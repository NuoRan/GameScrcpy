#include "ProfileEditSession.h"
#include "ProfileEditor.h"
#include "ProfileLibrary.h"
#include "ScriptWorkbenchFiles.h"

#include <gs/input/Profile.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantMap>

#include <windows.h>

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using gs::app::ProfileEditBook;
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
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QByteArray::fromStdString(text));
}

void writeFile(const std::filesystem::path& file, const std::string& text)
{
    std::filesystem::create_directories(file.parent_path());
    QFile out(QString::fromStdWString(file.wstring()));
    REQUIRE(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    out.write(QByteArray::fromStdString(text));
}

QString textOf(const std::filesystem::path& file)
{
    QFile in(QString::fromStdWString(file.wstring()));
    REQUIRE(in.open(QIODevice::ReadOnly));
    return QString::fromUtf8(in.readAll());
}

bool noApply(const QString&, const QString&, QString&)
{
    return false;
}

void settle()
{
    for (int round = 0; round < 3; ++round) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
}

ProfileLibrary::Discard removing()
{
    return [](const QString& path) {
        const QFileInfo info(path);
        return info.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
    };
}

constexpr std::string_view kProfile = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.tencent.tmgp.pubgmhd","orientation":"landscape"},
    "controls":[]})";

constexpr std::string_view kProfileWithOneKey = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.tencent.tmgp.pubgmhd","orientation":"landscape"},
    "controls":[{"id":"fire","type":"hold","inputs":{"press":"Mouse.Left"}}]})";

ProfileEditor* editorFor(const gs::app::ProfileEntry& entry)
{
    return new ProfileEditor(*entry.profile, gs::input::ScreenGeometry{.width = 2400, .height = 1080});
}

class HeldTemporary
{
public:
    explicit HeldTemporary(const std::filesystem::path& file)
        : m_handle(::CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                 nullptr))
    {
    }
    ~HeldTemporary() { release(); }
    HeldTemporary(const HeldTemporary&) = delete;
    HeldTemporary& operator=(const HeldTemporary&) = delete;

    [[nodiscard]] bool valid() const { return m_handle != INVALID_HANDLE_VALUE; }

    void release()
    {
        if (valid()) {
            ::CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
        }
    }

private:
    HANDLE m_handle;
};

struct Windows
{
    Windows() = default;
    Windows(const Windows&) = delete;
    Windows& operator=(const Windows&) = delete;
    ~Windows()
    {
        for (const QPointer<QObject>& window : windows) {
            delete window.data();
        }
        for (const QPointer<ProfileEditSession>& session : sessions) {
            delete session.data();
        }
    }

    int madeSessions = 0;
    int madeWindows = 0;
    int raised = 0;
    std::vector<QPointer<ProfileEditSession>> sessions;
    std::vector<QPointer<QObject>> windows;

    ProfileEditBook::MakeSession sessionMaker(ProfileLibrary& library, const gs::app::ProfileEntry& entry)
    {
        return [this, &library, id = entry.id, app = entry.app, profile = *entry.profile]() -> ProfileEditSession* {
            ++madeSessions;
            auto* session =
                new ProfileEditSession(library, new ProfileEditor(profile, gs::input::ScreenGeometry{.width = 2400,
                                                                                                   .height = 1080}),
                                       id, app, noApply);
            sessions.emplace_back(session);
            return session;
        };
    }

    ProfileEditBook::MakeWindow windowMaker()
    {
        return [this](ProfileEditSession&) -> QObject* {
            ++madeWindows;
            auto* window = new QObject;
            windows.emplace_back(window);
            return window;
        };
    }

    ProfileEditBook::Raise raiser() { return [this](QObject&) { ++raised; }; }
};

class FakeLogic final : public QObject
{
    Q_OBJECT

public:
    Q_INVOKABLE QStringList unsavedFiles() const { return {QStringLiteral("logic.ts")}; }
    Q_INVOKABLE QVariantMap saveUnsavedInto(const QString& folder)
    {
        if (fail) {
            return {{QStringLiteral("ok"), false}, {QStringLiteral("busy"), false}};
        }
        const gs::app::TextWrite wrote = gs::app::writeTextFile(
            QDir(folder).filePath(QStringLiteral("logic.ts")), QStringLiteral("export const fresh = 2;\n"), false,
            false);
        return {{QStringLiteral("ok"), wrote == gs::app::TextWrite::Written},
                {QStringLiteral("busy"), wrote == gs::app::TextWrite::Busy}};
    }

