#include "TaskLibrary.h"

#include <doctest/doctest.h>

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>
#include <QVariantList>
#include <QVariantMap>

#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

using gs::app::checkSchedule;
using gs::app::lastDueTime;
using gs::app::nextDueTime;
using gs::app::ScheduleCheck;
using gs::app::ScheduleVerdict;
using gs::app::ScreenPlan;
using gs::app::screenPlanFor;
using gs::app::sleepsWhenDone;
using gs::app::TaskEntry;
using gs::app::TaskLibrary;
using gs::app::TaskParamSpec;
using gs::app::taskParamsIn;

namespace {

std::filesystem::path pathOf(const QTemporaryDir& dir)
{
    return {dir.path().toStdWString()};
}

QDateTime utc(int year, int month, int day, int hour, int minute, int second = 0)
{
    return QDateTime(QDate(year, month, day), QTime(hour, minute, second), QTimeZone(QTimeZone::UTC));
}

TaskEntry timedTask(const QString& mode, const QString& time, QList<int> days = {})
{
    TaskEntry entry;
    entry.id = QStringLiteral("farm");
    entry.name = QStringLiteral("Farm");
    entry.schedule = mode;
    entry.time = time;
    entry.days = std::move(days);
    return entry;
}

}

TEST_CASE("ADR-0091: a task's settings are read from static params without running the code")
{
    const std::vector<TaskParamSpec> params = taskParamsIn(QStringLiteral(R"(
export default class Farm extends Task {
    static params = {
        rounds: param.number(10, { label: "Rounds", min: 1, max: 99 }),
        "map name": param.text('Erangel, the big one'),
        claim: param.toggle(false),
        broken: param.number(later),
    };

    async run() {
        const other = { x: param.number(3) };
    }
}
)"));
    REQUIRE(params.size() == 3);
    CHECK(params[0].name == QStringLiteral("rounds"));
    CHECK(params[0].kind == QStringLiteral("number"));
    CHECK(params[0].value.toDouble() == 10.0);
    CHECK(params[0].label == QStringLiteral("Rounds"));
    REQUIRE(params[0].min.has_value());
    CHECK(*params[0].min == 1.0);
    REQUIRE(params[0].max.has_value());
    CHECK(*params[0].max == 99.0);
    CHECK(params[1].name == QStringLiteral("map name"));
    CHECK(params[1].kind == QStringLiteral("text"));
    CHECK(params[1].value.toString() == QStringLiteral("Erangel, the big one"));
    CHECK(params[2].name == QStringLiteral("claim"));
    CHECK(params[2].kind == QStringLiteral("toggle"));
    CHECK(params[2].value == QVariant(false));
    CHECK(taskParamsIn(QStringLiteral("export default class A extends Task { async run() {} }")).empty());
}

TEST_CASE("R11: a tasks folder that cannot be listed keeps the tasks it had, and says why")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path folder = pathOf(root) / "tasks";
    TaskLibrary library(folder);
    const QString id = library.add(QStringLiteral("Nightly"));
    REQUIRE_FALSE(id.isEmpty());
    REQUIRE(library.tasks().size() == 1);
    CHECK(library.scanProblem().isEmpty());

    std::filesystem::remove_all(folder);
    std::ofstream(folder) << "not a folder";
    library.reload();
    CHECK(library.tasks().size() == 1);
    CHECK(library.find(id) != nullptr);
    CHECK(library.scanProblem().contains(QStringLiteral("cannot be read")));
}

