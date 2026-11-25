#include "ProfileEditSession.h"
#include "ProfileEditor.h"
#include "ProfileLibrary.h"

#include <gs/input/Profile.h>

#include <doctest/doctest.h>

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>

#include <filesystem>
#include <memory>
#include <string>

using gs::app::ProfileEditor;
using gs::app::ProfileEditSession;
using gs::app::ProfileLibrary;

namespace {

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
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);

    auto* editor = new ProfileEditor(*entry->profile, gs::input::ScreenGeometry{.width = 2400, .height = 1080});
    ProfileEditSession session(library, editor, entry->id, entry->app,
                               [](const QString&, const QString&, QString& problem) {
                                   problem = QStringLiteral("nothing to apply to");
                                   return false;
                               });
    QString said;
    QObject::connect(&session, &ProfileEditSession::problem, [&said](const QString& text) { said = text; });
    CHECK_FALSE(session.applyTo(QStringLiteral("S9")));
    CHECK(said == QStringLiteral("nothing to apply to"));

    CHECK(editor->addControl(QStringLiteral("tap"), 0.5, 0.5) != QString());
    CHECK(session.dirty());
    CHECK(session.save());
    CHECK_FALSE(session.dirty());
    CHECK(library.find(entry->id) != nullptr);
    CHECK(library.find(entry->id)->controls == 1);
}