#include "ProblemText.h"
#include "TaskLibrary.h"
#include "TaskRecords.h"
#include "Trash.h"
#include "UndoActions.h"

#include <doctest/doctest.h>

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>
#include <vector>

using gs::app::TaskEntry;
using gs::app::TaskLibrary;
using gs::app::TaskRecords;
using gs::app::TaskRetention;
using gs::app::TaskRunRecordsModel;
using gs::app::TaskRunStep;
using gs::app::Trash;
using gs::app::UndoActions;

namespace {

std::filesystem::path pathOf(const QTemporaryDir& dir)
{
    return {dir.path().toStdWString()};
}

constexpr qint64 kDay = 24 * 60 * 60 * 1000;

QImage smallPicture()
{
    QImage picture(8, 8, QImage::Format_RGB32);
    picture.fill(QColor(40, 80, 160));
    return picture;
}

QString startRun(TaskRecords& records, const QString& task, qint64 atMs)
{
    return records.begin(task, QStringLiteral("Farm"), QStringLiteral("gs-demo"), QStringLiteral("Demo"),
                         atMs);
}

}

TEST_CASE("R12: a run records every step with its name and a picture of that moment")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords records(pathOf(root));
    const qint64 at = QDateTime::currentMSecsSinceEpoch();
    const QString run = startRun(records, QStringLiteral("farm"), at);
    REQUIRE_FALSE(run.isEmpty());

    TaskRunStep first;
    first.name = QStringLiteral("进入大厅");
    first.node = QStringLiteral("n2");
    first.file = QStringLiteral("task.gsbp");
    first.startedMs = at;
    REQUIRE(records.step(run, first, smallPicture()));

    TaskRunStep second;
    second.name = QStringLiteral("选择副本");
    second.node = QStringLiteral("n3");
    second.file = QStringLiteral("task.gsbp");
    second.startedMs = at + 1000;
    REQUIRE(records.step(run, second, {}));

    records.end(run, QStringLiteral("failed"), QStringLiteral("waited 60 s"), QStringLiteral("node:n3"),
                QStringLiteral("GS-API-030"), {QStringLiteral("60")});

    const QVariantList runs = records.summariesOf(QStringLiteral("farm"));
    REQUIRE(runs.size() == 1);
    const QVariantMap summary = runs.front().toMap();
    CHECK(summary.value(QStringLiteral("result")).toString() == QStringLiteral("failed"));
    CHECK(summary.value(QStringLiteral("errorStep")).toString() == QStringLiteral("node:n3"));
    CHECK(summary.value(QStringLiteral("errorCode")).toString() == QStringLiteral("GS-API-030"));
    CHECK(summary.value(QStringLiteral("stepCount")).toInt() == 2);

    records.openRun(run);
    REQUIRE(records.steps()->count() == 2);
    const QVariantMap firstStep = records.steps()->stepAt(0);
    CHECK(firstStep.value(QStringLiteral("name")).toString() == QStringLiteral("进入大厅"));
    CHECK_FALSE(firstStep.value(QStringLiteral("frame")).toString().isEmpty());
    CHECK(QFile::exists(firstStep.value(QStringLiteral("frame")).toString()));
    const QVariantMap secondStep = records.steps()->stepAt(1);
    CHECK(secondStep.value(QStringLiteral("code")).toString().isEmpty());

    TaskRecords reread(pathOf(root));
    REQUIRE(reread.summariesOf(QStringLiteral("farm")).size() == 1);
    const QVariantMap again = reread.summariesOf(QStringLiteral("farm")).front().toMap();
    CHECK(again.value(QStringLiteral("stepCount")).toInt() == 2);
    CHECK(again.value(QStringLiteral("runId")).toString() == run);
    reread.openRun(run);
    CHECK(reread.steps()->count() == 2);
    CHECK(reread.steps()->stepAt(0).value(QStringLiteral("name")).toString() == QStringLiteral("进入大厅"));
}

TEST_CASE("R12: records older than the days kept are removed when they open, and a run still going stays")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    {
        TaskRecords records(pathOf(root));
        TaskRetention generous;
        generous.mode = QStringLiteral("days");
        generous.days = 3650;
        records.setRetention(generous, now);
        const QString old = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - 40 * kDay);
        REQUIRE_FALSE(old.isEmpty());
        records.end(old, QStringLiteral("done"), {}, {}, {}, {});
        const QString fresh = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                            QStringLiteral("A"), now - 2 * kDay);
        REQUIRE_FALSE(fresh.isEmpty());
        records.end(fresh, QStringLiteral("done"), {}, {}, {}, {});
        CHECK(records.runs()->count() == 2);
    }
    TaskRecords later(pathOf(root));
    CHECK(later.runs()->count() == 2);
    TaskRetention keep;
    keep.mode = QStringLiteral("days");
    keep.days = 30;
    later.setRetention(keep, now);
    const QVariantList runs = later.summariesOf({});
    REQUIRE(runs.size() == 1);
    CHECK(runs.front().toMap().value(QStringLiteral("startedMs")).toLongLong() == now - 2 * kDay);
}

TEST_CASE("R12: a run still going is not removed by the expiry pass")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    TaskRecords records(pathOf(root));
    const QString old = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 40 * kDay);
    REQUIRE_FALSE(old.isEmpty());
    TaskRetention keep;
    keep.mode = QStringLiteral("days");
    keep.days = 30;
    records.setRetention(keep, now);
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
}

