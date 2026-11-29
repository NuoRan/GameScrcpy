#include "BlueprintModel.h"

#include "AppSettings.h"

#include <gs/bp/Api.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QObject>
#include <QSignalBlocker>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QThreadPool>
#include <QTranslator>
#include <QVariant>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

using gs::app::BlueprintModel;
using gs::app::TextChange;

namespace {

class FakeText final : public QObject, public gs::app::BlueprintText
{
    Q_OBJECT
    Q_INTERFACES(gs::app::BlueprintText)
    Q_PROPERTY(QString path READ path CONSTANT FINAL)
    Q_PROPERTY(QString name READ name CONSTANT FINAL)
    Q_PROPERTY(bool readOnly READ readOnly CONSTANT FINAL)
    Q_PROPERTY(bool recorded READ recorded CONSTANT FINAL)
    Q_PROPERTY(QString keyControl READ keyControl WRITE setKeyControl NOTIFY keyControlChanged FINAL)

public:
    explicit FakeText(QString text, QString path = QStringLiteral("logic.gsbp"))
        : m_text(std::move(text))
        , m_path(std::move(path))
    {
        m_editor.setPlainText(m_text);
        m_editor.setModified(false);
        connect(&m_editor, &QTextDocument::contentsChanged, this, &FakeText::follow);
    }

    [[nodiscard]] QString text() const override { return m_text; }

    bool edit(std::span<const TextChange> changes) override
    {
        QString next = m_text;
        std::vector<TextChange> ordered(changes.begin(), changes.end());
        std::ranges::stable_sort(ordered, {}, &TextChange::start);
        for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
            if (it->start < 0 || it->end < it->start || it->end > next.size()) {
                return false;
            }
            next.replace(it->start, it->end - it->start, it->text);
        }
        ++m_edits;
        m_text = next;
        {
            const QSignalBlocker blocker(&m_editor);
            QTextCursor cursor(&m_editor);
            cursor.beginEditBlock();
            cursor.select(QTextCursor::Document);
            cursor.insertText(next);
            cursor.endEditBlock();
        }
        emit textChanged();
        return true;
    }

    [[nodiscard]] QTextDocument* editor() const override { return const_cast<QTextDocument*>(&m_editor); }
    [[nodiscard]] QString path() const { return m_path; }
    [[nodiscard]] QString name() const { return m_path.section(u'/', -1); }
    [[nodiscard]] bool readOnly() const { return false; }
    [[nodiscard]] bool recorded() const { return false; }
    [[nodiscard]] int edits() const noexcept { return m_edits; }
    [[nodiscard]] QString keyControl() const { return m_keyControl; }
    void setKeyControl(const QString& control)
    {
        if (control == m_keyControl) {
            return;
        }
        m_keyControl = control;
        emit keyControlChanged();
    }

    void type(const QString& text)
    {
        m_text = text;
        const QSignalBlocker blocker(&m_editor);
        m_editor.setPlainText(text);
        m_editor.setModified(false);
        emit textChanged();
    }

    void save() { emit saved(); }

signals:
    void textChanged();
    void saved();
    void keyControlChanged();

private:
    void follow()
    {
        QString next = m_editor.toRawText();
        next.replace(QChar(QChar::ParagraphSeparator), QChar(u'\n'));
        next.replace(QChar(QChar::LineSeparator), QChar(u'\n'));
        if (next == m_text) {
            return;
        }
        m_text = std::move(next);
        emit textChanged();
    }

    QString m_text;
    QString m_path;
    QString m_keyControl;
    int m_edits = 0;
    QTextDocument m_editor;
};

struct Application {
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            app = std::make_unique<QCoreApplication>(argc, argv.data());
        }
    }

    int argc = 1;
    std::vector<char*> argv{const_cast<char*>("gs_app_tests"), nullptr};
    std::unique_ptr<QCoreApplication> app;
};

class MarkingTranslator final : public QTranslator
{
public:
    explicit MarkingTranslator(QString prefix) : m_prefix(std::move(prefix))
    {
        QCoreApplication::installTranslator(this);
    }
    ~MarkingTranslator() override { QCoreApplication::removeTranslator(this); }

    [[nodiscard]] bool isEmpty() const override { return false; }

    [[nodiscard]] QString translate(const char* context, const char* sourceText, const char*, int) const override
    {
        if (QString::fromLatin1(context) != QStringLiteral("Blueprint")) {
            return {};
        }
        return m_prefix + QString::fromUtf8(sourceText);
    }

private:
    QString m_prefix;
};

struct DataFolder {
    explicit DataFolder(const QString& folder)
        : previous(qgetenv("GS_DATA_DIR"))
    {
        qputenv("GS_DATA_DIR", folder.toUtf8());
    }
    ~DataFolder()
    {
        if (previous.isEmpty()) {
            qunsetenv("GS_DATA_DIR");
        } else {
            qputenv("GS_DATA_DIR", previous);
        }
    }
    DataFolder(const DataFolder&) = delete;
    DataFolder& operator=(const DataFolder&) = delete;

    QByteArray previous;
};

const QString kBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[{"id":"v1","name":"holding","type":"bool","default":false,"category":"","description":"","keep":false,"editable":false,"public":false}],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":""}],"wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]},{"id":"f1","kind":"function","name":"Combo","public":true,"pure":false,"category":"","description":"","inputs":[],"outputs":[],"locals":[],"nodes":[{"id":"n3","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

QStringList pageKeys(const BlueprintModel& model)
{
    QStringList keys;
    for (const QVariant& value : model.pages()) {
        keys.push_back(value.toMap().value(QStringLiteral("key")).toString());
    }
    return keys;
}

int nodeCount(const BlueprintModel& model)
{
    return static_cast<int>(model.graph().value(QStringLiteral("nodes")).toList().size());
}

bool waitUntilLoaded(BlueprintModel& model, int ms = 30000)
{
    QElapsedTimer timer;
    timer.start();
    while (model.loading() && timer.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    return !model.loading();
}

QString sidebarText(const BlueprintModel& model)
{
    return QString::fromUtf8(QJsonDocument::fromVariant(model.sidebar()).toJson(QJsonDocument::Compact));
}

QString pageNamed(BlueprintModel& model, const QString& key)
{
    model.setPage(key);
    return model.page();
}

QVariantMap nodeKeyed(const BlueprintModel& model, const QString& key)
{
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        QVariantMap node = value.toMap();
        if (node.value(QStringLiteral("key")).toString() == key) {
            return node;
        }
    }
    return {};
}

QJsonObject parsed(const QString& text)
{
    return QJsonDocument::fromJson(text.toUtf8()).object();
}

bool hasInput(const BlueprintModel& model, const QString& key, const QString& pin)
{
    for (const QVariant& value : nodeKeyed(model, key).value(QStringLiteral("inputs")).toList()) {
        if (value.toMap().value(QStringLiteral("name")).toString() == pin) {
            return true;
        }
    }
    return false;
}

bool hasOutput(const BlueprintModel& model, const QString& key, const QString& pin)
{
    for (const QVariant& value : nodeKeyed(model, key).value(QStringLiteral("outputs")).toList()) {
        if (value.toMap().value(QStringLiteral("name")).toString() == pin) {
            return true;
        }
    }
    return false;
}

class FakeBench final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString folder READ folder CONSTANT FINAL)
    Q_PROPERTY(QVariantList files READ files CONSTANT FINAL)

public:
    explicit FakeBench(QString folder) : m_folder(std::move(folder)) {}

    [[nodiscard]] QString folder() const { return m_folder; }
    [[nodiscard]] QVariantList files() const { return {}; }

signals:
    void filesChanged();
    void sourcesChanged();

private:
    QString m_folder;
};

}

TEST_CASE("R10 BP-APP-101 a .gsbp document publishes its pages and the graph")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(model.problem().isEmpty());
    CHECK(model.problemLine() == 0);
    CHECK(model.compileState() == QStringLiteral("ok"));
    CHECK(model.errorCount() == 0);
    CHECK(model.results().isEmpty());
    const QStringList keys = pageKeys(model);
    REQUIRE(keys.size() == 2);
    CHECK_FALSE(model.page().isEmpty());

    CHECK(model.page() == QStringLiteral("g1"));
    CHECK(nodeCount(model) == 2);

    const QString functionPage = pageNamed(model, QStringLiteral("f1"));
    CHECK(functionPage == QStringLiteral("f1"));
    CHECK(nodeCount(model) == 1);
    CHECK(model.page() == functionPage);
    CHECK_FALSE(model.crumbs().isEmpty());
    model.setPage(QStringLiteral("g1"));
    CHECK(nodeKeyed(model, QStringLiteral("n2")).value(QStringLiteral("key")).toString() == QStringLiteral("n2"));
    CHECK(hasInput(model, QStringLiteral("n2"), QStringLiteral("duration")));
    CHECK_FALSE(model.check(QStringLiteral("n1"), QStringLiteral("then"), QStringLiteral("n2"),
                            QStringLiteral("duration")).isEmpty());
    CHECK(model.viewState().value(QStringLiteral("zoom")).toDouble() == doctest::Approx(1.0));

    CHECK_FALSE(model.graph().isEmpty());
    CHECK_FALSE(model.sidebar().isEmpty());
}

TEST_CASE("R12: a blueprint republishes its translated titles when the interface language changes")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    {
        const MarkingTranslator first(QStringLiteral("A:"));
        model.setDocument(&text);
        REQUIRE(model.ready());
        CHECK(nodeKeyed(model, QStringLiteral("n1")).value(QStringLiteral("title")).toString().startsWith(
            QStringLiteral("A:")));
        CHECK(nodeKeyed(model, QStringLiteral("n2")).value(QStringLiteral("title")).toString().startsWith(
            QStringLiteral("A:")));
    }
    int graphSignals = 0;
    QObject::connect(&model, &BlueprintModel::graphChanged, &model, [&graphSignals] { ++graphSignals; });
    {
        const MarkingTranslator second(QStringLiteral("B:"));
        model.retranslate();
        CHECK(graphSignals > 0);
        CHECK(nodeKeyed(model, QStringLiteral("n1")).value(QStringLiteral("title")).toString().startsWith(
            QStringLiteral("B:")));
        CHECK(nodeKeyed(model, QStringLiteral("n2")).value(QStringLiteral("title")).toString().startsWith(
            QStringLiteral("B:")));
    }
}

TEST_CASE("R12: undo and redo republish the graph and the sidebar from the text they restored")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    REQUIRE(nodeCount(model) == 2);
    CHECK_FALSE(sidebarText(model).isEmpty());

    int graphSignals = 0;
    QObject::connect(&model, &BlueprintModel::graphChanged, &model, [&graphSignals] { ++graphSignals; });

    CHECK(model.add(QStringLiteral("flow.delay"), 600.0, 60.0, QString(), QString())
              .value(QStringLiteral("problem"))
              .toString()
              .isEmpty());
    const int afterAdd = nodeCount(model);
    CHECK(afterAdd == 3);
    graphSignals = 0;

    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(model.graph().value(QStringLiteral("nodes")).toList().size() == 2);
    CHECK(nodeCount(model) == 2);
    CHECK(graphSignals > 0);
    CHECK(text.text() == kBlueprint);

    graphSignals = 0;
    CHECK(model.redo());
    QCoreApplication::processEvents();
    CHECK(nodeCount(model) == 3);
    CHECK(graphSignals > 0);
    CHECK(text.text().contains(QStringLiteral("flow.delay")));

    CHECK(model.renameMember(QStringLiteral("graph:g1"), QStringLiteral("Renamed")).isEmpty());
    CHECK(sidebarText(model).contains(QStringLiteral("Renamed")));
    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK_FALSE(sidebarText(model).contains(QStringLiteral("Renamed")));
    CHECK(sidebarText(model).contains(QStringLiteral("Event Graph")));
}

TEST_CASE("R10 BP-APP-102 one edit writes the whole file once and undo restores it")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK_FALSE(model.canUndo());

    CHECK(model.setValue(QStringLiteral("n2"), QStringLiteral("duration"), 800).isEmpty());
    CHECK(text.edits() == 1);
    CHECK(text.text() != kBlueprint);
    CHECK(text.text().endsWith(u'\n'));
    const QJsonArray nodes = parsed(text.text()).value(QStringLiteral("graphs")).toArray().at(0).toObject()
                                 .value(QStringLiteral("nodes")).toArray();
    REQUIRE(nodes.size() == 2);
    CHECK(nodes.at(1).toObject().value(QStringLiteral("values")).toObject()
              .value(QStringLiteral("duration")).toInt() == 800);

    CHECK(model.canUndo());
    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kBlueprint);
    CHECK_FALSE(model.canUndo());
    CHECK(model.canRedo());
    CHECK(model.graph().value(QStringLiteral("readOnly")).toBool() == false);

    CHECK(model.redo());
    QCoreApplication::processEvents();
    CHECK(text.text().contains(QStringLiteral("\"duration\": 800")));
    CHECK(hasInput(model, QStringLiteral("n2"), QStringLiteral("duration")));
}

