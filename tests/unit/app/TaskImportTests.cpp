#include "ProfileLibrary.h"
#include "TaskLibrary.h"

#include <gs/ext/Archive.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QChar>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantMap>

#include <array>
#include <filesystem>
#include <memory>

using gs::app::ProfileLibrary;
using gs::app::TaskEntry;
using gs::app::TaskLibrary;

namespace {

namespace fs = std::filesystem;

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
    char m_name[6] = "tests";
    int m_argc = 1;
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

fs::path pathOf(const QTemporaryDir& dir)
{
    return {dir.path().toStdWString()};
}

QString textOf(const fs::path& path)
{
    return QDir::fromNativeSeparators(QString::fromStdWString(path.wstring()));
}

bool writeInto(const fs::path& folder, const char* name, const QByteArray& bytes)
{
    std::error_code error;
    fs::create_directories((folder / name).parent_path(), error);
    QFile file(textOf(folder / name));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(bytes) == bytes.size();
}

const char* kTaskCode = R"(export default class Farm extends Task {
    static params = {
        rounds: param.number(3, { label: "Rounds", min: 1 }),
    };

    async run() {}
}
)";

const char* kBlueprint = R"({"format":"gamescrcpy.blueprint","version":1,"kind":"task",
    "variables":[{"id":"v1","name":"Rounds","type":"int","default":4,"category":"","description":"",
                  "keep":false,"editable":true,"public":false}],
    "graphs":[]})";

QJsonObject taskSettings(const QString& name, const QString& profile = {})
{
    QJsonObject object{{QStringLiteral("format"), QStringLiteral("gamescrcpy.task")},
                       {QStringLiteral("version"), 1},
                       {QStringLiteral("name"), name},
                       {QStringLiteral("phones"), QJsonArray{}},
                       {QStringLiteral("schedule"),
                        QJsonObject{{QStringLiteral("mode"), QStringLiteral("daily")},
                                    {QStringLiteral("time"), QStringLiteral("09:00")}}},
                       {QStringLiteral("values"), QJsonObject{{QStringLiteral("rounds"), 5}}}};
    if (!profile.isEmpty()) {
        object.insert(QStringLiteral("profile"), profile);
    }
    return object;
}

void writeTaskJson(const fs::path& folder, const QJsonObject& settings)
{
    REQUIRE(writeInto(folder, "task.json", QJsonDocument(settings).toJson(QJsonDocument::Indented)));
}

int foldersIn(const fs::path& directory)
{
    std::error_code error;
    int count = 0;
    for (auto at = fs::directory_iterator(directory, error); !error && at != fs::directory_iterator(); at.increment(error)) {
        ++count;
    }
    return count;
}

const char* kProfile = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.example.shooter"},
    "controls":[{"id":"fire","type":"hold","inputs":{"press":"Mouse.Left"}}]})";

}

TEST_CASE("R12: a task folder imports as a new task with its logic, schedule, values and pictures")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path source = pathOf(root) / "elsewhere" / "Nightly farm";
    writeTaskJson(source, taskSettings(QStringLiteral("Nightly farm")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));
    REQUIRE(writeInto(source, "res/button.png", QByteArray("\x89PNG\r\n\x1a\n", 8)));

    TaskLibrary library(pathOf(root) / "tasks");
    CHECK(library.tasks().isEmpty());
    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());

    const QString id = outcome.value(QStringLiteral("id")).toString();
    CHECK(id == QStringLiteral("nightly-farm"));
    CHECK(outcome.value(QStringLiteral("name")).toString() == QStringLiteral("Nightly farm"));
    const TaskEntry* entry = library.find(id);
    REQUIRE(entry != nullptr);
    CHECK(entry->name == QStringLiteral("Nightly farm"));
    CHECK(entry->entry == QStringLiteral("task.ts"));
    CHECK_FALSE(entry->blueprint);
    CHECK(entry->schedule == QStringLiteral("daily"));
    CHECK(entry->time == QStringLiteral("09:00"));
    REQUIRE(entry->params.size() == 1);
    CHECK(entry->params.front().name == QStringLiteral("rounds"));
    CHECK(library.paramsJson(id) == QStringLiteral(R"({"rounds":5})"));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("task.ts"))));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("tsconfig.json"))));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("res/button.png"))));
    CHECK(entry->phones.isEmpty());
    CHECK(foldersIn(pathOf(root) / "tasks") == 1);

    const TaskLibrary reread(pathOf(root) / "tasks");
    REQUIRE(reread.find(id) != nullptr);
    CHECK(reread.find(id)->schedule == QStringLiteral("daily"));
    CHECK(reread.paramsJson(id) == QStringLiteral(R"({"rounds":5})"));
}

