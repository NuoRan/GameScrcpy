#include "TaskRecords.h"

#include "ProblemText.h"
#include "Trash.h"
#include "UndoActions.h"

#include <gs/platform/AtomicFile.h>

#include <QBuffer>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>

#include <algorithm>
#include <iterator>
#include <ranges>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

TaskRecords* s_instance = nullptr;

constexpr int kFrameSide = 640;
constexpr int kFrameQuality = 70;
constexpr int kMostStepsKept = 5000;
constexpr std::size_t kMostRunBytes = std::size_t{8} << 20;

QString pathText(const std::filesystem::path& path)
{
    return QDir::fromNativeSeparators(QString::fromStdWString(path.wstring()));
}

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

qint64 nowOf(qint64 given)
{
    return given != 0 ? given : QDateTime::currentMSecsSinceEpoch();
}

QJsonArray stringsOf(const QStringList& list)
{
    return QJsonArray::fromStringList(list);
}

QStringList listOf(const QJsonValue& value)
{
    QStringList list;
    for (const QJsonValue& each : value.toArray()) {
        list.append(each.toString());
    }
    return list;
}

QJsonObject stepJson(const TaskRunStep& step)
{
    QJsonObject object{{QStringLiteral("name"), step.name},
                       {QStringLiteral("file"), step.file},
                       {QStringLiteral("position"), step.position},
                       {QStringLiteral("node"), step.node},
                       {QStringLiteral("function"), step.function},
                       {QStringLiteral("line"), step.line},
                       {QStringLiteral("column"), step.column},
                       {QStringLiteral("startedMs"), step.startedMs},
                       {QStringLiteral("durationMs"), step.durationMs},
                       {QStringLiteral("result"), step.result}};
    if (!step.code.isEmpty()) {
        object.insert(QStringLiteral("code"), step.code);
    }
    if (!step.message.isEmpty()) {
        object.insert(QStringLiteral("message"), step.message);
    }
    if (!step.args.isEmpty()) {
        object.insert(QStringLiteral("args"), stringsOf(step.args));
    }
    if (!step.frame.isEmpty()) {
        object.insert(QStringLiteral("frame"), step.frame);
    }
    if (!step.values.isEmpty()) {
        object.insert(QStringLiteral("values"), QJsonObject::fromVariantMap(step.values));
    }
    return object;
}

TaskRunStep stepOf(const QJsonObject& object)
{
    TaskRunStep step;
    step.name = object.value(QStringLiteral("name")).toString();
    step.file = object.value(QStringLiteral("file")).toString();
    step.position = object.value(QStringLiteral("position")).toString();
    step.node = object.value(QStringLiteral("node")).toString();
    step.function = object.value(QStringLiteral("function")).toString();
    step.line = object.value(QStringLiteral("line")).toInt();
    step.column = object.value(QStringLiteral("column")).toInt();
    step.startedMs = static_cast<qint64>(object.value(QStringLiteral("startedMs")).toDouble());
    step.durationMs = static_cast<qint64>(object.value(QStringLiteral("durationMs")).toDouble());
    step.result = object.value(QStringLiteral("result")).toString(step.result);
    step.code = object.value(QStringLiteral("code")).toString();
    step.message = object.value(QStringLiteral("message")).toString();
    step.args = listOf(object.value(QStringLiteral("args")));
    step.frame = object.value(QStringLiteral("frame")).toString();
    step.values = object.value(QStringLiteral("values")).toObject().toVariantMap();
    return step;
}

QJsonObject runJson(const TaskRunRecord& run)
{
    QJsonArray steps;
    for (const TaskRunStep& step : run.steps) {
        steps.append(stepJson(step));
    }
    QJsonObject object{{QStringLiteral("format"), QStringLiteral("gamescrcpy.task-run")},
                       {QStringLiteral("version"), 1},
                       {QStringLiteral("id"), run.id},
                       {QStringLiteral("task"), run.task},
                       {QStringLiteral("name"), run.name},
                       {QStringLiteral("serial"), run.serial},
                       {QStringLiteral("phone"), run.phone},
                       {QStringLiteral("startedMs"), run.startedMs},
                       {QStringLiteral("durationMs"), run.durationMs},
                       {QStringLiteral("result"), run.result},
                       {QStringLiteral("message"), run.message},
                       {QStringLiteral("errorStep"), run.errorStep},
                       {QStringLiteral("errorCode"), run.errorCode},
                       {QStringLiteral("stepsCut"), run.stepsCut},
                       {QStringLiteral("stepCount"), run.stepCount},
                       {QStringLiteral("steps"), steps}};
    if (!run.errorArgs.isEmpty()) {
        object.insert(QStringLiteral("errorArgs"), stringsOf(run.errorArgs));
    }
    return object;
}

