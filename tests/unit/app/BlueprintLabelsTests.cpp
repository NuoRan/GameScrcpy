#include "BlueprintApi.h"
#include "BlueprintLabels.h"

#include <gs/bp/RuleText.h>

#include <QCoreApplication>
#include <QFile>
#include <QString>
#include <QTranslator>
#include <QXmlStreamReader>

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using gs::app::BlueprintLabels;

namespace {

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

class FakeTranslator final : public QTranslator
{
public:
    explicit FakeTranslator(const char* only = nullptr) : m_only(only) {}

    void add(const char* source, const QString& text, const char* disambiguation = nullptr)
    {
        m_entries.push_back({QString::fromUtf8(disambiguation == nullptr ? "" : disambiguation),
                             QString::fromUtf8(source), text});
    }

    [[nodiscard]] QString translate(const char* context, const char* sourceText, const char* disambiguation,
                                    int n) const override
    {
        Q_UNUSED(n);
        if (m_only != nullptr && QString::fromUtf8(context) != QString::fromUtf8(m_only)) {
            return {};
        }
        if (m_only == nullptr && QString::fromUtf8(context) != QStringLiteral("Blueprint")) {
            return {};
        }
        const QString hint = QString::fromUtf8(disambiguation == nullptr ? "" : disambiguation);
        const QString source = QString::fromUtf8(sourceText);
        for (const Entry& entry : m_entries) {
            if (entry.hint == hint && entry.source == source) {
                return entry.text;
            }
        }
        return {};
    }

private:
    struct Entry {
        QString hint;
        QString source;
        QString text;
    };

    const char* m_only;
    std::vector<Entry> m_entries;
};

std::string tailOf(std::string_view key)
{
    const std::size_t colon = key.find(':');
    return std::string(colon == std::string_view::npos ? key : key.substr(colon + 1));
}

std::map<QString, QString> finishedTranslations(const QString& path, const QString& context)
{
    QFile file(path);
    REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly), path.toStdString());
    QXmlStreamReader xml(&file);
    std::map<QString, QString> found;
    QString name;
    QString source;
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        if (xml.name() == u"name") {
            name = xml.readElementText();
        } else if (xml.name() == u"source") {
            source = xml.readElementText();
        } else if (xml.name() == u"translation") {
            const bool unfinished = xml.attributes().value(u"type") == u"unfinished";
            const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements);
            if (name == context && !unfinished && !text.isEmpty()) {
                found.emplace(source, text);
            }
        }
    }
    REQUIRE_FALSE(xml.hasError());
    return found;
}

}

TEST_CASE("R10 BP-APP-125 every blueprint key the editor shows has a text of its own")
{
    const Application application;
    const BlueprintLabels labels;
    const char* const keys[]{
        "section:graphs", "section:code", "page:events", "page:function", "page:machine",
        "page:state", "badge:dispatcher", "badge:start", "type:function", "type:machine",
        "type:state", "title:comment", "node:customEvent", "node:controlEvent", "node:entry",
        "node:stateEntry", "node:state", "node:expression", "node:retriggerableDelay",
        "node:stop", "node:unbindAll", "node:callEvent", "pin:event", "pin:ifTrue",
        "pin:ifFalse", "detail:loop", "detail:control", "detail:event", "detail:ownControl",
        "detail:switchOn", "detail:expression", "detail:noArguments", "detail:overload",
        "detail:random", "detail:startClosed", "detail:startIndex", "detail:variable",
        "problem:unknown", "notice:convert", "notice:entryKept", "name:customEvent",
        "name:machine", "name:graph", "name:dispatcher", "reason:alreadyConnected", "reason:self",
        "reason:count",
        "reason:lastGraph", "reason:notReady",
        "ref:structMake", "ref:structBreak", "ref:structSet", "ref:pin", "ref:componentBase",
        "ref:resourceTemplate", "ref:resourceRegion", "ref:resourcePoint", "ref:resourcePath",
        "ref:resourceColor", "detail:consumeScreen",
        "reason:optionUsed", "reason:optionOrder", "reason:caseNumber", "reason:caseTwice",
        "reason:clipboard", "reason:entryFixed", "reason:eventHere", "reason:fixedBlock",
        "reason:insertShape", "reason:kind", "reason:noEntry", "reason:promoteNoThen",
        "reason:pureBreakpoint", "reason:stateName", "reason:stateTaken",
        "reason:transitionExists", "reason:unknownNode", "reason:valueConnected",
        "reason:wrongPage",
    };

    for (const char* key : keys) {
        const std::string name(key);
        CAPTURE(name);
        const char* english = BlueprintLabels::source(key);
        REQUIRE(english != nullptr);
        const std::string shown = labels.text(key);
        CHECK_FALSE(shown.empty());
        CHECK(shown == labels.english(key));
        CHECK(shown != tailOf(key));
    }
}

