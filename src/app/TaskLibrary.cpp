#include "TaskLibrary.h"

#include "ExtensionExport.h"
#include "ProblemText.h"
#include "ProfileLibrary.h"
#include "ScriptWorkbenchFiles.h"
#include "TranslateNoop.h"

#include <gs/bp/Asset.h>
#include <gs/ext/Archive.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>

#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace gs::app {

std::vector<TaskParamSpec> blueprintParamsIn(std::string_view json);

namespace {

TaskLibrary* s_instance = nullptr;
constexpr int kSettleMs = 300;
constexpr std::size_t kMostTaskBytes = std::size_t{1} << 20;
constexpr int kMostTaskNames = 100;
constexpr int kDaysInWeek = 7;

bool knownMode(const QString& mode)
{
    return mode == u"manual" || mode == u"daily" || mode == u"weekly" || mode == u"once";
}

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

QString pathText(const std::filesystem::path& path)
{
    return QDir::fromNativeSeparators(QString::fromStdWString(path.wstring()));
}

struct TaskText {
    QString text;
    bool readable = true;
};

TaskText readText(const std::filesystem::path& path)
{
    std::string contents;
    const std::error_code error = platform::readFile(path, kMostTaskBytes, contents);
    if (error) {
        return TaskText{.text = {}, .readable = platform::fileMissing(error)};
    }
    return TaskText{.text = QString::fromUtf8(contents), .readable = true};
}

QString idFor(const QString& name)
{
    QString id;
    for (const QChar c : name.trimmed()) {
        if (c.isLetterOrNumber()) {
            id += c.toLower();
        } else if (!id.isEmpty() && !id.endsWith(u'-')) {
            id += u'-';
        }
    }
    while (id.endsWith(u'-')) {
        id.chop(1);
    }
    return id.isEmpty() ? QStringLiteral("task") : id.left(kMostTaskNames);
}

QString starterTask(const QString& rounds)
{
    QString label = rounds;
    label.replace(u'\\', QStringLiteral("\\\\"));
    label.replace(u'"', QStringLiteral("\\\""));
    return QStringLiteral("export default class MyTask extends Task {\n"
                          "    static params = {\n"
                          "        rounds: param.number(3, { label: \"%1\", min: 1 }),\n"
                          "    };\n"
                          "\n"
                          "    async run({ signal }: TaskContext) {\n"
                          "        for (let round = 1; round <= this.params.rounds && !signal.aborted; round++) {\n"
                          "            this.progress(round + \" / \" + this.params.rounds);\n"
                          "            log.info(\"round\", round);\n"
                          "            await sleep(1000);\n"
                          "        }\n"
                          "    }\n"
                          "}\n")
        .arg(label);
}

QVariant chosenValue(const TaskParamSpec& spec, const QVariantMap& values)
{
    const QVariant given = values.value(spec.name);
    if (!given.isValid()) {
        return spec.value;
    }
    if (spec.kind == u"number") {
        bool ok = false;
        const double number = given.toDouble(&ok);
        if (!ok || !std::isfinite(number)) {
            return spec.value;
        }
        if (spec.min && number < *spec.min) {
            return *spec.min;
        }
        if (spec.max && number > *spec.max) {
            return *spec.max;
        }
        return number;
    }
    if (spec.kind == u"toggle") {
        return given.typeId() == QMetaType::Bool ? given : spec.value;
    }
    return given.toString();
}

struct Example {
    const char* id;
    const char* name;
    const char* description;
    const char* icon;
};

constexpr std::array<Example, 4> kExamples{{
    {"find-and-tap", GS_TRANSLATE_NOOP("TaskLibrary", "Find a picture and tap it"),
     GS_TRANSLATE_NOOP("TaskLibrary", "Looks for a picture on the phone and taps it as soon as it shows up, giving up "
                                      "after the time you set. To make it your own, put a picture cut from your "
                                      "phone's mirrored picture in the task's res folder (More, then Open folder) and "
                                      "type its name under Picture."),
     "search"},
    {"wait-then-tap", GS_TRANSLATE_NOOP("TaskLibrary", "Wait for a picture, then tap"),
     GS_TRANSLATE_NOOP("TaskLibrary", "Waits until a picture appears, then taps it or a place you choose, and writes a "
                                      "clear line to the log when it does not appear in time. To make it your own, put "
                                      "in your own picture as for Find a picture and tap it, and set how long to wait "
                                      "and where to tap."),
     "timer"},
    {"tap-in-order", GS_TRANSLATE_NOOP("TaskLibrary", "Tap places in order"),
     GS_TRANSLATE_NOOP("TaskLibrary", "Taps a few places one after another with a pause between taps, and can go round "
                                      "several times. To make it your own, list your places as x,y percentages of the "
                                      "picture, separated by semicolons, and set the pause and how many times to go "
                                      "round."),
     "tap-echo"},
    {"daily-check-in", GS_TRANSLATE_NOOP("TaskLibrary", "Daily check-in template"),
     GS_TRANSLATE_NOOP("TaskLibrary", "Opens an app, waits for its check-in button and taps it, then waits for the "
                                      "picture that shows it worked and writes the result to the log. To make it your "
                                      "own, enter your game's package name and put pictures from your game in place of "
                                      "the two in its res folder, which are stand-ins from the demo recording. It runs "
                                      "every day at 09:00; change that under How it starts."),
     "history"},
}};

constexpr std::array<const char*, 13> kExampleLabels{
    GS_TRANSLATE_NOOP("TaskLibrary", "Picture"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Search for (ms)"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Wait up to (ms)"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Tap where the picture is"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Otherwise tap at x (%)"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Otherwise tap at y (%)"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Places as x,y in percent, split by ;"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Wait between taps (ms)"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Times to go round"),
    GS_TRANSLATE_NOOP("TaskLibrary", "App to open (package name)"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Picture of the check-in button"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Picture shown once checked in"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Wait for each picture up to (ms)")};

constexpr std::array<const char*, 17> kExampleAboutTexts{
    GS_TRANSLATE_NOOP("TaskLibrary", "Look for the picture on the phone"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Tap where it showed up"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Log where it was tapped"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Give up after the time you set"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Wait until the picture shows up"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Tap where it is, or the place you chose"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Write a line to the log when it does not show up in time"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Read your list of places"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Tap each place in turn, with a pause between taps"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Go round again as many times as you set"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Open the app whose package name you set"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Wait for the check-in button and tap it"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Wait for the picture that shows it worked"),
    GS_TRANSLATE_NOOP("TaskLibrary", "Write the result to the log"),
    GS_TRANSLATE_NOOP("TaskLibrary", "A picture cut from the mirrored picture, in the task's res folder"),
    GS_TRANSLATE_NOOP("TaskLibrary", "A picture of your game's check-in button, in place of res/check-in.png"),
    GS_TRANSLATE_NOOP("TaskLibrary", "A picture shown once checked in, in place of res/done.png")};

QString translated(const char* text)
{
    return QCoreApplication::translate("TaskLibrary", text);
}

QString shownLabel(const QString& label)
{
    const std::string text = label.toStdString();
    const bool known = std::ranges::any_of(kExampleLabels, [&text](const char* each) { return text == each; });
    return known ? translated(text.c_str()) : label;
}

QString translatedAbout(const QString& text)
{
    if (!isExampleAboutText(text)) {
        return text;
    }
    const std::string source = text.toStdString();
    return translated(source.c_str());
}

QString freeNameIn(const std::vector<TaskEntry>& entries, const QString& wanted)
{
    const auto taken = [&entries](const QString& candidate) {
        return std::ranges::any_of(entries, [&candidate](const TaskEntry& entry) { return entry.name == candidate; });
    };
    QString name = wanted;
    for (int copy = 2; taken(name); ++copy) {
        name = wanted + u' ' + QString::number(copy);
    }
    return name;
}

std::optional<TaskExample> exampleIn(const std::filesystem::path& folder)
{
    const TaskText code = readText(folder / "task.ts");
    const TaskText blueprint = readText(folder / "task.gsbp");
    if (code.text.isEmpty() && blueprint.text.isEmpty()) {
        return std::nullopt;
    }
    const QString name = pathText(folder.filename());
    const QJsonObject object =
        QJsonDocument::fromJson(readText(folder / "task.json").text.toUtf8()).object();
    const QJsonObject schedule = object.value(QStringLiteral("schedule")).toObject();
    TaskExample example{.id = QStringLiteral("examples/") + name,
                        .name = object.value(QStringLiteral("name")).toString(name),
                        .folder = pathText(folder),
                        .params = blueprint.text.isEmpty() ? taskParamsIn(code.text)
                                                           : blueprintParamsIn(blueprint.text.toStdString())};
    const QJsonObject about = object.value(QStringLiteral("about")).toObject();
    for (const QJsonValue& step : about.value(QStringLiteral("steps")).toArray()) {
        example.steps.append(translatedAbout(step.toString()));
    }
    for (const QJsonValue& material : about.value(QStringLiteral("materials")).toArray()) {
        example.materials.append(translatedAbout(material.toString()));
    }
    const QJsonObject hints = about.value(QStringLiteral("params")).toObject();
    for (auto each = hints.constBegin(); each != hints.constEnd(); ++each) {
        example.paramHints.push_back({.name = each.key(), .hint = each.value().toString()});
    }
    if (const QString mode = schedule.value(QStringLiteral("mode")).toString(); knownMode(mode)) {
        example.schedule = mode;
    }
    if (const QString time = schedule.value(QStringLiteral("time")).toString();
        QTime::fromString(time, QStringLiteral("HH:mm")).isValid()) {
        example.time = time;
    }
    for (const QJsonValue day : schedule.value(QStringLiteral("days")).toArray()) {
        const int number = day.toInt();
        if (number >= 1 && number <= kDaysInWeek && !example.days.contains(number)) {
            example.days.append(number);
        }
    }
    std::sort(example.days.begin(), example.days.end());
    for (TaskParamSpec& spec : example.params) {
        spec.label = shownLabel(spec.label);
    }
    const auto known =
        std::ranges::find_if(kExamples, [&name](const Example& each) { return name == QLatin1StringView(each.id); });
    if (known != kExamples.end()) {
        example.name = translated(known->name);
        example.description = translated(known->description);
        example.icon = QString::fromLatin1(known->icon);
    } else {
        example.icon = QStringLiteral("bot");
    }
    return example;
}

std::size_t exampleRank(const QString& id)
{
    const QString folder = id.section(u'/', 1);
    const auto known =
        std::ranges::find_if(kExamples, [&folder](const Example& each) { return folder == QLatin1StringView(each.id); });
    return static_cast<std::size_t>(std::distance(kExamples.begin(), known));
}

bool tooLargeListing(const ext::ArchiveListing& listing)
{
    return std::ranges::any_of(listing.problems, [](const ext::Diagnostic& problem) {
        return problem.code == ext::Code::ArchiveTooLarge || problem.code == ext::Code::ArchiveEntryTooLarge ||
               problem.code == ext::Code::ArchiveTooManyEntries;
    });
}

const ext::Diagnostic* firstNamedFile(const std::vector<ext::Diagnostic>& problems)
{
    const auto named = std::ranges::find_if(problems, [](const ext::Diagnostic& problem) {
        return !problem.path.empty() && problem.path != "$";
    });
    return named != problems.end() ? &*named : nullptr;
}

const char* taskJsonProblem(const QByteArray& bytes, QJsonObject& settings)
{
    QJsonParseError parse{};
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError) {
        return "task.import-json";
    }
    if (!document.isObject()) {
        return "task.import-not-task-json";
    }
    settings = document.object();
    if (settings.value(QStringLiteral("format")).toString() != u"gamescrcpy.task") {
        return "task.import-not-task-json";
    }
    const QJsonValue version = settings.value(QStringLiteral("version"));
    if (version.isDouble() && version.toInt() > 1) {
        return "task.import-newer";
    }
    return nullptr;
}

const char* folderTaskJson(const std::filesystem::path& folder, QJsonObject& settings)
{
    std::string contents;
    const std::error_code error = platform::readFile(folder / "task.json", kMostTaskBytes, contents);
    if (error) {
        if (platform::fileMissing(error)) {
            return "task.import-not-a-task";
        }
        return error == std::errc::file_too_large ? "task.import-too-large" : "task.import-unreadable-json";
    }
    return taskJsonProblem(QByteArray(contents.data(), static_cast<qsizetype>(contents.size())), settings);
}

bool runsSomething(const std::filesystem::path& folder)
{
    std::error_code error;
    return std::filesystem::is_regular_file(folder / "task.ts", error) ||
           std::filesystem::is_regular_file(folder / "task.gsbp", error);
}

std::vector<std::filesystem::path> taskFoldersIn(const std::filesystem::path& root)
{
    std::vector<std::filesystem::path> found;
    std::error_code error;
    const auto holdsTask = [](const std::filesystem::path& folder) {
        std::error_code kind;
        return std::filesystem::is_regular_file(folder / "task.json", kind) && !kind;
    };
    if (holdsTask(root)) {
        found.push_back(root);
        return found;
    }
    for (auto at = std::filesystem::recursive_directory_iterator(root, error);
         !error && at != std::filesystem::recursive_directory_iterator(); at.increment(error)) {
        std::error_code kind;
        if (!at->is_directory(kind) || kind) {
            continue;
        }
        if (at->path().filename().wstring().starts_with(L'.')) {
            at.disable_recursion_pending();
            continue;
        }
        if (!holdsTask(at->path())) {
            continue;
        }
        found.push_back(at->path());
        at.disable_recursion_pending();
    }
    std::ranges::sort(found);
    return found;
}

const std::vector<std::string>& notCopied()
{
    static const std::vector<std::string> names{"node_modules"};
    return names;
}

}

bool isExampleAboutText(const QString& text)
{
    const std::string source = text.toStdString();
    return std::ranges::any_of(kExampleAboutTexts, [&source](const char* each) { return source == each; });
}

std::vector<TaskParamSpec> taskParamsIn(const QString& code)
{
    return declaredIn(code, QStringLiteral("params"), QStringLiteral("param"),
                      {QStringLiteral("number"), QStringLiteral("text"), QStringLiteral("toggle")});
}

QVariant variantOf(const nlohmann::json& value, const QString& kind)
{
    if (kind == u"toggle") {
        return value.is_boolean() ? value.get<bool>() : false;
    }
    if (kind == u"number") {
        return value.is_number() ? value.get<double>() : 0.0;
    }
    return value.is_string() ? QString::fromStdString(value.get<std::string>()) : QString();
}

std::vector<TaskParamSpec> blueprintParamsIn(std::string_view json)
{
    std::vector<TaskParamSpec> params;
    const bp::ReadResult read = bp::readAsset(json);
    if (!read.asset) {
        return params;
    }
    for (const bp::Variable& variable : read.asset->variables) {
        if (!variable.editable) {
            continue;
        }
        const QString type = QString::fromStdString(variable.type);
        const QString kind = type == u"bool"      ? QStringLiteral("toggle")
                             : type == u"int" || type == u"float" || type == u"duration"
                                 ? QStringLiteral("number")
                                 : QStringLiteral("text");
        QString label = QString::fromStdString(variable.name);
        std::optional<double> min;
        std::optional<double> max;
        if (variable.extra.is_object()) {
            const auto shown = variable.extra.find("label");
            if (shown != variable.extra.end() && shown->is_string()) {
                label = QString::fromStdString(shown->get<std::string>());
            }
            const auto low = variable.extra.find("min");
            if (low != variable.extra.end() && low->is_number()) {
                min = low->get<double>();
            }
            const auto high = variable.extra.find("max");
            if (high != variable.extra.end() && high->is_number()) {
                max = high->get<double>();
            }
        }
        params.push_back({.name = QString::fromStdString(variable.name),
                          .kind = kind,
                          .value = variantOf(variable.defaultValue, kind),
                          .label = label,
                          .min = min,
                          .max = max});
    }
    return params;
}

bool hasSchedule(const TaskEntry& entry) noexcept
{
    return entry.schedule == u"daily" || entry.schedule == u"weekly" || entry.schedule == u"once";
}

QDateTime lastDueTime(const TaskEntry& entry, const QDateTime& now)
{
    const QTime time = QTime::fromString(entry.time, QStringLiteral("HH:mm"));
    if (!hasSchedule(entry) || !time.isValid() || !now.isValid()) {
        return {};
    }
    for (int back = 0; back <= kDaysInWeek; ++back) {
        const QDate day = now.date().addDays(-back);
        if (entry.schedule == u"weekly" && !entry.days.contains(day.dayOfWeek())) {
            continue;
        }
        const QDateTime at(day, time, now.timeZone());
        if (at.isValid() && at <= now) {
            return at;
        }
    }
    return {};
}

namespace {

bool scheduledOn(const TaskEntry& entry, const QDate& day)
{
    return entry.schedule != u"weekly" || entry.days.contains(day.dayOfWeek());
}

}

QDateTime nextDueTime(const TaskEntry& entry, const QDateTime& now)
{
    const QTime time = QTime::fromString(entry.time, QStringLiteral("HH:mm"));
    if (!hasSchedule(entry) || !time.isValid() || !now.isValid()) {
        return {};
    }
    if (entry.schedule == u"once" && !entry.lastScheduled.isEmpty()) {
        return {};
    }
    for (int ahead = 0; ahead <= kDaysInWeek; ++ahead) {
        const QDate day = now.date().addDays(ahead);
        if (!scheduledOn(entry, day) || entry.lastScheduled == day.toString(Qt::ISODate)) {
            continue;
        }
        const QDateTime at(day, time, now.timeZone());
        if (!at.isValid()) {
            return {};
        }
        if (at > now) {
            return at;
        }
        if (at.msecsTo(now) <= kScheduleWindowMs) {
            return now;
        }
    }
    return {};
}

ScheduleCheck checkSchedule(const TaskEntry& entry, const QDateTime& previous, const QDateTime& now)
{
    if (entry.schedule == u"once" && !entry.lastScheduled.isEmpty()) {
        return {};
    }
    const QDateTime at = lastDueTime(entry, now);
    if (!at.isValid() || entry.lastScheduled == at.date().toString(Qt::ISODate)) {
        return {};
    }
    if (at.msecsTo(now) <= kScheduleWindowMs) {
        return {.verdict = ScheduleVerdict::Due, .at = at};
    }
    if (previous.isValid() && at > previous) {
        return {.verdict = ScheduleVerdict::Missed, .at = at};
    }
    return {};
}

ScreenPlan screenPlanFor(bool scheduledRun, bool connectedForRun) noexcept
{
    return {.wake = scheduledRun, .sleepAfter = scheduledRun && connectedForRun};
}

bool sleepsWhenDone(bool woke, int otherRunsOnPhone) noexcept
{
    return woke && otherRunsOnPhone == 0;
}

QString taskEntryClashText()
{
    return QCoreApplication::translate(
        "TaskLibrary", "This task has both task.gsbp and task.ts. Choose one of them as its entry in the task settings.");
}

QString taskEntryMessage(const TaskEntry& entry)
{
    if (!entry.entry.isEmpty()) {
        return {};
    }
    if (entry.entries.size() > 1) {
        return taskEntryClashText();
    }
    return QCoreApplication::translate("TaskLibrary", "This task has no task.gsbp or task.ts to run");
}

TaskLibrary::TaskLibrary(std::filesystem::path directory, QObject* parent)
    : QObject(parent), m_directory(std::move(directory))
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
    std::error_code ignored;
    std::filesystem::create_directories(m_directory, ignored);
    std::vector<std::filesystem::path> leftovers;
    for (std::filesystem::directory_iterator it(m_directory, ignored);
         !ignored && it != std::filesystem::directory_iterator(); it.increment(ignored)) {
        std::error_code kind;
        if (it->is_directory(kind) && it->path().filename().wstring().starts_with(L".import-")) {
            leftovers.push_back(it->path());
        }
    }
    for (const std::filesystem::path& leftover : leftovers) {
        std::error_code removed;
        std::filesystem::remove_all(leftover, removed);
    }
    m_settle.setInterval(kSettleMs);
    m_settle.setSingleShot(true); // source-rule-allow R9: a debounce; editors write a file in several steps
    connect(&m_settle, &QTimer::timeout, this, &TaskLibrary::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_settle.start(); });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_settle.start(); });
    reload();
}