TEST_CASE("ADR-0091: a new task can run at once, and its settings are kept in task.json")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));
    CHECK(library.tasks().isEmpty());
    const QString id = library.add(QStringLiteral("Daily check-in!"));
    CHECK(id == QStringLiteral("daily-check-in"));
    CHECK(library.add(QStringLiteral("Daily check-in!")) == QStringLiteral("daily-check-in-2"));
    CHECK(library.tasks().size() == 2);

    const TaskEntry* entry = library.find(id);
    REQUIRE(entry != nullptr);
    CHECK(entry->name == QStringLiteral("Daily check-in!"));
    CHECK(entry->schedule == QStringLiteral("manual"));
    REQUIRE(entry->params.size() == 1);
    CHECK(entry->params[0].name == QStringLiteral("rounds"));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("task.ts"))));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("tsconfig.json"))));
    CHECK(library.paramsJson(id) == QStringLiteral(R"({"rounds":3})"));

    CHECK(library.setValue(id, QStringLiteral("rounds"), 0));
    CHECK(library.paramsJson(id) == QStringLiteral(R"({"rounds":1})"));
    CHECK_FALSE(library.setValue(id, QStringLiteral("missing"), 1));
    CHECK(library.setPhones(id, {QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("a")}));
    CHECK(library.setSchedule(id, QStringLiteral("daily"), QStringLiteral("22:00")));
    CHECK_FALSE(library.setSchedule(id, QStringLiteral("hourly"), QStringLiteral("22:00")));
    CHECK_FALSE(library.setSchedule(id, QStringLiteral("daily"), QStringLiteral("25:00")));
    CHECK(library.setOption(id, QStringLiteral("onError"), QStringLiteral("retry")));
    CHECK_FALSE(library.setOption(id, QStringLiteral("onError"), QStringLiteral("explode")));
    CHECK(library.setOption(id, QStringLiteral("sleepAfter"), true));
    CHECK(library.rename(id, QStringLiteral("Check-in")));
    CHECK(library.markScheduled(id, QStringLiteral("2026-11-04")));

    TaskLibrary reread(pathOf(root));
    const TaskEntry* again = reread.find(id);
    REQUIRE(again != nullptr);
    CHECK(again->name == QStringLiteral("Check-in"));
    CHECK(again->phones == QStringList{QStringLiteral("a"), QStringLiteral("b")});
    CHECK(again->schedule == QStringLiteral("daily"));
    CHECK(again->time == QStringLiteral("22:00"));
    CHECK(again->onError == QStringLiteral("retry"));
    CHECK(again->sleepAfter);
    CHECK_FALSE(again->wake);
    CHECK(again->lastScheduled == QStringLiteral("2026-11-04"));
    CHECK(reread.paramsJson(id) == QStringLiteral(R"({"rounds":1})"));
    CHECK(reread.tasks().size() == 2);

    CHECK(reread.setSchedule(id, QStringLiteral("once"), QStringLiteral("07:30")));
    CHECK(reread.find(id)->lastScheduled.isEmpty());
}

TEST_CASE("ADR-0091: the recent task runs are kept beside the tasks folder for the next start")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path tasks = pathOf(root) / "tasks";
    {
        TaskLibrary library(tasks);
        CHECK(library.history().isEmpty());
        library.saveHistory({QVariantMap{{QStringLiteral("task"), QStringLiteral("daily")},
                                         {QStringLiteral("result"), QStringLiteral("done")},
                                         {QStringLiteral("durationMs"), 4200}}});
    }
    CHECK(QFile::exists(QDir(root.path()).filePath(QStringLiteral("task-history.json"))));
    const TaskLibrary again(tasks);
    const QVariantList history = again.history();
    REQUIRE(history.size() == 1);
    CHECK(history[0].toMap().value(QStringLiteral("task")).toString() == QStringLiteral("daily"));
    CHECK(history[0].toMap().value(QStringLiteral("result")).toString() == QStringLiteral("done"));
    CHECK(history[0].toMap().value(QStringLiteral("durationMs")).toInt() == 4200);
    CHECK(again.tasks().isEmpty());
    again.saveHistory({});
    CHECK(TaskLibrary(tasks).history().isEmpty());
}

TEST_CASE("ADR-0091: a weekly task keeps its days in task.json, and a task set to run once goes back to by hand after it ran")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));
    const QString id = library.add(QStringLiteral("Weekly farm"));
    REQUIRE_FALSE(id.isEmpty());

    REQUIRE(library.setSchedule(id, QStringLiteral("weekly"), QStringLiteral("21:30")));
    REQUIRE(library.find(id)->days.size() == 1);
    CHECK(library.find(id)->days.front() >= 1);
    CHECK(library.find(id)->days.front() <= 7);
    CHECK(library.setDays(id, {5, 1, 3, 3}));
    CHECK(library.find(id)->days == QList<int>{1, 3, 5});
    CHECK_FALSE(library.setDays(id, {}));
    CHECK_FALSE(library.setDays(id, {0, 2}));
    CHECK_FALSE(library.setDays(id, {8}));
    CHECK_FALSE(library.setDays(QStringLiteral("missing"), {1}));
    CHECK(library.find(id)->days == QList<int>{1, 3, 5});
    REQUIRE(library.tasks().size() == 1);
    const QVariantMap listed = library.tasks().front().toMap();
    CHECK(listed.value(QStringLiteral("schedule")).toString() == QStringLiteral("weekly"));
    CHECK(listed.value(QStringLiteral("days")).toList() == QVariantList{1, 3, 5});

    const TaskLibrary reread(pathOf(root));
    const TaskEntry* again = reread.find(id);
    REQUIRE(again != nullptr);
    CHECK(again->schedule == QStringLiteral("weekly"));
    CHECK(again->time == QStringLiteral("21:30"));
    CHECK(again->days == QList<int>{1, 3, 5});

    CHECK(library.setSchedule(id, QStringLiteral("once"), QStringLiteral("07:30")));
    CHECK(library.find(id)->schedule == QStringLiteral("once"));
    CHECK(library.markScheduled(id, QStringLiteral("2026-11-06")));
    CHECK(library.find(id)->schedule == QStringLiteral("manual"));
    const TaskLibrary afterOnce(pathOf(root));
    REQUIRE(afterOnce.find(id) != nullptr);
    CHECK(afterOnce.find(id)->schedule == QStringLiteral("manual"));
    CHECK(afterOnce.find(id)->days.isEmpty());

    CHECK(library.setSchedule(id, QStringLiteral("daily"), QStringLiteral("06:00")));
    CHECK(library.markScheduled(id, QStringLiteral("2026-11-07")));
    CHECK(library.find(id)->schedule == QStringLiteral("daily"));
}