TEST_CASE("R12: a rule sentence is the same English template the interface translates, with its arguments filled")
{
    const Application application;
    const BlueprintLabels labels;
    for (const std::string_view code : gs::bp::ruleCodes()) {
        CAPTURE(code);
        const std::string_view english = gs::bp::ruleTemplate(code);
        REQUIRE_FALSE(english.empty());
        CHECK(labels.rule(code) == english);
    }

    FakeTranslator translator("BlueprintRules");
    translator.add("“{0}” needs a value or a wire", QStringLiteral("“{0}”需要一个值或连线"));
    REQUIRE(QCoreApplication::installTranslator(&translator));
    CHECK(labels.rule("bp.requiredPin") == "“{0}”需要一个值或连线");
    CHECK(gs::bp::ruleText(&labels, "bp.requiredPin", {"Image"}) == "“Image”需要一个值或连线");
    CHECK(gs::bp::ruleProblem(gs::bp::Severity::Error, "bp.requiredPin", "g1", "n2", {}, {"Image"}).text
          == "“Image” needs a value or a wire");
    QCoreApplication::removeTranslator(&translator);
}

TEST_CASE("R12: every rule sentence has a finished Chinese translation that keeps its placeholders")
{
    const std::map<QString, QString> chinese =
        finishedTranslations(QStringLiteral(GS_APP_TEST_DATA_DIR "/../../../src/app/i18n/gamescrcpy_zh_CN.ts"),
                             QStringLiteral("BlueprintRules"));
    int missing = 0;
    for (const std::string_view code : gs::bp::ruleCodes()) {
        CAPTURE(code);
        const std::string_view english = gs::bp::ruleTemplate(code);
        const auto found = chinese.find(QString::fromUtf8(english.data(), static_cast<qsizetype>(english.size())));
        CHECK(found != chinese.end());
        if (found == chinese.end()) {
            ++missing;
            continue;
        }
        for (int index = 0; index < gs::bp::ruleArgumentCount(code); ++index) {
            CHECK(found->second.contains(QStringLiteral("{%1}").arg(index)));
        }
    }
    REQUIRE(missing == 0);
}

TEST_CASE("R12: the labels the workbench hands the blueprint compiler translate rule sentences too")
{
    const Application application;
    const gs::bp::Labels* labels = gs::app::blueprintLabels();
    REQUIRE(labels != nullptr);
    CHECK(labels->rule("bp.defaultActionNotFirst") == "Default Action must come right after its event");

    FakeTranslator translator("BlueprintRules");
    translator.add("“{0}” does not exist", QStringLiteral("“{0}”不存在"));
    translator.add("Default Action must come right after its event", QStringLiteral("默认行为必须紧跟它的事件"));
    REQUIRE(QCoreApplication::installTranslator(&translator));
    CHECK(labels->rule("bp.defaultActionNotFirst") == "默认行为必须紧跟它的事件");
    CHECK(gs::bp::ruleText(labels, "bp.missingExternal", {"double"}) == "“double”不存在");
    CHECK(gs::bp::ruleSentence("bp.missingExternal", {"double"}) == "“double” does not exist");
    QCoreApplication::removeTranslator(&translator);
    CHECK(labels->rule("bp.defaultActionNotFirst") == "Default Action must come right after its event");
}