    bool fail = false;
};

class FakeVision final : public QObject
{
    Q_OBJECT

signals:
    void savedChanged();
};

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

    auto* editor = editorFor(*entry);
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

    auto* editor = editorFor(*entry);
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

    auto* editor = editorFor(*entry);
    const QString folder = root.path() + QStringLiteral("/profiles/shooter");
    editor->setLogic(folder, QString(), [folder](QString&) { return folder; });
    ProfileEditSession session(library, editor, entry->id, entry->app, noApply);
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

TEST_CASE("R12: a profile edited without a phone is saved as a copy by the session itself")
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
    const QString profileId = entry->id;

    auto* editor = editorFor(*entry);
    ProfileEditSession session(library, editor, profileId, entry->app, noApply);
    REQUIRE(editor->addControl(QStringLiteral("tap"), 0.5, 0.5) != QString());
    REQUIRE(session.dirty());

    const QVariantMap outcome = session.saveAs(QStringLiteral("Shooter at night"));
    CHECK(outcome.value(QStringLiteral("ok")).toBool());
    const QString copyId = outcome.value(QStringLiteral("id")).toString();
    CHECK_FALSE(copyId.isEmpty());
    CHECK(copyId != profileId);
    CHECK(outcome.value(QStringLiteral("previousId")).toString() == profileId);
    CHECK(session.profileId() == copyId);
    CHECK(session.profileName() == QStringLiteral("Shooter at night"));
    CHECK_FALSE(session.dirty());

    REQUIRE(library.all().size() == 2);
    const gs::app::ProfileEntry* copy = library.find(copyId);
    REQUIRE(copy != nullptr);
    CHECK(copy->controls == 1);
    CHECK(copy->name == QStringLiteral("Shooter at night"));
    const gs::app::ProfileEntry* original = library.find(profileId);
    REQUIRE(original != nullptr);
    CHECK(original->controls == 0);
}

TEST_CASE("R12: saving a copy without a name or when the profile cannot be written says why")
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

    auto* editor = editorFor(*entry);
    ProfileEditSession session(library, editor, entry->id, entry->app, noApply);
    QString said;
    QObject::connect(&session, &ProfileEditSession::problem, &session, [&said](const QString& text) { said = text; });

    const QVariantMap unnamed = session.saveAs(QStringLiteral("   "));
    CHECK_FALSE(unnamed.value(QStringLiteral("ok")).toBool());
    CHECK(unnamed.value(QStringLiteral("code")).toString() == QStringLiteral("profile.save-as-unnamed"));
    CHECK(said == unnamed.value(QStringLiteral("problem")).toString());
    CHECK_FALSE(said.isEmpty());
    CHECK(library.all().size() == 1);

    QTemporaryDir gone;
    REQUIRE(gone.isValid());
    const std::filesystem::path away = std::filesystem::path(gone.path().toStdWString()) / "profiles";
    writeFile(away / "shooter.json", std::string(kProfile));
    ProfileLibrary blocked(away);
    REQUIRE(blocked.all().size() == 1);
    const gs::app::ProfileEntry* stranded = blocked.find(blocked.all().front().id);
    REQUIRE(stranded != nullptr);
    REQUIRE(stranded->profile != nullptr);
    REQUIRE(stranded->folder.empty());
    std::error_code cleared;
    std::filesystem::remove_all(away, cleared);
    REQUIRE_FALSE(cleared);
    auto* other = editorFor(*stranded);
    ProfileEditSession failed(blocked, other, stranded->id, stranded->app, noApply);
    QString reason;
    QObject::connect(&failed, &ProfileEditSession::problem, &failed,
                     [&reason](const QString& text) { reason = text; });
    const QVariantMap unwritten = failed.saveAs(QStringLiteral("Copy"));
    CHECK_FALSE(unwritten.value(QStringLiteral("ok")).toBool());
    CHECK(unwritten.value(QStringLiteral("code")).toString() == QStringLiteral("profile.save-as-failed"));
    CHECK_FALSE(reason.isEmpty());
    CHECK(reason == unwritten.value(QStringLiteral("problem")).toString());
    CHECK_FALSE(std::filesystem::exists(away));
    CHECK(failed.profileId() == stranded->id);
}