TaskLibrary::~TaskLibrary()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

TaskLibrary* TaskLibrary::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

TaskLibrary* TaskLibrary::instance() noexcept
{
    return s_instance;
}

const TaskEntry* TaskLibrary::find(const QString& id) const
{
    const auto found = std::ranges::find(m_entries, id, &TaskEntry::id);
    return found != m_entries.end() ? &*found : nullptr;
}

QString TaskLibrary::entryIn(const QString& folder)
{
    const QStringList present = entriesIn(folder);
    const QString named = namedEntry(folder);
    if (present.contains(named)) {
        return named;
    }
    return present.size() == 1 ? present.front() : QString();
}

QStringList TaskLibrary::entriesIn(const QString& folder)
{
    QStringList present;
    for (const QString& name : {blueprintEntryName(), entryName()}) {
        if (QFileInfo(QDir(folder).filePath(name)).isFile()) {
            present.append(name);
        }
    }
    return present;
}

QString TaskLibrary::namedEntry(const QString& folder)
{
    const QJsonObject object =
        QJsonDocument::fromJson(readText(toPath(folder) / "task.json").text.toUtf8()).object();
    const QString named = object.value(QStringLiteral("entry")).toString();
    if (named != entryName() && named != blueprintEntryName()) {
        return {};
    }
    if (!QFileInfo(QDir(folder).filePath(named)).isFile()) {
        return {};
    }
    return named;
}