TEST_CASE("ADR-0091: a scheduled task is due for five minutes after its time, and a time the computer slept through is missed")
{
    const TaskEntry daily = timedTask(QStringLiteral("daily"), QStringLiteral("08:00"));
    CHECK(lastDueTime(daily, utc(2026, 11, 6, 8, 0, 10)) == utc(2026, 11, 6, 8, 0));
    CHECK(lastDueTime(daily, utc(2026, 11, 6, 7, 59)) == utc(2026, 11, 5, 8, 0));
    CHECK_FALSE(lastDueTime(timedTask(QStringLiteral("manual"), QStringLiteral("08:00")), utc(2026, 11, 6, 9, 0)).isValid());
    CHECK_FALSE(lastDueTime(timedTask(QStringLiteral("daily"), QStringLiteral("25:00")), utc(2026, 11, 6, 9, 0)).isValid());

    CHECK(checkSchedule(daily, utc(2026, 11, 6, 7, 59, 30), utc(2026, 11, 6, 7, 59, 50)).verdict == ScheduleVerdict::Idle);
    const ScheduleCheck due = checkSchedule(daily, utc(2026, 11, 6, 7, 59, 50), utc(2026, 11, 6, 8, 0, 10));
    CHECK(due.verdict == ScheduleVerdict::Due);
    CHECK(due.at == utc(2026, 11, 6, 8, 0));
    CHECK(checkSchedule(daily, utc(2026, 11, 6, 7, 30), utc(2026, 11, 6, 8, 3)).verdict == ScheduleVerdict::Due);
    CHECK(checkSchedule(daily, utc(2026, 11, 6, 8, 4), utc(2026, 11, 6, 8, 4, 30)).verdict == ScheduleVerdict::Due);
    const ScheduleCheck missed = checkSchedule(daily, utc(2026, 11, 6, 7, 0), utc(2026, 11, 6, 9, 30));
    CHECK(missed.verdict == ScheduleVerdict::Missed);
    CHECK(missed.at == utc(2026, 11, 6, 8, 0));
    CHECK(checkSchedule(daily, utc(2026, 11, 6, 9, 29, 40), utc(2026, 11, 6, 9, 30)).verdict == ScheduleVerdict::Idle);
    CHECK(checkSchedule(daily, utc(2026, 11, 6, 9, 30), utc(2026, 11, 6, 9, 30)).verdict == ScheduleVerdict::Idle);
    CHECK(checkSchedule(daily, QDateTime(), utc(2026, 11, 6, 9, 30)).verdict == ScheduleVerdict::Idle);

    TaskEntry ran = daily;
    ran.lastScheduled = QStringLiteral("2026-11-06");
    CHECK(checkSchedule(ran, utc(2026, 11, 6, 7, 59, 50), utc(2026, 11, 6, 8, 0, 10)).verdict == ScheduleVerdict::Idle);
    CHECK(checkSchedule(ran, utc(2026, 11, 6, 7, 0), utc(2026, 11, 6, 9, 30)).verdict == ScheduleVerdict::Idle);
    CHECK(checkSchedule(ran, utc(2026, 11, 7, 7, 59, 50), utc(2026, 11, 7, 8, 0, 10)).verdict == ScheduleVerdict::Due);

    const TaskEntry weekly = timedTask(QStringLiteral("weekly"), QStringLiteral("08:00"), {1, 3});
    CHECK(checkSchedule(weekly, utc(2026, 11, 6, 7, 59, 50), utc(2026, 11, 6, 8, 0, 10)).verdict == ScheduleVerdict::Idle);
    CHECK(checkSchedule(weekly, utc(2026, 11, 4, 7, 59, 50), utc(2026, 11, 4, 8, 0, 10)).verdict == ScheduleVerdict::Due);
    const ScheduleCheck slept = checkSchedule(weekly, utc(2026, 11, 3, 22, 0), utc(2026, 11, 5, 10, 0));
    CHECK(slept.verdict == ScheduleVerdict::Missed);
    CHECK(slept.at == utc(2026, 11, 4, 8, 0));
    CHECK(checkSchedule(timedTask(QStringLiteral("weekly"), QStringLiteral("08:00")), utc(2026, 11, 4, 7, 59, 50),
                        utc(2026, 11, 4, 8, 0, 10))
              .verdict == ScheduleVerdict::Idle);

    TaskEntry once = timedTask(QStringLiteral("once"), QStringLiteral("08:00"));
    CHECK(checkSchedule(once, utc(2026, 11, 6, 7, 59, 50), utc(2026, 11, 6, 8, 0, 10)).verdict == ScheduleVerdict::Due);
    once.lastScheduled = QStringLiteral("2026-11-05");
    CHECK(checkSchedule(once, utc(2026, 11, 6, 7, 59, 50), utc(2026, 11, 6, 8, 0, 10)).verdict == ScheduleVerdict::Idle);
    CHECK(checkSchedule(timedTask(QStringLiteral("manual"), QStringLiteral("08:00")), utc(2026, 11, 6, 7, 59, 50),
                        utc(2026, 11, 6, 8, 0, 10))
              .verdict == ScheduleVerdict::Idle);
}

