#include "FolderWatcher.h"
#include "ProblemText.h"
#include "Trash.h"
#include "TaskLibrary.h"
#include "UndoActions.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QModelIndex>
#include <QString>
#include <QTemporaryDir>
#include <QTimeZone>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

namespace {

namespace fs = std::filesystem;

using gs::app::Trash;
using gs::app::TrashEntry;
using gs::app::UndoActions;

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

QString makeFolder(const QDir& root, const QString& name)
{
    const QString folder = root.filePath(name);
    REQUIRE(QDir().mkpath(folder));
    QFile file(QDir(folder).filePath(QStringLiteral("profile.json")));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write("{\"format\":\"gamescrcpy.profile\",\"version\":3,\"controls\":[]}");
    file.close();
    return QDir::cleanPath(folder);
}

fs::path pathOf(const QString& text)
{
    return {text.toStdWString()};
}

bool watches(const QStringList& watched, const QString& path)
{
    return std::ranges::any_of(watched, [&path](const QString& each) {
        return QDir::cleanPath(each).compare(QDir::cleanPath(path), Qt::CaseInsensitive) == 0;
    });
}

bool moveReal(const fs::path& from, const fs::path& to, std::error_code& error)
{
    fs::rename(from, to, error);
    if (!error) {
        return true;
    }
    if (error != std::errc::cross_device_link) {
        return false;
    }
    error.clear();
    fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::copy_symlinks, error);
    if (error) {
        std::error_code cleanup;
        fs::remove_all(to, cleanup);
        return false;
    }
    std::error_code removed;
    fs::remove_all(from, removed);
    if (removed) {
        error = removed;
        return false;
    }
    return true;
}

}

TEST_CASE("R12: a deleted folder waits in the program's own trash and comes back where it was")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Shooter"));
    REQUIRE(QFileInfo::exists(folder));

    Trash trash(pathOf(QDir(root.filePath(QStringLiteral("trash"))).absolutePath()), Trash::kDefaultKeepDays);
    const auto put = trash.keep(folder, QStringLiteral("profile"), QStringLiteral("Shooter"),
                                QStringLiteral("com.example.shooter"));
    REQUIRE(put.ok());
    CHECK_FALSE(QFileInfo::exists(folder));
    CHECK(trash.count() == 1);
    const std::vector<TrashEntry>& entries = trash.entries();
    REQUIRE(entries.size() == 1);
    CHECK(entries.front().kind == QStringLiteral("profile"));
    CHECK(entries.front().name == QStringLiteral("Shooter"));
    CHECK(entries.front().owner == QStringLiteral("com.example.shooter"));
    CHECK(entries.front().deletedAt.isValid());
    CHECK(QDir::cleanPath(entries.front().originalPath) == folder);
    CHECK(QFile::exists(QDir(trash.root()).filePath(entries.front().id + QStringLiteral("/trash.json"))));

    CHECK(trash.restore(entries.front().id).isEmpty());
    CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("profile.json"))));
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: a deleted folder whose name is taken again comes back with a number after its name")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Shooter"));
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));

    const auto put = trash.keep(folder, QStringLiteral("profile"), QStringLiteral("Shooter"), QString());
    REQUIRE(put.ok());
    const QString again = makeFolder(root, QStringLiteral("Shooter"));
    REQUIRE(QFileInfo::exists(again));

    CHECK(trash.restore(put.id).isEmpty());
    CHECK(QFileInfo::exists(QDir(root.filePath(QStringLiteral("Shooter (2)")))
                                .filePath(QStringLiteral("profile.json"))));
    CHECK(QFile::exists(QDir(again).filePath(QStringLiteral("profile.json"))));
}