TaskRunRecord runOf(const QJsonObject& object)
{
    TaskRunRecord run;
    run.id = object.value(QStringLiteral("id")).toString();
    run.task = object.value(QStringLiteral("task")).toString();
    run.name = object.value(QStringLiteral("name")).toString();
    run.serial = object.value(QStringLiteral("serial")).toString();
    run.phone = object.value(QStringLiteral("phone")).toString();
    run.startedMs = static_cast<qint64>(object.value(QStringLiteral("startedMs")).toDouble());
    run.durationMs = static_cast<qint64>(object.value(QStringLiteral("durationMs")).toDouble());
    run.result = object.value(QStringLiteral("result")).toString();
    run.message = object.value(QStringLiteral("message")).toString();
    run.errorStep = object.value(QStringLiteral("errorStep")).toString();
    run.errorCode = object.value(QStringLiteral("errorCode")).toString();
    run.errorArgs = listOf(object.value(QStringLiteral("errorArgs")));
    run.stepsCut = object.value(QStringLiteral("stepsCut")).toBool();
    run.stepCount = object.value(QStringLiteral("stepCount")).toInt();
    for (const QJsonValue& each : object.value(QStringLiteral("steps")).toArray()) {
        run.steps.push_back(stepOf(each.toObject()));
    }
    run.stepCount = std::max(run.stepCount, static_cast<int>(run.steps.size()));
    return run;
}

QString folderNameOf(const QString& task)
{
    QString safe;
    for (const QChar c : task) {
        if (c.isLetterOrNumber() || c == u'-' || c == u'_' || c == u'.') {
            safe += c;
        } else if (!safe.endsWith(u'_')) {
            safe += u'_';
        }
    }
    while (safe.endsWith(u'_')) {
        safe.chop(1);
    }
    return safe.isEmpty() ? QStringLiteral("task") : safe.left(96);
}

}

TaskRunRecordsModel::TaskRunRecordsModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int TaskRunRecordsModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant TaskRunRecordsModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const TaskRunRecord& run = m_rows[static_cast<std::size_t>(index.row())];
    switch (role) {
    case RunIdRole:
        return run.id;
    case TaskIdRole:
        return run.task;
    case TaskNameRole:
        return run.name;
    case SerialRole:
        return run.serial;
    case PhoneRole:
        return run.phone;
    case StartedMsRole:
        return run.startedMs;
    case DurationMsRole:
        return run.durationMs;
    case ResultRole:
        return run.result;
    case MessageRole:
        return run.message;
    case ErrorStepRole:
        return run.errorStep;
    case ErrorCodeRole:
        return run.errorCode;
    case StepCountRole:
        return run.stepCount;
    case StepsCutRole:
        return run.stepsCut;
    case HasStepsRole:
        return run.stepCount > 0;
    default:
        return {};
    }
}

QHash<int, QByteArray> TaskRunRecordsModel::roleNames() const
{
    return {{RunIdRole, "runId"},          {TaskIdRole, "taskId"},
            {TaskNameRole, "taskName"},    {SerialRole, "serial"},
            {PhoneRole, "phone"},          {StartedMsRole, "startedMs"},
            {DurationMsRole, "durationMs"}, {ResultRole, "result"},
            {MessageRole, "message"},      {ErrorStepRole, "errorStep"},
            {ErrorCodeRole, "errorCode"},  {StepCountRole, "stepCount"},
            {StepsCutRole, "stepsCut"},    {HasStepsRole, "hasSteps"}};
}

void TaskRunRecordsModel::setTask(const QString& task)
{
    if (task == m_task) {
        return;
    }
    m_task = task;
    emit taskChanged();
}

