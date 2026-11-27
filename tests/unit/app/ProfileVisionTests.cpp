#include "ProfileEditSession.h"
#include "ProfileEditor.h"
#include "ProfileLibrary.h"

#include <gs/input/Profile.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantMap>

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using gs::app::ProfileEditSession;
using gs::app::ProfileEditor;
using gs::app::ProfileLibrary;

namespace {

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class FakeVision final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool saved READ saved NOTIFY savedChanged FINAL)
    Q_PROPERTY(QString problem READ problem NOTIFY savedChanged FINAL)

public:
    [[nodiscard]] bool saved() const noexcept { return m_saved; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] int saves() const noexcept { return m_saves; }

    Q_INVOKABLE bool save()
    {
        ++m_saves;
        m_saved = !m_fails;
        m_problem = m_fails ? QStringLiteral("Not saved: the files in res/ cannot be written") : QString();
        emit savedChanged();
        return m_saved;
    }

    void change()
    {
        m_saved = false;
        emit savedChanged();
    }

    void failNext(bool fails)
    {
        m_fails = fails;
    }

    Q_INVOKABLE QVariantMap saveUnsavedInto(const QString& folder) const
    {
        const std::filesystem::path res = std::filesystem::path(folder.toStdWString()) / "res";
        std::filesystem::create_directories(res);
        QFile file(QString::fromStdWString((res / "unsaved.txt").wstring()));
        const bool ok = !m_fails && file.open(QIODevice::WriteOnly) && file.write("unsaved") == 7;
        return {{QStringLiteral("ok"), ok}, {QStringLiteral("busy"), false}};
    }

signals:
    void savedChanged();

private:
    bool m_saved = true;
    bool m_fails = false;
    int m_saves = 0;
    QString m_problem;
};

class FakeLogic final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int dirtyCount READ dirtyCount NOTIFY dirtyChanged FINAL)

public:
    [[nodiscard]] bool saved() const noexcept { return m_saved; }
    [[nodiscard]] int saves() const noexcept { return m_saves; }
    [[nodiscard]] int dirtyCount() const noexcept { return m_unsaved; }

    Q_INVOKABLE bool saveAll()
    {
        ++m_saves;
        if (m_fails) {
            return false;
        }
        m_saved = true;
        m_unsaved = 0;
        emit dirtyChanged();
        return true;
    }

    void change()
    {
        m_saved = false;
        ++m_unsaved;
        emit dirtyChanged();
    }

    void failNext(bool fails)
    {
        m_fails = fails;
    }

signals:
    void dirtyChanged();

private:
    bool m_saved = true;
    bool m_fails = false;
    int m_saves = 0;
    int m_unsaved = 0;
};

class VisionWithoutSave final : public QObject
{
    Q_OBJECT

signals:
    void savedChanged();
};

constexpr std::string_view kProfile = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.tencent.tmgp.pubgmhd","orientation":"landscape"},
    "controls":[]})";

gs::input::Profile loadedProfile()
{
    gs::input::LoadResult result = gs::input::loadProfile(std::string(kProfile));
    REQUIRE(result.ok());
    return result.profile;
}

void writeProfile(const std::filesystem::path& folder, const std::string& text)
{
    std::filesystem::create_directories(folder);
    QFile file(QString::fromStdWString((folder / "profile.json").wstring()));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::fromStdString(text));
}

const gs::input::ScreenGeometry kScreen{.width = 2400, .height = 1080};

}

TEST_CASE("R12: the editor opens the vision resources next to the picture and the logic, and only one of them at a time")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    auto* vision = new FakeVision;
    QStringList problems;
    QObject::connect(&editor, &ProfileEditor::visionProblem, [&problems](const QString& text) { problems.append(text); });
    editor.setVision(QString());
    editor.attachVision(vision);
    editor.attachLogic(new QObject);

    CHECK(editor.vision() == vision);
    CHECK(vision->parent() == &editor);
    CHECK_FALSE(editor.visionShown());
    CHECK_FALSE(editor.visionDirty());
    CHECK_FALSE(editor.dirty());

    REQUIRE(editor.showVision(true));
    CHECK(editor.visionShown());
    CHECK_FALSE(editor.logicShown());

    REQUIRE(editor.showLogic(true));
    CHECK(editor.logicShown());
    CHECK_FALSE(editor.visionShown());

    REQUIRE(editor.showVision(true));
    CHECK(editor.visionShown());
    CHECK_FALSE(editor.logicShown());
    CHECK(editor.showVision(false));
    CHECK_FALSE(editor.visionShown());
    CHECK(editor.vision() == vision);
    CHECK(problems.isEmpty());
}

