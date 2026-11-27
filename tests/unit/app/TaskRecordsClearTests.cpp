#include "TaskRecords.h"
#include "Trash.h"
#include "UndoActions.h"

#include <doctest/doctest.h>

#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <array>
#include <filesystem>
#include <memory>
#include <vector>

using gs::app::TaskRecords;
using gs::app::TaskRunStep;
using gs::app::Trash;
using gs::app::UndoActions;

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

std::filesystem::path pathOf(const QString& text)
{
    return {text.toStdWString()};
}

QImage smallPicture()
{
    QImage picture(8, 8, QImage::Format_RGB32);
    picture.fill(QColor(40, 80, 160));
    return picture;
}

}

TEST_CASE("R12: clearing a task's records keeps them in Recently deleted, and undo brings the folder, run.json and "
          "the list back")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    UndoActions undo;
    Trash trash(pathOf(base.filePath(QStringLiteral("trash"))), Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(base.path()));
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

TEST_CASE("R12: clearing all records keeps them in Recently deleted, and undo brings every run back")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    UndoActions undo;
    Trash trash(pathOf(base.filePath(QStringLiteral("trash"))), Trash::kDefaultKeepDays, &undo);
    TaskRecords records(pathOf(base.path()));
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
    CHECK(QFile::exists(QDir(records.folderOf(QStringLiteral("farm"))).filePath(runs.front() + QStringLiteral("/run.json"))));
}

TEST_CASE("R12: a record a run still writes to stays when the records are cleared, and its run.json is written")
{
    const Application application;
    QTemporaryDir root;
    REQUIRE(root.isValid());
    const QDir base(root.path());
    Trash trash(pathOf(base.filePath(QStringLiteral("trash"))));
    TaskRecords records(pathOf(base.path()));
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