TEST_CASE("R10 BP-APP-103 a change made outside the model is read again")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    REQUIRE(nodeCount(model) == 2);

    QString edited = kBlueprint;
    edited.replace(QStringLiteral("\"id\":\"n2\",\"type\":\"flow.delay\""),
                   QStringLiteral("\"id\":\"n2\",\"type\":\"flow.stop\""));
    edited.replace(QStringLiteral("\"values\":{\"duration\":500}"), QStringLiteral("\"values\":{}"));
    text.type(edited);
    QCoreApplication::processEvents();
    CHECK(model.problem().isEmpty());
    CHECK(hasInput(model, QStringLiteral("n2"), QStringLiteral("exec")));
    CHECK_FALSE(hasInput(model, QStringLiteral("n2"), QStringLiteral("duration")));
}

TEST_CASE("R10 BP-APP-104 a file that cannot be read keeps the last good graph read only")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    REQUIRE(nodeCount(model) == 2);
    const int edits = text.edits();

    text.type(QStringLiteral("{\"format\":\"gamescrcpy.blueprint\","));
    QCoreApplication::processEvents();
    CHECK_FALSE(model.problem().isEmpty());
    CHECK(model.ready());
    CHECK(model.graph().value(QStringLiteral("readOnly")).toBool());
    CHECK(nodeCount(model) == 2);
    CHECK(model.setValue(QStringLiteral("n2"), QStringLiteral("duration"), 900).isEmpty());
    CHECK(text.edits() == edits);

    text.type(kBlueprint);
    QCoreApplication::processEvents();
    CHECK(model.problem().isEmpty());
    CHECK_FALSE(model.graph().value(QStringLiteral("readOnly")).toBool());
}

TEST_CASE("R12: a key file that is not on disk yet still knows which component it belongs to")
{
    const Application application;
    QTemporaryDir profile;
    REQUIRE(profile.isValid());
    QFile json(QDir(profile.path()).filePath(QStringLiteral("profile.json")));
    REQUIRE(json.open(QIODevice::WriteOnly | QIODevice::Truncate));
    json.write(R"({"format":"gamescrcpy.profile","version":3,"controls":[
        {"id":"fire","name":"Fire","type":"hold","inputs":{"press":"KeyF"}}]})");
    json.close();
    FakeBench bench(profile.path());

    const QString keyFile = QStringLiteral("按键/F Fire.gsbp");
    FakeText text(QStringLiteral(R"json({"format":"gamescrcpy.blueprint","version":2,"kind":"control",
        "control":"fire","graphs":[{"id":"g1","kind":"event","nodes":[
        {"id":"n1","type":"event.control","x":40,"y":60,"data":{"event":"onPress"},"values":{},"comment":""},
        {"id":"n2","type":"default.action","x":300,"y":60,"data":{},"values":{},"comment":""}],
        "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json"),
             keyFile);
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(model.errorCount() > 0);

    text.setKeyControl(QStringLiteral("fire"));
    CHECK(model.errorCount() == 0);
}

TEST_CASE("R10 BP-APP-105 the page, its view and the open page survive a reopen")
{
    const Application application;
    QTemporaryDir profile;
    QTemporaryDir data;
    REQUIRE(profile.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    FakeBench bench(profile.path());
    QString secondary;
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        secondary = pageNamed(model, QStringLiteral("f1"));
        REQUIRE(secondary == QStringLiteral("f1"));
        model.setPage(secondary);
        model.setView(120, 80, 1.25);
        text.save();
    }
    CHECK(QFile::exists(QDir(data.path()).filePath(QStringLiteral("blueprints/state.json"))));
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        CHECK(model.page() == secondary);
        CHECK(model.viewState().value(QStringLiteral("x")).toDouble() == doctest::Approx(120));
        CHECK(model.viewState().value(QStringLiteral("y")).toDouble() == doctest::Approx(80));
        CHECK(model.viewState().value(QStringLiteral("zoom")).toDouble() == doctest::Approx(1.25));
    }
}

TEST_CASE("R10 BP-APP-106 a node the version does not know is an error that names it")
{
    const Application application;
    QString broken = kBlueprint;
    broken.replace(QStringLiteral("\"type\":\"flow.delay\""), QStringLiteral("\"type\":\"flow.future\""));
    FakeText text(broken);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(model.compileState() == QStringLiteral("errors"));
    CHECK(model.errorCount() >= 1);
    CHECK_FALSE(model.results().isEmpty());
    bool named = false;
    bool titled = false;
    for (const QVariant& value : model.results()) {
        const QVariantMap row = value.toMap();
        if (row.value(QStringLiteral("node")).toString() != QStringLiteral("n2")) {
            continue;
        }
        named = true;
        titled = row.value(QStringLiteral("pageTitle")).toString() == QStringLiteral("Event Graph");
    }
    CHECK(named);
    CHECK(titled);
}

TEST_CASE("R10 BP-APP-107 find lists what matches and focusing a node switches to its page")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK_FALSE(model.find(QStringLiteral("Wait")).isEmpty());

    const QString eventPage = pageNamed(model, QStringLiteral("g1"));
    REQUIRE(eventPage == QStringLiteral("g1"));
    QString focused;
    QObject::connect(&model, &BlueprintModel::focusRequested,
                     [&focused](const QString& key) { focused = key; });
    model.focusNode(QStringLiteral("n3"));
    CHECK(focused == QStringLiteral("n3"));
    CHECK(model.selection() == QStringList{QStringLiteral("n3")});
    CHECK(model.page() != eventPage);
    CHECK(nodeCount(model) == 1);
}

TEST_CASE("R10 BP-APP-108 the marks of a draft compare its blocks with the blocks of the version in use")
{
    const Application application;
    const QString draft = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n4","type":"flow.stop","x":300,"y":60,"data":{},"values":{},"comment":""}],"wires":[{"from":["n1","then"],"to":["n4","exec"]}],"comments":[]},{"id":"f1","kind":"function","name":"Combo","public":true,"pure":false,"category":"","description":"","inputs":[],"outputs":[],"locals":[],"nodes":[{"id":"n3","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");
    FakeText text(draft);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    CHECK(model.diffRemoved().isEmpty());

    model.setDiffBase(draft);
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        CHECK(value.toMap().value(QStringLiteral("diff")).toString().isEmpty());
    }
    CHECK(model.diffRemoved().isEmpty());

    model.setDiffBase(kBlueprint);
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        const QVariantMap node = value.toMap();
        const QString key = node.value(QStringLiteral("key")).toString();
        const QString mark = node.value(QStringLiteral("diff")).toString();
        const QString expected = key == QStringLiteral("n4") ? QStringLiteral("added")
                               : key == QStringLiteral("n1") ? QStringLiteral("changed")
                                                             : QString();
        CHECK(mark == expected);
    }
    REQUIRE(model.diffRemoved().size() == 1);
    CHECK(model.diffRemoved().front().toMap().value(QStringLiteral("key")).toString() == QStringLiteral("n2"));
    CHECK(model.diffRemoved().front().toMap().value(QStringLiteral("title")).toString() == QStringLiteral("Wait"));

    model.setDiffBase(QString());
    CHECK(model.diffRemoved().isEmpty());
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        CHECK(value.toMap().value(QStringLiteral("diff")).toString().isEmpty());
    }
}

TEST_CASE("R10 BP-APP-109 a diff base that cannot be read leaves the canvas unmarked")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));

    model.setDiffBase(QStringLiteral("{\"format\":"));
    CHECK(model.diffRemoved().isEmpty());
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        CHECK(value.toMap().value(QStringLiteral("diff")).toString().isEmpty());
    }
}