TEST_CASE("R12: a retention that keeps a number of runs is no longer accepted, and reads as the days it keeps")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    TaskRecords records(pathOf(root));
    TaskRetention generous;
    generous.mode = QStringLiteral("days");
    generous.days = 3650;
    records.setRetention(generous, now);
    const QString old = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 40 * kDay);
    REQUIRE_FALSE(old.isEmpty());
    records.end(old, QStringLiteral("done"), {}, {}, {}, {});
    const QString fresh = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                        QStringLiteral("A"), now - kDay);
    REQUIRE_FALSE(fresh.isEmpty());
    records.end(fresh, QStringLiteral("done"), {}, {}, {}, {});
    REQUIRE(records.runs()->count() == 2);

    TaskRetention keep;
    keep.mode = QStringLiteral("runs");
    keep.days = 30;
    records.setRetention(keep, now);
    CHECK(records.retention().mode == QStringLiteral("days"));
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
}

TEST_CASE("R12: keeping records forever removes nothing, not even runs older than any day limit")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    TaskRecords records(pathOf(root));
    TaskRetention keep;
    keep.mode = QStringLiteral("forever");
    records.setRetention(keep, now);
    const QString old = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 4000 * kDay);
    REQUIRE_FALSE(old.isEmpty());
    records.end(old, QStringLiteral("done"), {}, {}, {}, {});
    const QString fresh = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                        QStringLiteral("A"), now - kDay);
    REQUIRE_FALSE(fresh.isEmpty());
    records.end(fresh, QStringLiteral("done"), {}, {}, {}, {});
    records.setRetention(keep, now);
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 2);
}

TEST_CASE("R12: the old run history file is migrated into record folders once, and clearing a task drops only its "
          "own records")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path tasks = pathOf(root) / "tasks";
    std::filesystem::create_directories(tasks);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    {
        std::ofstream file(tasks.parent_path() / "task-history.json");
        file << R"([{"task":"farm","name":"Farm","phone":"Demo","result":"done","whenMs":)" << now - 10'000
             << R"(,"durationMs":4200},{"task":"check-in","name":"Check-in","result":"missed","whenMs":)"
             << now - 5'000 << R"(,"durationMs":0}])";
    }
    const TaskLibrary library(tasks);
    REQUIRE(library.tasks().isEmpty());
    const QVariantList history = library.history();
    REQUIRE(history.size() == 2);

    TaskRecords records(pathOf(root));
    gs::app::Trash trash(pathOf(root) / "trash");
    records.setTrash(&trash);
    records.migrateLegacy(history);
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 1);
    CHECK(records.summariesOf(QStringLiteral("farm")).front().toMap().value(QStringLiteral("message")).toString()
              .isEmpty());
    const QString migrated =
        records.summariesOf(QStringLiteral("farm")).front().toMap().value(QStringLiteral("runId")).toString();
    CHECK(migrated.startsWith(QStringLiteral("old-")));
    CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("farm")))
                            .filePath(migrated + QStringLiteral("/run.json"))));
    records.migrateLegacy(history);
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 1);

    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 1);
}

TEST_CASE("R12: a task remembers the profile it runs with, and the old task.json reads without one")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));
    const QString id = library.add(QStringLiteral("Farm"));
    REQUIRE_FALSE(id.isEmpty());
    CHECK(library.find(id)->profile.isEmpty());
    CHECK(library.setProfile(id, QStringLiteral("shooter-walk")));
    CHECK(library.find(id)->profile == QStringLiteral("shooter-walk"));
    CHECK(library.tasks().front().toMap().value(QStringLiteral("profile")).toString() == QStringLiteral("shooter-walk"));

    TaskLibrary reread(pathOf(root));
    REQUIRE(reread.find(id) != nullptr);
    CHECK(reread.find(id)->profile == QStringLiteral("shooter-walk"));
    CHECK(reread.setProfile(id, {}));
    CHECK(reread.find(id)->profile.isEmpty());

    QFile file(QDir(reread.find(id)->folder).filePath(QStringLiteral("task.json")));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    CHECK_FALSE(object.contains(QStringLiteral("profile")));
}

TEST_CASE("R12: an example explains its steps, the pictures it needs and what each setting does")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path examples = pathOf(root) / "examples";
    const std::filesystem::path farm = examples / "daily-check-in";
    std::filesystem::create_directories(farm / "res");
    {
        std::ofstream file(farm / "task.gsbp");
        file << "{}";
    }
    {
        std::ofstream file(farm / "task.json");
        file << R"({"name":"Daily check-in","about":{"steps":["Open the app","Tap check-in"],)"
             << R"("materials":["A picture of the button"],"params":{"app":"The package to open."}}})";
    }
    TaskLibrary library(pathOf(root) / "tasks");
    library.setExamplesFolder(examples);
    const QVariantList shelf = library.examples();
    REQUIRE(shelf.size() == 1);
    const QVariantMap example = shelf.front().toMap();
    CHECK(example.value(QStringLiteral("steps")).toStringList()
          == QStringList{QStringLiteral("Open the app"), QStringLiteral("Tap check-in")});
    CHECK(example.value(QStringLiteral("materials")).toStringList() == QStringList{QStringLiteral("A picture of the button")});
    const QVariantList hints = example.value(QStringLiteral("paramHints")).toList();
    REQUIRE(hints.size() == 1);
    CHECK(hints.front().toMap().value(QStringLiteral("name")).toString() == QStringLiteral("app"));
    CHECK(hints.front().toMap().value(QStringLiteral("hint")).toString() == QStringLiteral("The package to open."));
}

