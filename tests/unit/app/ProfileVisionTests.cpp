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

signals:
    void dirtyChanged();

private:
    bool m_saved = true;
    int m_saves = 0;
    int m_unsaved = 0;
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

#include "ProfileVisionTests.moc"