TEST_CASE("R10 BP-APP-111 references are searched in the file and in the whole profile")
{
    const Application application;
    QTemporaryDir profile;
    REQUIRE(profile.isValid());
    const QString logic = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[{"id":"g1","kind":"event","name":"","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n2","type":"call.api","x":300,"y":60,"data":{"member":"touch.tap"},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");
    const QString fire = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"control","control":"fire","graphs":[{"id":"g2","kind":"event","name":"","nodes":[{"id":"n2","type":"call.api","x":300,"y":60,"data":{"member":"touch.tap"},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");
    {
        QDir folder(profile.path());
        REQUIRE(folder.mkpath(QStringLiteral("controls")));
        QFile first(folder.filePath(QStringLiteral("logic.gsbp")));
        REQUIRE(first.open(QIODevice::WriteOnly));
        first.write(logic.toUtf8());
    }
    {
        QFile second(QDir(profile.path()).filePath(QStringLiteral("controls/fire.gsbp")));
        REQUIRE(second.open(QIODevice::WriteOnly));
        second.write(fire.toUtf8());
    }
    FakeBench bench(profile.path());
    FakeText text(logic);
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(model.referenceTargets(QStringLiteral("n2")) == QStringList{QStringLiteral("api:touch.tap")});
    CHECK(model.referenceTargets(QStringLiteral("n1")).isEmpty());
    CHECK(model.referenceTargets(QStringLiteral("nope")).isEmpty());

    model.findReferences(QStringLiteral("api:touch.tap"), false);
    QVariantMap references = model.blueprintReferences();
    CHECK(references.value(QStringLiteral("open")).toBool());
    CHECK(references.value(QStringLiteral("scope")).toString() == QStringLiteral("blueprint"));
    CHECK(references.value(QStringLiteral("name")).toString() == QStringLiteral("Tap at Position"));
    CHECK(references.value(QStringLiteral("count")).toInt() == 1);
    REQUIRE(references.value(QStringLiteral("rows")).toList().size() == 1);
    QVariantMap row = references.value(QStringLiteral("rows")).toList().at(0).toMap();
    CHECK(row.value(QStringLiteral("node")).toString() == QStringLiteral("n2"));
    CHECK(row.value(QStringLiteral("here")).toBool());
    CHECK_FALSE(row.value(QStringLiteral("detail")).toString().isEmpty());

    model.setReferenceScope(true);
    references = model.blueprintReferences();
    CHECK(references.value(QStringLiteral("scope")).toString() == QStringLiteral("profile"));
    CHECK(references.value(QStringLiteral("count")).toInt() == 2);
    const QVariantList rows = references.value(QStringLiteral("rows")).toList();
    REQUIRE(rows.size() == 2);
    CHECK(rows.at(0).toMap().value(QStringLiteral("file")).toString() == QStringLiteral("controls/fire.gsbp"));
    CHECK(rows.at(0).toMap().value(QStringLiteral("fileName")).toString() == QStringLiteral("fire.gsbp"));
    CHECK(rows.at(0).toMap().value(QStringLiteral("here")).toBool() == false);
    CHECK(rows.at(1).toMap().value(QStringLiteral("file")).toString() == QStringLiteral("logic.gsbp"));
    CHECK(rows.at(1).toMap().value(QStringLiteral("here")).toBool());

    model.findReferences(QStringLiteral("api:nothing"), false);
    CHECK(model.blueprintReferences().value(QStringLiteral("count")).toInt() == 0);
    CHECK(model.blueprintReferences().value(QStringLiteral("name")).toString() == QStringLiteral("api:nothing"));

    model.closeReferences();
    CHECK_FALSE(model.blueprintReferences().value(QStringLiteral("open")).toBool());
}

TEST_CASE("R10 BP-APP-109 bookmarks are set, jumped to, renamed, dropped and kept across a reload")
{
    const Application application;
    QTemporaryDir profile;
    QTemporaryDir data;
    REQUIRE(profile.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    FakeBench bench(profile.path());
    QString secondary;
    QString bookmarkId;
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        const QString eventPage = pageNamed(model, QStringLiteral("g1"));
        secondary = pageNamed(model, QStringLiteral("f1"));
        REQUIRE(eventPage == QStringLiteral("g1"));
        REQUIRE(secondary == QStringLiteral("f1"));
        CHECK_FALSE(model.jumpBookmark(3));
        model.setPage(secondary);
        model.setView(140, 60, 1.5);
        model.setBookmark(3);
        CHECK(model.bookmarks().size() == 1);
        QVariantMap bookmark = model.bookmarks().at(0).toMap();
        CHECK(bookmark.value(QStringLiteral("number")).toInt() == 3);
        CHECK(bookmark.value(QStringLiteral("page")).toString() == secondary);
        CHECK(bookmark.value(QStringLiteral("name")).toString() == QStringLiteral("Bookmark 3"));
        CHECK(bookmark.value(QStringLiteral("valid")).toBool());
        CHECK(bookmark.value(QStringLiteral("x")).toDouble() == doctest::Approx(140));
        bookmarkId = bookmark.value(QStringLiteral("id")).toString();
        CHECK_FALSE(bookmarkId.isEmpty());

        bool sectionFound = false;
        for (const QVariant& value : model.sidebar()) {
            const QVariantMap section = value.toMap();
            if (section.value(QStringLiteral("key")).toString() != QStringLiteral("bookmarks")) {
                continue;
            }
            sectionFound = true;
            CHECK(section.value(QStringLiteral("title")).toString() == QStringLiteral("Bookmarks"));
            const QVariantList items = section.value(QStringLiteral("items")).toList();
            REQUIRE(items.size() == 1);
            CHECK(items.at(0).toMap().value(QStringLiteral("key")).toString()
                  == QStringLiteral("bookmark:") + bookmarkId);
            CHECK(items.at(0).toMap().value(QStringLiteral("badge")).toString()
                  == QStringLiteral("Ctrl+3 \u00B7 Combo"));
            CHECK(items.at(0).toMap().value(QStringLiteral("disabled")).toBool() == false);
        }
        CHECK(sectionFound);

        model.setPage(eventPage);
        CHECK(model.jumpBookmark(3));
        CHECK(model.page() == secondary);
        CHECK(model.viewState().value(QStringLiteral("zoom")).toDouble() == doctest::Approx(1.5));
        CHECK(model.jumpBookmarkId(bookmarkId));

        model.setView(20, 30, 1.0);
        model.setBookmark(3);
        CHECK(model.bookmarks().size() == 1);
        CHECK(model.bookmarks().at(0).toMap().value(QStringLiteral("page")).toString() == secondary);
        CHECK(model.bookmarks().at(0).toMap().value(QStringLiteral("name")).toString()
              == QStringLiteral("Bookmark 3"));

        CHECK(model.renameBookmark(bookmarkId, QStringLiteral("combo start")).isEmpty());
        CHECK(model.bookmarks().at(0).toMap().value(QStringLiteral("name")).toString()
              == QStringLiteral("combo start"));
        CHECK(model.addBookmark(QStringLiteral("second")).isEmpty());
        CHECK(model.bookmarks().size() == 2);
        CHECK(model.bookmarks().at(1).toMap().value(QStringLiteral("number")).toInt() == 0);
        CHECK(model.bookmarks().at(1).toMap().value(QStringLiteral("name")).toString()
              == QStringLiteral("second"));
        text.save();
    }
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        REQUIRE(model.bookmarks().size() == 2);
        CHECK(model.bookmarks().at(0).toMap().value(QStringLiteral("name")).toString()
              == QStringLiteral("combo start"));
        CHECK(model.jumpBookmark(3));

        QString withoutFunction = kBlueprint;
        const int at = withoutFunction.indexOf(QStringLiteral(",{\"id\":\"f1\""));
        REQUIRE(at > 0);
        withoutFunction = withoutFunction.left(at) + QStringLiteral("]}");
        text.type(withoutFunction);
        QCoreApplication::processEvents();
        REQUIRE(model.ready());
        REQUIRE(model.bookmarks().size() == 2);
        CHECK(model.bookmarks().at(0).toMap().value(QStringLiteral("valid")).toBool() == false);
        CHECK_FALSE(model.jumpBookmark(3));
        bool disabled = false;
        for (const QVariant& value : model.sidebar()) {
            const QVariantMap section = value.toMap();
            if (section.value(QStringLiteral("key")).toString() != QStringLiteral("bookmarks")) {
                continue;
            }
            for (const QVariant& item : section.value(QStringLiteral("items")).toList()) {
                disabled = disabled || item.toMap().value(QStringLiteral("disabled")).toBool();
            }
        }
        CHECK(disabled);

        text.type(kBlueprint);
        QCoreApplication::processEvents();
        REQUIRE(model.ready());
        CHECK(model.bookmarks().at(0).toMap().value(QStringLiteral("valid")).toBool());
        CHECK(model.deleteBookmark(bookmarkId).isEmpty());
        CHECK(model.bookmarks().size() == 1);
        CHECK(model.jumpBookmarkId(bookmarkId) == false);
    }
}

TEST_CASE("R10 BP-APP-110 a timeline node gives its settings to the editor and takes its tracks back")
{
    const Application application;
    QString json = kBlueprint;
    const QString delay = QStringLiteral(
        "{\"id\":\"n2\",\"type\":\"flow.delay\",\"x\":300,\"y\":60,\"data\":{},\"values\":{\"duration\":500},\"comment\":\"\"}");
    const QString timeline = QStringLiteral(
        "{\"id\":\"n2\",\"type\":\"flow.timeline\",\"x\":300,\"y\":60,\"data\":{\"name\":\"Swipe\",\"length\":2,"
        "\"loop\":false,\"autoPlay\":false,\"tracks\":[{\"id\":\"k1\",\"name\":\"Speed\",\"kind\":\"float\","
        "\"keys\":[{\"t\":0,\"v\":0,\"interp\":\"linear\"},{\"t\":2,\"v\":1,\"interp\":\"linear\"}]}]},"
        "\"values\":{},\"comment\":\"\"}");
    REQUIRE(json.contains(delay));
    json.replace(delay, timeline);
    FakeText text(json);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setSelection({QStringLiteral("n2")});
    const QVariantMap loaded = model.timeline(QStringLiteral("n2"));
    CHECK(loaded.value(QStringLiteral("known")).toBool());
    CHECK(loaded.value(QStringLiteral("name")).toString() == QStringLiteral("Swipe"));
    CHECK(loaded.value(QStringLiteral("length")).toDouble() == doctest::Approx(2.0));
    const QVariantList tracks = loaded.value(QStringLiteral("tracks")).toList();
    REQUIRE(tracks.size() == 1);
    QVariantMap edited = tracks[0].toMap();
    edited.insert(QStringLiteral("name"), QStringLiteral("Fast"));
    CHECK(model.editTimeline(QStringLiteral("n2"), QStringLiteral("tracks"), QVariantList{edited}).isEmpty());
    const QVariantList after = model.timeline(QStringLiteral("n2")).value(QStringLiteral("tracks")).toList();
    REQUIRE(after.size() == 1);
    CHECK(after[0].toMap().value(QStringLiteral("name")).toString() == QStringLiteral("Fast"));
    bool loopNamed = false;
    for (const QVariant& group : model.details().value(QStringLiteral("groups")).toList()) {
        for (const QVariant& entry : group.toMap().value(QStringLiteral("fields")).toList()) {
            const QVariantMap field = entry.toMap();
            if (field.value(QStringLiteral("name")).toString() == QStringLiteral("loop")) {
                loopNamed = field.value(QStringLiteral("kind")).toString() == QStringLiteral("toggle")
                            && field.value(QStringLiteral("label")).toString() == QStringLiteral("Loop");
            }
        }
    }
    CHECK(loopNamed);
    CHECK_FALSE(model.editTimeline(QStringLiteral("n2"), QStringLiteral("length"), 0).isEmpty());
    CHECK(model.timeline(QStringLiteral("n2")).value(QStringLiteral("name")).toString() == QStringLiteral("Swipe"));
    CHECK(model.timeline(QStringLiteral("missing")).isEmpty());
}

TEST_CASE("R10 BP-APP-130 the model collapses blocks into a graph, expands it again and makes a macro")
{
    const Application application;
    const QString chain = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":""},{"id":"n3","type":"flow.doOnce","x":560,"y":60,"data":{"startClosed":false},"values":{},"comment":""}],"wires":[{"from":["n1","then"],"to":["n2","exec"]},{"from":["n2","then"],"to":["n3","exec"]}],"comments":[]}]})json");
    FakeText text(chain);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    const QString eventPage = pageNamed(model, QStringLiteral("g1"));
    REQUIRE(eventPage == QStringLiteral("g1"));
    CHECK(model.collapseNodes(QStringList{QStringLiteral("n2")}).isEmpty());
    REQUIRE(nodeCount(model) == 3);
    QString collapsedKey;
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        const QVariantMap node = value.toMap();
        if (node.value(QStringLiteral("kind")).toString() == QStringLiteral("collapsed")) {
            collapsedKey = node.value(QStringLiteral("key")).toString();
        }
    }
    REQUIRE_FALSE(collapsedKey.isEmpty());
    CHECK(pageKeys(model).size() == 1);
    CHECK(model.page() == eventPage);
    CHECK(model.expandNode(collapsedKey).isEmpty());
    REQUIRE(nodeCount(model) == 3);
    CHECK(model.nodeAt(collapsedKey).isEmpty());

    CHECK(model.collapseToMacro(QStringList{QStringLiteral("n2")}).isEmpty());
    REQUIRE(nodeCount(model) == 3);
    QString callKey;
    for (const QVariant& value : model.graph().value(QStringLiteral("nodes")).toList()) {
        const QVariantMap node = value.toMap();
        if (node.value(QStringLiteral("kind")).toString() == QStringLiteral("macro")) {
            callKey = node.value(QStringLiteral("key")).toString();
        }
    }
    REQUIRE_FALSE(callKey.isEmpty());
    bool macroSection = false;
    for (const QVariant& value : model.sidebar()) {
        const QVariantMap section = value.toMap();
        if (section.value(QStringLiteral("key")).toString() == QStringLiteral("macros")
            && section.value(QStringLiteral("count")).toString() == QStringLiteral("1")) {
            macroSection = true;
        }
    }
    CHECK(macroSection);
    CHECK(model.open(callKey) == model.page());
    CHECK(pageKeys(model).size() == 2);
    CHECK(nodeCount(model) == 3);
}

namespace {

QVariantMap detailFieldOf(const BlueprintModel& model, const QString& name)
{
    for (const QVariant& group : model.details().value(QStringLiteral("groups")).toList()) {
        for (const QVariant& field : group.toMap().value(QStringLiteral("fields")).toList()) {
            if (field.toMap().value(QStringLiteral("name")).toString() == name) {
                return field.toMap();
            }
        }
    }
    return {};
}

}

TEST_CASE("R10 BP-APP-110 a function page shows and edits its inputs without a selection")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setPage(QStringLiteral("f1"));
    model.setSelection({});
    CHECK(model.details().value(QStringLiteral("title")).toString() == QStringLiteral("Combo"));
    const QVariantMap inputs = detailFieldOf(model, QStringLiteral("inputs"));
    REQUIRE_FALSE(inputs.isEmpty());
    CHECK(inputs.value(QStringLiteral("kind")).toString() == QStringLiteral("params"));
    CHECK(inputs.value(QStringLiteral("defaults")).toBool());
    CHECK(inputs.value(QStringLiteral("newName")).toString() == QStringLiteral("NewParam"));
    CHECK(inputs.value(QStringLiteral("types")).toList().size() >= 12);
    CHECK(inputs.value(QStringLiteral("value")).toList().isEmpty());
    CHECK_FALSE(detailFieldOf(model, QStringLiteral("outputs")).isEmpty());
    CHECK_FALSE(detailFieldOf(model, QStringLiteral("locals")).isEmpty());

    QVariantMap row{{QStringLiteral("name"), QStringLiteral("times")},
                    {QStringLiteral("type"), QStringLiteral("int")},
                    {QStringLiteral("defaultText"), QStringLiteral("4")}};
    CHECK(model.editDetail(QStringLiteral("inputs"), QVariantList{row}).isEmpty());
    CHECK(text.edits() == 1);
    CHECK(text.text().contains(QStringLiteral("\"name\": \"times\"")));
    const QVariantMap stored = detailFieldOf(model, QStringLiteral("inputs"));
    REQUIRE(stored.value(QStringLiteral("value")).toList().size() == 1);
    const QVariantMap made = stored.value(QStringLiteral("value")).toList().front().toMap();
    CHECK(made.value(QStringLiteral("name")).toString() == QStringLiteral("times"));
    CHECK(made.value(QStringLiteral("type")).toString() == QStringLiteral("int"));
    CHECK(made.value(QStringLiteral("default")).toInt() == 4);
    const QString id = made.value(QStringLiteral("id")).toString();
    CHECK_FALSE(id.isEmpty());

    CHECK(model.canUndo());
    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kBlueprint);
    CHECK(detailFieldOf(model, QStringLiteral("inputs")).value(QStringLiteral("value")).toList().isEmpty());

    const int edits = text.edits();
    QVariantMap bad{{QStringLiteral("name"), QStringLiteral("1bad")},
                    {QStringLiteral("type"), QStringLiteral("int")}};
    CHECK_FALSE(model.editDetail(QStringLiteral("inputs"), QVariantList{bad}).isEmpty());
    CHECK(text.edits() == edits);
    CHECK_FALSE(model.editDetail(QStringLiteral("outputs"), QStringLiteral("not a list")).isEmpty());
    CHECK(text.edits() == edits);
}

TEST_CASE("R10 BP-APP-111 one row change is one undo step on a function page")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setPage(QStringLiteral("f1"));
    model.setSelection({});

    QVariantList rows;
    rows.push_back(QVariantMap{{QStringLiteral("name"), QStringLiteral("first")},
                               {QStringLiteral("type"), QStringLiteral("int")}});
    CHECK(model.editDetail(QStringLiteral("inputs"), rows).isEmpty());
    CHECK(text.edits() == 1);
    const QString firstId = detailFieldOf(model, QStringLiteral("inputs"))
                                .value(QStringLiteral("value")).toList().front().toMap()
                                .value(QStringLiteral("id")).toString();
    REQUIRE_FALSE(firstId.isEmpty());

    rows.push_back(QVariantMap{{QStringLiteral("name"), QStringLiteral("second")},
                               {QStringLiteral("type"), QStringLiteral("text")}});
    CHECK(model.editDetail(QStringLiteral("inputs"), rows).isEmpty());
    CHECK(text.edits() == 2);

    QVariantList kept;
    kept.push_back(rows.front().toMap());
    CHECK(model.editDetail(QStringLiteral("inputs"), kept).isEmpty());
    CHECK(text.edits() == 3);
    const QVariantList now = detailFieldOf(model, QStringLiteral("inputs")).value(QStringLiteral("value")).toList();
    REQUIRE(now.size() == 1);
    CHECK(now.front().toMap().value(QStringLiteral("id")).toString() == firstId);

    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.edits() >= 3);
    CHECK(detailFieldOf(model, QStringLiteral("inputs")).value(QStringLiteral("value")).toList().size() == 2);
}