TEST_CASE("R12: clearing a task's records moves their folders to Recently deleted, and undo puts the folder, "
          "run.json and the list back")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    TaskRunStep step;
    step.name = QStringLiteral("Only step");
    step.node = QStringLiteral("n1");
    step.startedMs = now - 900;
    REQUIRE(records.step(run, step, smallPicture()));
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = base.filePath(QStringLiteral("task-records/farm/") + run);
    REQUIRE(QFile::exists(folder + QStringLiteral("/run.json")));

    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK_FALSE(QFile::exists(folder));
    REQUIRE(trash.count() == 1);
    CHECK(trash.entries().front().kind == QStringLiteral("task-records"));

    REQUIRE(undo.count() == 1);
    CHECK(undo.latest().value(QStringLiteral("kind")).toString() == QStringLiteral("clear-task-history"));
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(QFile::exists(folder + QStringLiteral("/run.json")));
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
    records.openRun(run);
    REQUIRE(records.steps()->count() == 1);
    CHECK(records.steps()->stepAt(0).value(QStringLiteral("name")).toString() == QStringLiteral("Only step"));
}

TEST_CASE("R12: clearing all records moves their folders to Recently deleted, and undo brings every run back")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QStringList runs;
    for (const QString& task : {QStringLiteral("farm"), QStringLiteral("check-in")}) {
        const QString run = records.begin(task, task, QStringLiteral("a"), QStringLiteral("A"), now - 1'000);
        REQUIRE_FALSE(run.isEmpty());
        records.end(run, QStringLiteral("done"), {}, {}, {}, {});
        runs.append(run);
    }
    REQUIRE(records.runs()->count() == 2);

    CHECK(records.clearAll());
    CHECK(records.runs()->count() == 0);
    REQUIRE(trash.count() == 2);

    REQUIRE(undo.count() == 1);
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(records.runs()->count() == 2);
    CHECK(QFile::exists(base.filePath(QStringLiteral("task-records/farm/") + runs.front() + QStringLiteral("/run.json"))));
}

TEST_CASE("R12: a record whose run is still going stays when the records are cleared, and its run.json is written "
          "when it ends")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    Trash trash(pathOf(root) / "trash");
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString running = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(running.isEmpty());
    const QString finished = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                           QStringLiteral("A"), now - 2'000);
    REQUIRE_FALSE(finished.isEmpty());
    records.end(finished, QStringLiteral("done"), {}, {}, {}, {});

    CHECK(records.clearTask(QStringLiteral("farm")));
    const QVariantList left = records.summariesOf(QStringLiteral("farm"));
    REQUIRE(left.size() == 1);
    CHECK(left.front().toMap().value(QStringLiteral("runId")).toString() == running);
    CHECK(trash.count() == 1);
    records.end(running, QStringLiteral("stopped"), {}, {}, {}, {});
    CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("farm"))).filePath(running + QStringLiteral("/run.json"))));
}

TEST_CASE("R12: a clear that has nowhere to keep the folders changes nothing and says why")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    TaskRecords records(pathOf(root));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = base.filePath(QStringLiteral("task-records/farm/") + run);
    REQUIRE(QFile::exists(folder + QStringLiteral("/run.json")));

    CHECK_FALSE(records.clearTask(QStringLiteral("farm")));
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK_FALSE(records.keepProblem().isEmpty());
    CHECK(QFile::exists(folder + QStringLiteral("/run.json")));
}

TEST_CASE("R12: a cleared folder waits in Recently deleted until its keep days pass, then it goes for good")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    Trash trash(pathOf(root) / "trash", 30);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = base.filePath(QStringLiteral("task-records/farm/") + run);

    CHECK(records.clearTask(QStringLiteral("farm")));
    REQUIRE(trash.count() == 1);
    const QString kept = QDir(trash.root()).filePath(trash.entries().front().id);
    CHECK(QFile::exists(kept + QStringLiteral("/item/run.json")));
    CHECK_FALSE(QFile::exists(folder));

    const QString note = QDir(kept).filePath(QStringLiteral("trash.json"));
    QFile file(note);
    REQUIRE(file.open(QIODevice::ReadOnly));
    QJsonObject info = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    info.insert(QStringLiteral("deletedAt"),
                QDateTime::currentDateTimeUtc().addDays(-40).toString(Qt::ISODateWithMs));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(file.write(QJsonDocument(info).toJson()) > 0);
    file.close();

    CHECK(trash.purge() == 1);
    CHECK(trash.count() == 0);
    CHECK_FALSE(QFile::exists(kept));
}