TEST_CASE("R12: unsaved vision resources make the profile unsaved and are written when the editor saves")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    auto* vision = new FakeVision;
    QStringList problems;
    QObject::connect(&editor, &ProfileEditor::visionProblem, [&problems](const QString& text) { problems.append(text); });
    editor.attachVision(vision);

    vision->change();
    CHECK(editor.visionDirty());
    CHECK(editor.dirty());
    const QVariantMap unsaved = editor.unsavedChanges();
    CHECK(unsaved.value(QStringLiteral("vision")).toBool());
    CHECK(unsaved.value(QStringLiteral("keys")).toInt() == 0);
    CHECK(unsaved.value(QStringLiteral("logicFiles")).toInt() == 0);

    CHECK(editor.saveVision());
    CHECK(vision->saves() == 1);
    CHECK_FALSE(editor.visionDirty());
    CHECK_FALSE(editor.dirty());
    CHECK_FALSE(editor.unsavedChanges().value(QStringLiteral("vision")).toBool());

    vision->failNext(true);
    vision->change();
    CHECK_FALSE(editor.saveVision());
    CHECK(editor.visionDirty());
    CHECK(problems == QStringList{QStringLiteral("Not saved: the files in res/ cannot be written")});

    vision->failNext(false);
    CHECK(editor.saveVision());
    CHECK_FALSE(editor.visionDirty());
}

TEST_CASE("R12: a profile that cannot hold vision resources says why instead of opening them")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    QStringList problems;
    QObject::connect(&editor, &ProfileEditor::visionProblem, [&problems](const QString& text) { problems.append(text); });
    editor.setVision(QStringLiteral("Comes with an extension"));

    CHECK_FALSE(editor.showVision(true));
    CHECK_FALSE(editor.visionShown());
    CHECK(problems == QStringList{QStringLiteral("Comes with an extension")});
}

TEST_CASE("R12: the editor without a phone opens the vision resources through its opener, and says why when they are busy")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);

    auto* editor = new ProfileEditor(*entry->profile, kScreen);
    const QString folder = library.ensureFolder(entry->id);
    REQUIRE_FALSE(folder.isEmpty());
    editor->setLogic(folder, QString(), [folder](QString&) { return folder; });
    ProfileEditSession session(library, editor, entry->id, entry->app,
                               [](const QString&, const QString&, QString&) { return false; });
    QString said;
    QObject::connect(&session, &ProfileEditSession::problem, &session, [&said](const QString& text) { said = text; });

    bool busy = true;
    QString askedFor;
    session.setVisionOpener([&busy, &askedFor](const QString& wanted, QString& problem) -> QObject* {
        askedFor = wanted;
        if (busy) {
            problem = QStringLiteral("open in another window");
            return nullptr;
        }
        return new FakeVision;
    });

    CHECK_FALSE(editor->showVision(true));
    CHECK(askedFor == folder);
    CHECK(said == QStringLiteral("open in another window"));
    CHECK_FALSE(editor->visionShown());

    busy = false;
    said.clear();
    CHECK(editor->showVision(true));
    CHECK(editor->visionShown());
    CHECK(editor->vision() != nullptr);
    CHECK(said.isEmpty());
}

TEST_CASE("R12: saving an editor without a phone saves its vision resources too, and keeps the window open when they cannot be written")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);

    auto* editor = new ProfileEditor(*entry->profile, kScreen);
    auto* vision = new FakeVision;
    editor->attachVision(vision);
    ProfileEditSession session(library, editor, entry->id, entry->app,
                               [](const QString&, const QString&, QString&) { return false; });
    QString said;
    QObject::connect(&session, &ProfileEditSession::problem, &session, [&said](const QString& text) { said = text; });

    vision->change();
    CHECK(session.dirty());
    vision->failNext(true);
    CHECK_FALSE(session.save());
    CHECK(session.dirty());
    CHECK(said == QStringLiteral("Not saved: the files in res/ cannot be written"));

    vision->failNext(false);
    CHECK(session.save());
    CHECK_FALSE(session.dirty());
    CHECK(vision->saves() == 2);
    CHECK(said == QStringLiteral("Not saved: the files in res/ cannot be written"));
}