TaskEntry* TaskLibrary::entryOf(const QString& id)
{
    const auto found = std::ranges::find(m_entries, id, &TaskEntry::id);
    return found != m_entries.end() && !found->readOnly ? &*found : nullptr;
}

QString TaskLibrary::paramsJson(const QString& id) const
{
    const TaskEntry* entry = find(id);
    if (entry == nullptr) {
        return QStringLiteral("{}");
    }
    QJsonObject object;
    for (const TaskParamSpec& spec : entry->params) {
        object.insert(spec.name, QJsonValue::fromVariant(chosenValue(spec, entry->values)));
    }
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QString TaskLibrary::add(const QString& name, const QString& kind)
{
    const QString title = name.trimmed().isEmpty() ? tr("New task") : name.trimmed();
    const QString base = idFor(title);
    QString id = base;
    std::error_code error;
    for (int copy = 2; std::filesystem::exists(m_directory / toPath(id), error); ++copy) {
        id = base + u'-' + QString::number(copy);
    }
    const std::filesystem::path folder = m_directory / toPath(id);
    if (!std::filesystem::create_directories(folder, error) || error) {
        return {};
    }
    TaskEntry entry{.id = id, .name = title, .folder = pathText(folder)};
    const bool blueprint = kind == u"blueprint";
    entry.blueprint = blueprint;
    entry.entry = blueprint ? blueprintEntryName() : entryName();
    const QString starter =
        blueprint ? blueprintStarter(gs::bp::AssetKind::Task, pathText(folder), blueprintEntryName())
                  : starterTask(tr("Rounds"));
    if (platform::writeFileAtomically(folder / toPath(blueprint ? blueprintEntryName() : entryName()),
                                      starter.toStdString()) ||
        (!blueprint && platform::writeFileAtomically(folder / "tsconfig.json", script::profileTsconfig())) ||
        !write(entry)) {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
        return {};
    }
    emit taskCreated(id);
    reload();
    return id;
}

QString TaskLibrary::addWithCode(const QString& name, const QString& code, const QString& declarations)
{
    const QString title = freeNameIn(m_entries, name.trimmed().isEmpty() ? tr("New task") : name.trimmed());
    const QString base = idFor(title);
    QString id = base;
    std::error_code error;
    for (int copy = 2; std::filesystem::exists(m_directory / toPath(id), error); ++copy) {
        id = base + u'-' + QString::number(copy);
    }
    const std::filesystem::path folder = m_directory / toPath(id);
    if (!std::filesystem::create_directories(folder, error) || error) {
        return {};
    }
    TaskEntry entry{.id = id, .name = title, .folder = pathText(folder)};
    entry.entry = entryName();
    if (platform::writeFileAtomically(folder / "task.ts", code.toStdString()) ||
        platform::writeFileAtomically(folder / "tsconfig.json", script::profileTsconfig()) ||
        (!declarations.isEmpty() &&
         platform::writeFileAtomically(folder / "profile.d.ts", declarations.toStdString())) ||
        !write(entry)) {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
        return {};
    }
    emit taskCreated(id);
    reload();
    return id;
}

bool TaskLibrary::remove(const QString& id)
{
    const TaskEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly) {
        return false;
    }
    const QString folder = entry->folder;
    if (m_keep) {
        if (!m_keep(folder, entry->name, QString()).isEmpty()) {
            return false;
        }
    } else if (!QFile::moveToTrash(folder)) {
        return false;
    }
    emit taskRemoved(id);
    reload();
    return true;
}