TEST_CASE("R10 BP-APP-112 an asynchronous model says it is loading until its environment is ready")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    int loadingSignals = 0;
    QObject::connect(&model, &BlueprintModel::loadingChanged, &model, [&loadingSignals] { ++loadingSignals; });
    CHECK(model.loading());
    CHECK_FALSE(model.ready());
    CHECK_FALSE(model.asynchronous());

    model.setAsynchronous(true);
    model.setDocument(&text);
    CHECK(model.asynchronous());
    CHECK(model.loading());
    CHECK_FALSE(model.ready());
    CHECK(model.pages().isEmpty());
    CHECK(model.graph().isEmpty());
    CHECK(text.edits() == 0);

    REQUIRE(waitUntilLoaded(model));
    CHECK(loadingSignals == 1);
    CHECK_FALSE(model.loading());
    REQUIRE(model.ready());
    CHECK(model.problem().isEmpty());
    CHECK(pageKeys(model).size() == 2);
    CHECK(model.page() == QStringLiteral("g1"));
    CHECK(nodeCount(model) == 2);
    CHECK(model.setValue(QStringLiteral("n2"), QStringLiteral("duration"), 700).isEmpty());
    CHECK(text.edits() == 1);
}

TEST_CASE("R10 BP-APP-113 an asynchronous model lands the same graph as a synchronous one")
{
    const Application application;
    FakeText readNow(kBlueprint);
    BlueprintModel plain;
    plain.setDocument(&readNow);
    REQUIRE(plain.ready());

    FakeText readLater(kBlueprint);
    BlueprintModel model;
    model.setAsynchronous(true);
    model.setDocument(&readLater);
    REQUIRE(waitUntilLoaded(model));
    REQUIRE(model.ready());
    CHECK(model.graph() == plain.graph());
    CHECK(model.sidebar() == plain.sidebar());
    CHECK(pageKeys(model) == pageKeys(plain));
    CHECK(model.page() == plain.page());
    CHECK(model.problem() == plain.problem());
}

TEST_CASE("R11: a failed script API read is not read again while the installed API spaces stay the same")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setApiSource([](const nlohmann::json&) { return std::shared_ptr<const gs::bp::Api>(); });
    model.setAsynchronous(true);
    model.setDocument(&text);
    REQUIRE(waitUntilLoaded(model));
    const int reads = model.apiReads();
    CHECK(reads >= 1);
    for (int round = 0; round < 40; ++round) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    CHECK(model.apiReads() == reads);
    CHECK(model.loading() == false);
}

TEST_CASE("R11: a case opens on the page its own file names, and a page another case left open does not reach it")
{
    const Application application;
    QTemporaryDir first;
    REQUIRE(first.isValid());
    {
        const DataFolder guard(first.path());
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setDocument(&text);
        REQUIRE(model.ready());
        model.setPage(QStringLiteral("f1"));
        CHECK(model.page() == QStringLiteral("f1"));
        CHECK(QFile::exists(QDir(first.path()).filePath(QStringLiteral("blueprints/state.json"))));
    }

    QTemporaryDir second;
    REQUIRE(second.isValid());
    const DataFolder guard(second.path());
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(model.page() == QStringLiteral("g1"));
    CHECK(nodeCount(model) == 2);
    CHECK(gs::app::dataDirectory() == std::filesystem::path(second.path().toStdWString()));
}

TEST_CASE("R11: an asynchronous model asks for its script API in the same turn it is given a document, not one event-loop turn later")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setApiSource([](const nlohmann::json&) { return std::shared_ptr<const gs::bp::Api>(); });
    model.setAsynchronous(true);
    CHECK(model.apiReads() == 0);
    model.setDocument(&text);
    CHECK(model.apiReads() == 1);
    CHECK(model.loading());
    REQUIRE(waitUntilLoaded(model));
    CHECK_FALSE(model.loading());
    CHECK(model.ready());
    CHECK(model.apiReads() == 1);
}

TEST_CASE("R11 BP-APP-1131 a pause and a pin value sent before the blueprint loads are applied when it does")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setAsynchronous(true);
    model.setDocument(&text);
    CHECK(model.loading());
    CHECK(model.pausedNode().isEmpty());
    CHECK(model.pinValues().isEmpty());

    model.pausedAt(QStringLiteral("n2"), QVariantMap{{QStringLiteral("duration"), QStringLiteral("0.5 s")}});

    REQUIRE(waitUntilLoaded(model));
    REQUIRE(model.ready());
    CHECK(model.pausedNode() == QStringLiteral("n2"));
    CHECK(model.pinValues().value(QStringLiteral("n2")).toMap().value(QStringLiteral("duration")).toString()
          == QStringLiteral("0.5 s"));
}

TEST_CASE("R11 BP-APP-1132 a page and a node asked for before the blueprint loads are honoured afterwards")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setAsynchronous(true);
    model.setDocument(&text);
    CHECK(model.pages().isEmpty());

    model.setPage(QStringLiteral("f1"));
    QString focused;
    QObject::connect(&model, &BlueprintModel::focusRequested,
                     [&focused](const QString& key) { focused = key; });
    model.focusNode(QStringLiteral("n3"));

    REQUIRE(waitUntilLoaded(model));
    REQUIRE(model.ready());
    CHECK(model.page() == QStringLiteral("f1"));
    CHECK(focused == QStringLiteral("n3"));
    CHECK(model.selection() == QStringList{QStringLiteral("n3")});
}

TEST_CASE("R11 BP-APP-1133 a pause sent before the load is dropped once the model is told it resumed")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setAsynchronous(true);
    model.setDocument(&text);
    model.pausedAt(QStringLiteral("n2"), QVariantMap{{QStringLiteral("duration"), QStringLiteral("0.5 s")}});
    model.resumed();
    REQUIRE(waitUntilLoaded(model));
    REQUIRE(model.ready());
    CHECK(model.pausedNode().isEmpty());
    CHECK(model.pinValues().isEmpty());
}

TEST_CASE("R12: an asynchronous model reads its environment once and does not read it again while nothing changes")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setAsynchronous(true);
    model.setDocument(&text);
    REQUIRE(waitUntilLoaded(model));
    int graphs = 0;
    QObject::connect(&model, &BlueprintModel::graphChanged, &model, [&graphs] { ++graphs; });
    for (int round = 0; round < 4; ++round) {
        QThreadPool::globalInstance()->waitForDone();
        QCoreApplication::sendPostedEvents();
    }
    CHECK(graphs == 0);
    CHECK(model.ready());
}

#include "BlueprintModelTests.moc"

namespace {

const QString kControlBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"control","control":"holdF","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

const QByteArray kInterfaceFile =
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"interface","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"f1","kind":"function","name":"takeDamage","category":"","description":"","inputs":[{"id":"p1","name":"amount","type":"float"}],"outputs":[{"id":"p2","name":"left","type":"float"}],"locals":[],"nodes":[{"id":"n1","type":"function.entry","x":40,"y":60},{"id":"n2","type":"function.return","x":360,"y":60}],"wires":[],"comments":[]}]})json";

}

TEST_CASE("R10 BP-APP-160 a component blueprint implements a profile interface and drops it again")
{
    const Application application;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    REQUIRE(root.mkpath(QStringLiteral("interfaces")));
    QFile file(root.filePath(QStringLiteral("interfaces/Damageable.gsbp")));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(kInterfaceFile);
    file.close();

    FakeText text(kControlBlueprint, QStringLiteral("controls/holdF.gsbp"));
    FakeBench bench(dir.path());
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(pageKeys(model).size() == 1);

    const QVariantList available = model.interfaces();
    REQUIRE(available.size() == 1);
    CHECK(available.first().toMap().value(QStringLiteral("name")).toString() == QStringLiteral("Damageable"));
    CHECK(available.first().toMap().value(QStringLiteral("implemented")).toBool() == false);
    CHECK(available.first().toMap().value(QStringLiteral("functions")).toInt() == 1);

    CHECK(model.addInterface(QStringLiteral("Damageable")).isEmpty());
    CHECK(text.edits() == 1);
    CHECK(pageKeys(model).size() == 2);
    CHECK(sidebarText(model).contains(QStringLiteral("Damageable")));
    CHECK(model.interfaces().first().toMap().value(QStringLiteral("implemented")).toBool());
    CHECK(model.addInterface(QStringLiteral("Damageable")) != QString());

    CHECK(model.removeInterface(QStringLiteral("Damageable")).isEmpty());
    CHECK(pageKeys(model).size() == 1);
    CHECK_FALSE(sidebarText(model).contains(QStringLiteral("Damageable")));
}

TEST_CASE("R10 BP-APP-170 a json value typed into the panel reaches the file and a wrong one is refused")
{
    const Application application;
    const QString withFind = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"call.api","x":40,"y":60,"data":{"member":"vision.find"},"values":{"image":"pickup"},"comment":""}],"wires":[],"comments":[]}]})json");
    FakeText text(withFind);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setSelection({QStringLiteral("n1")});

    QVariantMap options;
    for (const QVariant& group : model.details().value(QStringLiteral("groups")).toList()) {
        for (const QVariant& field : group.toMap().value(QStringLiteral("fields")).toList()) {
            const QVariantMap spec = field.toMap();
            if (spec.value(QStringLiteral("name")).toString() == QStringLiteral("options")) {
                options = spec;
            }
        }
    }
    REQUIRE_FALSE(options.isEmpty());
    CHECK(options.value(QStringLiteral("kind")).toString() == QStringLiteral("json"));
    CHECK(options.value(QStringLiteral("type")).toString() == QStringLiteral("object:FindOptions"));
    CHECK(options.value(QStringLiteral("isDefault")).toBool());

    CHECK(model.editDetail(QStringLiteral("options"), QVariantMap{{QStringLiteral("threshold"), 0.8}}).isEmpty());
    CHECK(text.edits() == 1);
    CHECK(text.text().contains(QStringLiteral("threshold")));

    QVariantMap written;
    for (const QVariant& group : model.details().value(QStringLiteral("groups")).toList()) {
        for (const QVariant& field : group.toMap().value(QStringLiteral("fields")).toList()) {
            if (field.toMap().value(QStringLiteral("name")).toString() == QStringLiteral("options")) {
                written = field.toMap();
            }
        }
    }
    CHECK_FALSE(written.isEmpty());
    CHECK(written.value(QStringLiteral("isDefault")).toBool() == false);
    CHECK(written.value(QStringLiteral("value")).toMap().value(QStringLiteral("threshold")).toDouble()
          == doctest::Approx(0.8));

    const QString before = text.text();
    const QString problem = model.editDetail(QStringLiteral("options"),
                                             QVariantMap{{QStringLiteral("threshold"), QStringLiteral("high")}});
    CHECK_FALSE(problem.isEmpty());
    CHECK(problem.contains(QStringLiteral("threshold")));
    CHECK(text.text() == before);
    CHECK(text.edits() == 1);
}

TEST_CASE("R10 BP-APP-171 a view change reaches the model, the state file and the next bookmark")
{
    const Application application;
    QTemporaryDir profile;
    QTemporaryDir data;
    REQUIRE(profile.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    FakeBench bench(profile.path());
    QString bookmarkId;
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        QVariantMap seen;
        int notices = 0;
        QObject::connect(&model, &BlueprintModel::viewStateChanged, [&model, &seen, &notices] {
            ++notices;
            seen = model.viewState();
        });
        model.setView(31.5, -12, 0.68);
        CHECK(notices == 1);
        CHECK(seen.value(QStringLiteral("x")).toDouble() == doctest::Approx(31.5));
        CHECK(seen.value(QStringLiteral("y")).toDouble() == doctest::Approx(-12));
        CHECK(seen.value(QStringLiteral("zoom")).toDouble() == doctest::Approx(0.68));

        model.setBookmark(4);
        REQUIRE(model.bookmarks().size() == 1);
        const QVariantMap bookmark = model.bookmarks().at(0).toMap();
        CHECK(bookmark.value(QStringLiteral("x")).toDouble() == doctest::Approx(31.5));
        CHECK(bookmark.value(QStringLiteral("y")).toDouble() == doctest::Approx(-12));
        CHECK(bookmark.value(QStringLiteral("zoom")).toDouble() == doctest::Approx(0.68));
        bookmarkId = bookmark.value(QStringLiteral("id")).toString();
        REQUIRE_FALSE(bookmarkId.isEmpty());

        const QString other = pageNamed(model, QStringLiteral("f1"));
        REQUIRE(other == QStringLiteral("f1"));
        CHECK(model.page() == other);
        CHECK(model.viewState().value(QStringLiteral("zoom")).toDouble() == doctest::Approx(1.0));
        notices = 0;
        CHECK(model.jumpBookmark(4));
        CHECK(notices == 1);
        CHECK(seen.value(QStringLiteral("x")).toDouble() == doctest::Approx(31.5));
        CHECK(seen.value(QStringLiteral("zoom")).toDouble() == doctest::Approx(0.68));
        CHECK(model.page() != other);
    }
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        CHECK(model.viewState().value(QStringLiteral("x")).toDouble() == doctest::Approx(31.5));
        CHECK(model.viewState().value(QStringLiteral("zoom")).toDouble() == doctest::Approx(0.68));
        REQUIRE(model.bookmarks().size() == 1);
        CHECK(model.jumpBookmarkId(bookmarkId));
        CHECK(model.viewState().value(QStringLiteral("y")).toDouble() == doctest::Approx(-12));
    }
}