TEST_CASE("ADR-0091: a scheduled start wakes the phone, and puts back to sleep only a phone it connected once nothing else runs on it")
{
    const ScreenPlan both{.wake = true, .sleepAfter = true};
    const ScreenPlan wakeOnly{.wake = true, .sleepAfter = false};
    const ScreenPlan none{};
    CHECK(screenPlanFor(true, true) == both);
    CHECK(screenPlanFor(true, false) == wakeOnly);
    CHECK(screenPlanFor(false, true) == none);
    CHECK(screenPlanFor(false, false) == none);
    CHECK(sleepsWhenDone(true, 0));
    CHECK_FALSE(sleepsWhenDone(true, 1));
    CHECK_FALSE(sleepsWhenDone(false, 0));
}

TEST_CASE("R11: a schedule names the exact moment it is next due, and a day it already ran is skipped")
{
    TaskEntry daily = timedTask(QStringLiteral("daily"), QStringLiteral("08:00"));
    CHECK(nextDueTime(daily, utc(2026, 11, 6, 7, 0)) == utc(2026, 11, 6, 8, 0));
    CHECK(nextDueTime(daily, utc(2026, 11, 6, 8, 5, 1)) == utc(2026, 11, 7, 8, 0));
    daily.lastScheduled = QStringLiteral("2026-11-06");
    CHECK(nextDueTime(daily, utc(2026, 11, 6, 7, 0)) == utc(2026, 11, 7, 8, 0));

    const TaskEntry weekly = timedTask(QStringLiteral("weekly"), QStringLiteral("21:30"), {4});
    CHECK(nextDueTime(weekly, utc(2026, 11, 5, 22, 0)) == utc(2026, 11, 12, 21, 30));

    TaskEntry once = timedTask(QStringLiteral("once"), QStringLiteral("09:15"));
    CHECK(nextDueTime(once, utc(2026, 11, 6, 9, 0)) == utc(2026, 11, 6, 9, 15));
    once.lastScheduled = QStringLiteral("2026-11-06");
    CHECK_FALSE(nextDueTime(once, utc(2026, 11, 6, 9, 0)).isValid());

    CHECK_FALSE(nextDueTime(timedTask(QStringLiteral("manual"), QStringLiteral("08:00")), utc(2026, 11, 6, 7, 0))
                    .isValid());
    CHECK_FALSE(nextDueTime(timedTask(QStringLiteral("daily"), QStringLiteral("25:00")), utc(2026, 11, 6, 7, 0))
                    .isValid());
}