void TaskLibrary::setKeep(Keep keep)
{
    m_keep = std::move(keep);
}

bool TaskLibrary::rename(const QString& id, const QString& name)
{
    TaskEntry* entry = entryOf(id);
    const QString title = name.trimmed();
    if (entry == nullptr || title.isEmpty() || title == entry->name) {
        return false;
    }
    entry->name = title;
    return write(*entry);
}

bool TaskLibrary::setPhones(const QString& id, const QStringList& serials)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr) {
        return false;
    }
    entry->phones = serials;
    entry->phones.removeDuplicates();
    return write(*entry);
}

QStringList TaskLibrary::phonesToRun(const QStringList& ticked, const QStringList& mirroring) const
{
    QStringList running;
    for (const QString& serial : ticked) {
        if (!serial.isEmpty() && mirroring.contains(serial) && !running.contains(serial)) {
            running.append(serial);
        }
    }
    if (running.isEmpty() && ticked.isEmpty() && mirroring.size() == 1 && !mirroring.front().isEmpty()) {
        running.append(mirroring.front());
    }
    return running;
}

bool TaskLibrary::setSchedule(const QString& id, const QString& mode, const QString& time)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr || !knownMode(mode) || !QTime::fromString(time, QStringLiteral("HH:mm")).isValid()) {
        return false;
    }
    if (entry->schedule != mode || entry->time != time) {
        entry->lastScheduled.clear();
    }
    if (mode == u"weekly" && entry->days.isEmpty()) {
        entry->days = {QDate::currentDate().dayOfWeek()};
    }
    entry->schedule = mode;
    entry->time = time;
    return write(*entry);
}

bool TaskLibrary::setDays(const QString& id, const QList<int>& days)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr || days.isEmpty() ||
        std::any_of(days.cbegin(), days.cend(), [](int day) { return day < 1 || day > kDaysInWeek; })) {
        return false;
    }
    QList<int> chosen = days;
    std::sort(chosen.begin(), chosen.end());
    chosen.erase(std::unique(chosen.begin(), chosen.end()), chosen.end());
    if (chosen == entry->days) {
        return true;
    }
    entry->days = chosen;
    return write(*entry);
}