void TaskRunRecordsModel::setRecords(const std::vector<TaskRunRecord>& records)
{
    beginResetModel();
    m_rows.clear();
    for (const TaskRunRecord& run : records) {
        if (m_task.isEmpty() || run.task == m_task) {
            m_rows.push_back(run);
        }
    }
    endResetModel();
    emit countChanged();
}

TaskStepsModel::TaskStepsModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int TaskStepsModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant TaskStepsModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const TaskRunStep& step = m_steps[static_cast<std::size_t>(index.row())];
    switch (role) {
    case NameRole:
        return step.name;
    case FileRole:
        return step.file;
    case LineRole:
        return step.line;
    case ColumnRole:
        return step.column;
    case NodeRole:
        return step.node;
    case FunctionRole:
        return step.function;
    case StartedMsRole:
        return step.startedMs;
    case DurationMsRole:
        return step.durationMs;
    case ResultRole:
        return step.result;
    case CodeRole:
        return step.code;
    case MessageRole:
        return step.message;
    case FrameRole:
        return step.frame;
    case ValuesRole:
        return step.values;
    default:
        return {};
    }
}

QHash<int, QByteArray> TaskStepsModel::roleNames() const
{
    return {{NameRole, "name"},           {FileRole, "file"},
            {LineRole, "line"},           {ColumnRole, "column"},
            {NodeRole, "node"},           {FunctionRole, "function"},
            {StartedMsRole, "startedMs"}, {DurationMsRole, "durationMs"},
            {ResultRole, "result"},       {CodeRole, "code"},
            {MessageRole, "message"},     {FrameRole, "frame"},
            {ValuesRole, "values"}};
}

QVariantMap TaskStepsModel::stepAt(int row) const
{
    if (row < 0 || row >= count()) {
        return {};
    }
    const TaskRunStep& step = m_steps[static_cast<std::size_t>(row)];
    return QVariantMap{{QStringLiteral("name"), step.name},
                       {QStringLiteral("file"), step.file},
                       {QStringLiteral("line"), step.line},
                       {QStringLiteral("column"), step.column},
                       {QStringLiteral("node"), step.node},
                       {QStringLiteral("function"), step.function},
                       {QStringLiteral("startedMs"), step.startedMs},
                       {QStringLiteral("durationMs"), step.durationMs},
                       {QStringLiteral("result"), step.result},
                       {QStringLiteral("code"), step.code},
                       {QStringLiteral("message"), step.message},
                       {QStringLiteral("frame"), step.frame}};
}

void TaskStepsModel::setSteps(const QString& run, std::vector<TaskRunStep> steps)
{
    beginResetModel();
    m_run = run;
    m_steps = std::move(steps);
    endResetModel();
    emit runChanged();
    emit countChanged();
}

TaskRecords::TaskRecords(std::filesystem::path root, QObject* parent)
    : QObject(parent), m_root(std::move(root))
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
    std::error_code ignored;
    std::filesystem::create_directories(m_root / "task-records", ignored);
    reload();
    publish();
}

TaskRecords::~TaskRecords()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

TaskRecords* TaskRecords::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

TaskRecords* TaskRecords::instance() noexcept
{
    return s_instance;
}

void TaskRecords::setTrash(Trash* trash)
{
    m_trash = trash;
}

void TaskRecords::setRetention(const TaskRetention& retention, qint64 nowMs)
{
    m_retention = retention;
    if (m_retention.mode != u"runs") {
        m_retention.mode = QStringLiteral("days");
    }
    m_retention.days = std::clamp(m_retention.days, 1, 3650);
    m_retention.count = std::clamp(m_retention.count, 1, 1000);
    prune(nowMs);
    publish();
}

std::filesystem::path TaskRecords::runFolder(const QString& task, const QString& runId) const
{
    return m_root / "task-records" / toPath(folderNameOf(task)) / toPath(runId);
}

QString TaskRecords::folderOf(const QString& task) const
{
    return pathText(m_root / "task-records" / toPath(folderNameOf(task)));
}