TEST_CASE("R11: the clock wakes again right away for a due time that has just passed, and not after the window")
{
    const TaskEntry daily = timedTask(QStringLiteral("daily"), QStringLiteral("08:00"));
    CHECK(nextDueTime(daily, utc(2026, 11, 6, 8, 0, 30)) == utc(2026, 11, 6, 8, 0, 30));
    CHECK(nextDueTime(daily, utc(2026, 11, 6, 8, 4, 59)) == utc(2026, 11, 6, 8, 4, 59));
    CHECK(nextDueTime(daily, utc(2026, 11, 6, 8, 6, 0)) == utc(2026, 11, 7, 8, 0));

    TaskEntry done = daily;
    done.lastScheduled = QStringLiteral("2026-11-06");
    CHECK(nextDueTime(done, utc(2026, 11, 6, 8, 1, 0)) == utc(2026, 11, 7, 8, 0));

    const TaskEntry weekly = timedTask(QStringLiteral("weekly"), QStringLiteral("21:30"), {5});
    CHECK(nextDueTime(weekly, utc(2026, 11, 6, 21, 31, 0)) == utc(2026, 11, 6, 21, 31, 0));
    CHECK(nextDueTime(weekly, utc(2026, 11, 7, 12, 0)) == utc(2026, 11, 13, 21, 30));
}

TEST_CASE("R10: a new task is a blueprint by default and a code task when asked for one")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));

    const QString blueprint = library.add(QStringLiteral("Farm loop"), QStringLiteral("blueprint"));
    REQUIRE_FALSE(blueprint.isEmpty());
    const TaskEntry* entry = library.find(blueprint);
    REQUIRE(entry != nullptr);
    CHECK(entry->blueprint);
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("task.gsbp"))));
    CHECK_FALSE(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("task.ts"))));
    CHECK(TaskLibrary::entryIn(entry->folder) == QStringLiteral("task.gsbp"));

    const QString code = library.add(QStringLiteral("Farm loop"), QStringLiteral("code"));
    REQUIRE_FALSE(code.isEmpty());
    const TaskEntry* coded = library.find(code);
    REQUIRE(coded != nullptr);
    CHECK_FALSE(coded->blueprint);
    CHECK(QFile::exists(QDir(coded->folder).filePath(QStringLiteral("task.ts"))));
    CHECK(TaskLibrary::entryIn(coded->folder) == QStringLiteral("task.ts"));

    const QString plain = library.add(QStringLiteral("Farm loop"));
    REQUIRE_FALSE(plain.isEmpty());
    CHECK_FALSE(library.find(plain)->blueprint);
    CHECK(QFile::exists(QDir(library.find(plain)->folder).filePath(QStringLiteral("task.ts"))));

    TaskLibrary reread(pathOf(root));
    REQUIRE(reread.find(blueprint) != nullptr);
    CHECK(reread.find(blueprint)->blueprint);
    CHECK_FALSE(reread.find(code)->blueprint);
    CHECK(reread.tasks().size() == 3);
}

TEST_CASE("R10: a blueprint task's settings are its editable variables without running anything")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path folder = pathOf(root) / "farm";
    std::filesystem::create_directories(folder);
    const char* asset = R"({"format":"gamescrcpy.blueprint","version":1,"kind":"task",
        "variables":[{"id":"v1","name":"轮数","type":"int","default":4,"category":"","description":"",
                      "keep":false,"editable":true,"public":false},
                     {"id":"v2","name":"开镜","type":"bool","default":true,"category":"","description":"",
                      "keep":false,"editable":true,"public":false},
                     {"id":"v3","name":"隐藏","type":"text","default":"x","category":"","description":"",
                      "keep":false,"editable":false,"public":false}],
        "graphs":[]})";
    QFile file(QString::fromStdWString((folder / "task.gsbp").wstring()));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(file.write(asset) > 0);
    file.close();

    TaskLibrary library(pathOf(root));
    const TaskEntry* entry = library.find(QStringLiteral("farm"));
    REQUIRE(entry != nullptr);
    CHECK(entry->blueprint);
    REQUIRE(entry->params.size() == 2);
    CHECK(entry->params[0].name == QString::fromUtf8("轮数"));
    CHECK(entry->params[0].kind == QStringLiteral("number"));
    CHECK(entry->params[0].value.toDouble() == 4.0);
    CHECK(entry->params[1].name == QString::fromUtf8("开镜"));
    CHECK(entry->params[1].kind == QStringLiteral("toggle"));
    CHECK(entry->params[1].value == QVariant(true));
}