TEST_CASE("R12: importing a task whose id and name are taken gives the copy its own id and name")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root) / "tasks");
    const QString first = library.add(QStringLiteral("Farm"));
    REQUIRE(first == QStringLiteral("farm"));

    const fs::path source = pathOf(root) / "elsewhere" / "other";
    writeTaskJson(source, taskSettings(QStringLiteral("Farm")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));

    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const QString id = outcome.value(QStringLiteral("id")).toString();
    CHECK(id == QStringLiteral("farm-2"));
    REQUIRE(library.find(id) != nullptr);
    CHECK(library.find(id)->name == QStringLiteral("Farm (2)"));
    CHECK(library.tasks().size() == 2);

    const QVariantMap again = library.importTask(textOf(source));
    REQUIRE(again.value(QStringLiteral("ok")).toBool());
    CHECK(again.value(QStringLiteral("id")).toString() == QStringLiteral("farm-3"));
    REQUIRE(library.find(QStringLiteral("farm-3")) != nullptr);
    CHECK(library.find(QStringLiteral("farm-3"))->name == QStringLiteral("Farm (3)"));
}

TEST_CASE("R12: a folder that is not a task, has no logic or has a broken task.json is refused and leaves nothing behind")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path tasks = pathOf(root) / "tasks";
    TaskLibrary library(tasks);

    const fs::path plain = pathOf(root) / "elsewhere" / "not-a-task";
    REQUIRE(writeInto(plain, "readme.txt", QByteArray("hello")));
    const QVariantMap notATask = library.importTask(textOf(plain));
    CHECK_FALSE(notATask.value(QStringLiteral("ok")).toBool());
    CHECK(notATask.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-not-a-task"));
    CHECK_FALSE(notATask.value(QStringLiteral("problem")).toString().isEmpty());
    CHECK(notATask.value(QStringLiteral("problem")).toString() !=
          notATask.value(QStringLiteral("code")).toString());

    const fs::path noLogic = pathOf(root) / "elsewhere" / "no-logic";
    writeTaskJson(noLogic, taskSettings(QStringLiteral("No logic")));
    const QVariantMap refused = library.importTask(textOf(noLogic));
    CHECK_FALSE(refused.value(QStringLiteral("ok")).toBool());
    CHECK(refused.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-no-logic"));

    const fs::path broken = pathOf(root) / "elsewhere" / "broken";
    REQUIRE(writeInto(broken, "task.json", QByteArray("{name: nope")));
    REQUIRE(writeInto(broken, "task.ts", QByteArray(kTaskCode)));
    const QVariantMap unreadable = library.importTask(textOf(broken));
    CHECK_FALSE(unreadable.value(QStringLiteral("ok")).toBool());
    CHECK(unreadable.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-json"));

    const QVariantMap missing = library.importTask(textOf(pathOf(root) / "nowhere"));
    CHECK(missing.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-unreadable"));

    CHECK(library.tasks().isEmpty());
    CHECK(foldersIn(tasks) == 0);
}

TEST_CASE("R12: a zip of a task folder imports with the blueprint, pictures and settings inside it")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path source = pathOf(root) / "packing" / "zip-farm";
    writeTaskJson(source, taskSettings(QStringLiteral("Zip farm")));
    REQUIRE(writeInto(source, "task.gsbp", QByteArray(kBlueprint)));
    REQUIRE(writeInto(source, "res/next.png", QByteArray("\x89PNG\r\n\x1a\n", 8)));
    const fs::path archive = pathOf(root) / "zip-farm.zip";
    REQUIRE(gs::ext::packDirectory(source, archive).empty());

    TaskLibrary library(pathOf(root) / "tasks");
    const QVariantMap outcome = library.importTask(textOf(archive));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const QString id = outcome.value(QStringLiteral("id")).toString();
    CHECK(id == QStringLiteral("zip-farm"));
    const TaskEntry* entry = library.find(id);
    REQUIRE(entry != nullptr);
    CHECK(entry->blueprint);
    CHECK(entry->entry == QStringLiteral("task.gsbp"));
    CHECK(entry->name == QStringLiteral("Zip farm"));
    REQUIRE(entry->params.size() == 1);
    CHECK(entry->params.front().name == QStringLiteral("Rounds"));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("res/next.png"))));
    CHECK_FALSE(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("task.ts"))));
    CHECK_FALSE(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("tsconfig.json"))));
}