QString TaskRecords::begin(const QString& task, const QString& name, const QString& serial, const QString& phone,
                           qint64 startedMs)
{
    TaskRunRecord run;
    run.task = task;
    run.name = name;
    run.serial = serial;
    run.phone = phone;
    run.startedMs = nowOf(startedMs);
    run.result = QStringLiteral("running");
    run.id = QDateTime::fromMSecsSinceEpoch(run.startedMs).toString(QStringLiteral("yyyyMMdd-HHmmss")) + u'-'
             + QString::number(++m_lastRun);
    while (std::ranges::any_of(m_runs, [&run](const Summary& each) {
        return each.run.task == run.task && each.run.id == run.id;
    })) {
        run.id = QDateTime::fromMSecsSinceEpoch(run.startedMs).toString(QStringLiteral("yyyyMMdd-HHmmss")) + u'-'
                 + QString::number(++m_lastRun);
    }
    Summary entry{.run = run, .folder = runFolder(task, run.id)};
    std::error_code error;
    std::filesystem::create_directories(entry.folder, error);
    if (error) {
        qWarning("task records for %s cannot be written: %s", qUtf8Printable(name),
                 QString::fromStdString(error.message()).toUtf8().constData());
        return {};
    }
    m_runs.push_back(std::move(entry));
    m_live.insert(run.id);
    publish();
    return run.id;
}

TaskRecords::Summary* TaskRecords::find(const QString& runId)
{
    const auto at = std::ranges::find(m_runs, runId, [](const Summary& each) { return each.run.id; });
    return at != m_runs.end() ? &*at : nullptr;
}

const TaskRecords::Summary* TaskRecords::find(const QString& runId) const
{
    const auto at = std::ranges::find(m_runs, runId, [](const Summary& each) { return each.run.id; });
    return at != m_runs.end() ? &*at : nullptr;
}