namespace {

QJsonObject taskJsonOf(const TaskLibrary& library, const QString& id)
{
    const TaskEntry* entry = library.find(id);
    if (entry == nullptr) {
        return {};
    }
    QFile file(QDir(entry->folder).filePath(QStringLiteral("task.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object();
}

QList<int> daysInFile(const TaskLibrary& library, const QString& id)
{
    QList<int> days;
    const QJsonObject schedule = taskJsonOf(library, id).value(QStringLiteral("schedule")).toObject();
    for (const QJsonValue day : schedule.value(QStringLiteral("days")).toArray()) {
        days.append(day.toInt());
    }
    return days;
}

bool storeTaskJson(const TaskLibrary& library, const QString& id, const QJsonObject& object)
{
    const TaskEntry* entry = library.find(id);
    if (entry == nullptr) {
        return false;
    }
    QFile file(QDir(entry->folder).filePath(QStringLiteral("task.json")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(QJsonDocument(object).toJson(QJsonDocument::Indented)) > 0;
}

bool writeInto(const QString& folder, const QString& name, const QByteArray& bytes)
{
    QFile file(QDir(folder).filePath(name));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(bytes) == bytes.size();
}

}

TEST_CASE("R10: a code task's own settings reach task.json from the panel's controls")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));
    const QString id = library.add(QStringLiteral("Farm loop"), QStringLiteral("code"));
    REQUIRE_FALSE(id.isEmpty());
    REQUIRE(library.find(id) != nullptr);
    CHECK_FALSE(library.find(id)->blueprint);

    CHECK(library.setValue(id, QStringLiteral("rounds"), 5));
    CHECK(library.setOption(id, QStringLiteral("onError"), QStringLiteral("retry")));
    CHECK(library.setSchedule(id, QStringLiteral("daily"), QStringLiteral("09:30")));

    const QJsonObject object = taskJsonOf(library, id);
    CHECK(object.value(QStringLiteral("onError")).toString() == QStringLiteral("retry"));
    const QJsonObject schedule = object.value(QStringLiteral("schedule")).toObject();
    CHECK(schedule.value(QStringLiteral("mode")).toString() == QStringLiteral("daily"));
    CHECK(schedule.value(QStringLiteral("time")).toString() == QStringLiteral("09:30"));
    CHECK(object.value(QStringLiteral("values")).toObject().value(QStringLiteral("rounds")).toInt() == 5);
    CHECK(library.tasks().front().toMap().value(QStringLiteral("onError")).toString() == QStringLiteral("retry"));

    CHECK(library.setOption(id, QStringLiteral("onError"), QStringLiteral("stop")));
    CHECK(taskJsonOf(library, id).value(QStringLiteral("onError")).toString() == QStringLiteral("stop"));

    const TaskLibrary reread(pathOf(root));
    REQUIRE(reread.find(id) != nullptr);
    CHECK(reread.find(id)->onError == QStringLiteral("stop"));
    CHECK(reread.find(id)->schedule == QStringLiteral("daily"));
}

TEST_CASE("R10: only a weekly task keeps its days in task.json")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));
    const QString id = library.add(QStringLiteral("Weekly farm"));
    REQUIRE_FALSE(id.isEmpty());

    REQUIRE(library.setSchedule(id, QStringLiteral("weekly"), QStringLiteral("21:30")));
    REQUIRE(library.setDays(id, {5, 1, 3}));
    CHECK(daysInFile(library, id) == QList<int>{1, 3, 5});

    REQUIRE(library.setSchedule(id, QStringLiteral("daily"), QStringLiteral("06:00")));
    CHECK(daysInFile(library, id).isEmpty());
    REQUIRE(library.setSchedule(id, QStringLiteral("once"), QStringLiteral("07:00")));
    CHECK(daysInFile(library, id).isEmpty());
    REQUIRE(library.setSchedule(id, QStringLiteral("manual"), QStringLiteral("08:00")));
    CHECK(daysInFile(library, id).isEmpty());

    REQUIRE(library.setSchedule(id, QStringLiteral("weekly"), QStringLiteral("21:30")));
    CHECK_FALSE(daysInFile(library, id).isEmpty());

    const TaskLibrary reread(pathOf(root));
    REQUIRE(reread.find(id) != nullptr);
    CHECK(reread.find(id)->schedule == QStringLiteral("weekly"));
    REQUIRE_FALSE(reread.find(id)->days.isEmpty());

    TaskLibrary writable(pathOf(root));
    REQUIRE(writable.setSchedule(id, QStringLiteral("daily"), QStringLiteral("06:00")));
    const TaskLibrary afterDaily(pathOf(root));
    REQUIRE(afterDaily.find(id) != nullptr);
    CHECK(afterDaily.find(id)->days.isEmpty());
}