TEST_CASE("R10 BP-APP-172 a bookmark takes the view the canvas reports with it")
{
    const Application application;
    QTemporaryDir profile;
    QTemporaryDir data;
    REQUIRE(profile.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    FakeBench bench(profile.path());
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setBookmarkAt(6, 12.5, -8, 0.5);
    REQUIRE(model.bookmarks().size() == 1);
    const QVariantMap bookmark = model.bookmarks().at(0).toMap();
    CHECK(bookmark.value(QStringLiteral("number")).toInt() == 6);
    CHECK(bookmark.value(QStringLiteral("x")).toDouble() == doctest::Approx(12.5));
    CHECK(bookmark.value(QStringLiteral("y")).toDouble() == doctest::Approx(-8));
    CHECK(bookmark.value(QStringLiteral("zoom")).toDouble() == doctest::Approx(0.5));
    CHECK(model.viewState().value(QStringLiteral("x")).toDouble() == doctest::Approx(12.5));
    CHECK(model.viewState().value(QStringLiteral("zoom")).toDouble() == doctest::Approx(0.5));
}

namespace {

const QString kMemberBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[{"id":"v1","name":"holding","type":"bool","default":false,"category":"","description":"","keep":false,"editable":false,"public":false},{"id":"v2","name":"spare","type":"int","default":0,"category":"","description":"","keep":false,"editable":false,"public":false}],"structs":[{"id":"t1","name":"Target","fields":[{"id":"p1","name":"where","type":"point","default":{"x":0.5,"y":0.5}}]}],"enums":[{"id":"t2","name":"Mode","options":["idle","fight"]}],"dispatchers":[{"id":"d1","name":"changed","params":[],"public":true}],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n2","type":"event.custom","x":40,"y":200,"data":{"name":"fired","params":[],"public":false},"values":{},"comment":""},{"id":"n3","type":"var.get","x":300,"y":60,"data":{"variable":"v1"},"values":{},"comment":""}],"wires":[],"comments":[]},{"id":"f1","kind":"function","name":"Combo","public":true,"pure":false,"category":"","description":"","inputs":[],"outputs":[],"locals":[],"nodes":[{"id":"n10","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n11","type":"function.return","x":360,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]},{"id":"x1","kind":"macro","name":"Burst","inputs":[{"id":"p7","name":"Exec","type":"exec"}],"outputs":[{"id":"p8","name":"Completed","type":"exec"}],"nodes":[{"id":"n20","type":"macro.entry","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n21","type":"macro.exit","x":420,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]},{"id":"c1","kind":"collapsed","name":"Part","owner":"n2","nodes":[{"id":"n30","type":"tunnel.entry","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n31","type":"tunnel.exit","x":360,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

const QString kGraphBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[{"id":"g1","kind":"event","name":"Main","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]},{"id":"g2","kind":"event","name":"Battle","nodes":[{"id":"n2","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

}

TEST_CASE("R12: undoing a delete brings the sidebar entry back without switching files")
{
    const Application application;
    FakeText text(kMemberBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(sidebarText(model).contains(QStringLiteral("\"def:Target\"")));

    int graphSignals = 0;
    QObject::connect(&model, &BlueprintModel::graphChanged, &model, [&graphSignals] { ++graphSignals; });
    CHECK(model.deleteMember(QStringLiteral("def:Target")).isEmpty());
    CHECK_FALSE(sidebarText(model).contains(QStringLiteral("\"def:Target\"")));

    graphSignals = 0;
    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(sidebarText(model).contains(QStringLiteral("\"def:Target\"")));
    CHECK(graphSignals > 0);
    CHECK(text.text() == kMemberBlueprint);
}

TEST_CASE("R10 BP-APP-120 the sidebar's members are renamed and deleted through the model")
{
    const Application application;
    FakeText text(kMemberBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());

    CHECK(model.renameMember(QStringLiteral("variable:v1"), QStringLiteral("hero")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"hero\"")));
    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kMemberBlueprint);

    CHECK(model.renameMember(QStringLiteral("event:n2"), QStringLiteral("fired2")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"fired2\"")));
    CHECK(model.renameMember(QStringLiteral("fn:f1"), QStringLiteral("Chain")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"Chain\"")));
    CHECK(model.renameMember(QStringLiteral("macro:x1"), QStringLiteral("Burst2")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"Burst2\"")));
    CHECK(model.renameMember(QStringLiteral("def:t1"), QStringLiteral("Mark")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"Mark\"")));
    CHECK(model.renameMember(QStringLiteral("dispatcher:d1"), QStringLiteral("changed2")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"changed2\"")));
    CHECK_FALSE(model.renameMember(QStringLiteral("variable:v1"), QStringLiteral("not a name")).isEmpty());
    CHECK_FALSE(model.renameMember(QStringLiteral("def:t1"), QStringLiteral("Mode")).isEmpty());

    CHECK_FALSE(model.deleteMember(QStringLiteral("variable:v1")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"holding\"")));
    CHECK(model.deleteMember(QStringLiteral("variable:v2")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"name\": \"spare\"")));
    CHECK(model.deleteMember(QStringLiteral("event:n2")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"type\": \"event.custom\"")));
    CHECK(model.deleteMember(QStringLiteral("fn:f1")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"name\": \"Chain\"")));
    CHECK(model.deleteMember(QStringLiteral("macro:x1")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"name\": \"Burst2\"")));
    CHECK(model.deleteMember(QStringLiteral("def:t1")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"name\": \"Mark\"")));
    CHECK(model.deleteMember(QStringLiteral("dispatcher:d1")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"name\": \"changed2\"")));
    CHECK_FALSE(model.deleteMember(QStringLiteral("def:t9")).isEmpty());

    CHECK(sidebarText(model).contains(QStringLiteral("variable:")));
    CHECK_FALSE(sidebarText(model).contains(QStringLiteral("variable:v2")));
}

TEST_CASE("R10: BP-APP-127 an event graph is renamed and deleted through the model")
{
    const Application application;
    FakeText text(kGraphBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    REQUIRE(model.pages().size() == 2);

    CHECK(model.renameMember(QStringLiteral("graph:g2"), QStringLiteral("Arena")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"name\": \"Arena\"")));
    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kGraphBlueprint);

    CHECK_FALSE(model.renameMember(QStringLiteral("graph:g2"), QStringLiteral("Main")).isEmpty());
    CHECK(text.text() == kGraphBlueprint);

    model.setPage(QStringLiteral("g2"));
    REQUIRE(model.page() == QStringLiteral("g2"));
    CHECK(model.deleteMember(QStringLiteral("graph:g2")).isEmpty());
    CHECK_FALSE(text.text().contains(QStringLiteral("\"id\": \"g2\"")));
    CHECK(model.page() == QStringLiteral("g1"));
    CHECK(model.pages().size() == 1);

    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kGraphBlueprint);
    CHECK(model.pages().size() == 2);

    CHECK(model.deleteMember(QStringLiteral("graph:g2")).isEmpty());
    CHECK(model.pages().size() == 1);
    const QString refusal = model.deleteMember(QStringLiteral("graph:g1"));
    CHECK_FALSE(refusal.isEmpty());
    CHECK(refusal.contains(QStringLiteral("event graph")));
    CHECK(text.text().contains(QStringLiteral("\"id\": \"g1\"")));
}

TEST_CASE("R10 BP-APP-122 the variables section keeps a new variable through page changes and a cleared selection")
{
    const Application application;
    FakeText text(kMemberBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());

    model.setPage(QStringLiteral("g1"));
    REQUIRE(model.page() == QStringLiteral("g1"));
    model.newVariable();
    REQUIRE(model.variableEditor().value(QStringLiteral("kind")).toString() == QStringLiteral("bool"));
    QVariantMap spec = model.variableEditor();
    spec.remove(QStringLiteral("default"));
    spec.insert(QStringLiteral("name"), QStringLiteral("score"));
    spec.insert(QStringLiteral("kind"), QStringLiteral("int"));
    spec.insert(QStringLiteral("type"), QStringLiteral("int"));
    spec.insert(QStringLiteral("value"), QStringLiteral("3"));
    CHECK(model.saveVariable(spec).isEmpty());

    const auto scoreKey = [&model]() {
        const QJsonArray sections = QJsonDocument::fromVariant(model.sidebar()).array();
        for (const QJsonValue& section : sections) {
            if (section.toObject().value(QStringLiteral("key")).toString() != QStringLiteral("vars")) {
                continue;
            }
            for (const QJsonValue& item : section.toObject().value(QStringLiteral("items")).toArray()) {
                if (item.toObject().value(QStringLiteral("title")).toString() == QStringLiteral("score")) {
                    return item.toObject().value(QStringLiteral("key")).toString();
                }
            }
        }
        return QString();
    };

    CHECK(scoreKey() == QStringLiteral("variable:v3"));
    model.setSelection({});
    CHECK(scoreKey() == QStringLiteral("variable:v3"));
    model.setPage(QStringLiteral("f1"));
    CHECK(scoreKey() == QStringLiteral("variable:v3"));
    model.setPage(QStringLiteral("g1"));
    CHECK(scoreKey() == QStringLiteral("variable:v3"));
}

TEST_CASE("R10 BP-APP-121 a macro page shows its signature and a collapsed page its name")
{
    const Application application;
    FakeText text(kMemberBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));

    model.setPage(QStringLiteral("x1"));
    CHECK(model.page() == QStringLiteral("x1"));
    CHECK(model.selection().isEmpty());
    CHECK(model.details().value(QStringLiteral("title")).toString() == QStringLiteral("Burst"));
    const QVariantMap inputs = detailFieldOf(model, QStringLiteral("inputs"));
    REQUIRE_FALSE(inputs.isEmpty());
    CHECK(inputs.value(QStringLiteral("kind")).toString() == QStringLiteral("params"));
    CHECK(inputs.value(QStringLiteral("allowExec")).toBool());
    CHECK(inputs.value(QStringLiteral("value")).toList().size() == 1);
    CHECK_FALSE(detailFieldOf(model, QStringLiteral("outputs")).isEmpty());
    CHECK_FALSE(detailFieldOf(model, QStringLiteral("name")).isEmpty());

    model.setPage(QStringLiteral("c1"));
    CHECK(model.page() == QStringLiteral("c1"));
    CHECK(model.details().value(QStringLiteral("title")).toString() == QStringLiteral("Part"));
    CHECK_FALSE(detailFieldOf(model, QStringLiteral("name")).isEmpty());
}

TEST_CASE("R10 BP-APP-123 the variable editor's type list names every type, the picture one included")
{
    const Application application;
    FakeText text(kMemberBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.newVariable();
    const QVariantList types = model.variableEditor().value(QStringLiteral("types")).toList();
    REQUIRE(types.size() == 14);
    QStringList values;
    QString imageText;
    for (const QVariant& entry : types) {
        const QVariantMap choice = entry.toMap();
        const QString value = choice.value(QStringLiteral("value")).toString();
        const QString shown = choice.value(QStringLiteral("text")).toString();
        CHECK_FALSE(value.isEmpty());
        CHECK_FALSE(shown.isEmpty());
        values.push_back(value);
        if (value == QStringLiteral("image")) {
            imageText = shown;
        }
    }
    CHECK(values.contains(QStringLiteral("bool")));
    CHECK(values.contains(QStringLiteral("int")));
    CHECK(values.contains(QStringLiteral("image")));
    CHECK(values.contains(QStringLiteral("struct:t1")));
    CHECK(values.contains(QStringLiteral("enum:t2")));
    CHECK(imageText == QStringLiteral("Image"));
}

TEST_CASE("R10 BP-APP-124 a task blueprint can mark its variables as editable")
{
    const Application application;
    FakeText text(QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"task","variables":[{"id":"v1","name":"rounds","type":"int","default":1,"category":"","description":"","keep":false,"editable":false,"public":false}],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json"),
        QStringLiteral("run.gsbp"));
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));

    model.newVariable();
    CHECK(model.variableEditor().value(QStringLiteral("canBeEditable")).toBool());

    model.editVariable(QStringLiteral("v1"));
    const QVariantMap spec = model.variableEditor();
    CHECK(spec.value(QStringLiteral("scope")).toString() == QStringLiteral("file"));
    CHECK(spec.value(QStringLiteral("canBeEditable")).toBool());
}

namespace {

const QString kOtherBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Other Graph","nodes":[{"id":"n1","type":"flow.delay","x":40,"y":60,"data":{},"values":{"duration":250},"comment":"hold the key"}],"wires":[],"comments":[]}]})json");

}