TEST_CASE("R12: a run that is both a record and an old history line stays one row once the old history is migrated")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords records(pathOf(root));
    const qint64 at = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), at);
    REQUIRE_FALSE(run.isEmpty());
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});

    records.migrateLegacy(QVariantList{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                                   {QStringLiteral("name"), QStringLiteral("Farm")},
                                                   {QStringLiteral("result"), QStringLiteral("done")},
                                                   {QStringLiteral("whenMs"), at},
                                                   {QStringLiteral("durationMs"), 0}}});
    const QVariantList runs = records.summariesOf(QStringLiteral("farm"));
    REQUIRE(runs.size() == 1);
    CHECK(runs.front().toMap().value(QStringLiteral("runId")).toString() == run);
}

TEST_CASE("R12: an old history line becomes a record folder that a restart still reads, and handing it over again "
          "adds nothing")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const qint64 at = QDateTime::currentMSecsSinceEpoch() - 60'000;
    const QVariantList history{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                           {QStringLiteral("name"), QStringLiteral("Farm")},
                                           {QStringLiteral("phone"), QStringLiteral("Demo")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), at},
                                           {QStringLiteral("durationMs"), 4200}}};
    {
        TaskRecords records(pathOf(root));
        records.migrateLegacy(history);
        REQUIRE(records.summariesOf(QStringLiteral("farm")).size() == 1);
        CHECK(records.summariesOf(QStringLiteral("farm")).front().toMap().value(QStringLiteral("runId")).toString()
                  .startsWith(QStringLiteral("old-")));
    }
    TaskRecords again(pathOf(root));
    REQUIRE(again.summariesOf(QStringLiteral("farm")).size() == 1);
    const QVariantMap row = again.summariesOf(QStringLiteral("farm")).front().toMap();
    CHECK(row.value(QStringLiteral("startedMs")).toLongLong() == at);
    CHECK(row.value(QStringLiteral("durationMs")).toLongLong() == 4200);
    CHECK(row.value(QStringLiteral("result")).toString() == QStringLiteral("done"));
    again.migrateLegacy(history);
    CHECK(again.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(QFile::exists(QDir(root.path()).filePath(QStringLiteral("task-records/legacy-migrated.json"))));
}

TEST_CASE("R12: a task whose records were cleared does not come back from the old history after a restart")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    const qint64 at = QDateTime::currentMSecsSinceEpoch() - 60'000;
    const QVariantList history{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                           {QStringLiteral("name"), QStringLiteral("Farm")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), at},
                                           {QStringLiteral("durationMs"), 0}}};
    {
        TaskRecords records(pathOf(root));
        records.setTrash(&trash);
        records.migrateLegacy(history);
        REQUIRE(records.summariesOf(QStringLiteral("farm")).size() == 1);
        CHECK(records.clearTask(QStringLiteral("farm")));
    }
    TaskRecords again(pathOf(root));
    CHECK(again.summariesOf(QStringLiteral("farm")).isEmpty());
    again.migrateLegacy(history);
    CHECK(again.summariesOf(QStringLiteral("farm")).isEmpty());
}

TEST_CASE("R12: two tasks with an old history line at the same millisecond get a record each and open their own "
          "steps")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords records(pathOf(root));
    const qint64 at = QDateTime::currentMSecsSinceEpoch() - 30'000;
    records.migrateLegacy(QVariantList{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                                  {QStringLiteral("name"), QStringLiteral("Farm")},
                                                  {QStringLiteral("result"), QStringLiteral("done")},
                                                  {QStringLiteral("whenMs"), at},
                                                  {QStringLiteral("durationMs"), 0}},
                               QVariantMap{{QStringLiteral("task"), QStringLiteral("check-in")},
                                           {QStringLiteral("name"), QStringLiteral("Check-in")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), at},
                                           {QStringLiteral("durationMs"), 0}}});
    REQUIRE(records.summariesOf(QStringLiteral("farm")).size() == 1);
    REQUIRE(records.summariesOf(QStringLiteral("check-in")).size() == 1);
    const QString farm = records.summariesOf(QStringLiteral("farm")).front()
                             .toMap()
                             .value(QStringLiteral("runId"))
                             .toString();
    const QString check = records.summariesOf(QStringLiteral("check-in")).front()
                              .toMap()
                              .value(QStringLiteral("runId"))
                              .toString();
    CHECK(farm != check);
    CHECK(check == farm + QStringLiteral("-2"));
    CHECK(records.summaryOf(farm).value(QStringLiteral("task")).toString() == QStringLiteral("farm"));
    CHECK(records.summaryOf(check).value(QStringLiteral("task")).toString() == QStringLiteral("check-in"));
    CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("farm")))
                            .filePath(farm + QStringLiteral("/run.json"))));
    CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("check-in")))
                            .filePath(check + QStringLiteral("/run.json"))));
}