TEST_CASE("R12: items older than the keep days leave the trash when the program starts, newer ones stay")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folders = root.filePath(QStringLiteral("trash"));
    REQUIRE(QDir().mkpath(folders));

    const auto writeItem = [&folders, &root](const QString& id, int daysAgo) {
        REQUIRE(QDir().mkpath(QDir(folders).filePath(id + QStringLiteral("/item"))));
        QFile file(QDir(folders).filePath(id + QStringLiteral("/trash.json")));
        REQUIRE(file.open(QIODevice::WriteOnly));
        const QJsonObject info{
            {QStringLiteral("format"), QStringLiteral("gamescrcpy.trash")},
            {QStringLiteral("version"), 1},
            {QStringLiteral("kind"), QStringLiteral("task")},
            {QStringLiteral("name"), id},
            {QStringLiteral("owner"), QString()},
            {QStringLiteral("path"), QDir::toNativeSeparators(root.filePath(id))},
            {QStringLiteral("deletedAt"),
             QDateTime::currentDateTimeUtc().addDays(-daysAgo).toString(Qt::ISODate)},
        };
        file.write(QJsonDocument(info).toJson());
    };
    writeItem(QStringLiteral("old"), 40);
    writeItem(QStringLiteral("young"), 3);

    Trash trash(pathOf(folders), 30);
    CHECK(trash.count() == 1);
    REQUIRE(trash.entries().size() == 1);
    CHECK(trash.entries().front().name == QStringLiteral("young"));
    CHECK_FALSE(QFileInfo::exists(QDir(folders).filePath(QStringLiteral("old"))));
    CHECK(QFileInfo::exists(QDir(folders).filePath(QStringLiteral("young"))));
}

TEST_CASE("R12: an item that cannot be moved says so and stays where it was")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Task"));
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));

    CHECK_FALSE(trash.keep(root.filePath(QStringLiteral("missing")), QStringLiteral("task"),
                           QStringLiteral("Missing"), QString())
                    .ok());
    CHECK_FALSE(trash.lastProblem().isEmpty());
    CHECK(QFileInfo::exists(folder));
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: the program's watches inside a folder let go while it moves to the trash, and come back when it stays")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString moving = makeFolder(root, QStringLiteral("profiles/Moving"));
    const QString staying = makeFolder(root, QStringLiteral("profiles/Staying"));
    const QString movingRes = makeFolder(QDir(moving), QStringLiteral("res"));
    const QString stayingRes = makeFolder(QDir(staying), QStringLiteral("res"));
    const QString profiles = QDir::cleanPath(root.filePath(QStringLiteral("profiles")));

    gs::app::FolderWatcher watcher;
    watcher.addPaths({moving, movingRes, staying, stayingRes, profiles});
    watcher.addPath(QDir(moving).filePath(QStringLiteral("profile.json")));
    REQUIRE(watcher.directories().size() == 5);

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    const auto put = trash.keep(moving, QStringLiteral("profile"), QStringLiteral("Moving"), QString());
    REQUIRE(put.ok());
    CHECK(put.detail.isEmpty());
    CHECK_FALSE(QFileInfo::exists(moving));
    CHECK_FALSE(watches(watcher.directories(), moving));
    CHECK_FALSE(watches(watcher.directories(), movingRes));
    CHECK(watcher.files().isEmpty());
    CHECK(watches(watcher.directories(), staying));
    CHECK(watches(watcher.directories(), stayingRes));
    CHECK(watches(watcher.directories(), profiles));

    const std::error_code denied = std::make_error_code(std::errc::permission_denied);
    QStringList duringMove;
    trash.setMover([&](const fs::path&, const fs::path&, std::error_code& error) {
        duringMove = watcher.directories();
        error = denied;
        return false;
    });
    const auto refused = trash.keep(staying, QStringLiteral("profile"), QStringLiteral("Staying"), QString());
    CHECK_FALSE(refused.ok());
    CHECK(refused.detail == QString::fromStdString(denied.message()));
    CHECK(trash.lastProblem() == refused.problem);
    CHECK(trash.lastProblemDetail() == refused.detail);
    CHECK_FALSE(watches(duringMove, stayingRes));
    CHECK(watches(duringMove, profiles));
    CHECK(QFileInfo::exists(stayingRes));
    CHECK(watches(watcher.directories(), staying));
    CHECK(watches(watcher.directories(), stayingRes));
}