bool TaskLibrary::setEntry(const QString& id, const QString& name)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr || (name != entryName() && name != blueprintEntryName())) {
        return false;
    }
    if (!QFileInfo(QDir(entry->folder).filePath(name)).isFile()) {
        return false;
    }
    if (entry->entry != name) {
        const std::filesystem::path folder = toPath(entry->folder);
        const TaskText code = readText(folder / toPath(entryName()));
        const TaskText blueprint = readText(folder / toPath(blueprintEntryName()));
        entry->entry = name;
        entry->entryClash = false;
        entry->blueprint = name == blueprintEntryName();
        entry->params = entry->blueprint ? blueprintParamsIn(blueprint.text.toStdString()) : taskParamsIn(code.text);
    } else {
        return true;
    }
    return write(*entry);
}

QString TaskLibrary::entryClashText() const
{
    return gs::app::taskEntryClashText();
}

bool TaskLibrary::setValue(const QString& id, const QString& name, const QVariant& value)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr) {
        return false;
    }
    const auto spec = std::ranges::find(entry->params, name, &TaskParamSpec::name);
    if (spec == entry->params.end()) {
        return false;
    }
    QVariantMap values = entry->values;
    values.insert(name, value);
    entry->values.insert(name, chosenValue(*spec, values));
    return write(*entry);
}

bool TaskLibrary::setOption(const QString& id, const QString& key, const QVariant& value)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr) {
        return false;
    }
    if (key == u"onError" && (value.toString() == u"stop" || value.toString() == u"retry")) {
        entry->onError = value.toString();
    } else if (key == u"wake") {
        entry->wake = value.toBool();
    } else if (key == u"sleepAfter") {
        entry->sleepAfter = value.toBool();
    } else {
        return false;
    }
    return write(*entry);
}

bool TaskLibrary::setProfile(const QString& id, const QString& profileId)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr || entry->profile == profileId) {
        return entry != nullptr;
    }
    entry->profile = profileId;
    return write(*entry);
}

QVariantList TaskLibrary::history() const
{
    return QJsonDocument::fromJson(readText(m_directory.parent_path() / "task-history.json").text.toUtf8())
        .array()
        .toVariantList();
}

void TaskLibrary::saveHistory(const QVariantList& history) const
{
    const std::string bytes = QJsonDocument(QJsonArray::fromVariantList(history)).toJson(QJsonDocument::Compact).toStdString();
    static_cast<void>(platform::writeFileAtomically(m_directory.parent_path() / "task-history.json", bytes));
}

void TaskLibrary::setExtensionTasks(std::vector<ExtensionTask> tasks)
{
    if (tasks == m_extensionTasks) {
        return;
    }
    m_extensionTasks = std::move(tasks);
    reload();
}

void TaskLibrary::setProfileLibrary(ProfileLibrary* library)
{
    m_profiles = library;
}

QString TaskLibrary::copyToMine(const QString& id)
{
    const TaskEntry* source = find(id);
    if (source == nullptr || !source->readOnly) {
        return {};
    }
    const QString base = idFor(source->name);
    QString target = base;
    std::error_code error;
    for (int copy = 2; std::filesystem::exists(m_directory / toPath(target), error); ++copy) {
        target = base + u'-' + QString::number(copy);
    }
    const std::filesystem::path folder = m_directory / toPath(target);
    std::filesystem::copy(toPath(source->folder), folder, std::filesystem::copy_options::recursive, error);
    TaskEntry entry{.id = target, .name = source->name, .folder = pathText(folder)};
    entry.onError = source->onError;
    entry.wake = source->wake;
    entry.sleepAfter = source->sleepAfter;
    entry.values = source->values;
    entry.entry = entryIn(pathText(folder));
    if (error || !write(entry)) {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
        return {};
    }
    emit taskCreated(target);
    reload();
    return target;
}

bool TaskLibrary::exportPackage(const QString& id, const QString& fileOrUrl) const
{
    const TaskEntry* entry = find(id);
    const std::optional<std::filesystem::path> target = exportTarget(fileOrUrl);
    if (entry == nullptr || entry->readOnly || !target) {
        return false;
    }
    const ExportedTask task{.id = entry->id,
                            .name = entry->name,
                            .folder = toPath(entry->folder),
                            .entry = entry->entry,
                            .values = entry->values,
                            .onError = entry->onError,
                            .wake = entry->wake,
                            .sleepAfter = entry->sleepAfter};
    return exportTaskPackage(task, *target);
}

QVariantMap TaskLibrary::failedImport(const char* code, const QStringList& arguments) const
{
    const ProblemText::Message message = ProblemText::of(code, arguments);
    return {{QStringLiteral("ok"), false},
            {QStringLiteral("problem"), message.summary},
            {QStringLiteral("code"), message.code}};
}

QString TaskLibrary::freeIdIn(const QString& base) const
{
    const QString stem = base.isEmpty() ? QStringLiteral("task") : base;
    std::error_code error;
    for (int copy = 1;; ++copy) {
        const QString id = copy == 1 ? stem : stem + u'-' + QString::number(copy);
        const bool taken = std::filesystem::exists(m_directory / toPath(id), error);
        if (error) {
            return {};
        }
        if (!taken) {
            return id;
        }
    }
}

QString TaskLibrary::freeName(const QString& wanted) const
{
    const QString base = wanted.trimmed().isEmpty() ? tr("New task") : wanted.trimmed();
    const auto taken = [this](const QString& candidate) {
        return std::ranges::any_of(m_entries, [&candidate](const TaskEntry& entry) {
            return QString::compare(entry.name, candidate, Qt::CaseInsensitive) == 0;
        });
    };
    QString name = base;
    for (int copy = 2; taken(name); ++copy) {
        name = base + QStringLiteral(" (%1)").arg(copy);
    }
    return name;
}