TEST_CASE("R12: saving a copy takes the unsaved vision resources to the copy and opens them there, leaving the original as it was")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);
    const QString originalId = entry->id;
    const std::filesystem::path original = entry->folder;
    REQUIRE_FALSE(original.empty());

    auto* editor = new ProfileEditor(*entry->profile, kScreen);
    ProfileEditSession session(library, editor, originalId, entry->app,
                               [](const QString&, const QString&, QString&) { return false; });
    session.bindProfile();
    QStringList opened;
    std::vector<FakeVision*> benches;
    session.setVisionOpener([&opened, &benches](const QString& folder, QString&) -> QObject* {
        opened.append(folder);
        benches.push_back(new FakeVision);
        return benches.back();
    });

    REQUIRE(editor->showVision(true));
    REQUIRE(opened.size() == 1);
    benches.front()->change();
    REQUIRE(session.dirty());

    const QVariantMap outcome = session.saveAs(QStringLiteral("Shooter at night"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const gs::app::ProfileEntry* copy = library.find(outcome.value(QStringLiteral("id")).toString());
    REQUIRE(copy != nullptr);
    REQUIRE_FALSE(copy->folder.empty());
    CHECK(session.profileId() == copy->id);

    CHECK(std::filesystem::is_regular_file(copy->folder / "res" / "unsaved.txt"));
    CHECK_FALSE(std::filesystem::exists(original / "res" / "unsaved.txt"));
    REQUIRE(opened.size() == 2);
    CHECK(std::filesystem::equivalent(std::filesystem::path(opened.back().toStdWString()), copy->folder));
    CHECK(editor->visionShown());
    CHECK(editor->vision() == benches.back());
    CHECK_FALSE(session.dirty());
    CHECK(library.find(originalId) != nullptr);
}

TEST_CASE("R12: a copy that cannot take the unsaved vision resources is not made, and the editor stays on the original")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);
    const QString originalId = entry->id;

    auto* editor = new ProfileEditor(*entry->profile, kScreen);
    auto* vision = new FakeVision;
    editor->attachVision(vision);
    ProfileEditSession session(library, editor, originalId, entry->app,
                               [](const QString&, const QString&, QString&) { return false; });
    session.bindProfile();
    vision->change();
    vision->failNext(true);

    const QVariantMap outcome = session.saveAs(QStringLiteral("Shooter at night"));
    CHECK_FALSE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(library.all().size() == 1);
    CHECK(session.profileId() == originalId);
    CHECK(editor->vision() == vision);
    CHECK(session.dirty());
}

TEST_CASE("R12: a copy of a profile from an extension can have vision resources of its own")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "mine", std::string(kProfile));
    writeProfile(profiles / "alice" / "standard", std::string(kProfile));
    ProfileLibrary library(profiles);
    const QString offered = QStringLiteral("alice.pack/standard");
    library.setExtensionProfiles({gs::app::ExtensionProfile{.id = offered,
                                                            .extensionId = QStringLiteral("alice.pack"),
                                                            .extensionName = QStringLiteral("Alice pack"),
                                                            .version = QStringLiteral("1.0.0"),
                                                            .json = QByteArray(kProfile),
                                                            .folder = profiles / "alice" / "standard"}});
    const gs::app::ProfileEntry* extension = library.find(offered);
    REQUIRE(extension != nullptr);
    REQUIRE(extension->profile != nullptr);
    REQUIRE(extension->readOnly());

    auto* editor = new ProfileEditor(*extension->profile, kScreen);
    ProfileEditSession session(library, editor, offered, extension->app,
                               [](const QString&, const QString&, QString&) { return false; });
    session.bindProfile();
    QStringList opened;
    session.setVisionOpener([&opened](const QString& folder, QString&) -> QObject* {
        opened.append(folder);
        return new FakeVision;
    });
    CHECK_FALSE(editor->visionBlocked().isEmpty());
    CHECK_FALSE(editor->showVision(true));
    CHECK(opened.isEmpty());

    const QVariantMap outcome = session.saveAs(QStringLiteral("My standard"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const gs::app::ProfileEntry* copy = library.find(outcome.value(QStringLiteral("id")).toString());
    REQUIRE(copy != nullptr);
    CHECK_FALSE(copy->readOnly());
    CHECK(editor->visionBlocked().isEmpty());
    CHECK(editor->showVision(true));
    REQUIRE(opened.size() == 1);
    CHECK(std::filesystem::equivalent(std::filesystem::path(opened.front().toStdWString()), copy->folder));
}

TEST_CASE("R12: the editor shows a component's logic in place of the profile's, with the way back to the profile's own")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    auto* profileBench = new FakeLogic;
    auto* componentBench = new FakeLogic;
    editor.attachLogic(profileBench);

    REQUIRE(editor.showLogic(true));
    CHECK(editor.shownLogic() == profileBench);
    CHECK_FALSE(editor.componentLogic());
    CHECK(editor.componentLogicRef().isEmpty());

    REQUIRE(editor.showComponentLogic(componentBench, QStringLiteral("mine/drive"), QStringLiteral("Drive")));
    CHECK(editor.componentLogic());
    CHECK(editor.componentLogicRef() == QStringLiteral("mine/drive"));
    CHECK(editor.componentLogicName() == QStringLiteral("Drive"));
    CHECK(editor.shownLogic() == componentBench);
    CHECK(editor.logicShown());
    CHECK(componentBench->parent() == &editor);

    componentBench->change();
    CHECK(editor.componentLogicDirty());
    CHECK(editor.dirty());
    CHECK(editor.unsavedChanges().value(QStringLiteral("logicFiles")).toInt() == 1);
    CHECK(editor.saveComponentLogic());
    CHECK_FALSE(editor.componentLogicDirty());
    CHECK_FALSE(editor.dirty());

    CHECK(editor.backToProfileLogic());
    CHECK_FALSE(editor.componentLogic());
    CHECK(editor.shownLogic() == profileBench);
    CHECK(editor.logicShown());
    CHECK_FALSE(editor.backToProfileLogic());
}

