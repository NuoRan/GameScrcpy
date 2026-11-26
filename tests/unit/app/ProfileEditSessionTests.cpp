#include "ProfileEditSession.h"
#include "ProfileEditor.h"
#include "ProfileLibrary.h"

#include <gs/input/Profile.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

using gs::app::ProfileEditor;
using gs::app::ProfileEditSession;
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

void writeProfile(const std::filesystem::path& folder, const std::string& text)
{
    std::filesystem::create_directories(folder);
    QFile file(QString::fromStdWString((folder / "profile.json").wstring()));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::fromStdString(text));
}

constexpr std::string_view kProfile = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.tencent.tmgp.pubgmhd","orientation":"landscape"},
    "controls":[]})";

}

TEST_CASE("R12: a profile can be edited without a phone, and the editor shows the game's last picture")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles);
    REQUIRE(library.all().size() == 1);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);

    auto* editor = new ProfileEditor(*entry->profile, gs::input::ScreenGeometry{.width = 2400, .height = 1080});
    bool applied = false;
    ProfileEditSession session(
        library, editor, entry->id, entry->app,
        [&applied](const QString& serial, const QString& profileId, QString& problem) {
            applied = serial == QStringLiteral("S1") && !profileId.isEmpty();
            if (!applied) {
                problem = QStringLiteral("no");
            }
            return applied;
        });
    CHECK(session.profileId() == entry->id);
    CHECK(session.profileName() == QStringLiteral("Shooter"));
    CHECK(session.gamePackage() == QStringLiteral("com.tencent.tmgp.pubgmhd"));
    CHECK(session.editor() != nullptr);
    CHECK_FALSE(session.readOnly());

    CHECK_FALSE(session.hasPicture());
    session.setStill(QUrl::fromLocalFile(QStringLiteral("C:/pictures/game.jpg")), QStringLiteral("Last picture · 11-25"));
    CHECK(session.hasPicture());
    CHECK(session.editor()->gamePicture().toString().endsWith(QStringLiteral("game.jpg")));
    CHECK(session.editor()->gamePictureNote() == QStringLiteral("Last picture · 11-25"));

    CHECK(session.applyTo(QStringLiteral("S1")));
    CHECK(applied);
}

TEST_CASE("R12: a profile edited without a phone reports the reason it cannot be saved")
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
    const QString profileId = entry->id;
    const QString profileApp = entry->app;

    auto* editor = new ProfileEditor(*entry->profile, gs::input::ScreenGeometry{.width = 2400, .height = 1080});
    ProfileEditSession session(library, editor, profileId, profileApp,
                               [](const QString&, const QString&, QString& problem) {
                                   problem = QStringLiteral("nothing to apply to");
                                   return false;
                               });
    QString said;
    QObject::connect(&session, &ProfileEditSession::problem, &session, [&said](const QString& text) { said = text; });
    CHECK_FALSE(session.applyTo(QStringLiteral("S9")));
    CHECK(said == QStringLiteral("nothing to apply to"));

    CHECK(editor->addControl(QStringLiteral("tap"), 0.5, 0.5) != QString());
    CHECK(session.dirty());
    CHECK(session.save());
    CHECK_FALSE(session.dirty());
    const gs::app::ProfileEntry* saved = library.find(profileId);
    REQUIRE(saved != nullptr);
    CHECK(saved->controls == 1);
}

TEST_CASE("R12: the editor opened without a phone switches to its logic, and says why when the logic is busy")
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

    auto* editor = new ProfileEditor(*entry->profile, gs::input::ScreenGeometry{.width = 2400, .height = 1080});
    const QString folder = root.path() + QStringLiteral("/profiles/shooter");
    editor->setLogic(folder, QString(), [folder](QString&) { return folder; });
    ProfileEditSession session(library, editor, entry->id, entry->app,
                               [](const QString&, const QString&, QString&) { return false; });
    QString said;
    QObject::connect(&session, &ProfileEditSession::problem, &session, [&said](const QString& text) { said = text; });

    CHECK_FALSE(editor->showLogic(true));
    CHECK_FALSE(editor->logicShown());

    bool busy = true;
    QString askedFor;
    session.setLogicOpener([&busy, &askedFor](const QString& wanted, QString& problem) -> QObject* {
        askedFor = wanted;
        if (busy) {
            problem = QStringLiteral("open somewhere else");
            return nullptr;
        }
        return new QObject;
    });
    CHECK_FALSE(editor->showLogic(true));
    CHECK(askedFor == folder);
    CHECK(said == QStringLiteral("open somewhere else"));
    CHECK_FALSE(editor->logicShown());

    busy = false;
    said.clear();
    CHECK(editor->showLogic(true));
    CHECK(editor->logicShown());
    CHECK(editor->logic() != nullptr);
    CHECK(said.isEmpty());
    CHECK(editor->showLogic(false));
    CHECK_FALSE(editor->logicShown());
}