TEST_CASE("R12: a copy whose file another program holds says the file is busy and writes nothing")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeFile(profiles / "shooter.json", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);
    REQUIRE(entry->folder.empty());

    auto* editor = editorFor(*entry);
    ProfileEditSession session(library, editor, entry->id, entry->app, noApply);
    writeFile(profiles / "Copy.json.tmp", "half a file");
    HeldTemporary held(profiles / "Copy.json.tmp");
    REQUIRE(held.valid());

    const QVariantMap unwritten = session.saveAs(QStringLiteral("Copy"));
    CHECK_FALSE(unwritten.value(QStringLiteral("ok")).toBool());
    CHECK(unwritten.value(QStringLiteral("code")).toString() == QStringLiteral("profile.save-as-busy"));
    CHECK(library.all().size() == 1);
    CHECK(session.profileId() == entry->id);
    held.release();
    CHECK_FALSE(std::filesystem::exists(profiles / "Copy.json"));
}

TEST_CASE("R12: saving a copy brings the profile's logic and pictures with it and leaves the original as it was")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    writeFile(profiles / "shooter" / "logic.ts", "export const fromDisk = 1;\n");
    writeFile(profiles / "shooter" / "res" / "a.txt", "picture");
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);
    REQUIRE_FALSE(entry->folder.empty());
    const QString profileId = entry->id;

    bool informed = false;
    QObject::connect(&library, &ProfileLibrary::profileDuplicated, [&informed](const QString& from, const QString& to) {
        informed = from != to;
    });

    auto* editor = editorFor(*entry);
    ProfileEditSession session(library, editor, profileId, entry->app, noApply);
    session.bindProfile();
    REQUIRE(editor->addControl(QStringLiteral("tap"), 0.5, 0.5) != QString());

    const QVariantMap outcome = session.saveAs(QStringLiteral("Shooter in the dark"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(informed);
    const QString copyId = outcome.value(QStringLiteral("id")).toString();
    const gs::app::ProfileEntry* copy = library.find(copyId);
    REQUIRE(copy != nullptr);
    REQUIRE_FALSE(copy->folder.empty());
    CHECK(textOf(copy->folder / "logic.ts") == QStringLiteral("export const fromDisk = 1;\n"));
    CHECK(textOf(copy->folder / "res" / "a.txt") == QStringLiteral("picture"));
    CHECK(copy->controls == 1);
    CHECK(copy->logic);

    CHECK(textOf(profiles / profileId.toStdString() / "logic.ts") == QStringLiteral("export const fromDisk = 1;\n"));
    const gs::app::ProfileEntry* original = library.find(profileId);
    REQUIRE(original != nullptr);
    CHECK(original->controls == 0);
    CHECK(original->logic);
}

TEST_CASE("R12: after saving a copy the editor's logic belongs to the copy and the original stays a file")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeFile(profiles / "shooter.json", std::string(kProfile));
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);
    REQUIRE(entry->folder.empty());

    auto* editor = editorFor(*entry);
    ProfileEditSession session(library, editor, entry->id, entry->app, noApply);
    session.bindProfile();
    QStringList wanted;
    QObject::connect(editor, &ProfileEditor::logicWanted, [&wanted](const QString& folder) { wanted.append(folder); });
    CHECK(editor->addControl(QStringLiteral("tap"), 0.5, 0.5) != QString());

    const QVariantMap outcome = session.saveAs(QStringLiteral("Night shooter"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const QString copyId = outcome.value(QStringLiteral("id")).toString();
    const gs::app::ProfileEntry* copy = library.find(copyId);
    REQUIRE(copy != nullptr);
    CHECK(copy->folder.empty());

    editor->showLogic(true);
    REQUIRE_FALSE(wanted.isEmpty());
    const std::filesystem::path copyFolder = profiles / copyId.toStdString();
    CHECK(wanted.back() == QString::fromStdWString(copyFolder.wstring()));
    CHECK(std::filesystem::is_directory(copyFolder));
    CHECK(std::filesystem::is_regular_file(profiles / "shooter.json"));
    CHECK_FALSE(std::filesystem::exists(profiles / "shooter"));
    const gs::app::ProfileEntry* grown = library.find(copyId);
    REQUIRE(grown != nullptr);
    CHECK_FALSE(grown->folder.empty());
}

TEST_CASE("R12: a copy of a profile from an extension can have logic of its own")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "mine", std::string(kProfile));
    writeProfile(profiles / "alice" / "standard", std::string(kProfile));
    writeFile(profiles / "alice" / "standard" / "logic.ts", "export const shipped = 1;\n");
    ProfileLibrary library(profiles);
    REQUIRE(library.all().size() == 1);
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

    auto* editor = editorFor(*extension);
    ProfileEditSession session(library, editor, offered, extension->app, noApply);
    session.bindProfile();
    CHECK_FALSE(editor->logicBlocked().isEmpty());
    CHECK_FALSE(editor->showLogic(true));

    const QVariantMap outcome = session.saveAs(QStringLiteral("Mine now"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const QString copyId = outcome.value(QStringLiteral("id")).toString();
    CHECK_FALSE(session.readOnly());
    CHECK(editor->logicBlocked().isEmpty());
    const gs::app::ProfileEntry* copy = library.find(copyId);
    REQUIRE(copy != nullptr);
    REQUIRE_FALSE(copy->folder.empty());
    CHECK(textOf(copy->folder / "logic.ts") == QStringLiteral("export const shipped = 1;\n"));
    QStringList wanted;
    QObject::connect(editor, &ProfileEditor::logicWanted, [&wanted](const QString& folder) { wanted.append(folder); });
    editor->showLogic(true);
    REQUIRE_FALSE(wanted.isEmpty());
    CHECK(wanted.back() == QString::fromStdWString(copy->folder.wstring()));
    CHECK(textOf(profiles / "alice" / "standard" / "logic.ts") == QStringLiteral("export const shipped = 1;\n"));
}

TEST_CASE("R12: a profile that is being edited keeps one session and one window however often it is opened")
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
    const QString id = entry->id;

    Windows windows;
    ProfileEditBook book;
    REQUIRE(book.open(id, windows.sessionMaker(library, *entry), windows.windowMaker(), windows.raiser()) != nullptr);
    CHECK(windows.madeSessions == 1);
    CHECK(windows.madeWindows == 1);
    CHECK(windows.raised == 1);
    CHECK(book.size() == 1);
    CHECK(book.sessions().size() == 1);

    CHECK(book.open(id, windows.sessionMaker(library, *entry), windows.windowMaker(), windows.raiser()) ==
          windows.sessions.front().data());
    CHECK(windows.madeSessions == 1);
    CHECK(windows.madeWindows == 1);
    CHECK(windows.raised == 2);
    CHECK(book.size() == 1);

    windows.windows.front()->deleteLater();
    settle();
    REQUIRE(windows.sessions.front() == nullptr);
    CHECK(book.size() == 0);
    CHECK(book.session(id) == nullptr);

    REQUIRE(book.open(id, windows.sessionMaker(library, *entry), windows.windowMaker(), windows.raiser()) != nullptr);
    CHECK(windows.madeSessions == 2);
    CHECK(windows.madeWindows == 2);
    CHECK(book.size() == 1);
}