QString TaskLibrary::takeIn(const QString& id, const QString& title, const QJsonObject& settings,
                            const std::filesystem::path& staged)
{
    const std::filesystem::path folder = m_directory / toPath(id);
    std::error_code error;
    std::filesystem::rename(staged, folder, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove_all(staged, ignored);
        return {};
    }
    const auto discard = [&folder] {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
    };
    QJsonObject written = settings;
    written.insert(QStringLiteral("name"), title);
    written.insert(QStringLiteral("format"), QStringLiteral("gamescrcpy.task"));
    if (!written.contains(QStringLiteral("version"))) {
        written.insert(QStringLiteral("version"), 1);
    }
    written.remove(QStringLiteral("phones"));
    written.remove(QStringLiteral("lastScheduled"));
    written.remove(QStringLiteral("example"));
    const QStringList present = entriesIn(pathText(folder));
    const QString named = written.value(QStringLiteral("entry")).toString();
    if (present.contains(named)) {
        written.insert(QStringLiteral("entry"), named);
    } else if (present.size() == 1) {
        written.insert(QStringLiteral("entry"), present.front());
    } else {
        written.remove(QStringLiteral("entry"));
    }
    if (platform::writeFileAtomically(folder / "task.json",
                                      QJsonDocument(written).toJson(QJsonDocument::Indented).toStdString())) {
        discard();
        return {};
    }
    std::error_code kind;
    if (entryIn(pathText(folder)) == entryName() &&
        std::filesystem::status(folder / "tsconfig.json", kind).type() == std::filesystem::file_type::not_found &&
        platform::writeFileAtomically(folder / "tsconfig.json", script::profileTsconfig())) {
        discard();
        return {};
    }
    emit taskCreated(id);
    reload();
    return id;
}

TaskLibrary::ImportAttempt TaskLibrary::importFrom(const QString& source, const QJsonObject& settings,
                                                   const QString& title)
{
    const std::filesystem::path from = toPath(source);
    const ext::ArchiveListing listing = ext::inspectDirectory(from, {}, notCopied());
    if (!listing.ok()) {
        if (tooLargeListing(listing)) {
            return ImportAttempt{.id = {}, .problem = "task.import-too-large"};
        }
        const ext::Diagnostic* named = firstNamedFile(listing.problems);
        QString detail = named != nullptr ? QString::fromStdString(named->path) : QString();
        if (detail.isEmpty() && !listing.problems.empty()) {
            detail = QString::fromStdString(listing.problems.front().detail);
        }
        if (detail.isEmpty()) {
            detail = QString::fromStdWString(from.filename().wstring());
        }
        return ImportAttempt{.id = {}, .problem = "task.import-unreadable-files", .detail = detail};
    }
    const QString id = freeIdIn(idFor(title));
    if (id.isEmpty()) {
        return ImportAttempt{.id = {}, .problem = "task.import-failed"};
    }
    const std::filesystem::path staging = m_directory / toPath(QStringLiteral(".import-") + id);
    std::error_code error;
    std::filesystem::remove_all(staging, error);
    for (const ext::ArchiveEntry& file : listing.files) {
        const std::filesystem::path relative = toPath(QString::fromStdString(file.path));
        std::filesystem::create_directories((staging / relative).parent_path(), error);
        if (!error) {
            std::filesystem::copy_file(from / relative, staging / relative, error);
        }
        if (error) {
            std::error_code ignored;
            std::filesystem::remove_all(staging, ignored);
            return ImportAttempt{.id = {},
                                 .problem = "task.import-unreadable-files",
                                 .detail = QString::fromStdString(file.path)};
        }
    }
    const QString made = takeIn(id, title, settings, staging);
    if (made.isEmpty()) {
        std::error_code ignored;
        std::filesystem::remove_all(staging, ignored);
        return ImportAttempt{.id = {}, .problem = "task.import-failed"};
    }
    return ImportAttempt{.id = made};
}

QVariantMap TaskLibrary::importTask(const QString& fileOrUrl)
{
    if (fileOrUrl.isEmpty() || fileOrUrl.contains(QChar::Null)) {
        return failedImport("task.import-unreadable");
    }
    const QUrl url(fileOrUrl);
    const QString local = url.isLocalFile() ? url.toLocalFile() : fileOrUrl;
    if (local.isEmpty() || local.contains(QChar::Null)) {
        return failedImport("task.import-unreadable");
    }
    const QFileInfo info(local);
    if (!info.exists()) {
        return failedImport("task.import-unreadable");
    }
    const QString stem = info.isDir() ? info.fileName() : info.completeBaseName();
    std::optional<QTemporaryDir> unpacked;
    if (!info.isDir()) {
        const ext::ArchiveListing listing = ext::inspectArchive(toPath(local));
        if (!listing.ok()) {
            return failedImport(tooLargeListing(listing) ? "task.import-too-large" : "task.import-unsupported");
        }
        unpacked.emplace();
        if (!unpacked->isValid() ||
            !ext::extractArchive(toPath(local), toPath(unpacked->path())).empty()) {
            return failedImport("task.import-unsupported");
        }
    }
    const std::filesystem::path root = unpacked ? toPath(unpacked->path()) : toPath(local);
    const std::vector<std::filesystem::path> found = taskFoldersIn(root);
    if (found.empty()) {
        return failedImport("task.import-not-a-task");
    }
    if (found.size() > 1) {
        return failedImport("task.import-many-tasks");
    }
    const std::filesystem::path source = found.front();
    QJsonObject settings;
    if (const char* problem = folderTaskJson(source, settings)) {
        return failedImport(problem);
    }
    if (!runsSomething(source)) {
        return failedImport("task.import-no-logic");
    }
    const QString title = freeName(settings.value(QStringLiteral("name")).toString(stem));
    const ImportAttempt attempt = importFrom(pathText(source), settings, title);
    if (attempt.id.isEmpty()) {
        return failedImport(attempt.problem, attempt.detail.isEmpty() ? QStringList{} : QStringList{attempt.detail});
    }
    QVariantMap result{{QStringLiteral("ok"), true},
                       {QStringLiteral("id"), attempt.id},
                       {QStringLiteral("name"), title}};
    QStringList warnings;
    QStringList warningCodes;
    const TaskEntry* imported = find(attempt.id);
    if (imported != nullptr && imported->entryClash) {
        const ProblemText::Message message = ProblemText::of("GS-CHECK-010");
        warnings.append(message.summary);
        warningCodes.append(message.code);
    }
    const QString profile = settings.value(QStringLiteral("profile")).toString();
    if (!profile.isEmpty()) {
        Q_ASSERT(m_profiles != nullptr);
        if (m_profiles == nullptr || m_profiles->profile(profile) == nullptr) {
            const ProblemText::Message message = ProblemText::of("task.import-profile-missing", {profile});
            warnings.append(message.summary);
            warningCodes.append(message.code);
        }
    }
    if (!warnings.isEmpty()) {
        result.insert(QStringLiteral("warning"), warnings.join(u'\n'));
        result.insert(QStringLiteral("warningCode"), warningCodes.front());
        result.insert(QStringLiteral("warningCodes"), warningCodes);
    }
    return result;
}

QString TaskLibrary::reveal(const QString& id) const
{
    const TaskEntry* entry = find(id);
    if (entry == nullptr) {
        return tr("The task no longer exists");
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(entry->folder))) {
        return tr("The folder of %1 cannot be opened").arg(entry->name);
    }
    return {};
}

bool TaskLibrary::markScheduled(const QString& id, const QString& day)
{
    TaskEntry* entry = entryOf(id);
    if (entry == nullptr) {
        return false;
    }
    entry->lastScheduled = day;
    if (entry->schedule == u"once") {
        entry->schedule = QStringLiteral("manual");
    }
    return write(*entry);
}