TEST_CASE("R12: the watches inside a folder and what goes with it come back when a part cannot move and all is put back")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Extension"));
    const QString res = makeFolder(QDir(folder), QStringLiteral("res"));
    const QString store = makeFolder(root, QStringLiteral("store"));
    const QString storeData = makeFolder(QDir(store), QStringLiteral("data"));

    gs::app::FolderWatcher watcher;
    watcher.addPaths({folder, res, store, storeData});
    REQUIRE(watcher.directories().size() == 4);

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    QStringList whileStoreMoves;
    trash.setMover([&](const fs::path& from, const fs::path& to, std::error_code& error) {
        if (from.filename() == L"store") {
            whileStoreMoves = watcher.directories();
            error = std::make_error_code(std::errc::permission_denied);
            return false;
        }
        return moveReal(from, to, error);
    });
    const auto put = trash.keep(folder, QStringLiteral("extension"), QStringLiteral("Extension"),
                                QStringLiteral("alice.extension"), QJsonObject{}, false,
                                {{QStringLiteral("store"), store}});
    CHECK_FALSE(put.ok());
    CHECK(put.problem == gs::app::ProblemText::of("trash.move-failed", {QStringLiteral("Extension")}).summary);
    CHECK_FALSE(watches(whileStoreMoves, res));
    CHECK_FALSE(watches(whileStoreMoves, storeData));
    REQUIRE(QFileInfo::exists(res));
    CHECK(watches(watcher.directories(), folder));
    CHECK(watches(watcher.directories(), res));
    CHECK(watches(watcher.directories(), store));
    CHECK(watches(watcher.directories(), storeData));
}

TEST_CASE("R12: undo puts the deleted folder back and the trash keeps it too")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Driving"));

    UndoActions undo;
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))), Trash::kDefaultKeepDays, &undo);
    const auto put = trash.keep(folder, QStringLiteral("profile"), QStringLiteral("Driving"), QString());
    REQUIRE(put.ok());
    REQUIRE(undo.count() == 1);
    const QVariantMap latest = undo.latest();
    CHECK(latest.value(QStringLiteral("kind")).toString() == QStringLiteral("delete"));
    CHECK(latest.value(QStringLiteral("text")).toString().contains(QStringLiteral("Driving")));

    CHECK(undo.undo(latest.value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("profile.json"))));
    CHECK(trash.count() == 0);
    CHECK(undo.count() == 0);
}

TEST_CASE("R12: emptying the trash removes every item and no undo brings them back")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString first = makeFolder(root, QStringLiteral("One"));
    const QString second = makeFolder(root, QStringLiteral("Two"));
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    REQUIRE(trash.keep(first, QStringLiteral("task"), QStringLiteral("One"), QString()).ok());
    REQUIRE(trash.keep(second, QStringLiteral("task"), QStringLiteral("Two"), QString()).ok());
    REQUIRE(trash.count() == 2);

    CHECK(trash.empty().isEmpty());
    CHECK(trash.count() == 0);
    CHECK_FALSE(QFileInfo::exists(first));
    CHECK_FALSE(QFileInfo::exists(second));
}

TEST_CASE("R12: a part of an item whose name the trash cannot keep is refused before anything moves")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Task"));
    const QString store = QDir(root.filePath(QStringLiteral("store"))).absolutePath();
    REQUIRE(QDir().mkpath(store));
    QFile kept(QDir(store).filePath(QStringLiteral("data.json")));
    REQUIRE(kept.open(QIODevice::WriteOnly));
    kept.write("{}");
    kept.close();

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    int moved = 0;
    trash.setMover([&moved](const fs::path& from, const fs::path& to, std::error_code& error) {
        ++moved;
        return moveReal(from, to, error);
    });
    const auto put = trash.keep(folder, QStringLiteral("task"), QStringLiteral("Task"), QString(), QJsonObject{},
                                false, {{QStringLiteral("Store"), store}});
    CHECK_FALSE(put.ok());
    CHECK(put.problem == gs::app::ProblemText::of("trash.bad-name").summary);
    CHECK(trash.lastProblem() == put.problem);
    CHECK(moved == 0);
    CHECK(trash.count() == 0);
    CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("profile.json"))));
    CHECK(QFileInfo::exists(QDir(store).filePath(QStringLiteral("data.json"))));
    CHECK_FALSE(QFileInfo::exists(QDir(store).filePath(QStringLiteral("also-Store"))));
}