bool TaskRecords::step(const QString& runId, TaskRunStep step, const QImage& frame)
{
    Summary* summary = find(runId);
    if (summary == nullptr) {
        return false;
    }
    TaskRunRecord& run = summary->run;
    ++run.stepCount;
    if (static_cast<int>(run.steps.size()) >= kMostStepsKept) {
        run.stepsCut = true;
        return false;
    }
    if (step.name.isEmpty()) {
        step.name = step.node.isEmpty() ? step.function : step.node;
    }
    if (step.name.isEmpty()) {
        step.name = step.file.isEmpty() ? QStringLiteral("step") : step.file;
    }
    if (!frame.isNull()) {
        const QString name = QStringLiteral("step-%1.jpg").arg(run.steps.size() + 1, 4, 10, QChar(u'0'));
        QImage small = frame;
        if (small.width() > kFrameSide || small.height() > kFrameSide) {
            small = small.scaled(kFrameSide, kFrameSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        QByteArray bytes;
        QBuffer buffer(&bytes);
        if (buffer.open(QIODevice::WriteOnly) && small.save(&buffer, "JPG", kFrameQuality) &&
            platform::writeFileAtomically(summary->folder / toPath(name), bytes.toStdString()) == std::error_code{}) {
            step.frame = pathText(summary->folder / toPath(name));
        }
    }
    run.steps.push_back(std::move(step));
    return true;
}

void TaskRecords::end(const QString& runId, const QString& result, const QString& message, const QString& errorStep,
                      const QString& errorCode, const QStringList& errorArgs)
{
    Summary* summary = find(runId);
    if (summary == nullptr) {
        return;
    }
    TaskRunRecord& run = summary->run;
    run.result = result;
    run.message = message;
    run.errorStep = errorStep;
    run.errorCode = errorCode;
    run.errorArgs = errorArgs;
    const qint64 finished = QDateTime::currentMSecsSinceEpoch();
    run.durationMs = std::max<qint64>(0, finished - run.startedMs);
    qint64 at = run.startedMs;
    for (TaskRunStep& step : run.steps) {
        const qint64 until = step.startedMs > at ? step.startedMs : at;
        step.durationMs = std::max<qint64>(0, until - at);
        at = std::max(at, step.startedMs);
    }
    if (!run.steps.empty()) {
        run.steps.back().durationMs = std::max<qint64>(0, finished - run.steps.back().startedMs);
    }
    static_cast<void>(writeRun(*summary));
    m_live.erase(runId);
    prune();
    publish();
}

void TaskRecords::drop(const QString& runId)
{
    const auto at = std::ranges::find(m_runs, runId, [](const Summary& each) { return each.run.id; });
    if (at == m_runs.end()) {
        return;
    }
    if (!at->folder.empty()) {
        std::error_code ignored;
        std::filesystem::remove_all(at->folder, ignored);
    }
    m_live.erase(runId);
    m_runs.erase(at);
    publish();
}

bool TaskRecords::writeRun(const Summary& summary) const
{
    const QJsonObject object = runJson(summary.run);
    const std::string bytes = QJsonDocument(object).toJson(QJsonDocument::Indented).toStdString();
    return platform::writeFileAtomically(summary.folder / "run.json", bytes) == std::error_code{};
}

std::optional<TaskRecords::Summary> TaskRecords::readRun(const std::filesystem::path& folder) const
{
    std::string contents;
    if (platform::readFile(folder / "run.json", kMostRunBytes, contents) != std::error_code{}) {
        return std::nullopt;
    }
    const QJsonObject object = QJsonDocument::fromJson(QByteArray::fromStdString(contents)).object();
    Summary summary{.run = runOf(object), .folder = folder};
    if (summary.run.id.isEmpty()) {
        summary.run.id = pathText(folder.filename());
    }
    return summary;
}

void TaskRecords::reload()
{
    m_runs.clear();
    m_live.clear();
    std::error_code error;
    const std::filesystem::path root = m_root / "task-records";
    for (std::filesystem::directory_iterator task(root, error), end; !error && task != end; task.increment(error)) {
        std::error_code kind;
        if (!task->is_directory(kind)) {
            continue;
        }
        for (std::filesystem::directory_iterator run(task->path(), error), last; !error && run != last;
             run.increment(error)) {
            if (!run->is_directory(kind)) {
                continue;
            }
            if (std::optional<Summary> each = readRun(run->path())) {
                m_runs.push_back(std::move(*each));
            }
        }
    }
    addLegacy(QVariantList{});
    std::ranges::stable_sort(m_runs, [](const Summary& left, const Summary& right) {
        return left.run.startedMs > right.run.startedMs;
    });
}

QStringList TaskRecords::tasksWithRecords() const
{
    QStringList tasks;
    for (const Summary& summary : m_runs) {
        if (!tasks.contains(summary.run.task)) {
            tasks.append(summary.run.task);
        }
    }
    return tasks;
}

QVariantList TaskRecords::summariesOf(const QString& task) const
{
    QVariantList list;
    for (const Summary& summary : m_runs) {
        if (!task.isEmpty() && summary.run.task != task) {
            continue;
        }
        const TaskRunRecord& run = summary.run;
        list.append(QVariantMap{{QStringLiteral("runId"), run.id},
                                {QStringLiteral("task"), run.task},
                                {QStringLiteral("name"), run.name},
                                {QStringLiteral("serial"), run.serial},
                                {QStringLiteral("phone"), run.phone},
                                {QStringLiteral("startedMs"), run.startedMs},
                                {QStringLiteral("durationMs"), run.durationMs},
                                {QStringLiteral("result"), run.result},
                                {QStringLiteral("message"), run.message},
                                {QStringLiteral("errorStep"), run.errorStep},
                                {QStringLiteral("errorCode"), run.errorCode},
                                {QStringLiteral("stepCount"), run.stepCount},
                                {QStringLiteral("stepsCut"), run.stepsCut},
                                {QStringLiteral("hasSteps"), run.stepCount > 0}});
    }
    return list;
}

QVariantMap TaskRecords::summaryOf(const QString& runId) const
{
    const Summary* summary = find(runId);
    if (summary == nullptr) {
        return {};
    }
    const TaskRunRecord& run = summary->run;
    return QVariantMap{{QStringLiteral("runId"), run.id},
                       {QStringLiteral("task"), run.task},
                       {QStringLiteral("name"), run.name},
                       {QStringLiteral("serial"), run.serial},
                       {QStringLiteral("phone"), run.phone},
                       {QStringLiteral("startedMs"), run.startedMs},
                       {QStringLiteral("durationMs"), run.durationMs},
                       {QStringLiteral("result"), run.result},
                       {QStringLiteral("message"), run.message},
                       {QStringLiteral("errorStep"), run.errorStep},
                       {QStringLiteral("errorCode"), run.errorCode},
                       {QStringLiteral("stepCount"), run.stepCount},
                       {QStringLiteral("stepsCut"), run.stepsCut},
                       {QStringLiteral("hasSteps"), run.stepCount > 0}};
}

qint64 TaskRecords::usageBytes(const QString& task) const
{
    qint64 bytes = 0;
    std::error_code error;
    const std::filesystem::path root =
        task.isEmpty() ? m_root / "task-records" : m_root / "task-records" / toPath(folderNameOf(task));
    for (std::filesystem::recursive_directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
        std::error_code size;
        if (it->is_regular_file(size)) {
            bytes += static_cast<qint64>(it->file_size(size));
        }
    }
    return bytes;
}

void TaskRecords::prune(qint64 nowMs)
{
    const qint64 now = nowOf(nowMs);
    const qint64 cutoff = now - m_retention.days * 24LL * 60 * 60 * 1000;
    std::map<QString, std::vector<int>> byTask;
    for (std::size_t i = 0; i < m_runs.size(); ++i) {
        byTask[m_runs[i].run.task].push_back(static_cast<int>(i));
    }
    std::vector<std::size_t> doomed;
    for (auto& [task, rows] : byTask) {
        static_cast<void>(task);
        std::ranges::sort(rows, [this](int left, int right) {
            return m_runs[static_cast<std::size_t>(left)].run.startedMs >
                   m_runs[static_cast<std::size_t>(right)].run.startedMs;
        });
        for (std::size_t rank = 0; rank < rows.size(); ++rank) {
            const Summary& summary = m_runs[static_cast<std::size_t>(rows[rank])];
            const bool live = m_live.contains(summary.run.id);
            const bool tooOld = m_retention.mode == u"days" ? summary.run.startedMs < cutoff
                                                           : static_cast<int>(rank) >= m_retention.count;
            if (tooOld && !live) {
                doomed.push_back(static_cast<std::size_t>(rows[rank]));
            }
        }
    }
    if (doomed.empty()) {
        return;
    }
    std::ranges::sort(doomed);
    for (auto each = doomed.rbegin(); each != doomed.rend(); ++each) {
        if (!m_runs[*each].folder.empty()) {
            std::error_code ignored;
            std::filesystem::remove_all(m_runs[*each].folder, ignored);
        }
        m_runs.erase(m_runs.begin() + static_cast<qsizetype>(*each));
    }
}

bool TaskRecords::clearTask(const QString& task)
{
    if (task.isEmpty() || summariesOf(task).isEmpty()) {
        return false;
    }
    const TaskRecordsClear kept = keepRuns(task);
    if (!kept.ok()) {
        setProblem(kept.problem);
        return false;
    }
    setProblem({});
    if (kept.empty()) {
        return false;
    }
    if (UndoActions* undo = UndoActions::instance()) {
        undo->record(QStringLiteral("clear-task-history"), tr("Cleared the run records"), [this, kept] {
            return restoreRuns(kept);
        });
    }
    return true;
}

bool TaskRecords::clearAll()
{
    if (m_runs.empty()) {
        return false;
    }
    const TaskRecordsClear kept = keepRuns({});
    if (!kept.ok()) {
        setProblem(kept.problem);
        return false;
    }
    setProblem({});
    if (kept.empty()) {
        return false;
    }
    if (UndoActions* undo = UndoActions::instance()) {
        undo->record(QStringLiteral("clear-task-history"), tr("Cleared all the run records"), [this, kept] {
            return restoreRuns(kept);
        });
    }
    return true;
}

TaskRecordsClear TaskRecords::keepRuns(const QString& task)
{
    TaskRecordsClear kept;
    std::vector<Summary> moved;
    for (auto each = m_runs.begin(); each != m_runs.end();) {
        if (!task.isEmpty() && each->run.task != task) {
            ++each;
            continue;
        }
        if (m_live.contains(each->run.id)) {
            ++each;
            continue;
        }
        if (!each->folder.empty()) {
            if (m_trash == nullptr) {
                kept.problem = ProblemText::of("trash.move-failed", {each->run.name}).summary;
                break;
            }
            const TrashPut put = m_trash->keepQuiet(pathText(each->folder), QStringLiteral("task-records"),
                                                    each->run.name, each->run.phone);
            if (!put.ok()) {
                kept.problem = put.problem;
                break;
            }
            kept.trashIds.append(put.id);
        } else {
            kept.legacy.push_back(each->run);
        }
        moved.push_back(*each);
        each = m_runs.erase(each);
    }
    if (!kept.ok()) {
        for (const QString& id : kept.trashIds) {
            const QString problem = m_trash->restore(id);
            if (!problem.isEmpty()) {
                qWarning("a run folder put in Recently deleted could not be put back: %s", qUtf8Printable(problem));
            }
        }
        m_runs.insert(m_runs.end(), std::make_move_iterator(moved.begin()), std::make_move_iterator(moved.end()));
        std::ranges::stable_sort(m_runs, [](const Summary& left, const Summary& right) {
            return left.run.startedMs > right.run.startedMs;
        });
        publish();
        return TaskRecordsClear{.problem = kept.problem};
    }
    publish();
    return kept;
}

QString TaskRecords::restoreRuns(const TaskRecordsClear& kept)
{
    if (m_trash == nullptr) {
        return ProblemText::of("trash.restore-gone").summary;
    }
    std::vector<Summary> live;
    for (const Summary& summary : m_runs) {
        if (m_live.contains(summary.run.id)) {
            live.push_back(summary);
        }
    }
    QString problem;
    for (const QString& id : kept.trashIds) {
        const QString each = m_trash->restore(id);
        if (problem.isEmpty()) {
            problem = each;
        }
    }
    reload();
    for (const Summary& summary : live) {
        if (find(summary.run.id) == nullptr) {
            m_runs.push_back(summary);
        }
        m_live.insert(summary.run.id);
    }
    for (const TaskRunRecord& run : kept.legacy) {
        if (find(run.id) == nullptr) {
            m_runs.push_back(Summary{.run = run, .folder = {}});
        }
    }
    std::ranges::stable_sort(m_runs, [](const Summary& left, const Summary& right) {
        return left.run.startedMs > right.run.startedMs;
    });
    publish();
    return problem;
}

void TaskRecords::openRun(const QString& runId)
{
    if (const Summary* summary = find(runId); summary != nullptr) {
        m_stepsModel.setSteps(runId, summary->run.steps);
    }
}

void TaskRecords::refresh()
{
    reload();
    prune();
    publish();
}

void TaskRecords::addLegacy(const QVariantList& history)
{
    if (history.isEmpty()) {
        return;
    }
    bool added = false;
    for (const QVariant& item : history) {
        const QVariantMap entry = item.toMap();
        TaskRunRecord run;
        run.task = entry.value(QStringLiteral("task")).toString();
        run.name = entry.value(QStringLiteral("name")).toString();
        run.serial = entry.value(QStringLiteral("serial")).toString();
        run.phone = entry.value(QStringLiteral("phone")).toString();
        run.startedMs = static_cast<qint64>(entry.value(QStringLiteral("whenMs")).toDouble());
        run.durationMs = static_cast<qint64>(entry.value(QStringLiteral("durationMs")).toDouble());
        run.result = entry.value(QStringLiteral("result")).toString();
        run.message = entry.value(QStringLiteral("message")).toString();
        if (run.task.isEmpty() || run.startedMs <= 0) {
            continue;
        }
        run.id = QStringLiteral("old-")
                 + QDateTime::fromMSecsSinceEpoch(run.startedMs).toString(QStringLiteral("yyyyMMdd-HHmmss"));
        if (std::ranges::any_of(m_runs, [&run](const Summary& each) { return each.run.id == run.id; })) {
            continue;
        }
        m_runs.push_back(Summary{.run = std::move(run), .folder = {}});
        added = true;
    }
    if (added) {
        std::ranges::stable_sort(m_runs, [](const Summary& left, const Summary& right) {
            return left.run.startedMs > right.run.startedMs;
        });
    }
}

void TaskRecords::publish()
{
    std::vector<TaskRunRecord> runs;
    runs.reserve(m_runs.size());
    for (const Summary& summary : m_runs) {
        runs.push_back(summary.run);
    }
    m_runsModel.setRecords(runs);
    emit recordsChanged();
}

void TaskRecords::setProblem(QString text)
{
    if (m_keepProblem == text) {
        return;
    }
    m_keepProblem = std::move(text);
    emit keepProblemChanged();
}

}