TEST_CASE("R10 BP-APP-174 a text search covers every blueprint of the profile and names each file")
{
    const Application application;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    {
        QFile logic(root.filePath(QStringLiteral("logic.gsbp")));
        REQUIRE(logic.open(QIODevice::WriteOnly));
        logic.write(kBlueprint.toUtf8());
    }
    {
        QFile library(root.filePath(QStringLiteral("library.gsbp")));
        REQUIRE(library.open(QIODevice::WriteOnly));
        library.write(kOtherBlueprint.toUtf8());
    }

    FakeText text(kBlueprint, QStringLiteral("logic.gsbp"));
    FakeBench bench(dir.path());
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());

    const QVariantMap found = model.findInProfile(QStringLiteral("hold"));
    CHECK(found.value(QStringLiteral("open")).toBool());
    CHECK(found.value(QStringLiteral("mode")).toString() == QStringLiteral("text"));
    CHECK(found.value(QStringLiteral("query")).toString() == QStringLiteral("hold"));
    const QVariantList rows = found.value(QStringLiteral("rows")).toList();
    REQUIRE(rows.size() == 1);
    const QVariantMap row = rows.first().toMap();
    CHECK(row.value(QStringLiteral("file")).toString() == QStringLiteral("library.gsbp"));
    CHECK(row.value(QStringLiteral("fileName")).toString() == QStringLiteral("library.gsbp"));
    CHECK(row.value(QStringLiteral("pageTitle")).toString() == QStringLiteral("Other Graph"));
    CHECK(row.value(QStringLiteral("node")).toString() == QStringLiteral("n1"));
    CHECK(row.value(QStringLiteral("detail")).toString() == QStringLiteral("hold the key"));
    CHECK(row.value(QStringLiteral("here")).toBool() == false);

    QVariantMap logicRow;
    for (const QVariant& value : model.findInProfile(QStringLiteral("Wait")).value(QStringLiteral("rows")).toList()) {
        const QVariantMap each = value.toMap();
        if (each.value(QStringLiteral("file")).toString() == QStringLiteral("logic.gsbp")) {
            logicRow = each;
        }
    }
    CHECK_FALSE(logicRow.isEmpty());
    CHECK(logicRow.value(QStringLiteral("here")).toBool());
    CHECK(logicRow.value(QStringLiteral("fileName")).toString() == QStringLiteral("logic.gsbp"));

    const QVariantMap empty = model.findInProfile(QString());
    CHECK(empty.value(QStringLiteral("rows")).toList().isEmpty());
    CHECK(empty.value(QStringLiteral("open")).toBool());
}

namespace {

const QString kPasteSource = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[{"id":"v1","name":"Health","type":"int","default":0,"category":"","description":"","keep":false,"editable":false,"public":false}],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"var.get","x":40,"y":60,"data":{"variable":"v1"},"values":{},"comment":""},{"id":"n2","type":"call.function","x":300,"y":60,"data":{"function":"f1"},"values":{},"comment":""}],"wires":[],"comments":[]},{"id":"f1","kind":"function","name":"Jump","public":true,"pure":false,"category":"","description":"","inputs":[],"outputs":[],"locals":[],"nodes":[{"id":"n3","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

const QString kPasteOther = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[{"id":"v1","name":"Speed","type":"int","default":0,"category":"","description":"","keep":false,"editable":false,"public":false}],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[],"wires":[],"comments":[]},{"id":"f1","kind":"function","name":"Walk","public":true,"pure":false,"category":"","description":"","inputs":[],"outputs":[],"locals":[],"nodes":[{"id":"n3","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

const QString kPasteSame = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[{"id":"v1","name":"Health","type":"int","default":0,"category":"","description":"","keep":false,"editable":false,"public":false}],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[],"wires":[],"comments":[]},{"id":"f1","kind":"function","name":"Jump","public":true,"pure":false,"category":"","description":"","inputs":[],"outputs":[],"locals":[],"nodes":[{"id":"n3","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

QStringList pastedValues(const QString& text, const QString& type, const QString& field)
{
    QStringList values;
    const QJsonArray graphs = parsed(text).value(QStringLiteral("graphs")).toArray();
    for (const QJsonValue& graph : graphs) {
        for (const QJsonValue& node : graph.toObject().value(QStringLiteral("nodes")).toArray()) {
            const QJsonObject object = node.toObject();
            if (object.value(QStringLiteral("type")).toString() == type) {
                values.push_back(object.value(QStringLiteral("data")).toObject()
                                     .value(field).toString());
            }
        }
    }
    return values;
}

}

TEST_CASE("R10 BP-APP-175 a pasted block keeps its own references and says which ones are missing")
{
    const Application application;
    QTemporaryDir profile;
    REQUIRE(profile.isValid());
    FakeBench bench(profile.path());

    FakeText sourceText(kPasteSource);
    BlueprintModel source;
    source.setBench(&bench);
    source.setDocument(&sourceText);
    REQUIRE(source.ready());
    const QString copied = source.copyText({QStringLiteral("n1"), QStringLiteral("n2")});
    CHECK(copied.contains(QStringLiteral("\"refs\"")));
    CHECK(copied.contains(QStringLiteral("Health")));
    CHECK(copied.contains(QStringLiteral("Jump")));

    FakeText otherText(kPasteOther);
    BlueprintModel other;
    other.setBench(&bench);
    other.setDocument(&otherText);
    REQUIRE(other.ready());
    QStringList toasts;
    QObject::connect(&other, &BlueprintModel::toast, [&toasts](const QString& text) { toasts.push_back(text); });
    CHECK(other.paste(copied, 200, 200).isEmpty());
    REQUIRE(toasts.size() == 1);
    CHECK(toasts.first().contains(QStringLiteral("2")));
    CHECK(pastedValues(otherText.text(), QStringLiteral("var.get"), QStringLiteral("variable"))
          == QStringList{QStringLiteral("Health")});
    CHECK(pastedValues(otherText.text(), QStringLiteral("call.function"), QStringLiteral("function"))
          == QStringList{QStringLiteral("Jump")});
    bool namedHealth = false;
    bool namedJump = false;
    for (const QVariant& value : other.results()) {
        const QString text = value.toMap().value(QStringLiteral("text")).toString();
        namedHealth = namedHealth || text.contains(QStringLiteral("Health"));
        namedJump = namedJump || text.contains(QStringLiteral("Jump"));
    }
    CHECK(namedHealth);
    CHECK(namedJump);

    FakeText sameText(kPasteSame);
    BlueprintModel same;
    same.setBench(&bench);
    same.setDocument(&sameText);
    REQUIRE(same.ready());
    QStringList quiet;
    QObject::connect(&same, &BlueprintModel::toast, [&quiet](const QString& text) { quiet.push_back(text); });
    CHECK(same.paste(copied, 200, 200).isEmpty());
    CHECK(quiet.isEmpty());
    CHECK(pastedValues(sameText.text(), QStringLiteral("var.get"), QStringLiteral("variable"))
          == QStringList{QStringLiteral("v1")});
    CHECK(pastedValues(sameText.text(), QStringLiteral("call.function"), QStringLiteral("function"))
          == QStringList{QStringLiteral("f1")});
}

TEST_CASE("R10 BP-APP-176 a favorite block is remembered in the personal state and not in the file")
{
    const Application application;
    QTemporaryDir profile;
    QTemporaryDir data;
    REQUIRE(profile.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    FakeBench bench(profile.path());
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        CHECK_FALSE(model.isFavorite(QStringLiteral("flow.delay")));
        model.toggleFavorite(QStringLiteral("flow.delay"));
        CHECK(model.isFavorite(QStringLiteral("flow.delay")));
        CHECK(model.favoriteBlocks() == QStringList{QStringLiteral("flow.delay")});
        CHECK(text.text() == kBlueprint);
        QCoreApplication::processEvents();
        QFile state(QDir(data.path()).filePath(QStringLiteral("blueprints/state.json")));
        REQUIRE(state.open(QIODevice::ReadOnly));
        CHECK(QString::fromUtf8(state.readAll()).contains(QStringLiteral("\"favorites\"")));
    }
    {
        FakeText text(kBlueprint);
        BlueprintModel model;
        int announced = 0;
        QObject::connect(&model, &BlueprintModel::favoritesChanged, [&announced] { ++announced; });
        model.setBench(&bench);
        model.setDocument(&text);
        REQUIRE(model.ready());
        CHECK(model.isFavorite(QStringLiteral("flow.delay")));
        CHECK(model.favoriteBlocks() == QStringList{QStringLiteral("flow.delay")});
        CHECK(announced >= 1);
        model.toggleFavorite(QStringLiteral("flow.delay"));
        CHECK_FALSE(model.isFavorite(QStringLiteral("flow.delay")));
    }
}

namespace {

const QString kBreakBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[{"id":"t1","name":"Target","fields":[{"id":"p1","name":"where","type":"point","default":{"x":0.5,"y":0.5}},{"id":"p2","name":"speed","type":"float","default":0}]}],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"struct.break","x":40,"y":60,"data":{"struct":"t1"},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

}

TEST_CASE("R10 BP-APP-177 hiding unconnected pins drops every pin without a wire and brings them back")
{
    const Application application;
    FakeText text(kBreakBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setSelection({QStringLiteral("n1")});
    const QVariantMap toggle = detailFieldOf(model, QStringLiteral("hideUnconnected"));
    REQUIRE_FALSE(toggle.isEmpty());
    CHECK(toggle.value(QStringLiteral("kind")).toString() == QStringLiteral("toggle"));
    CHECK(toggle.value(QStringLiteral("value")).toBool() == false);
    CHECK(hasOutput(model, QStringLiteral("n1"), QStringLiteral("p1")));
    CHECK(hasOutput(model, QStringLiteral("n1"), QStringLiteral("p2")));

    CHECK(model.editDetail(QStringLiteral("hideUnconnected"), true).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"hideUnconnected\": true")));
    CHECK_FALSE(hasInput(model, QStringLiteral("n1"), QStringLiteral("value")));
    CHECK_FALSE(hasOutput(model, QStringLiteral("n1"), QStringLiteral("p1")));
    CHECK_FALSE(hasOutput(model, QStringLiteral("n1"), QStringLiteral("p2")));
    CHECK(detailFieldOf(model, QStringLiteral("hideUnconnected")).value(QStringLiteral("value")).toBool());

    CHECK(model.editDetail(QStringLiteral("hideUnconnected"), false).isEmpty());
    CHECK(hasInput(model, QStringLiteral("n1"), QStringLiteral("value")));
    CHECK(hasOutput(model, QStringLiteral("n1"), QStringLiteral("p1")));
    CHECK(hasOutput(model, QStringLiteral("n1"), QStringLiteral("p2")));
}

namespace {

const QString kAlignBlueprint = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"flow.stop","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n2","type":"flow.stop","x":300,"y":200,"data":{},"values":{},"comment":""},{"id":"n3","type":"flow.stop","x":700,"y":400,"data":{},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");

QVariantMap alignSizes()
{
    QVariantMap sizes;
    sizes.insert(QStringLiteral("n1"), QVariantList{100, 60});
    sizes.insert(QStringLiteral("n2"), QVariantList{120, 80});
    sizes.insert(QStringLiteral("n3"), QVariantList{80, 40});
    return sizes;
}

double numberKeyed(const BlueprintModel& model, const QString& key, const QString& field)
{
    return nodeKeyed(model, key).value(field).toDouble();
}

}

TEST_CASE("R10 BP-APP-178 several selected blocks align on an edge")
{
    const Application application;
    FakeText text(kAlignBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setSelection({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")});
    model.measured(alignSizes());

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")}, QStringLiteral("left"))
          .isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("x")) == 40);
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("x")) == 40);
    CHECK(numberKeyed(model, QStringLiteral("n3"), QStringLiteral("x")) == 40);

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")}, QStringLiteral("top"))
          .isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("y")) == 60);
    CHECK(numberKeyed(model, QStringLiteral("n3"), QStringLiteral("y")) == 60);

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")}, QStringLiteral("right"))
          .isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("x")) == 60);
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("x")) == 40);
    CHECK(numberKeyed(model, QStringLiteral("n3"), QStringLiteral("x")) == 80);

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")},
                           QStringLiteral("bottom"))
          .isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("y")) == 80);
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("y")) == 60);
    CHECK(numberKeyed(model, QStringLiteral("n3"), QStringLiteral("y")) == 100);
}

TEST_CASE("R11 BP-APP-1350 measuring a block changes its size without rebuilding the whole graph")
{
    const Application application;
    FakeText text(kAlignBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());

    int graphs = 0;
    QObject::connect(&model, &BlueprintModel::graphChanged, &model, [&graphs] { ++graphs; });

    model.measured(alignSizes());
    CHECK(graphs == 0);

    QVariantMap wider = alignSizes();
    wider.insert(QStringLiteral("n1"), QVariantList{500, 60});
    model.measured(wider);
    CHECK(graphs == 0);

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2")}, QStringLiteral("right")).isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("x")) == 40);
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("x")) == 420);
}

TEST_CASE("R11 BP-APP-1351 a block measured before the graph is read keeps that size once it is read")
{
    const Application application;
    FakeText text(kAlignBlueprint);
    BlueprintModel model;
    model.setAsynchronous(true);
    model.setDocument(&text);
    CHECK(model.loading());
    model.measured(alignSizes());
    REQUIRE(waitUntilLoaded(model));
    REQUIRE(model.ready());
    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2")}, QStringLiteral("right")).isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("x")) == 320);
}

TEST_CASE("R10 BP-APP-179 distributing the selected blocks leaves equal gaps")
{
    const Application application;
    FakeText text(kAlignBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setSelection({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")});
    model.measured(alignSizes());

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")},
                           QStringLiteral("distributeH"))
          .isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("x")) == 40);
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("x")) == 360);
    CHECK(numberKeyed(model, QStringLiteral("n3"), QStringLiteral("x")) == 700);

    CHECK(model.alignNodes({QStringLiteral("n1"), QStringLiteral("n2"), QStringLiteral("n3")},
                           QStringLiteral("distributeV"))
          .isEmpty());
    CHECK(numberKeyed(model, QStringLiteral("n1"), QStringLiteral("y")) == 60);
    CHECK(numberKeyed(model, QStringLiteral("n2"), QStringLiteral("y")) == 220);
    CHECK(numberKeyed(model, QStringLiteral("n3"), QStringLiteral("y")) == 400);
}