TEST_CASE("R12: the newest undo goes first and only the newest few are kept")
{
    const Application application;
    UndoActions undo;
    int undone = 0;
    for (int index = 0; index < UndoActions::kMostKept + 3; ++index) {
        undo.record(QStringLiteral("delete"), QStringLiteral("item %1").arg(index), [&undone] {
            ++undone;
            return QString{};
        });
    }
    CHECK(undo.count() == UndoActions::kMostKept);
    CHECK(undo.latest().value(QStringLiteral("text")).toString()
          == QStringLiteral("item %1").arg(UndoActions::kMostKept + 2));

    const QString id = undo.latest().value(QStringLiteral("id")).toString();
    CHECK(undo.undo(id).isEmpty());
    CHECK(undone == 1);
    CHECK(undo.count() == UndoActions::kMostKept - 1);
    CHECK(undo.latest().value(QStringLiteral("text")).toString()
          == QStringLiteral("item %1").arg(UndoActions::kMostKept + 1));
}

TEST_CASE("R12: an unknown undo does nothing")
{
    const Application application;
    UndoActions undo;
    CHECK_FALSE(undo.undo(QStringLiteral("undo-404")).isEmpty());
    CHECK(undo.count() == 0);
    CHECK(undo.latest().isEmpty());
}

TEST_CASE("R12: a deleted task goes to the program's trash and comes back to the task list")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    gs::app::TaskLibrary tasks(pathOf(root.filePath(QStringLiteral("tasks"))));
    const QString id = tasks.add(QStringLiteral("Nightly"));
    REQUIRE_FALSE(id.isEmpty());
    const QString folder = tasks.find(id)->folder;

    UndoActions undo;
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))), Trash::kDefaultKeepDays, &undo);
    tasks.setKeep([&trash](const QString& path, const QString& name, const QString& owner) {
        return trash.keep(path, QStringLiteral("task"), name, owner).problem;
    });

    CHECK(tasks.remove(id));
    CHECK(tasks.find(id) == nullptr);
    CHECK_FALSE(QFileInfo::exists(folder));
    REQUIRE(trash.count() == 1);
    CHECK(trash.entries().front().kind == QStringLiteral("task"));
    CHECK(trash.entries().front().name == QStringLiteral("Nightly"));

    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    tasks.reload();
    CHECK(tasks.find(id) != nullptr);
    CHECK(QFileInfo::exists(folder));
}

TEST_CASE("R12: deleting a task that the trash cannot take keeps it and says so")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    gs::app::TaskLibrary tasks(pathOf(root.filePath(QStringLiteral("tasks"))));
    const QString id = tasks.add(QStringLiteral("Nightly"));
    REQUIRE_FALSE(id.isEmpty());
    const QString folder = tasks.find(id)->folder;

    tasks.setKeep([](const QString&, const QString&, const QString&) {
        return QStringLiteral("the trash is full");
    });
    CHECK_FALSE(tasks.remove(id));
    CHECK(tasks.find(id) != nullptr);
    CHECK(QFileInfo::exists(folder));
}