TEST_CASE("R12: a component's logic is not left behind unsaved when another one takes its place")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    auto* first = new FakeLogic;
    auto* second = new FakeLogic;

    REQUIRE(editor.showComponentLogic(first, QStringLiteral("mine/a"), QStringLiteral("A")));
    first->change();
    CHECK(editor.showComponentLogic(second, QStringLiteral("mine/b"), QStringLiteral("B")));
    CHECK(first->saves() == 1);
    CHECK(first->saved());
    CHECK(editor.componentLogicRef() == QStringLiteral("mine/b"));
    CHECK_FALSE(editor.componentLogicDirty());
}

TEST_CASE("R12: a component's logic that cannot be saved keeps its place instead of being replaced")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    auto* first = new FakeLogic;
    auto second = std::make_unique<FakeLogic>();

    REQUIRE(editor.showComponentLogic(first, QStringLiteral("mine/a"), QStringLiteral("A")));
    first->change();
    first->failNext(true);
    CHECK_FALSE(editor.showComponentLogic(second.get(), QStringLiteral("mine/b"), QStringLiteral("B")));
    CHECK(first->saves() == 1);
    CHECK(editor.shownLogic() == first);
    CHECK(editor.componentLogicRef() == QStringLiteral("mine/a"));
    CHECK(editor.componentLogicDirty());
    CHECK(second->parent() == nullptr);

    first->failNext(false);
    CHECK(editor.showComponentLogic(second.release(), QStringLiteral("mine/b"), QStringLiteral("B")));
    CHECK(editor.componentLogicRef() == QStringLiteral("mine/b"));
}

TEST_CASE("R12: vision resources that cannot be asked to save say so instead of failing quietly")
{
    const Application application;
    ProfileEditor editor(loadedProfile(), kScreen);
    QStringList problems;
    QObject::connect(&editor, &ProfileEditor::visionProblem, [&problems](const QString& text) { problems.append(text); });
    editor.attachVision(new VisionWithoutSave);

    CHECK_FALSE(editor.saveVision());
    CHECK(problems == QStringList{QStringLiteral("The vision resources of Shooter could not be saved")});
}

TEST_CASE("R12: a component's logic opens in the editor already showing it, then one that places it, never in a draft preview")
{
    const Application application;
    gs::input::LoadResult placed = gs::input::loadProfile(R"({"format":"gamescrcpy.profile","version":3,
        "meta":{"name":"Racer","app":"com.example.racer","orientation":"landscape"},
        "controls":[{"id":"volley","type":"component","component":"mine/drive"}]})");
    REQUIRE(placed.ok());
    ProfileEditor plain(loadedProfile(), kScreen);
    ProfileEditor placing(placed.profile, kScreen);
    ProfileEditor showing(loadedProfile(), kScreen);
    ProfileEditor preview(placed.profile, kScreen);
    preview.setPreview({.client = QStringLiteral("assistant"), .live = loadedProfile()});
    REQUIRE(preview.preview());
    const QString ref = QStringLiteral("mine/drive");

    const std::vector<ProfileEditor*> editors{&plain, nullptr, &placing, &preview, &showing};
    CHECK(gs::app::componentEditorOrder(editors, ref) == std::vector<std::size_t>{2, 0, 4});

    REQUIRE(showing.showComponentLogic(new FakeLogic, ref, QStringLiteral("Drive")));
    CHECK(gs::app::componentEditorOrder(editors, ref) == std::vector<std::size_t>{4, 2, 0});

    REQUIRE(showing.showComponentLogic(new FakeLogic, QStringLiteral("mine/other"), QStringLiteral("Other")));
    CHECK(gs::app::componentEditorOrder(editors, ref) == std::vector<std::size_t>{2, 0, 4});

    CHECK(gs::app::componentEditorOrder({&preview, nullptr}, ref).empty());
}

#include "ProfileVisionTests.moc"