TEST_CASE("R12: clearing one task and undoing keeps the other task's old runs and brings the cleared ones back")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QVariantList history{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                           {QStringLiteral("name"), QStringLiteral("Farm")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), now - 90'000},
                                           {QStringLiteral("durationMs"), 0}},
                               QVariantMap{{QStringLiteral("task"), QStringLiteral("check-in")},
                                           {QStringLiteral("name"), QStringLiteral("Check-in")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), now - 80'000},
                                           {QStringLiteral("durationMs"), 0}}};
    records.migrateLegacy(history);
    const QString farmOld = records.summariesOf(QStringLiteral("farm")).front()
                                .toMap()
                                .value(QStringLiteral("runId"))
                                .toString();
    REQUIRE(farmOld.startsWith(QStringLiteral("old-")));
    const QString farmNew = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - 70'000);
    records.end(farmNew, QStringLiteral("done"), {}, {}, {}, {});
    const QString checkOld = records.summariesOf(QStringLiteral("check-in")).front()
                                 .toMap()
                                 .value(QStringLiteral("runId"))
                                 .toString();
    const QString checkNew = records.begin(QStringLiteral("check-in"), QStringLiteral("Check-in"),
                                           QStringLiteral("a"), QStringLiteral("A"), now - 60'000);
    records.end(checkNew, QStringLiteral("done"), {}, {}, {}, {});
    REQUIRE(records.summariesOf(QStringLiteral("farm")).size() == 2);
    REQUIRE(records.summariesOf(QStringLiteral("check-in")).size() == 2);

    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 2);
    REQUIRE(undo.count() == 1);
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 2);
    CHECK_FALSE(records.summaryOf(farmOld).isEmpty());
    CHECK_FALSE(records.summaryOf(farmNew).isEmpty());
    CHECK_FALSE(records.summaryOf(checkOld).isEmpty());
    CHECK_FALSE(records.summaryOf(checkNew).isEmpty());
    CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("farm")))
                            .filePath(farmOld + QStringLiteral("/run.json"))));
}

TEST_CASE("R12: an undo puts a record back where Recently deleted left it, and its steps still open")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    records.migrateLegacy(QVariantList{QVariantMap{{QStringLiteral("task"), QStringLiteral("check-in")},
                                                  {QStringLiteral("name"), QStringLiteral("Check-in")},
                                                  {QStringLiteral("result"), QStringLiteral("done")},
                                                  {QStringLiteral("whenMs"), now - 9'000},
                                                  {QStringLiteral("durationMs"), 0}}});
    REQUIRE(records.summariesOf(QStringLiteral("check-in")).size() == 1);
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    TaskRunStep step;
    step.name = QStringLiteral("Only step");
    step.node = QStringLiteral("n1");
    step.startedMs = now - 900;
    REQUIRE(records.step(run, step, smallPicture()));
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = base.filePath(QStringLiteral("task-records/farm/") + run);
    REQUIRE(QFile::exists(folder + QStringLiteral("/run.json")));

    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK_FALSE(QFile::exists(folder));
    std::error_code made;
    std::filesystem::create_directories(std::filesystem::path(folder.toStdWString()), made);
    REQUIRE_FALSE(made);

    REQUIRE(undo.count() == 1);
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    const QString moved = folder + QStringLiteral(" (2)");
    REQUIRE(QFile::exists(moved + QStringLiteral("/run.json")));
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 1);
    records.openRun(run);
    REQUIRE(records.steps()->count() == 1);
    CHECK(records.steps()->stepAt(0).value(QStringLiteral("name")).toString() == QStringLiteral("Only step"));
    {
        TaskRecords fresh(pathOf(root));
        fresh.openRun(run);
        REQUIRE(fresh.steps()->count() == 1);
        CHECK(fresh.steps()->stepAt(0).value(QStringLiteral("name")).toString() == QStringLiteral("Only step"));
    }

    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(trash.count() == 1);
    CHECK_FALSE(QFile::exists(moved));
    REQUIRE(trash.entries().size() == 1);
    CHECK(QDir::cleanPath(QDir::fromNativeSeparators(trash.entries().front().originalPath))
          == QDir::cleanPath(moved));
}

TEST_CASE("R12: clearing records when only a run still going is left counts as done and records no undo")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString running = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(running.isEmpty());

    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(records.keepProblem().isEmpty());
    CHECK(trash.count() == 0);
    CHECK(undo.count() == 0);
    CHECK(records.clearAll());
    CHECK(undo.count() == 0);
}

TEST_CASE("R12: clearing all the records when there are none succeeds and leaves nothing to undo")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    REQUIRE(records.runs()->count() == 0);

    CHECK(records.clearAll());
    CHECK(records.runs()->count() == 0);
    CHECK(records.keepProblem().isEmpty());
    CHECK(undo.count() == 0);
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: a run whose folder is gone no longer blocks clearing the records of its task")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    Trash trash(pathOf(root) / "trash");
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = base.filePath(QStringLiteral("task-records/farm/") + run);
    REQUIRE(QFile::exists(folder + QStringLiteral("/run.json")));
    std::error_code ignored;
    std::filesystem::remove_all(std::filesystem::path(folder.toStdWString()), ignored);
    REQUIRE_FALSE(QFile::exists(folder));

    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK(records.keepProblem().isEmpty());
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: old runs that cannot all be kept say so and leave no mark, and a later start keeps the rest without "
          "doubling any")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    const qint64 at = QDateTime::currentMSecsSinceEpoch() - 60'000;
    const QVariantList history{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                           {QStringLiteral("name"), QStringLiteral("Farm")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), at},
                                           {QStringLiteral("durationMs"), 0}},
                               QVariantMap{{QStringLiteral("task"), QStringLiteral("check-in")},
                                           {QStringLiteral("name"), QStringLiteral("Check-in")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), at + 1'000},
                                           {QStringLiteral("durationMs"), 0}}};
    const QString mark = base.filePath(QStringLiteral("task-records/legacy-migrated.json"));
    REQUIRE(base.mkpath(QStringLiteral("task-records")));
    std::filesystem::path blocked;
    {
        TaskRecords records(pathOf(root));
        blocked = std::filesystem::path(records.folderOf(QStringLiteral("check-in")).toStdWString());
        {
            std::ofstream blocker(blocked, std::ios::binary);
            REQUIRE(blocker.good());
        }
        records.migrateLegacy(history);
        CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
        CHECK(records.summariesOf(QStringLiteral("check-in")).isEmpty());
        CHECK(records.keepProblem() == gs::app::ProblemText::of("task-records.migrate-failed").summary);
        CHECK_FALSE(QFile::exists(mark));
    }
    std::error_code removed;
    REQUIRE(std::filesystem::remove(blocked, removed));

    TaskRecords again(pathOf(root));
    REQUIRE(again.summariesOf(QStringLiteral("farm")).size() == 1);
    again.migrateLegacy(history);
    CHECK(again.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(again.summariesOf(QStringLiteral("check-in")).size() == 1);
    CHECK(again.keepProblem().isEmpty());
    CHECK(QFile::exists(mark));
}