TEST_CASE("R12: a task package from the export dialog imports back with the settings it was exported with")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path exported = pathOf(root) / "round-trip.gsext";
    {
        TaskLibrary library(pathOf(root) / "tasks");
        const QString id = library.add(QStringLiteral("Round trip"), QStringLiteral("code"));
        REQUIRE_FALSE(id.isEmpty());
        REQUIRE(library.setValue(id, QStringLiteral("rounds"), 2));
        REQUIRE(library.setSchedule(id, QStringLiteral("weekly"), QStringLiteral("21:30")));
        REQUIRE(library.setDays(id, {1, 4}));
        REQUIRE(library.setOption(id, QStringLiteral("onError"), QStringLiteral("retry")));
        REQUIRE(library.exportPackage(id, textOf(exported)));
    }
    REQUIRE(QFile::exists(textOf(exported)));

    TaskLibrary receiver(pathOf(root) / "receiver");
    const QVariantMap outcome = receiver.importTask(textOf(exported));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const TaskEntry* entry = receiver.find(outcome.value(QStringLiteral("id")).toString());
    REQUIRE(entry != nullptr);
    CHECK(entry->name == QStringLiteral("Round trip"));
    CHECK(entry->schedule == QStringLiteral("manual"));
    CHECK(entry->onError == QStringLiteral("retry"));
    CHECK(entry->entry == QStringLiteral("task.ts"));
    CHECK(receiver.paramsJson(entry->id) == QStringLiteral(R"({"rounds":2})"));
    CHECK(QFile::exists(QDir(entry->folder).filePath(QStringLiteral("task.ts"))));
}

TEST_CASE("R12: a task that names a profile this computer does not have imports and says so")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path source = pathOf(root) / "elsewhere" / "needs-profile";
    writeTaskJson(source, taskSettings(QStringLiteral("Needs profile"), QStringLiteral("mine/absent")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));

    ProfileLibrary profiles(pathOf(root) / "profiles");
    TaskLibrary library(pathOf(root) / "tasks");
    library.setProfileLibrary(&profiles);
    const QVariantMap outcome = library.importTask(textOf(source));
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(outcome.value(QStringLiteral("warningCodes")).toStringList() ==
          QStringList{QStringLiteral("task.import-profile-missing")});
    CHECK(outcome.value(QStringLiteral("warning")).toString().contains(QStringLiteral("mine/absent")));
}