TEST_CASE("R12: a deleted profile and a deleted recording land in the trash under their own kinds")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString profile = makeFolder(root, QStringLiteral("profiles/Shooter"));
    const QString recording = makeFolder(root, QStringLiteral("recordings/Pixel 8 2026-11-26 14.02.00"));

    UndoActions undo;
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))), Trash::kDefaultKeepDays, &undo);
    REQUIRE(trash.keep(profile, QStringLiteral("profile"), QStringLiteral("Shooter"), QString()).ok());
    REQUIRE(trash.keep(recording, QStringLiteral("recording"), QStringLiteral("Pixel 8 · 00:42"),
                       QStringLiteral("Pixel 8"))
                .ok());
    REQUIRE(trash.count() == 2);
    const std::vector<TrashEntry>& entries = trash.entries();
    CHECK(entries.front().kind == QStringLiteral("recording"));
    CHECK(entries.front().owner == QStringLiteral("Pixel 8"));
    CHECK(entries.back().kind == QStringLiteral("profile"));

    const std::vector<TrashEntry> listed = trash.entries();
    for (const TrashEntry& entry : listed) {
        CHECK(trash.restore(entry.id).isEmpty());
    }
    CHECK(QFileInfo::exists(profile));
    CHECK(QFileInfo::exists(recording));
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: a time written with Z comes back as the same instant, and the list shows the local time of it")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folders = root.filePath(QStringLiteral("trash"));
    REQUIRE(QDir().mkpath(folders));
    const QDateTime at = QDateTime::currentDateTimeUtc().addSecs(-60);
    const QString id =
        QStringLiteral("profile-") + at.toString(QStringLiteral("yyyyMMdd-HHmmss")) + QStringLiteral("-1");
    REQUIRE(QDir().mkpath(QDir(folders).filePath(id + QStringLiteral("/item"))));
    {
        QFile file(QDir(folders).filePath(id + QStringLiteral("/trash.json")));
        REQUIRE(file.open(QIODevice::WriteOnly));
        const QJsonObject info{
            {QStringLiteral("format"), QStringLiteral("gamescrcpy.trash")},
            {QStringLiteral("version"), 1},
            {QStringLiteral("kind"), QStringLiteral("profile")},
            {QStringLiteral("name"), QStringLiteral("aa")},
            {QStringLiteral("owner"), QString()},
            {QStringLiteral("path"), QDir::toNativeSeparators(root.filePath(QStringLiteral("aa")))},
            {QStringLiteral("deletedAt"), at.toString(Qt::ISODateWithMs)},
        };
        file.write(QJsonDocument(info).toJson());
    }

    Trash trash(pathOf(folders), 30);
    REQUIRE(trash.count() == 1);
    const TrashEntry& entry = trash.entries().front();
    CHECK(entry.deletedAt.timeSpec() == Qt::UTC);
    CHECK(entry.deletedAt.toMSecsSinceEpoch() == at.toMSecsSinceEpoch());

    const QModelIndex index = trash.items()->index(0, 0);
    const QDateTime shown = trash.items()->data(index, gs::app::TrashModel::DeletedAtRole).toDateTime();
    REQUIRE(shown.isValid());
    CHECK(shown.toMSecsSinceEpoch() == at.toMSecsSinceEpoch());
    CHECK(shown.timeSpec() == Qt::LocalTime);
    CHECK(shown.toString(QStringLiteral("MM-dd HH:mm")) == at.toLocalTime().toString(QStringLiteral("MM-dd HH:mm")));
    CHECK(shown == at.toLocalTime());
}

TEST_CASE("R12: a time written without a zone is read as UTC, so an old item keeps the moment it went in")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folders = root.filePath(QStringLiteral("trash"));
    REQUIRE(QDir().mkpath(folders));
    const QDateTime at = QDateTime::currentDateTimeUtc().addSecs(-60);
    const QString text = at.date().toString(Qt::ISODate) + u'T' + at.time().toString(Qt::ISODate);
    const QString id =
        QStringLiteral("task-") + at.toString(QStringLiteral("yyyyMMdd-HHmmss")) + QStringLiteral("-1");
    REQUIRE(QDir().mkpath(QDir(folders).filePath(id + QStringLiteral("/item"))));
    {
        QFile file(QDir(folders).filePath(id + QStringLiteral("/trash.json")));
        REQUIRE(file.open(QIODevice::WriteOnly));
        const QJsonObject info{
            {QStringLiteral("format"), QStringLiteral("gamescrcpy.trash")},
            {QStringLiteral("version"), 1},
            {QStringLiteral("kind"), QStringLiteral("task")},
            {QStringLiteral("name"), QStringLiteral("Nightly")},
            {QStringLiteral("owner"), QString()},
            {QStringLiteral("path"), QDir::toNativeSeparators(root.filePath(QStringLiteral("Nightly")))},
            {QStringLiteral("deletedAt"), text},
        };
        file.write(QJsonDocument(info).toJson());
    }

    Trash trash(pathOf(folders), 30);
    REQUIRE(trash.count() == 1);
    const TrashEntry& entry = trash.entries().front();
    CHECK(entry.deletedAt.timeSpec() == Qt::UTC);
    CHECK(entry.deletedAt == QDateTime::fromSecsSinceEpoch(at.toSecsSinceEpoch(), QTimeZone::UTC));
}

