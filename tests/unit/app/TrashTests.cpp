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

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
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