bool TaskLibrary::write(const TaskEntry& entry)
{
    QJsonObject schedule{{QStringLiteral("mode"), entry.schedule}, {QStringLiteral("time"), entry.time}};
    if (entry.schedule == u"weekly" && !entry.days.isEmpty()) {
        QJsonArray days;
        for (const int day : entry.days) {
            days.append(day);
        }
        schedule.insert(QStringLiteral("days"), days);
    }
    QJsonObject object{
        {QStringLiteral("format"), QStringLiteral("gamescrcpy.task")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("name"), entry.name},
        {QStringLiteral("phones"), QJsonArray::fromStringList(entry.phones)},
        {QStringLiteral("schedule"), schedule},
        {QStringLiteral("onError"), entry.onError},
        {QStringLiteral("wake"), entry.wake},
        {QStringLiteral("sleepAfter"), entry.sleepAfter},
        {QStringLiteral("values"), QJsonObject::fromVariantMap(entry.values)},
    };
    if (!entry.lastScheduled.isEmpty()) {
        object.insert(QStringLiteral("lastScheduled"), entry.lastScheduled);
    }
    if (!entry.example.isEmpty()) {
        object.insert(QStringLiteral("example"), entry.example);
    }
    if (!entry.profile.isEmpty()) {
        object.insert(QStringLiteral("profile"), entry.profile);
    }
    if (!entry.entry.isEmpty()) {
        object.insert(QStringLiteral("entry"), entry.entry);
    }
    const std::string bytes = QJsonDocument(object).toJson(QJsonDocument::Indented).toStdString();
    if (platform::writeFileAtomically(toPath(entry.folder) / "task.json", bytes)) {
        return false;
    }
    refreshList();
    return true;
}

void TaskLibrary::reload()
{
    std::vector<TaskEntry> entries;
    QString unreadable;
    std::error_code error;
    for (std::filesystem::directory_iterator it(m_directory, error);
         !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
        std::error_code kind;
        if (!it->is_directory(kind)) {
            continue;
        }
        if (it->path().filename().wstring().starts_with(L'.')) {
            continue;
        }
        const std::filesystem::path folder = it->path();
        const TaskText code = readText(folder / "task.ts");
        const TaskText blueprint = readText(folder / "task.gsbp");
        if (code.text.isEmpty() && blueprint.text.isEmpty() &&
            !std::filesystem::exists(folder / "task.json", kind)) {
            continue;
        }
        TaskEntry entry{.id = QString::fromStdWString(folder.filename().wstring()), .folder = pathText(folder)};
        const TaskText taskJson = readText(folder / "task.json");
        const QJsonObject object = QJsonDocument::fromJson(taskJson.text.toUtf8()).object();
        entry.name = object.value(QStringLiteral("name")).toString(entry.id);
        if ((!code.readable || !blueprint.readable || !taskJson.readable) && unreadable.isEmpty()) {
            unreadable = tr("The files of %1 cannot be read, so the task may not run what it shows")
                             .arg(entry.name);
        }
        for (const QJsonValue phone : object.value(QStringLiteral("phones")).toArray()) {
            entry.phones.append(phone.toString());
        }
        const QJsonObject schedule = object.value(QStringLiteral("schedule")).toObject();
        entry.schedule = schedule.value(QStringLiteral("mode")).toString(entry.schedule);
        entry.time = schedule.value(QStringLiteral("time")).toString(entry.time);
        for (const QJsonValue day : schedule.value(QStringLiteral("days")).toArray()) {
            const int number = day.toInt();
            if (number >= 1 && number <= kDaysInWeek && !entry.days.contains(number)) {
                entry.days.append(number);
            }
        }
        std::sort(entry.days.begin(), entry.days.end());
        entry.onError = object.value(QStringLiteral("onError")).toString(entry.onError);
        entry.wake = object.value(QStringLiteral("wake")).toBool();
        entry.sleepAfter = object.value(QStringLiteral("sleepAfter")).toBool();
        entry.values = object.value(QStringLiteral("values")).toObject().toVariantMap();
        entry.lastScheduled = object.value(QStringLiteral("lastScheduled")).toString();
        entry.example = object.value(QStringLiteral("example")).toString();
        entry.profile = object.value(QStringLiteral("profile")).toString();
        entry.entries = entriesIn(entry.folder);
        entry.entry = entryIn(entry.folder);
        entry.entryClash = entry.entries.size() > 1 && entry.entry.isEmpty();
        entry.blueprint =
            entry.entry.isEmpty() ? !blueprint.text.isEmpty() : entry.entry == blueprintEntryName();
        entry.params = entry.blueprint ? blueprintParamsIn(blueprint.text.toStdString()) : taskParamsIn(code.text);
        entries.push_back(std::move(entry));
    }
    std::ranges::sort(entries, [](const TaskEntry& left, const TaskEntry& right) {
        return QString::localeAwareCompare(left.name, right.name) < 0;
    });
    std::vector<TaskEntry> contributed;
    for (const ExtensionTask& task : m_extensionTasks) {
        const TaskText code = readText(task.folder / "task.ts");
        const TaskText blueprint = readText(task.folder / "task.gsbp");
        if (code.text.isEmpty() && blueprint.text.isEmpty()) {
            continue;
        }
        const QJsonObject object =
            QJsonDocument::fromJson(readText(task.folder / "task.json").text.toUtf8()).object();
        TaskEntry entry{.id = task.id,
                        .name = object.value(QStringLiteral("name")).toString(task.name),
                        .folder = pathText(task.folder)};
        entry.onError = object.value(QStringLiteral("onError")).toString(entry.onError);
        entry.wake = object.value(QStringLiteral("wake")).toBool();
        entry.sleepAfter = object.value(QStringLiteral("sleepAfter")).toBool();
        entry.values = object.value(QStringLiteral("values")).toObject().toVariantMap();
        entry.entries = entriesIn(entry.folder);
        entry.entry = entryIn(entry.folder);
        entry.entryClash = entry.entries.size() > 1 && entry.entry.isEmpty();
        entry.blueprint =
            entry.entry.isEmpty() ? !blueprint.text.isEmpty() : entry.entry == blueprintEntryName();
        entry.params = entry.blueprint ? blueprintParamsIn(blueprint.text.toStdString()) : taskParamsIn(code.text);
        entry.readOnly = true;
        entry.extensionId = task.extensionId;
        entry.extensionName = task.extensionName;
        contributed.push_back(std::move(entry));
    }
    std::ranges::sort(contributed, [](const TaskEntry& left, const TaskEntry& right) {
        return QString::localeAwareCompare(left.name, right.name) < 0;
    });
    std::ranges::move(contributed, std::back_inserter(entries));
    if (error) {
        setScanProblem(tr("The folder of tasks cannot be read: %1").arg(QString::fromStdString(error.message())));
        return;
    }
    setScanProblem(unreadable);
    m_entries = std::move(entries);
    refreshList();
    watch();
}