TEST_CASE("R12: old runs whose mark cannot be written are kept, say so, and are not doubled by the next start")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    const qint64 at = QDateTime::currentMSecsSinceEpoch() - 60'000;
    const QVariantList history{QVariantMap{{QStringLiteral("task"), QStringLiteral("farm")},
                                           {QStringLiteral("name"), QStringLiteral("Farm")},
                                           {QStringLiteral("result"), QStringLiteral("done")},
                                           {QStringLiteral("whenMs"), at},
                                           {QStringLiteral("durationMs"), 0}}};
    const QString mark = base.filePath(QStringLiteral("task-records/legacy-migrated.json"));
    REQUIRE(base.mkpath(QStringLiteral("task-records/legacy-migrated.json")));
    {
        TaskRecords records(pathOf(root));
        records.migrateLegacy(history);
        REQUIRE(records.summariesOf(QStringLiteral("farm")).size() == 1);
        const QString run = records.summariesOf(QStringLiteral("farm")).front()
                                .toMap()
                                .value(QStringLiteral("runId"))
                                .toString();
        CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("farm"))).filePath(run + QStringLiteral("/run.json"))));
        CHECK(records.keepProblem() == gs::app::ProblemText::of("task-records.migrate-failed").summary);
    }
    REQUIRE(QDir(mark).removeRecursively());

    TaskRecords again(pathOf(root));
    again.migrateLegacy(history);
    CHECK(again.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(again.keepProblem().isEmpty());
    CHECK(QFileInfo(mark).isFile());
}

TEST_CASE("R12: a cleared record that is no longer in Recently deleted is not put back as a row, and the undo says why")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});

    REQUIRE(records.clearTask(QStringLiteral("farm")));
    REQUIRE(trash.count() == 1);
    const QString kept = QDir(trash.root()).filePath(trash.entries().front().id);
    REQUIRE(QDir(kept + QStringLiteral("/item")).removeRecursively());

    REQUIRE(undo.count() == 1);
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString())
          == gs::app::ProblemText::of("trash.restore-gone").summary);
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK(records.summaryOf(run).isEmpty());
}

TEST_CASE("R12: clearing the records and restoring them brings back every run in its old order with its steps")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    QStringList started;
    for (int i = 0; i < 3; ++i) {
        const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - i * 10'000);
        REQUIRE_FALSE(run.isEmpty());
        TaskRunStep step;
        step.name = QStringLiteral("Step %1").arg(i);
        step.node = QStringLiteral("n%1").arg(i);
        step.startedMs = now - i * 10'000;
        REQUIRE(records.step(run, step, smallPicture()));
        records.end(run, QStringLiteral("done"), {}, {}, {}, {});
        started.append(run);
    }
    const QVariantList before = records.summariesOf(QStringLiteral("farm"));
    REQUIRE(before.size() == 3);
    CHECK(undo.count() == 0);

    CHECK(records.clearAll());
    CHECK(records.runs()->count() == 0);
    REQUIRE(undo.count() == 1);
    CHECK(undo.latest().value(QStringLiteral("kind")).toString() == QStringLiteral("clear-task-history"));
    CHECK(records.keepProblem().isEmpty());

    const QString cleared = undo.latest().value(QStringLiteral("id")).toString();
    CHECK(undo.undo(cleared).isEmpty());
    CHECK(undo.count() == 0);
    CHECK(undo.latest().isEmpty());
    CHECK(undo.undo(cleared) == QStringLiteral("undo.unknown"));
    const QVariantList after = records.summariesOf(QStringLiteral("farm"));
    REQUIRE(after.size() == before.size());
    for (int i = 0; i < before.size(); ++i) {
        CHECK(after[i].toMap().value(QStringLiteral("runId")).toString()
              == before[i].toMap().value(QStringLiteral("runId")).toString());
    }
    records.openRun(started.at(1));
    REQUIRE(records.steps()->count() == 1);
    const QVariantMap step = records.steps()->stepAt(0);
    CHECK(step.value(QStringLiteral("name")).toString() == QStringLiteral("Step 1"));
    const QString frame = step.value(QStringLiteral("frame")).toString();
    REQUIRE_FALSE(frame.isEmpty());
    CHECK(QFile::exists(frame));
}