TEST_CASE("R10: the extension services and key events the picker lists read their labels")
{
    const Application application;
    const BlueprintLabels labels;
    for (const char* key : {"Extensions.call", "Extensions.provide", "type:Extensions", "type:Key",
                            "Key.onPress", "Key.onDoubleTap", "Key.onLongPress"}) {
        CAPTURE(key);
        CHECK(BlueprintLabels::source(key) != nullptr);
        CHECK_FALSE(labels.text(key).empty());
    }
    CHECK(labels.text("Extensions.call") == "Call Service");
    CHECK(labels.text("Extensions.provide") == "Provide Service");
    CHECK(labels.text("type:Extensions") == "Extensions");
    CHECK(labels.text("type:Key") == "Key");
    CHECK(labels.text("Key.onDoubleTap") == "On Double Tapped");

    FakeTranslator translator;
    translator.add("Extensions", QStringLiteral("扩展"));
    translator.add("Call Service", QStringLiteral("调用服务"));
    translator.add("Provide Service", QStringLiteral("提供服务"));
    translator.add("Key", QStringLiteral("按键"));
    translator.add("On Double Tapped", QStringLiteral("双击时"));
    REQUIRE(QCoreApplication::installTranslator(&translator));
    CHECK(labels.text("type:Extensions") == "扩展");
    CHECK(labels.text("Extensions.call") == "调用服务");
    CHECK(labels.text("Extensions.provide") == "提供服务");
    CHECK(labels.text("Key.onDoubleTap") == "双击时");
    QCoreApplication::removeTranslator(&translator);
}

TEST_CASE("R11: a block still answers to the name it had before the naming rules")
{
    const Application application;
    const BlueprintLabels labels;
    CHECK(labels.earlierNames("On Key Pressed") == "Key Event 按键事件");
    CHECK(labels.earlierNames("Tap at Position") == "Tap Screen 点击屏幕");
    CHECK(labels.earlierNames("Wait") == "Delay 延迟");
    CHECK(labels.earlierNames("Branch").empty());
}

TEST_CASE("R10 BP-APP-126 one English word with two meanings keeps its labels apart")
{
    const Application application;
    FakeTranslator translator;
    translator.add("Length", QStringLiteral("length"));
    translator.add("Length", QStringLiteral("length-size"), "collection size");
    translator.add("Length", QStringLiteral("length-time"), "timeline");
    translator.add("Add", QStringLiteral("add-sum"), "addition");
    translator.add("Add", QStringLiteral("add-collection"), "collection");
    translator.add("Reverse", QStringLiteral("reverse-list"), "list");
    translator.add("Reverse", QStringLiteral("reverse-timeline"), "timeline");
    translator.add("Set", QStringLiteral("set-collection"), "collection");
    translator.add("Set", QStringLiteral("set-value"), "setting a value");
    translator.add("Interface", QStringLiteral("interface-ui"));
    translator.add("Interface", QStringLiteral("interface-blueprint"), "blueprint interface");
    translator.add("Log", QStringLiteral("log"));
    translator.add("Natural Log", QStringLiteral("loge"));
    REQUIRE(QCoreApplication::installTranslator(&translator));

    const BlueprintLabels labels;
    CHECK(labels.text("node:arrayLength") == "length");
    CHECK(labels.text("pin:length") == "length");
    CHECK(labels.text("node:mapLength") == "length-size");
    CHECK(labels.text("node:setLength") == "length-size");
    CHECK(labels.text("detail:length") == "length-time");

    CHECK(labels.text("op:+") == "add-sum");
    CHECK(labels.text("node:arrayAdd") == "add-collection");
    CHECK(labels.text("node:mapAdd") == "add-collection");
    CHECK(labels.text("node:setAdd") == "add-collection");

    CHECK(labels.text("node:arrayReverse") == "reverse-list");
    CHECK(labels.text("pin:reverse") == "reverse-timeline");

    CHECK(labels.text("group:set") == "set-collection");
    CHECK(labels.text("pin:set") == "set-collection");
    CHECK(labels.text("variable:set") == "set-collection");
    CHECK(labels.text("ref:set") == "set-value");

    CHECK(labels.text("group:ui") == "interface-ui");
    CHECK(labels.text("badge:interface") == "interface-blueprint");
    CHECK(labels.text("detail:interface") == "interface-blueprint");

    CHECK(labels.text("group:log") == "log");
    CHECK(labels.text("node:math.log") == "loge");

    CHECK(labels.text("node:mapLength") != labels.text("node:arrayLength"));
    CHECK(labels.text("detail:length") != labels.text("node:arrayLength"));
    CHECK(labels.text("op:+") != labels.text("node:arrayAdd"));
    CHECK(labels.text("node:arrayReverse") != labels.text("pin:reverse"));
    CHECK(labels.text("ref:set") != labels.text("group:set"));
    CHECK(labels.text("badge:interface") != labels.text("group:ui"));
    CHECK(labels.text("node:math.log") != labels.text("group:log"));

    QCoreApplication::removeTranslator(&translator);
}