TEST_CASE("R12: a task whose profile is on this computer imports without a warning")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path profilesFolder = pathOf(root) / "profiles" / "shooter";
    REQUIRE(writeInto(profilesFolder, "profile.json", QByteArray(kProfile)));
    const fs::path source = pathOf(root) / "elsewhere" / "has-profile";
    writeTaskJson(source, taskSettings(QStringLiteral("Has profile"), QStringLiteral("shooter")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));

    ProfileLibrary profiles(pathOf(root) / "profiles");
    REQUIRE(profiles.profile(QStringLiteral("shooter")) != nullptr);
    TaskLibrary library(pathOf(root) / "tasks");
    library.setProfileLibrary(&profiles);
    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK_FALSE(outcome.contains(QStringLiteral("warning")));
    CHECK_FALSE(outcome.contains(QStringLiteral("warningCode")));
    CHECK_FALSE(outcome.contains(QStringLiteral("warningCodes")));
}

TEST_CASE("R12: an import looks the profile up in the library it was given, not in the first one the program made")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    ProfileLibrary first(pathOf(root) / "first-profiles");
    REQUIRE(ProfileLibrary::instance() == &first);
    REQUIRE(first.profile(QStringLiteral("shooter")) == nullptr);

    const fs::path profilesFolder = pathOf(root) / "profiles" / "shooter";
    REQUIRE(writeInto(profilesFolder, "profile.json", QByteArray(kProfile)));
    const fs::path source = pathOf(root) / "elsewhere" / "given-library";
    writeTaskJson(source, taskSettings(QStringLiteral("Given library"), QStringLiteral("shooter")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));

    ProfileLibrary given(pathOf(root) / "profiles");
    REQUIRE(given.profile(QStringLiteral("shooter")) != nullptr);
    REQUIRE(ProfileLibrary::instance() == &first);
    TaskLibrary library(pathOf(root) / "tasks");
    library.setProfileLibrary(&given);
    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK_FALSE(outcome.contains(QStringLiteral("warningCodes")));
}

TEST_CASE("R12: a folder or a zip that holds two tasks is refused and leaves nothing behind")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path tasks = pathOf(root) / "tasks";
    TaskLibrary library(tasks);

    const fs::path pair = pathOf(root) / "elsewhere" / "two-tasks";
    writeTaskJson(pair / "first", taskSettings(QStringLiteral("First")));
    REQUIRE(writeInto(pair / "first", "task.ts", QByteArray(kTaskCode)));
    writeTaskJson(pair / "second", taskSettings(QStringLiteral("Second")));
    REQUIRE(writeInto(pair / "second", "task.ts", QByteArray(kTaskCode)));

    const QVariantMap folder = library.importTask(textOf(pair));
    CAPTURE(folder.value(QStringLiteral("problem")).toString());
    CHECK_FALSE(folder.value(QStringLiteral("ok")).toBool());
    CHECK(folder.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-many-tasks"));
    CHECK(foldersIn(tasks) == 0);

    const fs::path archive = pathOf(root) / "two-tasks.zip";
    REQUIRE(gs::ext::packDirectory(pair, archive).empty());
    const QVariantMap packed = library.importTask(textOf(archive));
    CAPTURE(packed.value(QStringLiteral("problem")).toString());
    CHECK_FALSE(packed.value(QStringLiteral("ok")).toBool());
    CHECK(packed.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-many-tasks"));
    CHECK(library.tasks().isEmpty());
    CHECK(foldersIn(tasks) == 0);
}

TEST_CASE("R12: a task with a file that cannot be copied is refused by name and leaves nothing behind")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path tasks = pathOf(root) / "tasks";
    TaskLibrary library(tasks);
    const fs::path source = pathOf(root) / "elsewhere" / "odd-file";
    writeTaskJson(source, taskSettings(QStringLiteral("Odd file")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));
    REQUIRE(writeInto(source, "bad\x7F" "name.txt", QByteArray("x")));

    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    CHECK_FALSE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(outcome.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-unreadable-files"));
    CHECK(outcome.value(QStringLiteral("problem")).toString().contains(QStringLiteral("bad")));
    CHECK(outcome.value(QStringLiteral("problem")).toString().contains(QStringLiteral("name.txt")));
    CHECK(library.tasks().isEmpty());
    CHECK(foldersIn(tasks) == 0);
}

TEST_CASE("R12: a path with a null character is refused instead of being cut short")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    TaskLibrary library(pathOf(root) / "tasks");
    const QString cut = textOf(pathOf(root)) + QChar::Null + QStringLiteral("/tasks");
    const QVariantMap outcome = library.importTask(cut);
    CHECK_FALSE(outcome.value(QStringLiteral("ok")).toBool());
    CHECK(outcome.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-unreadable"));
}

TEST_CASE("R12: a task.json that is not a GameScrcpy task file is refused")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path tasks = pathOf(root) / "tasks";
    TaskLibrary library(tasks);
    const fs::path source = pathOf(root) / "elsewhere" / "foreign-json";
    QJsonObject settings = taskSettings(QStringLiteral("Foreign json"));
    settings.insert(QStringLiteral("format"), QStringLiteral("something.else"));
    writeTaskJson(source, settings);
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));

    const QVariantMap wrong = library.importTask(textOf(source));
    CAPTURE(wrong.value(QStringLiteral("problem")).toString());
    CHECK_FALSE(wrong.value(QStringLiteral("ok")).toBool());
    CHECK(wrong.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-not-task-json"));

    QJsonObject bare = taskSettings(QStringLiteral("No format"));
    bare.remove(QStringLiteral("format"));
    writeTaskJson(source, bare);
    const QVariantMap missing = library.importTask(textOf(source));
    CHECK(missing.value(QStringLiteral("code")).toString() == QStringLiteral("task.import-not-task-json"));
    CHECK(library.tasks().isEmpty());
    CHECK(foldersIn(tasks) == 0);
}