TEST_CASE("R12: restoring the cleared records keeps the runs that started after the clear, in the order of time")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString older = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                        QStringLiteral("A"), now - 3'000);
    REQUIRE_FALSE(older.isEmpty());
    records.end(older, QStringLiteral("done"), {}, {}, {}, {});
    const QString newer = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                        QStringLiteral("A"), now - 2'000);
    REQUIRE_FALSE(newer.isEmpty());
    records.end(newer, QStringLiteral("done"), {}, {}, {}, {});

    CHECK(records.clearAll());
    CHECK(records.runs()->count() == 0);
    const QString written = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(written.isEmpty());
    records.end(written, QStringLiteral("done"), {}, {}, {}, {});

    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(undo.count() == 0);
    CHECK(undo.latest().isEmpty());
    const QVariantList all = records.summariesOf(QStringLiteral("farm"));
    REQUIRE(all.size() == 3);
    CHECK(all[0].toMap().value(QStringLiteral("runId")).toString() == written);
    CHECK(all[1].toMap().value(QStringLiteral("runId")).toString() == newer);
    CHECK(all[2].toMap().value(QStringLiteral("runId")).toString() == older);
    CHECK(records.summaryOf(written).value(QStringLiteral("result")).toString() == QStringLiteral("done"));
}

TEST_CASE("R12: a second clear replaces what can be restored, so only the second one comes back")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const QString& task : {QStringLiteral("farm"), QStringLiteral("check-in")}) {
        const QString run = records.begin(task, task, QStringLiteral("a"), QStringLiteral("A"), now - 1'000);
        REQUIRE_FALSE(run.isEmpty());
        records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    }

    CHECK(records.clearTask(QStringLiteral("farm")));
    REQUIRE(undo.count() == 1);
    const QString first = undo.latest().value(QStringLiteral("id")).toString();
    CHECK(records.clearTask(QStringLiteral("check-in")));
    REQUIRE(undo.count() == 1);
    const QString second = undo.latest().value(QStringLiteral("id")).toString();
    CHECK(second != first);
    CHECK(records.runs()->count() == 0);

    CHECK(undo.undo(first) == QStringLiteral("undo.unknown"));
    CHECK(records.runs()->count() == 0);

    CHECK(undo.undo(second).isEmpty());
    CHECK(undo.count() == 0);
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 1);
    CHECK(undo.undo(second) == QStringLiteral("undo.unknown"));
    CHECK(records.summariesOf(QStringLiteral("farm")).isEmpty());
    CHECK(records.summariesOf(QStringLiteral("check-in")).size() == 1);
}

TEST_CASE("R12: records that were never cleared cannot be restored, and a clear that moves nothing offers nothing")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    CHECK(undo.count() == 0);

    const QString running = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                          QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(running.isEmpty());
    CHECK(records.clearTask(QStringLiteral("farm")));
    CHECK(undo.count() == 0);
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);

    TaskRecords fresh(pathOf(root));
    fresh.setTrash(&trash);
    CHECK(fresh.runs()->count() == 0);
    CHECK(undo.count() == 0);

    const QString done = fresh.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                     QStringLiteral("A"), now - 500);
    REQUIRE_FALSE(done.isEmpty());
    fresh.end(done, QStringLiteral("done"), {}, {}, {}, {});
    TaskRecords later(pathOf(root));
    later.setTrash(&trash);
    REQUIRE(later.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(undo.count() == 0);
    CHECK(later.clearAll());
    REQUIRE(undo.count() == 1);
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(later.summariesOf(QStringLiteral("farm")).size() == 1);
}

TEST_CASE("R12: runs kept by the task page's clear come back through its own undo, and the records offer no second "
          "restore of them")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});

    const gs::app::TaskRecordsClear kept = records.keepRuns({});
    REQUIRE(kept.ok());
    REQUIRE(kept.runs.size() == 1);
    CHECK(records.runs()->count() == 0);
    CHECK(undo.count() == 0);

    CHECK(records.restoreRuns(kept).isEmpty());
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
    CHECK(undo.count() == 0);
    CHECK(records.summariesOf(QStringLiteral("farm")).size() == 1);
}

TEST_CASE("R12: a record put back next to a folder that took its place still shows its step pictures after a restart")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    TaskRunStep step;
    step.name = QStringLiteral("Only step");
    step.node = QStringLiteral("n1");
    step.startedMs = now - 900;
    REQUIRE(records.step(run, step, smallPicture()));
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = QDir(records.folderOf(QStringLiteral("farm"))).filePath(run);

    REQUIRE(records.clearTask(QStringLiteral("farm")));
    REQUIRE(QDir().mkpath(folder));
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());

    const QString moved = folder + QStringLiteral(" (2)");
    TaskRecords fresh(pathOf(root));
    fresh.openRun(run);
    REQUIRE(fresh.steps()->count() == 1);
    const QString frame = fresh.steps()->stepAt(0).value(QStringLiteral("frame")).toString();
    CHECK(QDir::cleanPath(QFileInfo(frame).absolutePath()) == QDir::cleanPath(moved));
    CHECK(QFile::exists(frame));
}