TEST_CASE("R12: a copy saved from the editor window becomes the profile that window edits")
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
    const QString original = entry->id;

    Windows windows;
    ProfileEditBook book;
    REQUIRE(book.open(original, windows.sessionMaker(library, *entry), windows.windowMaker(), windows.raiser()) !=
            nullptr);
    ProfileEditSession* session = book.session(original);
    REQUIRE(session != nullptr);
    REQUIRE(book.window(*session) == windows.windows.front().data());

    const QVariantMap outcome = session->saveAs(QStringLiteral("Night shooter"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(book.rebind(*session, session->profileId()));
    CHECK(book.window(*session) == windows.windows.front().data());
    CHECK(book.session(original) == nullptr);
    CHECK(book.session(session->profileId()) == session);
    CHECK(book.sessions().size() == 1);
    CHECK(book.size() == 1);

    book.forget(*session);
    CHECK(book.session(session->profileId()) == nullptr);
    CHECK(book.window(*session) == nullptr);
    CHECK(book.sessions().empty());
    CHECK(book.size() == 0);
}

TEST_CASE("R12: an editor cannot take an id another editor already holds")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    writeProfile(profiles / "driver", std::string(kProfileWithOneKey));
    ProfileLibrary library(profiles);
    REQUIRE(library.all().size() == 2);
    const QString first = library.all()[0].id;
    const QString second = library.all()[1].id;
    const gs::app::ProfileEntry one = *library.find(first);
    const gs::app::ProfileEntry two = *library.find(second);

    Windows windows;
    ProfileEditBook book;
    REQUIRE(book.open(first, windows.sessionMaker(library, one), windows.windowMaker(), windows.raiser()) != nullptr);
    REQUIRE(book.open(second, windows.sessionMaker(library, two), windows.windowMaker(), windows.raiser()) != nullptr);
    REQUIRE(book.size() == 2);

    ProfileEditSession* moved = book.session(first);
    REQUIRE(moved != nullptr);
    CHECK_FALSE(book.rebind(*moved, second));
    CHECK(book.session(first) == moved);
    CHECK(book.session(second) == windows.sessions[1].data());
    CHECK(book.size() == 2);
}