void TaskLibrary::retranslate()
{
    setExamplesFolder(m_examplesDirectory);
    reload();
}

void TaskLibrary::setScanProblem(QString text)
{
    if (m_scanProblem == text) {
        return;
    }
    m_scanProblem = std::move(text);
    emit scanProblemChanged();
}

void TaskLibrary::refreshList()
{
    QVariantList list;
    for (const TaskEntry& entry : m_entries) {
        QVariantList params;
        for (const TaskParamSpec& spec : entry.params) {
            QVariantMap param{{QStringLiteral("name"), spec.name},
                              {QStringLiteral("kind"), spec.kind},
                              {QStringLiteral("label"), spec.label.isEmpty() ? spec.name : shownLabel(spec.label)},
                              {QStringLiteral("value"), chosenValue(spec, entry.values)},
                              {QStringLiteral("fallback"), spec.value}};
            if (spec.min) {
                param.insert(QStringLiteral("min"), *spec.min);
            }
            if (spec.max) {
                param.insert(QStringLiteral("max"), *spec.max);
            }
            params.append(param);
        }
        QVariantList days;
        for (const int day : entry.days) {
            days.append(day);
        }
        const TaskExample* origin = entry.example.isEmpty() ? nullptr : findExample(entry.example);
        list.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                {QStringLiteral("name"), entry.name},
                                {QStringLiteral("folder"), entry.folder},
                                {QStringLiteral("phones"), entry.phones},
                                {QStringLiteral("schedule"), entry.schedule},
                                {QStringLiteral("time"), entry.time},
                                {QStringLiteral("days"), days},
                                {QStringLiteral("onError"), entry.onError},
                                {QStringLiteral("wake"), entry.wake},
                                {QStringLiteral("sleepAfter"), entry.sleepAfter},
                                {QStringLiteral("blueprint"), entry.blueprint},
                                {QStringLiteral("entry"), entry.entry},
                                {QStringLiteral("entries"), entry.entries},
                                {QStringLiteral("entryClash"), entry.entryClash},
                                {QStringLiteral("params"), params},
                                {QStringLiteral("readOnly"), entry.readOnly},
                                {QStringLiteral("extension"), entry.extensionName},
                                {QStringLiteral("profile"), entry.profile},
                                {QStringLiteral("exampleNote"), origin != nullptr ? origin->description : QString()}});
    }
    if (list != m_list) {
        m_list = std::move(list);
        emit tasksChanged();
    }
}

void TaskLibrary::watch()
{
    const QStringList watched = m_watcher.files() + m_watcher.directories();
    if (!watched.isEmpty()) {
        m_watcher.removePaths(watched);
    }
    QStringList paths{pathText(m_directory)};
    for (const TaskEntry& entry : m_entries) {
        if (!entry.readOnly) {
            paths << entry.folder << entry.folder + QStringLiteral("/task.ts")
                  << entry.folder + QStringLiteral("/task.gsbp");
        }
    }
    paths.removeIf([](const QString& path) { return !QFile::exists(path); });
    if (!paths.isEmpty()) {
        m_watcher.addPaths(paths);
    }
}

const TaskExample* TaskLibrary::findExample(const QString& id) const
{
    const auto found = std::ranges::find(m_examples, id, &TaskExample::id);
    return found != m_examples.end() ? &*found : nullptr;
}

void TaskLibrary::setExamplesFolder(std::filesystem::path folder)
{
    m_examplesDirectory = std::move(folder);
    std::vector<std::filesystem::path> folders;
    std::error_code error;
    for (std::filesystem::directory_iterator it(m_examplesDirectory, error), end; !error && it != end;
         it.increment(error)) {
        std::error_code kind;
        if (it->is_directory(kind)) {
            folders.push_back(it->path());
        }
    }
    std::ranges::sort(folders);
    std::vector<TaskExample> shelf;
    for (const std::filesystem::path& each : folders) {
        if (std::optional<TaskExample> example = exampleIn(each)) {
            shelf.push_back(std::move(*example));
        }
    }
    std::ranges::stable_sort(shelf, {}, [](const TaskExample& example) { return exampleRank(example.id); });
    QVariantList list;
    for (const TaskExample& example : shelf) {
        QVariantList params;
        for (const TaskParamSpec& spec : example.params) {
            QVariantMap param{{QStringLiteral("name"), spec.name},
                              {QStringLiteral("kind"), spec.kind},
                              {QStringLiteral("label"), spec.label.isEmpty() ? spec.name : spec.label},
                              {QStringLiteral("value"), spec.value}};
            if (spec.min) {
                param.insert(QStringLiteral("min"), *spec.min);
            }
            if (spec.max) {
                param.insert(QStringLiteral("max"), *spec.max);
            }
            params.append(param);
        }
        QVariantList paramHints;
        for (const TaskExampleParam& hint : example.paramHints) {
            paramHints.append(QVariantMap{{QStringLiteral("name"), hint.name}, {QStringLiteral("hint"), hint.hint}});
        }
        list.append(QVariantMap{{QStringLiteral("id"), example.id},
                                {QStringLiteral("name"), example.name},
                                {QStringLiteral("description"), example.description},
                                {QStringLiteral("icon"), example.icon},
                                {QStringLiteral("schedule"), example.schedule},
                                {QStringLiteral("time"), example.time},
                                {QStringLiteral("steps"), example.steps},
                                {QStringLiteral("materials"), example.materials},
                                {QStringLiteral("paramHints"), paramHints},
                                {QStringLiteral("params"), params}});
    }
    m_examples = std::move(shelf);
    if (list != m_exampleList) {
        m_exampleList = std::move(list);
        emit examplesChanged();
    }
    refreshList();
}

QString TaskLibrary::copyExample(const QString& id)
{
    const TaskExample* example = findExample(id);
    if (example == nullptr) {
        return {};
    }
    const QString base = idFor(id.section(u'/', 1));
    QString target = base;
    std::error_code error;
    for (int copy = 2; std::filesystem::exists(m_directory / toPath(target), error); ++copy) {
        target = base + u'-' + QString::number(copy);
    }
    const std::filesystem::path folder = m_directory / toPath(target);
    std::filesystem::copy(toPath(example->folder), folder, std::filesystem::copy_options::recursive, error);
    TaskEntry entry{.id = target, .name = freeNameIn(m_entries, example->name), .folder = pathText(folder)};
    entry.schedule = example->schedule;
    entry.time = example->time;
    entry.days = example->days;
    entry.example = example->id;
    entry.entry = entryIn(pathText(folder));
    if (error || !write(entry)) {
        std::error_code ignored;
        std::filesystem::remove_all(folder, ignored);
        return {};
    }
    emit taskCreated(target);
    reload();
    return target;
}

}