TEST_CASE("R10 BP-APP-180 watched pins and breakpoints are listed, kept and cleared")
{
    const Application application;
    QTemporaryDir profile;
    QTemporaryDir data;
    REQUIRE(profile.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    FakeBench bench(profile.path());
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());

    CHECK_FALSE(model.isWatched(QStringLiteral("n2"), QStringLiteral("duration")));
    model.toggleWatch(QStringLiteral("n2"), QStringLiteral("duration"));
    CHECK(model.isWatched(QStringLiteral("n2"), QStringLiteral("duration")));
    CHECK(model.watchedPins() == QStringList{QStringLiteral("n2.duration")});
    REQUIRE(model.watches().size() == 1);
    const QVariantMap watch = model.watches().first().toMap();
    CHECK(watch.value(QStringLiteral("node")).toString() == QStringLiteral("n2"));
    CHECK(watch.value(QStringLiteral("pin")).toString() == QStringLiteral("duration"));
    CHECK_FALSE(watch.value(QStringLiteral("label")).toString().isEmpty());
    CHECK(watch.value(QStringLiteral("valid")).toBool());
    QCoreApplication::processEvents();
    {
        QFile state(QDir(data.path()).filePath(QStringLiteral("blueprints/state.json")));
        REQUIRE(state.open(QIODevice::ReadOnly));
        const QString saved = QString::fromUtf8(state.readAll());
        CHECK(saved.contains(QStringLiteral("\"watches\"")));
        CHECK(saved.contains(QStringLiteral("\"node\": \"n2\"")));
    }

    model.setDebugging(true);
    model.pausedAt(QStringLiteral("n2"), QVariantMap{{QStringLiteral("duration"), QStringLiteral("0.5 s")}});
    CHECK(model.watchValues().value(QStringLiteral("n2.duration")).toString() == QStringLiteral("0.5 s"));
    model.resumed();
    CHECK(model.watchValues().value(QStringLiteral("n2.duration")).toString() == QStringLiteral("0.5 s"));
    model.setDebugging(false);
    CHECK(model.watchValues().isEmpty());
    CHECK(model.isWatched(QStringLiteral("n2"), QStringLiteral("duration")));

    model.toggleWatch(QStringLiteral("n2"), QStringLiteral("duration"));
    CHECK_FALSE(model.isWatched(QStringLiteral("n2"), QStringLiteral("duration")));
    model.toggleWatch(QStringLiteral("n2"), QStringLiteral("duration"));
    model.clearWatches();
    CHECK(model.watches().isEmpty());

    CHECK(model.breakpointPositions().isEmpty());
    CHECK(model.toggleBreakpoint(QStringLiteral("n1")).isEmpty());
    REQUIRE(model.breakpointRows().size() == 1);
    const QVariantMap stop = model.breakpointRows().first().toMap();
    CHECK(stop.value(QStringLiteral("position")).toString() == QStringLiteral("n1"));
    CHECK(stop.value(QStringLiteral("pageTitle")).toString() == QStringLiteral("Event Graph"));
    CHECK_FALSE(stop.value(QStringLiteral("title")).toString().isEmpty());
    model.clearBreakpoints();
    CHECK(model.breakpointRows().isEmpty());
}

TEST_CASE("R10 BP-APP-173 a pin hint names the pin's type and the member's first sentence")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());

    const QVariantMap duration = model.pinHint(QStringLiteral("n2"), QStringLiteral("duration"));
    CHECK(duration.value(QStringLiteral("type")).toString() == QStringLiteral("Duration"));
    CHECK(model.pinHint(QStringLiteral("n2"), QStringLiteral("then")).value(QStringLiteral("type")).toString()
          == QStringLiteral("Exec"));
    CHECK(model.pinHint(QStringLiteral("n2"), QStringLiteral("nope")).isEmpty());
    CHECK(model.pinHint(QStringLiteral("nope"), QStringLiteral("then")).isEmpty());
}

TEST_CASE("R10 BP-APP-181 saving library.ts refreshes the placed code blocks and their tooltips")
{
    const Application application;
    QTemporaryDir dir;
    QTemporaryDir data;
    REQUIRE(dir.isValid());
    REQUIRE(data.isValid());
    const DataFolder guard(data.path());
    const QString libraryPath = QDir(dir.path()).filePath(QStringLiteral("library.ts"));
    const auto writeLibrary = [&libraryPath](const QByteArray& text) {
        QFile file(libraryPath);
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(text);
    };
    writeLibrary("/**\n * Doubles.\n */\nexport function twice(x: number): number { return x * 2; }\n");
    const QString logic = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},{"id":"n2","type":"call.library","x":300,"y":60,"data":{"file":"library.ts","name":"twice"},"values":{"x":2},"comment":""}],"wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json");
    FakeBench bench(dir.path());
    FakeText text(logic);
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(hasInput(model, QStringLiteral("n2"), QStringLiteral("x")));
    CHECK_FALSE(hasInput(model, QStringLiteral("n2"), QStringLiteral("y")));
    const QVariantMap hint = model.pinHint(QStringLiteral("n2"), QStringLiteral("result"));
    CHECK(hint.value(QStringLiteral("description")).toString().contains(QStringLiteral("From library.ts")));

    writeLibrary("export function twice(a: number, b: number): number { return a + b; }\n");
    emit bench.sourcesChanged();
    CHECK(hasInput(model, QStringLiteral("n2"), QStringLiteral("a")));
    CHECK(hasInput(model, QStringLiteral("n2"), QStringLiteral("b")));
    CHECK_FALSE(hasInput(model, QStringLiteral("n2"), QStringLiteral("x")));

    writeLibrary("export function other(): void {}\n");
    emit bench.sourcesChanged();
    CHECK(nodeKeyed(model, QStringLiteral("n2"))
              .value(QStringLiteral("problem"))
              .toString()
              .contains(QStringLiteral("twice")));
}

namespace {

const QString kDefinitionLogic = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"call.blueprint","x":40,"y":40,"data":{"file":"library.gsbp","name":"Shoot"}},{"id":"n2","type":"call.blueprint","x":40,"y":160,"data":{"file":"library.gsbp","name":"Found"}},{"id":"n3","type":"call.function","x":40,"y":280,"data":{"function":"f1"}}],"wires":[],"comments":[]},{"id":"f1","kind":"function","name":"Local","nodes":[],"wires":[],"comments":[]}]})json");

const QString kDefinitionLibrary = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"library","graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"e9","type":"event.custom","x":40,"y":40,"data":{"name":"Found","public":true}}],"wires":[],"comments":[]},{"id":"f7","kind":"function","name":"Shoot","public":true,"nodes":[],"wires":[],"comments":[]}]})json");

const QString kParentComponent = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"component","component":{"name":"Wheel","description":"","icon":"","category":"","base":"builtin:Hold"},"graphs":[]})json");

const QString kParentDerived = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"component","component":{"name":"Fast wheel","description":"","icon":"","category":"","base":"component:mine/wheel"},"graphs":[]})json");

const QString kParentControl = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"control","control":"fire","graphs":[]})json");

const QString kParentProfile = QStringLiteral(
    R"json({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Parent"},"controls":[{"id":"fire","name":"Fire","type":"hold","anchor":"bottomRight","offset":[-0.1,-0.2],"inputs":{"press":"KeyF"}}]})json");

}

TEST_CASE("R10 BP-APP-181 a block's definition names the file and the page it lives in")
{
    const Application application;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    QDir root(dir.path());
    {
        QFile library(root.filePath(QStringLiteral("library.gsbp")));
        REQUIRE(library.open(QIODevice::WriteOnly));
        library.write(kDefinitionLibrary.toUtf8());
    }
    FakeText text(kDefinitionLogic, QStringLiteral("logic.gsbp"));
    FakeBench bench(dir.path());
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());

    const QVariantMap call = model.definition(QStringLiteral("n1"));
    CHECK(call.value(QStringLiteral("kind")).toString() == QStringLiteral("file"));
    CHECK(call.value(QStringLiteral("file")).toString() == QStringLiteral("library.gsbp"));
    CHECK(call.value(QStringLiteral("page")).toString() == QStringLiteral("f7"));
    CHECK(call.value(QStringLiteral("symbol")).toString() == QStringLiteral("Shoot"));
    CHECK(model.open(QStringLiteral("n1")) == QStringLiteral("file:library.gsbp"));

    const QVariantMap event = model.definition(QStringLiteral("n2"));
    CHECK(event.value(QStringLiteral("kind")).toString() == QStringLiteral("file"));
    CHECK(event.value(QStringLiteral("page")).toString() == QStringLiteral("g1"));
    CHECK(event.value(QStringLiteral("node")).toString() == QStringLiteral("e9"));

    const QVariantMap page = model.definition(QStringLiteral("n3"));
    CHECK(page.value(QStringLiteral("kind")).toString() == QStringLiteral("page"));
    CHECK(page.value(QStringLiteral("page")).toString() == QStringLiteral("f1"));
    CHECK(model.open(QStringLiteral("n3")) == QStringLiteral("f1"));

    CHECK(model.definition(QStringLiteral("missing")).isEmpty());
}

TEST_CASE("R10 BP-APP-182 a component blueprint names the class it is based on")
{
    const Application application;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QDir root(dir.path());
    FakeBench bench(dir.path());

    FakeText builtin(kParentComponent, QStringLiteral("component.gsbp"));
    BlueprintModel one;
    one.setBench(&bench);
    one.setDocument(&builtin);
    REQUIRE(one.ready());
    const QVariantMap shape = one.parentClass();
    CHECK(shape.value(QStringLiteral("kind")).toString() == QStringLiteral("help"));
    CHECK(shape.value(QStringLiteral("title")).toString() == QStringLiteral("Hold"));
    CHECK(shape.value(QStringLiteral("topic")).toString() == QStringLiteral("keymap-editor"));

    FakeText derived(kParentDerived, QStringLiteral("component.gsbp"));
    BlueprintModel two;
    two.setBench(&bench);
    two.setDocument(&derived);
    REQUIRE(two.ready());
    const QVariantMap component = two.parentClass();
    CHECK(component.value(QStringLiteral("kind")).toString() == QStringLiteral("component"));
    CHECK(component.value(QStringLiteral("ref")).toString() == QStringLiteral("mine/wheel"));
    CHECK_FALSE(component.value(QStringLiteral("title")).toString().isEmpty());

    {
        QFile profile(root.filePath(QStringLiteral("profile.json")));
        REQUIRE(profile.open(QIODevice::WriteOnly));
        profile.write(kParentProfile.toUtf8());
    }
    FakeText control(kParentControl, QStringLiteral("controls/fire.gsbp"));
    BlueprintModel three;
    three.setBench(&bench);
    three.setDocument(&control);
    REQUIRE(three.ready());
    const QVariantMap held = three.parentClass();
    CHECK(held.value(QStringLiteral("kind")).toString() == QStringLiteral("help"));
    CHECK(held.value(QStringLiteral("title")).toString() == QStringLiteral("Hold"));

    FakeText logic(kDefinitionLogic, QStringLiteral("logic.gsbp"));
    BlueprintModel four;
    four.setBench(&bench);
    four.setDocument(&logic);
    REQUIRE(four.ready());
    CHECK(four.parentClass().isEmpty());
}

TEST_CASE("R10: BP-APP-128 a block placed on one page survives page changes and one undo removes it")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    const QString eventPage = pageNamed(model, QStringLiteral("g1"));
    REQUIRE(eventPage == QStringLiteral("g1"));
    REQUIRE(model.page() == eventPage);

    const QVariantMap added = model.add(QStringLiteral("flow.stop"), 300, 300, QString(), QString());
    CHECK(added.value(QStringLiteral("problem")).toString().isEmpty());
    const QString key = added.value(QStringLiteral("key")).toString();
    REQUIRE_FALSE(key.isEmpty());
    CHECK(text.edits() == 1);
    CHECK(text.text().contains(QStringLiteral("\"type\": \"flow.stop\"")));
    REQUIRE_FALSE(nodeKeyed(model, key).isEmpty());

    model.setPage(QStringLiteral("f1"));
    CHECK(model.page() == QStringLiteral("f1"));
    model.setPage(eventPage);
    CHECK(model.page() == eventPage);
    REQUIRE_FALSE(nodeKeyed(model, key).isEmpty());
    CHECK(model.canUndo());

    text.save();
    CHECK(parsed(text.text()).value(QStringLiteral("graphs")).toArray().at(0).toObject()
              .value(QStringLiteral("nodes")).toArray().size() == 3);

    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kBlueprint);
    CHECK(nodeKeyed(model, key).isEmpty());
    CHECK_FALSE(model.canUndo());
}

