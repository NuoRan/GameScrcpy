#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <vector>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class Trash;

struct TaskRunStep {
    QString name;
    QString file;
    QString position;
    QString node;
    QString function;
    int line = 0;
    int column = 0;
    qint64 startedMs = 0;
    qint64 durationMs = 0;
    QString result = QStringLiteral("done");
    QString code;
    QString message;
    QStringList args;
    QString frame;
    QVariantMap values;
};

struct TaskRunRecord {
    QString id;
    QString task;
    QString name;
    QString serial;
    QString phone;
    qint64 startedMs = 0;
    qint64 durationMs = 0;
    QString result;
    QString message;
    QString errorStep;
    QString errorCode;
    QStringList errorArgs;
    bool stepsCut = false;
    int stepCount = 0;
    std::vector<TaskRunStep> steps;
};

struct TaskRetention {
    QString mode = QStringLiteral("days");
    int days = 30;
    int count = 100;
};

struct TaskRecordsClear {
    struct Kept {
        TaskRunRecord run;
        QString trashId;
    };

    std::vector<Kept> runs;
    QString problem;

    [[nodiscard]] bool ok() const noexcept { return problem.isEmpty(); }
    [[nodiscard]] bool empty() const noexcept { return runs.empty(); }
};

class TaskRunRecordsModel final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The task records service holds the run list")
    Q_PROPERTY(QString task READ task WRITE setTask NOTIFY taskChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        RunIdRole = Qt::UserRole + 1,
        TaskIdRole,
        TaskNameRole,
        SerialRole,
        PhoneRole,
        StartedMsRole,
        DurationMsRole,
        ResultRole,
        MessageRole,
        ErrorStepRole,
        ErrorCodeRole,
        StepCountRole,
        StepsCutRole,
    };
    Q_ENUM(Role)

    explicit TaskRunRecordsModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString task() const { return m_task; }
    void setTask(const QString& task);
    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }

    void setRecords(std::vector<TaskRunRecord> records);

signals:
    void taskChanged();
    void countChanged();

private:
    void filter();

    QString m_task;
    std::vector<TaskRunRecord> m_records;
    std::vector<std::size_t> m_rows;
};

class TaskStepsModel final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The task records service holds the steps of a run")
    Q_PROPERTY(QString run READ run NOTIFY runChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(QString leadFrame READ leadFrame NOTIFY runChanged FINAL)

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        FileRole,
        LineRole,
        ColumnRole,
        NodeRole,
        FunctionRole,
        StartedMsRole,
        DurationMsRole,
        ResultRole,
        CodeRole,
        MessageRole,
        FrameRole,
        ValuesRole,
    };
    Q_ENUM(Role)

    explicit TaskStepsModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString run() const { return m_run; }
    [[nodiscard]] int count() const { return static_cast<int>(m_steps.size()); }
    [[nodiscard]] QString leadFrame() const;
    [[nodiscard]] QVariantMap stepAt(int row) const;
    void setSteps(const QString& run, std::vector<TaskRunStep> steps);

signals:
    void runChanged();
    void countChanged();

private:
    QString m_run;
    std::vector<TaskRunStep> m_steps;
};

class TaskRecords final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(gs::app::TaskRunRecordsModel* runs READ runs CONSTANT FINAL)
    Q_PROPERTY(gs::app::TaskStepsModel* steps READ steps CONSTANT FINAL)
    Q_PROPERTY(QString keepProblem READ keepProblem NOTIFY keepProblemChanged FINAL)
    Q_PROPERTY(bool canRestoreClearedRuns READ canRestoreClearedRuns NOTIFY canRestoreClearedRunsChanged FINAL)

public:
    explicit TaskRecords(std::filesystem::path root, QObject* parent = nullptr);
    ~TaskRecords() override;
    TaskRecords(const TaskRecords&) = delete;
    TaskRecords& operator=(const TaskRecords&) = delete;

    static TaskRecords* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static TaskRecords* instance() noexcept;

    void setTrash(Trash* trash);

    [[nodiscard]] TaskRunRecordsModel* runs() { return &m_runsModel; }
    [[nodiscard]] TaskStepsModel* steps() { return &m_stepsModel; }
    [[nodiscard]] QString keepProblem() const { return m_keepProblem; }
    [[nodiscard]] bool canRestoreClearedRuns() const noexcept { return !m_cleared.runs.empty(); }

    void setRetention(const TaskRetention& retention, qint64 nowMs = 0);
    [[nodiscard]] TaskRetention retention() const { return m_retention; }
    void prune(qint64 nowMs = 0);

    [[nodiscard]] QString begin(const QString& task, const QString& name, const QString& serial, const QString& phone,
                                qint64 startedMs);
    bool step(const QString& runId, TaskRunStep step, const QImage& frame);
    void end(const QString& runId, const QString& result, const QString& message, const QString& errorStep,
             const QString& errorCode, const QStringList& errorArgs);
    void drop(const QString& runId);

    [[nodiscard]] QVariantList summariesOf(const QString& task) const;
    [[nodiscard]] QStringList tasksWithRecords() const;
    [[nodiscard]] QString folderOf(const QString& task) const;
    [[nodiscard]] qint64 usageBytes(const QString& task = {}) const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool clearTask(const QString& task);
    Q_INVOKABLE bool clearAll();
    Q_INVOKABLE QString restoreClearedRuns();
    Q_INVOKABLE void openRun(const QString& runId);
    Q_INVOKABLE void closeRun();
    Q_INVOKABLE QVariantMap summaryOf(const QString& runId) const;

    [[nodiscard]] TaskRecordsClear keepRuns(const QString& task);
    [[nodiscard]] QString restoreRuns(const TaskRecordsClear& kept);

    void migrateLegacy(const QVariantList& history);

signals:
    void keepProblemChanged();
    void canRestoreClearedRunsChanged();
    void recordsChanged();

private:
    struct Summary {
        TaskRunRecord run;
        std::filesystem::path folder;
    };

    [[nodiscard]] std::filesystem::path runFolder(const QString& task, const QString& runId) const;
    [[nodiscard]] bool writeRun(const Summary& summary) const;
    [[nodiscard]] std::optional<Summary> readRun(const std::filesystem::path& folder) const;
    [[nodiscard]] std::filesystem::path migrationMark() const;
    void reload();
    void publish();
    void setProblem(QString text);
    [[nodiscard]] quint64 holdClearedRuns(TaskRecordsClear kept);
    [[nodiscard]] QString restoreClearedRunsAt(quint64 serial);
    [[nodiscard]] Summary* find(const QString& runId);
    [[nodiscard]] const Summary* find(const QString& runId) const;

    std::filesystem::path m_root;
    TaskRetention m_retention;
    QString m_keepProblem;
    TaskRecordsClear m_cleared;
    quint64 m_clearedSerial = 0;
    QString m_clearedUndo;
    std::vector<Summary> m_runs;
    std::set<QString> m_live;
    quint64 m_lastRun = 0;
    Trash* m_trash = nullptr;
    TaskRunRecordsModel m_runsModel;
    TaskStepsModel m_stepsModel;
};

}