TEST_CASE("R12: restoring an item that is no longer in the trash says so")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    CHECK_FALSE(trash.restore(QStringLiteral("profile-20260101-000000-1")).isEmpty());
}

TEST_CASE("R12: an item whose part cannot be moved in is put back whole, and the caller is told nothing was removed")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Extension"));
    const QString store = QDir(root.filePath(QStringLiteral("store"))).absolutePath();
    REQUIRE(QDir().mkpath(store));
    QFile kept(QDir(store).filePath(QStringLiteral("data.json")));
    REQUIRE(kept.open(QIODevice::WriteOnly));
    kept.write("{}");
    kept.close();

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    bool blocked = false;
    trash.setMover([&blocked](const fs::path& from, const fs::path& to, std::error_code& error) {
        if (!blocked && from.filename() == L"store") {
            blocked = true;
            error = std::make_error_code(std::errc::permission_denied);
            return false;
        }
        return moveReal(from, to, error);
    });
    const auto put = trash.keep(folder, QStringLiteral("extension"), QStringLiteral("Extension"),
                                QStringLiteral("alice.extension"), QJsonObject{}, false,
                                {{QStringLiteral("store"), store}});
    CHECK(blocked);
    CHECK_FALSE(put.ok());
    CHECK(put.problem ==
          gs::app::ProblemText::of("trash.move-failed", {QStringLiteral("Extension")}).summary);
    CHECK(trash.lastProblem() == put.problem);
    CHECK(trash.count() == 0);
    CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("profile.json"))));
    CHECK(QFileInfo::exists(QDir(store).filePath(QStringLiteral("data.json"))));
}

TEST_CASE("R12: an item that cannot be moved in nor put back stays in the trash as one entry, and the caller is told it "
          "was not removed")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Extension"));
    const QString store = QDir(root.filePath(QStringLiteral("store"))).absolutePath();
    REQUIRE(QDir().mkpath(store));
    QFile kept(QDir(store).filePath(QStringLiteral("data.json")));
    REQUIRE(kept.open(QIODevice::WriteOnly));
    kept.write("{}");
    kept.close();

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    bool partBlocked = false;
    trash.setMover([&partBlocked](const fs::path& from, const fs::path& to, std::error_code& error) {
        const bool intoTrash = from.filename() == L"store";
        const bool outOfTrash = from.filename() == L"item";
        if (intoTrash || outOfTrash) {
            partBlocked = true;
            error = std::make_error_code(std::errc::permission_denied);
            return false;
        }
        return moveReal(from, to, error);
    });
    const auto put = trash.keep(folder, QStringLiteral("extension"), QStringLiteral("Extension"),
                                QStringLiteral("alice.extension"), QJsonObject{}, false,
                                {{QStringLiteral("store"), store}});
    CHECK(partBlocked);
    CHECK_FALSE(put.ok());
    CHECK(put.problem == gs::app::ProblemText::of("trash.move-failed-kept", {QStringLiteral("Extension")}).summary);
    REQUIRE(trash.count() == 1);
    const QString id = trash.entries().front().id;
    CHECK(trash.entries().front().name == QStringLiteral("Extension"));
    CHECK(QFileInfo::exists(QDir(trash.root()).filePath(id + QStringLiteral("/item/profile.json"))));
    CHECK(QFileInfo::exists(QDir(trash.root()).filePath(id + QStringLiteral("/trash.json"))));
    CHECK_FALSE(QFileInfo::exists(folder));
    CHECK(QFileInfo::exists(QDir(store).filePath(QStringLiteral("data.json"))));
}