TEST_CASE("R12: a record put back whose run.json cannot be rewritten with its new picture paths says so")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    UndoActions undo;
    Trash trash(pathOf(root) / "trash", Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(root));
    records.setTrash(&trash);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = records.begin(QStringLiteral("farm"), QStringLiteral("Farm"), QStringLiteral("a"),
                                      QStringLiteral("A"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    TaskRunStep step;
    step.name = QStringLiteral("Only step");
    step.node = QStringLiteral("n1");
    step.startedMs = now - 900;
    REQUIRE(records.step(run, step, smallPicture()));
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});
    const QString folder = QDir(records.folderOf(QStringLiteral("farm"))).filePath(run);

    REQUIRE(records.clearTask(QStringLiteral("farm")));
    REQUIRE(trash.entries().size() == 1);
    const QString item = QDir(trash.root()).filePath(trash.entries().front().id + QStringLiteral("/item"));
    REQUIRE(QFile::remove(item + QStringLiteral("/run.json")));
    REQUIRE(QDir().mkpath(item + QStringLiteral("/run.json")));
    REQUIRE(QDir().mkpath(folder));

    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString())
          == gs::app::ProblemText::of("task-records.restore-unsaved", {QStringLiteral("Farm")}).summary);
    REQUIRE(records.summariesOf(QStringLiteral("farm")).size() == 1);
    records.openRun(run);
    REQUIRE(records.steps()->count() == 1);
    CHECK(QFile::exists(records.steps()->stepAt(0).value(QStringLiteral("frame")).toString()));
}

TEST_CASE("R12: the run list shows the runs of the task it is set to, and setting another task lists that task's")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords records(pathOf(root));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString farm = startRun(records, QStringLiteral("farm"), now - 2'000);
    const QString check = startRun(records, QStringLiteral("check-in"), now - 1'000);
    REQUIRE_FALSE(farm.isEmpty());
    REQUIRE_FALSE(check.isEmpty());
    records.end(farm, QStringLiteral("done"), {}, {}, {}, {});
    records.end(check, QStringLiteral("done"), {}, {}, {}, {});
    TaskRunRecordsModel* runs = records.runs();
    REQUIRE(runs->count() == 2);

    runs->setTask(QStringLiteral("farm"));
    REQUIRE(runs->count() == 1);
    CHECK(runs->data(runs->index(0), TaskRunRecordsModel::RunIdRole).toString() == farm);

    runs->setTask(QStringLiteral("check-in"));
    REQUIRE(runs->count() == 1);
    CHECK(runs->data(runs->index(0), TaskRunRecordsModel::RunIdRole).toString() == check);

    runs->setTask({});
    CHECK(runs->count() == 2);
}

TEST_CASE("R12: opening a run that is not in the records, or closing the open run, leaves no steps of the run before")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords records(pathOf(root));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString run = startRun(records, QStringLiteral("farm"), now - 1'000);
    REQUIRE_FALSE(run.isEmpty());
    TaskRunStep step;
    step.name = QStringLiteral("Only step");
    step.startedMs = now - 900;
    REQUIRE(records.step(run, step, smallPicture()));
    records.end(run, QStringLiteral("done"), {}, {}, {}, {});

    records.openRun(run);
    REQUIRE(records.steps()->count() == 1);
    CHECK(records.steps()->run() == run);

    records.openRun(QStringLiteral("not-a-run"));
    CHECK(records.steps()->count() == 0);
    CHECK(records.steps()->run().isEmpty());
    CHECK(records.steps()->leadFrame().isEmpty());

    records.openRun(run);
    REQUIRE(records.steps()->count() == 1);
    records.closeRun();
    CHECK(records.steps()->count() == 0);
    CHECK(records.steps()->run().isEmpty());
}

TEST_CASE("R12: a run opens on the picture of its first step, else of the step that failed, else of the first step "
          "that has one, and on none when no step has a picture")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskRecords records(pathOf(root));
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto record = [&](qint64 at, const std::vector<std::pair<QString, bool>>& steps) {
        const QString run = startRun(records, QStringLiteral("farm"), at);
        REQUIRE_FALSE(run.isEmpty());
        for (const auto& [result, pictured] : steps) {
            TaskRunStep step;
            step.name = result;
            step.result = result;
            step.startedMs = at;
            REQUIRE(records.step(run, step, pictured ? smallPicture() : QImage{}));
        }
        records.end(run, QStringLiteral("done"), {}, {}, {}, {});
        records.openRun(run);
        REQUIRE(records.steps()->count() == static_cast<int>(steps.size()));
    };
    const auto frameOf = [&](int row) { return records.steps()->stepAt(row).value(QStringLiteral("frame")).toString(); };

    record(now - 4'000, {{QStringLiteral("done"), true}, {QStringLiteral("failed"), true}});
    CHECK(records.steps()->leadFrame() == frameOf(0));

    record(now - 3'000, {{QStringLiteral("done"), false}, {QStringLiteral("done"), true}, {QStringLiteral("failed"), true}});
    CHECK(records.steps()->leadFrame() == frameOf(2));

    record(now - 2'000, {{QStringLiteral("done"), false}, {QStringLiteral("done"), true}, {QStringLiteral("failed"), false}});
    CHECK(records.steps()->leadFrame() == frameOf(1));

    record(now - 1'000, {{QStringLiteral("done"), false}, {QStringLiteral("failed"), false}});
    CHECK(records.steps()->leadFrame().isEmpty());
}