TEST_CASE("R12: BP-APP-190 a block added on a wire is one undo step and comes back on redo")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    REQUIRE(nodeCount(model) == 2);

    const QVariantMap placed =
        model.insertBlockOnWire(QStringLiteral("n1:then>n2:exec"), QStringLiteral("flow.doOnce"));
    CHECK(placed.value(QStringLiteral("problem")).toString().isEmpty());
    const QString key = placed.value(QStringLiteral("key")).toString();
    REQUIRE_FALSE(key.isEmpty());
    CHECK(text.edits() == 1);
    REQUIRE(nodeCount(model) == 3);
    CHECK_FALSE(nodeKeyed(model, QStringLiteral("n2")).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"type\": \"flow.doOnce\"")));

    CHECK(model.undo());
    QCoreApplication::processEvents();
    CHECK(text.text() == kBlueprint);
    CHECK(nodeCount(model) == 2);
    CHECK(model.canRedo());

    CHECK(model.redo());
    QCoreApplication::processEvents();
    REQUIRE(nodeCount(model) == 3);
    CHECK_FALSE(nodeKeyed(model, key).isEmpty());
    CHECK(text.text().contains(QStringLiteral("\"type\": \"flow.doOnce\"")));
}

TEST_CASE("R12: BP-APP-191 deleting a middle block through the model keeps the block after it")
{
    const Application application;
    FakeText text(kBlueprint);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    REQUIRE(nodeCount(model) == 2);

    const QVariantMap tail = model.add(QStringLiteral("flow.stop"), 560, 60, QString(), QString());
    REQUIRE(tail.value(QStringLiteral("problem")).toString().isEmpty());
    const QString tailKey = tail.value(QStringLiteral("key")).toString();
    REQUIRE_FALSE(tailKey.isEmpty());
    CHECK(model.connectPins(QStringLiteral("n2"), QStringLiteral("then"), tailKey, QStringLiteral("exec")).isEmpty());
    REQUIRE(nodeCount(model) == 3);

    CHECK(model.removeAndReconnect(QStringList{QStringLiteral("n2")}).isEmpty());
    REQUIRE(nodeCount(model) == 2);
    CHECK(nodeKeyed(model, QStringLiteral("n2")).isEmpty());
    CHECK_FALSE(nodeKeyed(model, tailKey).isEmpty());

    CHECK(model.undo());
    QCoreApplication::processEvents();
    REQUIRE(nodeCount(model) == 3);
    CHECK_FALSE(nodeKeyed(model, QStringLiteral("n2")).isEmpty());

    CHECK(model.remove(QStringList{QStringLiteral("n2")}).isEmpty());
    REQUIRE(nodeCount(model) == 2);
    CHECK(nodeKeyed(model, QStringLiteral("n2")).isEmpty());
    CHECK_FALSE(nodeKeyed(model, tailKey).isEmpty());
}

TEST_CASE("R10: BP-APP-129 the value pins of a math block are shown even before they are filled")
{
    const Application application;
    const QString math = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[],"structs":[],"enums":[],"dispatchers":[],"graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"math.add","x":40,"y":60,"data":{"count":2},"values":{},"comment":""}],"wires":[],"comments":[]}]})json");
    FakeText text(math);
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    REQUIRE(model.page() == QStringLiteral("g1"));
    const QVariantMap node = nodeKeyed(model, QStringLiteral("n1"));
    REQUIRE_FALSE(node.isEmpty());
    const QVariantList inputs = node.value(QStringLiteral("inputs")).toList();
    REQUIRE(inputs.size() == 2);
    QStringList names;
    for (const QVariant& value : inputs) {
        const QVariantMap pin = value.toMap();
        names.push_back(pin.value(QStringLiteral("name")).toString());
        CHECK(pin.value(QStringLiteral("optional")).toBool());
        CHECK(pin.value(QStringLiteral("alwaysShown")).toBool());
    }
    CHECK(names == QStringList{QStringLiteral("a"), QStringLiteral("b")});
    CHECK(text.edits() == 0);
}

TEST_CASE("R10: BP-APP-183 an edit on a model with no document says the blueprint is not ready")
{
    const Application application;
    BlueprintModel model;
    const QVariantMap made = model.add(QStringLiteral("flow.stop"), 0, 0, QString(), QString());
    CHECK(made.value(QStringLiteral("key")).toString().isEmpty());
    CHECK(made.value(QStringLiteral("problem")).toString() == QStringLiteral("The blueprint is not ready"));
    const QVariantMap dropped = model.drop(QVariantList{}, 0, 0, QString(), QString());
    CHECK(dropped.value(QStringLiteral("problem")).toString() == QStringLiteral("The blueprint is not ready"));
}

TEST_CASE("R10: BP-APP-184 a macro, a state machine, a custom event and a code block name their definition")
{
    const Application application;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString logic = QStringLiteral(
        R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[{"id":"g1","kind":"event","name":"Event Graph","nodes":[{"id":"n1","type":"call.macro","x":40,"y":40,"data":{"macro":"x1"}},{"id":"n2","type":"flow.machine","x":40,"y":160,"data":{"machine":"m1"}},{"id":"n3","type":"call.event","x":40,"y":280,"data":{"event":"n4"}},{"id":"n4","type":"event.custom","x":300,"y":40,"data":{"name":"Ping","params":[]}},{"id":"n5","type":"call.library","x":40,"y":400,"data":{"file":"library.ts","name":"greet"}}],"wires":[],"comments":[]},{"id":"x1","kind":"macro","name":"Burst","inputs":[],"outputs":[],"nodes":[],"wires":[],"comments":[]},{"id":"m1","kind":"machine","name":"Idle","owner":"n2","nodes":[],"wires":[],"comments":[]}]})json");
    FakeText text(logic, QStringLiteral("logic.gsbp"));
    FakeBench bench(dir.path());
    BlueprintModel model;
    model.setBench(&bench);
    model.setDocument(&text);
    REQUIRE(model.ready());

    const QVariantMap macro = model.definition(QStringLiteral("n1"));
    CHECK(macro.value(QStringLiteral("kind")).toString() == QStringLiteral("page"));
    CHECK(macro.value(QStringLiteral("page")).toString() == QStringLiteral("x1"));

    const QVariantMap machine = model.definition(QStringLiteral("n2"));
    CHECK(machine.value(QStringLiteral("kind")).toString() == QStringLiteral("page"));
    CHECK(machine.value(QStringLiteral("page")).toString() == QStringLiteral("m1"));

    const QVariantMap call = model.definition(QStringLiteral("n3"));
    CHECK(call.value(QStringLiteral("kind")).toString() == QStringLiteral("node"));
    CHECK(call.value(QStringLiteral("node")).toString() == QStringLiteral("n4"));

    const QVariantMap code = model.definition(QStringLiteral("n5"));
    CHECK(code.value(QStringLiteral("kind")).toString() == QStringLiteral("code"));
    CHECK(code.value(QStringLiteral("file")).toString() == QStringLiteral("library.ts"));
    CHECK(code.value(QStringLiteral("symbol")).toString() == QStringLiteral("greet"));

    CHECK(model.open(QStringLiteral("n1")) == QStringLiteral("x1"));
}

const QString kMachine = QStringLiteral(
    R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
      {"id":"g1","kind":"event","name":"Event Graph","nodes":[
        {"id":"n1","type":"flow.machine","x":40,"y":60,"data":{"machine":"m1"},"values":{},"comment":""}],
       "wires":[],"comments":[]},
      {"id":"m1","kind":"machine","name":"Farm","owner":"n1","nodes":[
        {"id":"n2","type":"machine.state","x":40,"y":60,"data":{"state":"s1","start":true},"values":{},"comment":""},
        {"id":"n3","type":"machine.state","x":300,"y":60,"data":{"state":"s2"},"values":{},"comment":""}],
       "wires":[{"from":["n2","out"],"to":["n3","in"],"label":""}],"comments":[]},
      {"id":"s1","kind":"state","name":"Idle","machine":"m1","nodes":[],"wires":[],"comments":[]},
      {"id":"s2","kind":"state","name":"Firing","machine":"m1","nodes":[],"wires":[],"comments":[]}]})json");

TEST_CASE("R12: a running state machine reports its state, its clock and the transitions it walked")
{
    const Application application;
    FakeText text(kMachine, QStringLiteral("logic.gsbp"));
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    CHECK(model.machineRun().value(QStringLiteral("running")).toBool() == false);

    model.machineState(QStringLiteral("m1"), QStringLiteral("Idle"), QString(), 1000.0);
    QVariantMap shown = model.machineRun();
    CHECK(shown.value(QStringLiteral("running")).toBool());
    CHECK(shown.value(QStringLiteral("machine")).toString() == QStringLiteral("m1"));
    CHECK(shown.value(QStringLiteral("machineTitle")).toString() == QStringLiteral("Farm"));
    CHECK(shown.value(QStringLiteral("state")).toString() == QStringLiteral("Idle"));
    CHECK(shown.value(QStringLiteral("stateKey")).toString() == QStringLiteral("s1"));
    CHECK(shown.value(QStringLiteral("since")).toDouble() == 1000.0);
    CHECK(shown.value(QStringLiteral("wire")).toString().isEmpty());
    CHECK(shown.value(QStringLiteral("transitions")).toList().isEmpty());

    model.machineState(QStringLiteral("m1"), QStringLiteral("Firing"), QStringLiteral("saw the target"), 2000.0);
    shown = model.machineRun();
    CHECK(shown.value(QStringLiteral("stateKey")).toString() == QStringLiteral("s2"));
    CHECK(shown.value(QStringLiteral("wire")).toString() == QStringLiteral("n2:out>n3:in"));
    CHECK(shown.value(QStringLiteral("walked")).toStringList() == QStringList{QStringLiteral("n2:out>n3:in")});
    CHECK(shown.value(QStringLiteral("visited")).toStringList().size() == 2);
    const QVariantList transitions = shown.value(QStringLiteral("transitions")).toList();
    REQUIRE(transitions.size() == 1);
    const QVariantMap move = transitions.front().toMap();
    CHECK(move.value(QStringLiteral("from")).toString() == QStringLiteral("s1"));
    CHECK(move.value(QStringLiteral("to")).toString() == QStringLiteral("s2"));
    CHECK(move.value(QStringLiteral("reason")).toString() == QStringLiteral("saw the target"));

    model.machineState(QStringLiteral("m1"), QString(), QString(), 0.0);
    shown = model.machineRun();
    CHECK(shown.value(QStringLiteral("running")).toBool() == false);
    CHECK(shown.value(QStringLiteral("walked")).toStringList().isEmpty());
}

TEST_CASE("R12: a state machine reported by the blueprint node's own id still finds its machine")
{
    const Application application;
    FakeText text(kMachine, QStringLiteral("logic.gsbp"));
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());

    model.machineState(QStringLiteral("n1"), QStringLiteral("Idle"), QString(), 500.0);
    const QVariantMap shown = model.machineRun();
    CHECK(shown.value(QStringLiteral("running")).toBool());
    CHECK(shown.value(QStringLiteral("machine")).toString() == QStringLiteral("m1"));
}

TEST_CASE("R12: a recording replays its state machine onto the page")
{
    const Application application;
    FakeText text(kMachine, QStringLiteral("logic.gsbp"));
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());

    model.replayMachines({QVariantMap{{QStringLiteral("file"), QStringLiteral("logic.gsbp")},
                                      {QStringLiteral("machine"), QStringLiteral("m1")},
                                      {QStringLiteral("state"), QStringLiteral("Idle")},
                                      {QStringLiteral("reason"), QString()},
                                      {QStringLiteral("since"), 0},
                                      {QStringLiteral("at"), 1000.0}},
                          QVariantMap{{QStringLiteral("file"), QStringLiteral("logic.gsbp")},
                                      {QStringLiteral("machine"), QStringLiteral("m1")},
                                      {QStringLiteral("state"), QStringLiteral("Firing")},
                                      {QStringLiteral("reason"), QStringLiteral("recording")},
                                      {QStringLiteral("since"), 0},
                                      {QStringLiteral("at"), 1500.0}}});
    const QVariantMap replayed = model.machineRun();
    CHECK(replayed.value(QStringLiteral("stateKey")).toString() == QStringLiteral("s2"));
    CHECK(replayed.value(QStringLiteral("transitions")).toList().size() == 1);
    CHECK(replayed.value(QStringLiteral("walked")).toStringList() == QStringList{QStringLiteral("n2:out>n3:in")});
}

TEST_CASE("R12: a state's own transition log still lists what moved it there")
{
    const Application application;
    FakeText text(kMachine, QStringLiteral("logic.gsbp"));
    BlueprintModel model;
    model.setDocument(&text);
    REQUIRE(model.ready());
    model.setPage(QStringLiteral("m1"));
    model.setSelection({QStringLiteral("n2")});

    model.machineState(QStringLiteral("m1"), QStringLiteral("Idle"), QString(), 1000.0);
    model.machineState(QStringLiteral("m1"), QStringLiteral("Firing"), QStringLiteral("saw the target"), 2000.0);

    CHECK(model.selection() == QStringList{QStringLiteral("n2")});
    const QVariantMap details = model.details();
    QVariantList texts;
    bool foundLog = false;
    for (const QVariant& value : details.value(QStringLiteral("groups")).toList()) {
        for (const QVariant& field : value.toMap().value(QStringLiteral("fields")).toList()) {
            const QVariantMap shown = field.toMap();
            if (shown.value(QStringLiteral("name")).toString() != QStringLiteral("log")) {
                continue;
            }
            foundLog = true;
            for (const QVariant& row : shown.value(QStringLiteral("entries")).toList()) {
                texts.push_back(row.toMap().value(QStringLiteral("text")));
            }
        }
    }
    REQUIRE(foundLog);
    REQUIRE(texts.size() == 1);
    CHECK(texts.front().toString() == QStringLiteral("saw the target → Firing"));
}