TEST_CASE("R12: a deleted profile's editor goes away without saving, and the same id then opens afresh")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    ProfileLibrary library(profiles, removing());
    const QString id = library.all().front().id;
    const gs::app::ProfileEntry* entry = library.find(id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);

    Windows windows;
    ProfileEditBook book;
    QObject::connect(&library, &ProfileLibrary::profileRemoved, [&book](const QString& gone) { book.close(gone); });
    REQUIRE(book.open(id, windows.sessionMaker(library, *entry), windows.windowMaker(), windows.raiser()) != nullptr);
    ProfileEditSession* stale = book.session(id);
    REQUIRE(stale != nullptr);
    QPointer<ProfileEditSession> held(stale);
    windows.sessions.front()->editor()->addControl(QStringLiteral("tap"), 0.5, 0.5);
    REQUIRE(windows.sessions.front()->dirty());

    REQUIRE(library.remove(id));
    settle();
    CHECK(book.session(id) == nullptr);
    CHECK(book.size() == 0);
    CHECK(held == nullptr);
    CHECK(windows.windows.front() == nullptr);
    CHECK_FALSE(std::filesystem::exists(profiles / "shooter"));
    CHECK_FALSE(std::filesystem::exists(profiles / "shooter.json"));

    writeProfile(profiles / "shooter", std::string(kProfileWithOneKey));
    library.reload();
    const gs::app::ProfileEntry* gone = library.find(id);
    REQUIRE(gone != nullptr);
    REQUIRE(gone->profile != nullptr);
    CHECK(gone->controls == 1);

    ProfileEditSession* fresh = book.open(id, windows.sessionMaker(library, *gone), windows.windowMaker(),
                                          windows.raiser());
    REQUIRE(fresh != nullptr);
    CHECK(fresh != held);
    CHECK(windows.madeSessions == 2);
    REQUIRE(fresh->editor() != nullptr);
    CHECK(fresh->editor()->profile().controls.size() == 1);
    CHECK_FALSE(fresh->dirty());
}

TEST_CASE("R12: a logic file that is not saved yet goes into the copy and is dropped from the original")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path profiles = std::filesystem::path(root.path().toStdWString()) / "profiles";
    writeProfile(profiles / "shooter", std::string(kProfile));
    writeFile(profiles / "shooter" / "logic.ts", "export const onDisk = 1;\n");
    ProfileLibrary library(profiles);
    const gs::app::ProfileEntry* entry = library.find(library.all().front().id);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->profile != nullptr);
    REQUIRE_FALSE(entry->folder.empty());
    const QString profileId = entry->id;

    auto* editor = editorFor(*entry);
    auto* bench = new FakeLogic;
    QPointer<FakeLogic> showing(bench);
    editor->attachLogic(bench);
    editor->setLogic(QString::fromStdWString(entry->folder.wstring()), QString(), [folder = entry->folder](QString&) {
        return QString::fromStdWString(folder.wstring());
    });
    ProfileEditSession session(library, editor, profileId, entry->app, noApply);

    const QVariantMap outcome = session.saveAs(QStringLiteral("Shooter kept"));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(showing == nullptr);
    const QString copyId = outcome.value(QStringLiteral("id")).toString();
    const gs::app::ProfileEntry* copy = library.find(copyId);
    REQUIRE(copy != nullptr);
    CHECK(textOf(copy->folder / "logic.ts") == QStringLiteral("export const fresh = 2;\n"));
    CHECK(textOf(profiles / profileId.toStdString() / "logic.ts") == QStringLiteral("export const onDisk = 1;\n"));
}