TEST_CASE("R10: a task runs on the phones that are ticked and mirroring, and the only phone is ticked for a task that "
          "has none")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));
    const QString id = library.add(QStringLiteral("Farm"));
    REQUIRE_FALSE(id.isEmpty());

    CHECK(library.phonesToRun({}, {}).isEmpty());
    CHECK(library.phonesToRun({QStringLiteral("gs-demo")}, {}).isEmpty());
    CHECK(library.phonesToRun({}, {QStringLiteral("gs-demo")}) == QStringList{QStringLiteral("gs-demo")});
    CHECK(library.phonesToRun({}, {QStringLiteral("one"), QStringLiteral("two")}).isEmpty());
    CHECK(library.phonesToRun({QStringLiteral("one")}, {QStringLiteral("one"), QStringLiteral("two")})
          == QStringList{QStringLiteral("one")});
    CHECK(library.phonesToRun({QStringLiteral("one"), QStringLiteral("two")}, {QStringLiteral("two")})
          == QStringList{QStringLiteral("two")});
    CHECK(library.phonesToRun({QStringLiteral("two")}, {QStringLiteral("one")}).isEmpty());

    CHECK(library.find(id)->phones.isEmpty());
    const TaskLibrary reread(pathOf(root));
    REQUIRE(reread.find(id) != nullptr);
    CHECK(reread.find(id)->phones.isEmpty());
    CHECK(reread.phonesToRun(reread.find(id)->phones, {QStringLiteral("gs-demo")})
          == QStringList{QStringLiteral("gs-demo")});
}

namespace {

const char* kTwoFileBlueprint = R"({"format":"gamescrcpy.blueprint","version":1,"kind":"task",
        "variables":[{"id":"v1","name":"轮数","type":"int","default":4,"category":"","description":"",
                      "keep":false,"editable":true,"public":false}],
        "graphs":[]})";

const char* kTwoFileCode = R"(export default class MyTask extends Task {
    static params = {
        rounds: param.number(2, { label: "Rounds", min: 1 }),
    };

    async run() {}
}
)";

QString twoFileTask(QTemporaryDir& root)
{
    const std::filesystem::path folder = pathOf(root) / "farm";
    std::filesystem::create_directories(folder);
    const QString shown = QDir::fromNativeSeparators(QString::fromStdWString(folder.wstring()));
    if (!writeInto(shown, QStringLiteral("task.gsbp"), kTwoFileBlueprint) ||
        !writeInto(shown, QStringLiteral("task.ts"), kTwoFileCode) ||
        !writeInto(shown, QStringLiteral("task.json"), R"({"name":"Farm"})")) {
        return {};
    }
    return shown;
}

}

TEST_CASE("R10: task.json keeps the entry, and a task with one file runs it without one")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root));

    const QString blueprint = library.add(QStringLiteral("Farm loop"), QStringLiteral("blueprint"));
    REQUIRE_FALSE(blueprint.isEmpty());
    const TaskEntry* made = library.find(blueprint);
    REQUIRE(made != nullptr);
    CHECK(made->entry == QStringLiteral("task.gsbp"));
    CHECK(made->entries == QStringList{QStringLiteral("task.gsbp")});
    CHECK_FALSE(made->entryClash);
    CHECK(gs::app::taskEntryMessage(*made).isEmpty());
    CHECK(taskJsonOf(library, blueprint).value(QStringLiteral("entry")).toString() == QStringLiteral("task.gsbp"));
    CHECK(TaskLibrary::entryIn(made->folder) == QStringLiteral("task.gsbp"));

    const QString code = library.add(QStringLiteral("Farm loop"), QStringLiteral("code"));
    REQUIRE_FALSE(code.isEmpty());
    CHECK(library.find(code)->entry == QStringLiteral("task.ts"));
    CHECK(taskJsonOf(library, code).value(QStringLiteral("entry")).toString() == QStringLiteral("task.ts"));

    QJsonObject object = taskJsonOf(library, blueprint);
    object.remove(QStringLiteral("entry"));
    REQUIRE(storeTaskJson(library, blueprint, object));

    const TaskLibrary reread(pathOf(root));
    REQUIRE(reread.find(blueprint) != nullptr);
    CHECK(reread.find(blueprint)->entry == QStringLiteral("task.gsbp"));
    CHECK_FALSE(reread.find(blueprint)->entryClash);
    CHECK(gs::app::taskEntryMessage(*reread.find(blueprint)).isEmpty());
    CHECK(TaskLibrary::namedEntry(reread.find(blueprint)->folder).isEmpty());
}