TEST_CASE("R12: a part the note lists that never made it into the trash does not stop the rest of the item coming back")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Extension"));
    const QString store = QDir(root.filePath(QStringLiteral("store"))).absolutePath();
    REQUIRE(QDir().mkpath(store));
    QFile kept(QDir(store).filePath(QStringLiteral("data.json")));
    REQUIRE(kept.open(QIODevice::WriteOnly));
    kept.write("{}");
    kept.close();

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    const auto put = trash.keep(folder, QStringLiteral("extension"), QStringLiteral("Extension"),
                                QStringLiteral("alice.extension"), QJsonObject{}, false);
    REQUIRE(put.ok());
    const fs::path notePath = pathOf(trash.root()) / put.id.toStdWString() / L"trash.json";
    REQUIRE(fs::exists(notePath));
    QFile note(QString::fromStdWString(notePath.wstring()));
    REQUIRE(note.open(QIODevice::ReadOnly));
    QJsonObject info = QJsonDocument::fromJson(note.readAll()).object();
    note.close();
    info.insert(QStringLiteral("extra"),
                QJsonObject{{QStringLiteral("also"), QJsonObject{{QStringLiteral("store"),
                                                                  QDir::toNativeSeparators(store)}}}});
    REQUIRE(note.open(QIODevice::WriteOnly | QIODevice::Truncate));
    note.write(QJsonDocument(info).toJson());
    note.close();
    REQUIRE_FALSE(fs::exists(pathOf(trash.root()) / put.id.toStdWString() / L"also-store"));
    trash.reload();

    CHECK(trash.restore(put.id).isEmpty());
    CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("profile.json"))));
    CHECK(QFileInfo::exists(QDir(store).filePath(QStringLiteral("data.json"))));
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: a restore whose part stays behind keeps the item in the trash and says which part stayed")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const QDir root(directory.path());
    const QString folder = makeFolder(root, QStringLiteral("Extension"));
    const QString store = QDir(root.filePath(QStringLiteral("store"))).absolutePath();
    REQUIRE(QDir().mkpath(store));
    QFile kept(QDir(store).filePath(QStringLiteral("data.json")));
    REQUIRE(kept.open(QIODevice::WriteOnly));
    kept.write("{}");
    kept.close();

    Trash trash(pathOf(root.filePath(QStringLiteral("trash"))));
    const auto put = trash.keep(folder, QStringLiteral("extension"), QStringLiteral("Extension"),
                                QStringLiteral("alice.extension"), QJsonObject{}, false,
                                {{QStringLiteral("store"), store}});
    REQUIRE(put.ok());
    trash.setMover([](const fs::path& from, const fs::path& to, std::error_code& error) {
        if (from.filename() == L"also-store") {
            error = std::make_error_code(std::errc::permission_denied);
            return false;
        }
        return moveReal(from, to, error);
    });
    const gs::app::TrashRestore outcome = trash.restoreTraced(put.id);
    CHECK_FALSE(outcome.ok());
    CHECK(outcome.left == QStringList{QStringLiteral("store")});
    CHECK(outcome.problem == gs::app::ProblemText::of("trash.restore-blocked", {QStringLiteral("Extension"),
                                                                               QStringLiteral("store")})
                                 .summary);
    CHECK_FALSE(QFileInfo::exists(folder));
    CHECK(trash.count() == 1);
    CHECK(QFileInfo::exists(QDir(trash.root()).filePath(put.id + QStringLiteral("/item/profile.json"))));
    CHECK(QFileInfo::exists(QDir(trash.root()).filePath(put.id + QStringLiteral("/also-store/data.json"))));
    CHECK_FALSE(QFileInfo::exists(QDir(store).filePath(QStringLiteral("data.json"))));
    QFile note(QDir(trash.root()).filePath(put.id + QStringLiteral("/trash.json")));
    REQUIRE(note.open(QIODevice::ReadOnly));
    const QJsonObject extra = QJsonDocument::fromJson(note.readAll())
                                  .object()
                                  .value(QStringLiteral("extra"))
                                  .toObject();
    CHECK(extra.value(QStringLiteral("also")).toObject().contains(QStringLiteral("store")));
}