TEST_CASE("R12: a copy is not made when its logic cannot be written, and the original stays as it was")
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

    auto* editor = editorFor(*entry);
    auto* bench = new FakeLogic;
    editor->attachLogic(bench);
    ProfileEditSession session(library, editor, profileId, entry->app, noApply);
    bench->fail = true;

    const QVariantMap outcome = session.saveAs(QStringLiteral("Shooter kept"));
    CHECK_FALSE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(outcome.value(QStringLiteral("code")).toString() == QStringLiteral("profile.save-as-failed"));
    CHECK(library.all().size() == 1);
    CHECK(session.profileId() == profileId);
    CHECK_FALSE(std::filesystem::exists(profiles / "Shooter kept"));
}

TEST_CASE("R12: vision opened without a phone shows in the profile's one editor window")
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
    const QString id = entry->id;

    Windows windows;
    int visions = 0;
    const ProfileEditBook::MakeSession plain = windows.sessionMaker(library, *entry);
    const ProfileEditBook::MakeSession make = [&plain, &visions]() -> ProfileEditSession* {
        ProfileEditSession* made = plain();
        made->bindProfile();
        made->setVisionOpener([&visions](const QString&, QString&) -> QObject* {
            ++visions;
            return new FakeVision;
        });
        return made;
    };
    ProfileEditBook book;
    ProfileEditSession* session = book.openVision(id, make, windows.windowMaker(), windows.raiser());
    REQUIRE(session != nullptr);
    CHECK(windows.madeSessions == 1);
    REQUIRE(windows.madeWindows == 1);
    CHECK(windows.raised == 1);
    CHECK(book.window(*session) == windows.windows.front().data());
    REQUIRE(session->editor() != nullptr);
    CHECK(session->editor()->visionShown());
    CHECK(visions == 1);

    REQUIRE(session->editor()->showVision(false));
    CHECK(book.openVision(id, make, windows.windowMaker(), windows.raiser()) == session);
    CHECK(windows.madeSessions == 1);
    CHECK(windows.madeWindows == 1);
    CHECK(windows.raised == 2);
    CHECK(book.size() == 1);
    CHECK(session->editor()->visionShown());
    CHECK(visions == 1);
}

TEST_CASE("R12: vision is not opened in an editor that has no window")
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
    const QString id = entry->id;

    Windows windows;
    int visions = 0;
    const ProfileEditBook::MakeSession plain = windows.sessionMaker(library, *entry);
    const ProfileEditBook::MakeSession make = [&plain, &visions]() -> ProfileEditSession* {
        ProfileEditSession* made = plain();
        made->bindProfile();
        made->setVisionOpener([&visions](const QString&, QString&) -> QObject* {
            ++visions;
            return new FakeVision;
        });
        return made;
    };
    ProfileEditBook book;
    const ProfileEditBook::MakeWindow none = [](ProfileEditSession&) -> QObject* { return nullptr; };
    CHECK(book.openVision(id, make, none, windows.raiser()) == nullptr);
    CHECK(visions == 0);
    CHECK(windows.raised == 0);
    ProfileEditSession* waiting = book.session(id);
    REQUIRE(waiting != nullptr);
    REQUIRE(waiting->editor() != nullptr);
    CHECK_FALSE(waiting->editor()->visionShown());

    CHECK(book.openVision(id, make, windows.windowMaker(), windows.raiser()) == waiting);
    CHECK(windows.madeSessions == 1);
    REQUIRE(windows.madeWindows == 1);
    CHECK(book.window(*waiting) == windows.windows.front().data());
    CHECK(waiting->editor()->visionShown());
    CHECK(visions == 1);
}

#include "ProfileEditSessionTests.moc"