TEST_CASE("R12: a task with both a blueprint and code and no entry imports with a warning to choose one")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path source = pathOf(root) / "elsewhere" / "two-entries";
    writeTaskJson(source, taskSettings(QStringLiteral("Two entries")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));
    REQUIRE(writeInto(source, "task.gsbp", QByteArray(kBlueprint)));

    TaskLibrary library(pathOf(root) / "tasks");
    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const TaskEntry* entry = library.find(outcome.value(QStringLiteral("id")).toString());
    REQUIRE(entry != nullptr);
    CHECK(entry->entryClash);
    CHECK(entry->entry.isEmpty());
    CHECK(outcome.value(QStringLiteral("warningCodes")).toStringList() == QStringList{QStringLiteral("GS-CHECK-010")});
    CHECK(outcome.value(QStringLiteral("warning")).toString().contains(QStringLiteral("both task.gsbp and task.ts")));
}

TEST_CASE("R12: an entry clash and a missing profile are both reported with the clash first")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const fs::path source = pathOf(root) / "elsewhere" / "clash-and-profile";
    writeTaskJson(source, taskSettings(QStringLiteral("Clash and profile"), QStringLiteral("mine/absent")));
    REQUIRE(writeInto(source, "task.ts", QByteArray(kTaskCode)));
    REQUIRE(writeInto(source, "task.gsbp", QByteArray(kBlueprint)));

    ProfileLibrary profiles(pathOf(root) / "profiles");
    TaskLibrary library(pathOf(root) / "tasks");
    library.setProfileLibrary(&profiles);
    const QVariantMap outcome = library.importTask(textOf(source));
    CAPTURE(outcome.value(QStringLiteral("problem")).toString());
    REQUIRE(outcome.value(QStringLiteral("ok")).toBool());
    const QStringList codes = outcome.value(QStringLiteral("warningCodes")).toStringList();
    REQUIRE(codes.size() == 2);
    CHECK(codes[0] == QStringLiteral("GS-CHECK-010"));
    CHECK(codes[1] == QStringLiteral("task.import-profile-missing"));
    const QString warning = outcome.value(QStringLiteral("warning")).toString();
    CHECK(warning.indexOf(QStringLiteral("both task.gsbp and task.ts")) <
          warning.indexOf(QStringLiteral("mine/absent")));
}