TEST_CASE("R10: a task with both files and no entry does not run until one is chosen")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QString folder = twoFileTask(root);
    REQUIRE_FALSE(folder.isEmpty());

    TaskLibrary library(pathOf(root));
    const TaskEntry* entry = library.find(QStringLiteral("farm"));
    REQUIRE(entry != nullptr);
    CHECK(entry->entries
          == QStringList{QStringLiteral("task.gsbp"), QStringLiteral("task.ts")});
    CHECK(entry->entry.isEmpty());
    CHECK(entry->entryClash);
    CHECK(TaskLibrary::entryIn(folder).isEmpty());
    CHECK(TaskLibrary::namedEntry(folder).isEmpty());
    CHECK(gs::app::taskEntryMessage(*entry) == gs::app::taskEntryClashText());
    CHECK_FALSE(gs::app::taskEntryMessage(*entry).isEmpty());

    CHECK(library.setEntry(QStringLiteral("farm"), QStringLiteral("task.ts")));
    CHECK(library.find(QStringLiteral("farm"))->entry == QStringLiteral("task.ts"));
    CHECK_FALSE(library.find(QStringLiteral("farm"))->entryClash);
    CHECK_FALSE(library.find(QStringLiteral("farm"))->blueprint);
    CHECK(library.find(QStringLiteral("farm"))->params.size() == 1);
    CHECK(library.find(QStringLiteral("farm"))->params.front().name == QStringLiteral("rounds"));
    CHECK(gs::app::taskEntryMessage(*library.find(QStringLiteral("farm"))).isEmpty());
    CHECK(taskJsonOf(library, QStringLiteral("farm")).value(QStringLiteral("entry")).toString()
          == QStringLiteral("task.ts"));

    TaskLibrary afterCode(pathOf(root));
    REQUIRE(afterCode.find(QStringLiteral("farm")) != nullptr);
    CHECK(afterCode.find(QStringLiteral("farm"))->entry == QStringLiteral("task.ts"));
    CHECK(TaskLibrary::entryIn(folder) == QStringLiteral("task.ts"));

    REQUIRE(afterCode.setEntry(QStringLiteral("farm"), QStringLiteral("task.gsbp")));
    CHECK(afterCode.find(QStringLiteral("farm"))->blueprint);
    CHECK(afterCode.find(QStringLiteral("farm"))->params.size() == 1);
    CHECK(afterCode.find(QStringLiteral("farm"))->params.front().name == QString::fromUtf8("轮数"));
    CHECK(taskJsonOf(afterCode, QStringLiteral("farm")).value(QStringLiteral("entry")).toString()
          == QStringLiteral("task.gsbp"));

    CHECK_FALSE(afterCode.setEntry(QStringLiteral("farm"), QStringLiteral("logic.ts")));
    CHECK_FALSE(afterCode.setEntry(QStringLiteral("missing"), QStringLiteral("task.ts")));
}

TEST_CASE("R10: an entry that names a file that is gone falls back to the one that is there")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QString folder = twoFileTask(root);
    REQUIRE_FALSE(folder.isEmpty());
    QFile gone(QDir(folder).filePath(QStringLiteral("task.gsbp")));
    REQUIRE(gone.remove());
    REQUIRE(writeInto(folder, QStringLiteral("task.json"), R"({"name":"Farm","entry":"task.gsbp"})"));

    TaskLibrary library(pathOf(root));
    const TaskEntry* entry = library.find(QStringLiteral("farm"));
    REQUIRE(entry != nullptr);
    CHECK(entry->entries == QStringList{QStringLiteral("task.ts")});
    CHECK(entry->entry == QStringLiteral("task.ts"));
    CHECK_FALSE(entry->entryClash);
    CHECK(gs::app::taskEntryMessage(*entry).isEmpty());
    CHECK_FALSE(entry->blueprint);
}

TEST_CASE("R10: a task with no file to run says so")
{
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const std::filesystem::path folder = pathOf(root) / "empty";
    std::filesystem::create_directories(folder);
    const QString shown = QDir::fromNativeSeparators(QString::fromStdWString(folder.wstring()));
    REQUIRE(writeInto(shown, QStringLiteral("task.json"), R"({"name":"Empty"})"));

    const TaskLibrary library(pathOf(root));
    const TaskEntry* entry = library.find(QStringLiteral("empty"));
    REQUIRE(entry != nullptr);
    CHECK(entry->entries.isEmpty());
    CHECK(entry->entry.isEmpty());
    CHECK_FALSE(entry->entryClash);
    CHECK(gs::app::taskEntryMessage(*entry) == QStringLiteral("This task has no task.gsbp or task.ts to run"));
}
