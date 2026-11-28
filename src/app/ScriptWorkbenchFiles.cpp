#include "ScriptWorkbenchFiles.h"

#include "BlueprintJson.h"
#include "BlueprintLabels.h"
#include "BlueprintModel.h"
#include "ComponentLibrary.h"
#include "ProblemText.h"
#include "QtConversions.h"
#include "ScriptWorkbenchConsole.h"

#include <gs/bp/Api.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>
#include <gs/bp/Folder.h>
#include <gs/bp/Starter.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QUrl>

#include <algorithm>
#include <array>
#include <filesystem>
#include <iterator>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

constexpr std::size_t kMostTreeEntries = 2000;
constexpr std::size_t kMostTaskJsonBytes = std::size_t{1} << 16;
constexpr std::size_t kMostBlueprintBytes = std::size_t{2} << 20;
constexpr qint64 kMostKeyFileBytes = qint64{1} << 22;
constexpr int kMostTreeDepth = 12;
constexpr qsizetype kMostWatchedFolders = 256;
constexpr std::string_view kBom = "\xEF\xBB\xBF";

constexpr auto kCodeSuffixes = std::to_array<std::u16string_view>({u"ts", u"mts", u"cts", u"js", u"mjs", u"cjs"});
constexpr auto kImageSuffixes = std::to_array<std::u16string_view>({u"png", u"jpg", u"jpeg", u"bmp", u"gif", u"webp"});
constexpr auto kTextSuffixes = std::to_array<std::u16string_view>({u"json", u"md", u"txt", u"csv", u"yml", u"yaml"});
constexpr auto kBlueprintSuffixes = std::to_array<std::u16string_view>({u"gsbp"});

template <std::size_t N>
bool listed(QStringView suffix, const std::array<std::u16string_view, N>& suffixes)
{
    return std::ranges::any_of(suffixes, [suffix](std::u16string_view candidate) {
        return suffix.compare(QStringView(candidate.data(), static_cast<qsizetype>(candidate.size())),
                              Qt::CaseInsensitive) == 0;
    });
}

QString translated(const char* text)
{
    return QCoreApplication::translate("ScriptWorkbenchFiles", text);
}

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

QFileInfoList entriesOf(const QString& directory)
{
    return QDir(directory).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                                         QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
}

void listInto(ScriptTree& tree, const QDir& root, const QString& relative, int depth, const QSet<QString>& collapsed)
{
    if (depth > kMostTreeDepth) {
        ++tree.deepFolders;
        return;
    }
    for (const QFileInfo& info : entriesOf(relative.isEmpty() ? root.path() : root.filePath(relative))) {
        const QString name = info.fileName();
        if (!shownInTree(name)) {
            continue;
        }
        if (tree.files.size() >= kMostTreeEntries) {
            ++tree.hiddenEntries;
            continue;
        }
        const QString path = relative.isEmpty() ? name : relative + u'/' + name;
        const bool folder = info.isDir();
        const bool open = folder && !collapsed.contains(path);
        tree.files.push_back({.path = path,
                              .name = name,
                              .depth = depth,
                              .folder = folder,
                              .open = open,
                              .kind = folder ? ScriptFileKind::Other : fileKindOf(path)});
        if (open) {
            listInto(tree, root, path, depth + 1, collapsed);
        }
    }
}

void foldersInto(QStringList& folders, const QString& directory, int depth)
{
    if (depth > kMostTreeDepth) {
        return;
    }
    for (const QFileInfo& info : entriesOf(directory)) {
        if (folders.size() >= kMostWatchedFolders) {
            return;
        }
        if (info.isDir() && shownInTree(info.fileName())) {
            folders.append(info.absoluteFilePath());
            foldersInto(folders, info.absoluteFilePath(), depth + 1);
        }
    }
}

bool plainIdentifier(const QString& name)
{
    const auto leading = [](QChar c) {
        return (c >= u'a' && c <= u'z') || (c >= u'A' && c <= u'Z') || c == u'_' || c == u'$';
    };
    return !name.isEmpty() && leading(name.front()) &&
           std::all_of(name.begin() + 1, name.end(), [&leading](QChar c) { return leading(c) || (c >= u'0' && c <= u'9'); });
}

bool forbiddenSegment(QStringView segment)
{
    const QStringView forbidden(u"\\:*?\"<>|");
    if (segment.isEmpty() || segment == QStringView(u".") || segment == QStringView(u"..")) {
        return true;
    }
    if (segment.endsWith(u'.') || segment.endsWith(u' ')) {
        return true;
    }
    return std::ranges::any_of(segment,
                               [forbidden](QChar c) { return c.unicode() < 0x20 || forbidden.contains(c); });
}

}

QString controlAccess(const QString& id)
{
    if (plainIdentifier(id)) {
        return QStringLiteral("controls.") + id;
    }
    QString escaped = id;
    escaped.replace(u'\\', QStringLiteral("\\\\"));
    escaped.replace(u'"', QStringLiteral("\\\""));
    return QStringLiteral("controls[\"") + escaped + QStringLiteral("\"]");
}

bool shownInTree(QStringView name)
{
    return !name.isEmpty() && !name.startsWith(u'.') && name != QStringView(u"node_modules") &&
           name != QStringView(u"types") && !name.endsWith(QStringView(u".blueprint.json"), Qt::CaseInsensitive);
}

ScriptFileKind fileKindOf(QStringView path)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    const QStringView name = path.sliced(slash + 1);
    if (slash < 0 && name.compare(QStringView(u"profile.json"), Qt::CaseInsensitive) == 0) {
        return ScriptFileKind::Profile;
    }
    const qsizetype dot = name.lastIndexOf(u'.');
    if (dot < 0) {
        return ScriptFileKind::Other;
    }
    const QStringView suffix = name.sliced(dot + 1);
    if (listed(suffix, kBlueprintSuffixes)) {
        return ScriptFileKind::Blueprint;
    }
    if (listed(suffix, kCodeSuffixes)) {
        return ScriptFileKind::Code;
    }
    if (listed(suffix, kImageSuffixes)) {
        return ScriptFileKind::Image;
    }
    if (listed(suffix, kTextSuffixes)) {
        return ScriptFileKind::Text;
    }
    return ScriptFileKind::Other;
}

bool controlBlueprintsIn(const QString& folder)
{
    const QDir controls(QDir(folder).filePath(QStringLiteral("controls")));
    for (const QFileInfo& info : controls.entryInfoList(QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        const QString suffix = info.suffix();
        if (listed(QStringView(suffix), kBlueprintSuffixes)) {
            return true;
        }
    }
    return false;
}

bool blueprintPath(QStringView path)
{
    return fileKindOf(path) == ScriptFileKind::Blueprint;
}

ScriptTree scriptTree(const QString& folder, const QSet<QString>& collapsed)
{
    ScriptTree tree;
    listInto(tree, QDir(folder), {}, 0, collapsed);
    return tree;
}

QStringList watchedFolders(const QString& folder)
{
    QStringList folders{QDir(folder).absolutePath()};
    foldersInto(folders, folder, 0);
    return folders;
}

QString logicEntryIn(const QString& folder)
{
    std::string bytes;
    const QString taskFile = QDir(folder).filePath(QStringLiteral("task.json"));
    const std::error_code read =
        platform::readFile(toPath(taskFile), kMostTaskJsonBytes, bytes, platform::WhenBusy::GiveUp);
    if (!read) {
        const QString chosen = QJsonDocument::fromJson(QByteArray::fromStdString(bytes))
                                   .object()
                                   .value(QStringLiteral("entry"))
                                   .toString();
        if ((chosen == u"task.ts" || chosen == u"task.gsbp") &&
            QFileInfo(QDir(folder).filePath(chosen)).isFile()) {
            return chosen;
        }
    }
    for (const QString& name : {QStringLiteral("logic.ts"), QStringLiteral("logic.js"), QStringLiteral("logic.gsbp"),
                                QStringLiteral("task.ts"), QStringLiteral("task.gsbp"),
                                QStringLiteral("component.ts"), QStringLiteral("component.gsbp")}) {
        if (QFileInfo(QDir(folder).filePath(name)).isFile()) {
            return name;
        }
    }
    return {};
}

bool openFolderInManager(const QString& folder)
{
    return QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

bool openInExternalEditor(const QString& folder, const QString& file)
{
    const QString target = file.isEmpty() ? QString() : QDir(folder).filePath(file);
    if (const QString code = QStandardPaths::findExecutable(QStringLiteral("code")); !code.isEmpty()) {
        QStringList arguments{QDir::toNativeSeparators(folder)};
        if (!target.isEmpty()) {
            arguments << QStringLiteral("--goto") << QDir::toNativeSeparators(target);
        }
        if (QProcess::startDetached(code, arguments, folder)) {
            return true;
        }
    }
    return QDesktopServices::openUrl(QUrl::fromLocalFile(target.isEmpty() ? folder : target));
}

SourcePlace symbolPlace(const QString& text, const QString& symbol)
{
    SourcePlace place;
    if (symbol.isEmpty()) {
        return place;
    }
    const QRegularExpression pattern(
        QStringLiteral("\\bexport\\s+(?:default\\s+)?(?:async\\s+)?(?:function|const|let|class)\\s+(%1)\\b")
            .arg(QRegularExpression::escape(symbol)));
    const QStringList lines = text.split(u'\n');
    for (int at = 0; at < lines.size(); ++at) {
        const QRegularExpressionMatch match = pattern.match(lines.at(at));
        if (!match.hasMatch()) {
            continue;
        }
        place.line = at + 1;
        place.column = static_cast<int>(match.capturedStart(1)) + 1;
        break;
    }
    return place;
}

void applyEditorLineHeight(QTextDocument& text, int height)
{
    if (height <= 0) {
        return;
    }
    QTextBlockFormat format;
    format.setLineHeight(height, QTextBlockFormat::FixedHeight);
    QTextCursor cursor(&text);
    cursor.beginEditBlock();
    for (QTextBlock block = text.begin(); block.isValid(); block = block.next()) {
        cursor.setPosition(block.position());
        cursor.setBlockFormat(format);
    }
    cursor.endEditBlock();
}

bool recordingFolderReady(const QString& folder)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(folder));
    if (clean.isEmpty() || clean == u".") {
        return false;
    }
    const QFileInfo info(clean);
    if (!info.isDir()) {
        return false;
    }
    return QFileInfo(QDir(clean).filePath(QStringLiteral("session.json"))).isFile();
}

std::vector<ScriptProblem> mergedProblems(const std::vector<ScriptProblem>& checked,
                                          const std::vector<ScriptProblem>& run)
{
    std::vector<ScriptProblem> all = checked;
    for (const ScriptProblem& problem : run) {
        const bool known = std::ranges::any_of(all, [&problem](const ScriptProblem& other) {
            return !problem.file.isEmpty() && other.file == problem.file && other.line == problem.line &&
                   other.column == problem.column && other.code == problem.code &&
                   other.message == problem.message;
        });
        if (!known) {
            all.push_back(problem);
        }
    }
    return all;
}

QString starterLogic(const QStringList& controlIds)
{
    QString text = QStringLiteral("log.info(\"profile logic loaded\");\n");
    if (!controlIds.isEmpty()) {
        const QString control = controlAccess(controlIds.front());
        text += QStringLiteral("\n") + control + QStringLiteral(".onPress(async () => {\n    log.info(\"pressed\", ") +
                control + QStringLiteral(".name);\n});\n");
    }
    return text;
}

QString starterLibrary()
{
    return QStringLiteral("/**\n"
                          " * Greets a player by name.\n"
                          " * @category My functions\n"
                          " */\n"
                          "export function greet(name: string): string {\n"
                          "    return \"Hello, \" + name;\n"
                          "}\n"
                          "\n"
                          "/**\n"
                          " * Waits, then greets a player by name.\n"
                          " * @category My functions\n"
                          " */\n"
                          "export async function greetLater(name: string, ms: number): Promise<void> {\n"
                          "    await sleep(ms);\n"
                          "    log.info(greet(name));\n"
                          "}\n");
}

QString controlStarter(const QString& id, const QString& shape)
{
    QStringList events;
    if (shape == u"Tap" || shape == u"LongPress" || shape == u"Swipe") {
        events = {QStringLiteral("onPress")};
    } else if (shape == u"Hold" || shape == u"Turbo" || shape == u"MultiPress") {
        events = {QStringLiteral("onPress"), QStringLiteral("onRelease")};
    }
    const QString control = controlAccess(id);
    QString text;
    for (const QString& event : events) {
        text += control + u'.' + event + QStringLiteral("(() => {\n}, { consume: false });\n");
    }
    return text;
}

LogicSnippet referenceSnippet(const QString& id)
{
    const QString head = controlAccess(id) + QStringLiteral(".onPress(async () => {\n    ");
    return {.text = head + QStringLiteral("\n});\n"), .caret = static_cast<int>(head.size())};
}

QString syntaxDetail(const QString& english)
{
    constexpr auto kPrefix = std::string_view{"syntax error: "};
    const std::string text = english.toStdString();
    if (!text.starts_with(kPrefix)) {
        return english;
    }
    return QString::fromStdString(text.substr(kPrefix.size()));
}

QString localizedCheckMessage(const ScriptProblem& problem)
{
    const QString& code = problem.code;
    if (code == QStringLiteral("GS0100")) {
        return QCoreApplication::translate("ScriptCheck", "Syntax error: %1").arg(syntaxDetail(problem.message));
    }
    if (!code.startsWith(u"GS")) {
        return problem.message;
    }
    const std::string text = code.toStdString();
    const std::span<const ProblemText::Template> templates = ProblemText::templates();
    const auto known = std::ranges::find(templates, std::string_view(text), &ProblemText::Template::code);
    if (known == templates.end() || known->arguments != problem.arguments.size()) {
        return problem.message;
    }
    return ProblemText::of(text, problem.arguments).summary;
}

QString replayNoteOf(int operations, bool ok, const QString& name, const QString& ended)
{
    if (!ok) {
        return QCoreApplication::translate("gs::app::ScriptWorkbench", "The logic failed on %1; the console shows why")
            .arg(name);
    }
    if (operations == 0) {
        return QCoreApplication::translate("gs::app::ScriptWorkbench",
                                           "%1 has no operations, so there was nothing for the logic to react to")
            .arg(name);
    }
    return QCoreApplication::translate("gs::app::ScriptWorkbench", "Ran on %1 up to %2 ms").arg(name, ended);
}

QString consoleSummaryOf(const gs::script::Report& report)
{
    const auto console = [](const char* text) { return QCoreApplication::translate("gs::app::ScriptRuntime", text); };
    const QString module = QString::fromStdString(report.location.module);
    const qint64 ran = static_cast<qint64>(report.duration.count() / 1000);
    const qint64 limit = static_cast<qint64>(report.limit.count() / 1000);
    switch (report.kind) {
    case gs::script::ReportKind::Log:
        return {};
    case gs::script::ReportKind::ScriptLoaded:
        return console("Loaded %1").arg(module);
    case gs::script::ReportKind::ScriptFailed:
        if (report.limit.count() > 0) {
            return console("The script ran %1 ms without yielding and was stopped (limit %2 ms)").arg(ran).arg(limit);
        }
        return {};
    case gs::script::ReportKind::TaskInterrupted:
        return console("A task ran %1 ms without yielding and was stopped (limit %2 ms)").arg(ran).arg(limit);
    case gs::script::ReportKind::SliceSpike:
        return console("A task ran %1 ms without yielding (a warning above %2 ms)").arg(ran).arg(limit);
    case gs::script::ReportKind::SustainedLoad:
        return console("Scripts were busy %1 ms of the last %2 ms (a warning above %3 ms)")
            .arg(ran)
            .arg(static_cast<qint64>(report.window.count() / 1000))
            .arg(limit);
    case gs::script::ReportKind::MemoryWarning:
        return console("Scripts use %1 MiB of memory (a warning above %2 MiB)")
            .arg(QString::number(static_cast<double>(report.bytes) / (1024.0 * 1024.0), 'f', 1),
                 QString::number(static_cast<double>(report.byteLimit) / (1024.0 * 1024.0), 'f', 1));
    case gs::script::ReportKind::MemoryLimit:
        return console("Scripts reached the %1 MiB memory limit and were stopped")
            .arg(QString::number(static_cast<double>(report.byteLimit) / (1024.0 * 1024.0), 'f', 1));
    case gs::script::ReportKind::TaskFailed:
    case gs::script::ReportKind::UnhandledRejection:
    case gs::script::ReportKind::TaskFinished:
    case gs::script::ReportKind::TaskCancelled:
    case gs::script::ReportKind::DebugHits:
    case gs::script::ReportKind::DebugPaused:
    case gs::script::ReportKind::DebugResumed:
    case gs::script::ReportKind::DebugUnavailable:
        break;
    }
    return {};
}

void localizeProblem(ScriptProblem& problem)
{
    const QString english = problem.message;
    problem.message = localizedCheckMessage(problem);
    if (problem.detail.isEmpty() && problem.message != english) {
        problem.detail = english;
    }
}

OpeningState openingStateOf(bool hasLogic, bool readDone, bool compiling)
{
    if (!hasLogic) {
        return {};
    }
    if (!readDone) {
        return {.step = OpeningStep::Reading, .done = false};
    }
    if (compiling) {
        return {.step = OpeningStep::Compiling, .done = false};
    }
    return {};
}

QVariantMap openingProgressOf(const OpeningState& state, const QString& name)
{
    const int index = state.done ? static_cast<int>(kOpeningSteps) : static_cast<int>(state.step);
    return {{QStringLiteral("step"), openingStepName(state.step)},
            {QStringLiteral("index"), index},
            {QStringLiteral("count"), static_cast<int>(kOpeningSteps)},
            {QStringLiteral("done"), state.done},
            {QStringLiteral("name"), name}};
}

bool debugReadyOf(bool openingComplete, bool canRun, bool taskWindow, bool debugging)
{
    if (taskWindow) {
        return false;
    }
    return debugging || (openingComplete && canRun);
}

MigrationOffer migrationOfferOf(const gs::bp::MigrationState& state, const gs::bp::MigrationOfferView& offer)
{
    MigrationOffer made;
    if (!state.needed || !state.problem.empty()) {
        return made;
    }
    made.canMigrate = offer.needed;
    for (const std::string& file : offer.written) {
        made.written.append(toQString(file));
    }
    for (const std::string& file : offer.removed) {
        made.removed.append(toQString(file));
    }
    if (!offer.problem.empty()) {
        made.problem = ProblemText::of("blueprint.migrate-offer-problem", {toQString(offer.problem)}).summary;
    }
    return made;
}

QString folderStamp(const QString& folder)
{
    const QDir dir(folder);
    const QFileInfoList files =
        dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    QString stamp = QString::number(files.size());
    qint64 newest = 0;
    for (const QFileInfo& file : files) {
        newest = std::max(newest, file.lastModified().toMSecsSinceEpoch());
    }
    return stamp + QStringLiteral(":") + QString::number(newest);
}

QString openingStepName(OpeningStep step)
{
    switch (step) {
    case OpeningStep::Reading:
        return QStringLiteral("reading");
    case OpeningStep::Compiling:
        return QStringLiteral("compiling");
    case OpeningStep::None:
        break;
    }
    return {};
}

QByteArray profileTsconfig()
{
    return QByteArray::fromStdString(script::profileTsconfig());
}

LogicWrite writeStarterLogic(const QString& folder, const QStringList& controlIds)
{
    if (!logicEntryIn(folder).isEmpty()) {
        return LogicWrite::Exists;
    }
    const std::filesystem::path root = toPath(folder);
    const std::string logic = starterLogic(controlIds).toStdString();
    std::error_code error = platform::writeFileAtomically(root / "logic.ts", logic);
    if (!error) {
        std::error_code missing;
        if (!std::filesystem::exists(root / "tsconfig.json", missing) && !missing) {
            error = platform::writeFileAtomically(root / "tsconfig.json", script::profileTsconfig());
        }
    }
    if (error) {
        return platform::fileBusy(error) ? LogicWrite::Busy : LogicWrite::Failed;
    }
    return LogicWrite::Written;
}

QString checkedFileName(const QString& typed, QString& problem, FileNameMode mode)
{
    QString name = QDir::fromNativeSeparators(typed.trimmed());
    if (name.isEmpty()) {
        problem = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "Type a name for the file"));
        return {};
    }
    if (name.startsWith(u'/')) {
        problem = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "Name a file inside the profile folder"));
        return {};
    }
    const QStringList segments = name.split(u'/');
    if (std::ranges::any_of(segments, [](const QString& segment) { return forbiddenSegment(segment); })) {
        problem = translated(QT_TRANSLATE_NOOP(
            "ScriptWorkbenchFiles",
            "A file name cannot be empty, contain \\ : * ? \" < > | or end with a dot or a space"));
        return {};
    }
    if (std::ranges::any_of(segments, [](const QString& segment) { return !shownInTree(segment); })) {
        problem = translated(QT_TRANSLATE_NOOP(
            "ScriptWorkbenchFiles", "Names that start with a dot, node_modules and types are hidden here; choose another"));
        return {};
    }
    if (mode == FileNameMode::Code) {
        if (name.endsWith(QStringLiteral(".gsbp"), Qt::CaseInsensitive)) {
            problem = translated(QT_TRANSLATE_NOOP(
                "ScriptWorkbenchFiles", "This box makes code files; choose a blueprint entry of this menu for a blueprint"));
            return {};
        }
        const qsizetype dot = name.lastIndexOf(u'.');
        const qsizetype slash = name.lastIndexOf(u'/');
        if (dot <= slash + 1) {
            name += QStringLiteral(".ts");
        }
    }
    problem.clear();
    return name;
}

QString renamedFilePath(QStringView path, const QString& typed, QString& problem)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    const QString folder = slash < 0 ? QString() : path.first(slash + 1).toString();
    const QString current = path.sliced(slash + 1).toString();
    QString wanted = typed.trimmed();
    if (wanted.isEmpty()) {
        problem = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "Type a name for the file"));
        return {};
    }
    if (wanted.contains(u'/') || wanted.contains(u'\\')) {
        problem = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                               "Type only the new name; the file stays in its folder"));
        return {};
    }
    if (!wanted.contains(u'.')) {
        const qsizetype dot = current.lastIndexOf(u'.');
        if (dot > 0) {
            wanted += current.mid(dot);
        }
    }
    const QString name = checkedFileName(wanted, problem, FileNameMode::Any);
    if (name.isEmpty()) {
        return {};
    }
    if (blueprintPath(path) != blueprintPath(name)) {
        problem = translated(QT_TRANSLATE_NOOP(
            "ScriptWorkbenchFiles", "Keep .gsbp for blueprints and another extension for code, text and pictures"));
        return {};
    }
    problem.clear();
    return folder + name;
}

QString keyControlOfFile(const QString& folder, QStringView path)
{
    if (gs::bp::roleOfFile(path.toString().toStdString()) != gs::bp::FileRole::Key) {
        return {};
    }
    return toQString(gs::bp::controlOfKeyFile(toPath(folder), path.toString().toStdString()));
}

namespace {

struct KeyFileAsset {
    bool read = false;
    gs::bp::Asset asset;
};

struct KeyFileState {
    QString path;
    QString control;
    bool keyDefault = false;
    bool unreadable = false;
    bool onDisk = true;
    int blocks = 0;
    int defaultBlocks = 0;
};

KeyFileAsset readKeyFile(const QString& folder, const QString& path)
{
    KeyFileAsset made;
    QFile file(QDir(folder).filePath(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return made;
    }
    const QByteArray bytes = file.read(kMostKeyFileBytes);
    const std::string text(bytes.constData(), static_cast<std::size_t>(bytes.size()));
    const gs::bp::ReadResult read = gs::bp::readAsset(text);
    if (!read.asset || read.asset->kind != gs::bp::AssetKind::Control) {
        return made;
    }
    made.read = true;
    made.asset = *read.asset;
    return made;
}

int blocksOf(const gs::bp::Asset& asset)
{
    int blocks = 0;
    for (const gs::bp::Graph& graph : asset.graphs) {
        blocks += static_cast<int>(std::ranges::count_if(graph.nodes, [](const gs::bp::Node& node) {
            return !gs::bp::isGhost(node);
        }));
    }
    return blocks;
}

QString controlByFileName(const QString& path, const input::Profile& profile)
{
    const std::string name = gs::bp::baseNameOf(path.toStdString());
    constexpr std::string_view kExtension = gs::bp::kExtension;
    if (name.size() <= kExtension.size()) {
        return {};
    }
    const std::string stem = name.substr(0, name.size() - kExtension.size());
    for (const input::Control& control : profile.controls) {
        if (gs::bp::keyFileStem(profile, control.id) == stem) {
            return toQString(control.id);
        }
    }
    return {};
}

KeyFileState stateOf(const QString& folder, const QString& path, const gs::bp::Context& environment,
                     const input::Profile& profile, std::map<std::string, int, std::less<>>& defaultBlocks)
{
    KeyFileState state{.path = path};
    const KeyFileAsset file = readKeyFile(folder, path);
    if (file.read) {
        state.control = toQString(file.asset.control);
    }
    if (state.control.isEmpty()) {
        state.control = controlByFileName(path, profile);
    }
    state.unreadable = !file.read;
    if (!file.read || state.control.isEmpty()) {
        return state;
    }
    gs::bp::Asset probe = file.asset;
    if (probe.control.empty()) {
        probe.control = state.control.toStdString();
    }
    state.keyDefault = gs::bp::isControlStarter(probe, environment);
    state.blocks = blocksOf(file.asset);
    const std::string control = state.control.toStdString();
    const auto known = defaultBlocks.find(control);
    if (known == defaultBlocks.end()) {
        state.defaultBlocks = blocksOf(gs::bp::controlStarter(environment, control));
        defaultBlocks.emplace(control, state.defaultBlocks);
    } else {
        state.defaultBlocks = known->second;
    }
    return state;
}

}

std::vector<PendingKeyFile> pendingKeyFiles(const QString& folder, const input::Profile& profile)
{
    std::vector<PendingKeyFile> pending;
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(folder, QString());
    if (environment == nullptr) {
        return pending;
    }
    const gs::bp::FolderState state = gs::bp::readFolder(toPath(folder), &profile);
    std::vector<std::string> taken;
    std::set<std::string, std::less<>> have;
    for (const gs::bp::FolderFile& file : state.files) {
        if (file.role != gs::bp::FileRole::Key) {
            continue;
        }
        taken.push_back(gs::bp::baseNameOf(file.file));
        QString control = toQString(file.control);
        if (control.isEmpty()) {
            control = controlByFileName(toQString(file.file), profile);
        }
        if (!control.isEmpty()) {
            have.insert(control.toStdString());
        }
    }
    for (const gs::bp::ControlInfo& control : environment->controls) {
        if (have.contains(control.id)) {
            continue;
        }
        const std::string name = gs::bp::fileNameFor(gs::bp::keyFileStem(profile, control.id), taken);
        taken.push_back(name);
        pending.push_back(PendingKeyFile{.path = toQString(std::string(gs::bp::kKeyFolder) + "/" + name),
                                         .control = toQString(control.id)});
    }
    return pending;
}

void markKeyFiles(ScriptTree& tree, const QString& folder, const input::Profile& profile, const QSet<QString>& collapsed)
{
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(folder, QString());
    if (environment == nullptr) {
        return;
    }
    const std::vector<PendingKeyFile> pending = pendingKeyFiles(folder, profile);
    std::map<QString, PendingKeyFile, std::less<>> pendingByPath;
    for (const PendingKeyFile& entry : pending) {
        pendingByPath.emplace(entry.path, entry);
    }
    std::map<std::string, int, std::less<>> defaultBlocks;
    for (ScriptFile& file : tree.files) {
        if (file.folder || gs::bp::roleOfFile(file.path.toStdString()) != gs::bp::FileRole::Key) {
            continue;
        }
        const KeyFileState state = stateOf(folder, file.path, *environment, profile, defaultBlocks);
        file.keyFile = true;
        file.control = state.control;
        file.keyDefault = state.keyDefault;
        file.unreadable = state.unreadable;
        file.blocks = state.blocks;
        file.defaultBlocks = state.defaultBlocks;
        pendingByPath.erase(file.path);
    }
    if (pendingByPath.empty()) {
        return;
    }
    const QString keyFolder = toQString(gs::bp::kKeyFolder);
    const auto folderAt = std::ranges::find_if(tree.files, [&keyFolder](const ScriptFile& file) {
        return file.depth == 0 && file.path == keyFolder;
    });
    const bool open = folderAt != tree.files.end() ? folderAt->open : !collapsed.contains(keyFolder);
    std::vector<ScriptFile> rows;
    if (folderAt == tree.files.end()) {
        rows.push_back(ScriptFile{.path = keyFolder,
                                  .name = keyFolder,
                                  .depth = 0,
                                  .folder = true,
                                  .open = open,
                                  .kind = ScriptFileKind::Other});
    }
    if (open) {
        for (const auto& [path, entry] : pendingByPath) {
            const std::string control = entry.control.toStdString();
            const auto known = defaultBlocks.find(control);
            const int blocks = known != defaultBlocks.end()
                                 ? known->second
                                 : blocksOf(gs::bp::controlStarter(*environment, control));
            defaultBlocks.emplace(control, blocks);
            rows.push_back(ScriptFile{.path = entry.path,
                                      .name = QFileInfo(entry.path).fileName(),
                                      .depth = 1,
                                      .folder = false,
                                      .open = true,
                                      .kind = ScriptFileKind::Blueprint,
                                      .keyFile = true,
                                      .control = entry.control,
                                      .keyDefault = true,
                                      .onDisk = false,
                                      .blocks = 0,
                                      .defaultBlocks = blocks});
        }
    }
    const std::size_t room = kMostTreeEntries > tree.files.size() ? kMostTreeEntries - tree.files.size() : 0;
    if (rows.size() > room) {
        tree.hiddenEntries += rows.size() - room;
        rows.resize(room);
    }
    if (folderAt != tree.files.end()) {
        tree.files.insert(std::next(folderAt), rows.begin(), rows.end());
        return;
    }
    const auto comesAfter = [&keyFolder](const ScriptFile& file) {
        if (file.depth != 0) {
            return false;
        }
        if (!file.folder) {
            return true;
        }
        return file.name.compare(keyFolder, Qt::CaseInsensitive) > 0;
    };
    tree.files.insert(std::ranges::find_if(tree.files, comesAfter), rows.begin(), rows.end());
}

std::vector<ScriptFile> keyFileRows(const QString& folder, const input::Profile& profile)
{
    ScriptTree tree = scriptTree(folder, {});
    markKeyFiles(tree, folder, profile, {});
    std::vector<ScriptFile> rows;
    for (const ScriptFile& file : tree.files) {
        if (file.keyFile) {
            rows.push_back(file);
        }
    }
    return rows;
}

namespace {

std::shared_ptr<const gs::bp::Api> plainApi()
{
    static const std::shared_ptr<const gs::bp::Api> api = [] {
        std::string report;
        std::string declarations;
        for (const script::ApiFile& file : script::apiFiles()) {
            if (file.path.ends_with("api-report.json")) {
                report = file.contents;
            } else if (file.path.ends_with("gamescrcpy.d.ts")) {
                declarations = file.contents;
            }
        }
        return bp::loadApi(report, declarations).api;
    }();
    return api;
}

const gs::bp::Labels& contextLabels()
{
    static const BlueprintLabels labels;
    return labels;
}

}

std::shared_ptr<const gs::bp::Context> blueprintContext(const QString& folder, const QString& module)
{
    std::shared_ptr<bp::Context> context =
        bp::readContext(toPath(folder), module.toStdString(), plainApi(), &contextLabels());
    if (ComponentLibrary* library = ComponentLibrary::instance()) {
        library->refineComponentContext(*context);
    }
    return context;
}

QString keyControlIn(const QString& folder, const QString& path, const QString& documentControl,
                     const input::Profile& profile, const gs::bp::Context& environment)
{
    if (!environment.ownControl.empty()) {
        return toQString(environment.ownControl);
    }
    if (!documentControl.isEmpty()) {
        return documentControl;
    }
    if (const QString control = controlByFileName(path, profile); !control.isEmpty()) {
        return control;
    }
    return toQString(gs::bp::controlOfKeyFile(toPath(folder), path.toStdString()));
}

bool replaceKeyDefault(BlueprintText& document, const QString& text)
{
    QTextDocument* editor = document.editor();
    if (editor != nullptr) {
        QTextCursor cursor(editor);
        cursor.beginEditBlock();
        cursor.select(QTextCursor::Document);
        cursor.insertText(text);
        cursor.endEditBlock();
        return true;
    }
    const QString current = document.text();
    const TextChange change{0, static_cast<int>(current.size()), text};
    return document.edit(std::span<const TextChange>(&change, 1));
}

std::function<bool(const QString& text)> defaultLogicTest(const QString& folder, const QString& path,
                                                          const input::Profile& profile,
                                                          const gs::bp::Context& environment)
{
    if (gs::bp::roleOfFile(path.toStdString()) != gs::bp::FileRole::Key) {
        return {};
    }
    auto held = std::make_shared<gs::bp::Context>(environment);
    if (held->ownControl.empty()) {
        held->ownControl = keyControlIn(folder, path, QString(), profile, environment).toStdString();
    }
    const std::shared_ptr<const gs::bp::Context> ready = held;
    return [ready](const QString& text) {
        const gs::bp::ReadResult read = gs::bp::readAsset(text.toStdString());
        return read.asset.has_value() && gs::bp::isControlStarter(*read.asset, *ready);
    };
}

QString blueprintStarter(gs::bp::AssetKind kind, const QString& folder, const QString& module, const QString& base)
{
    gs::bp::Asset asset = bp::Blueprint::starter(kind, *blueprintContext(folder, module));
    if (!base.isEmpty()) {
        asset.component.base = base.toStdString();
    }
    return QString::fromStdString(bp::writeAsset(asset));
}

gs::bp::AssetKind blueprintKindOfPath(QStringView path, bool taskFolder, bool componentFolder)
{
    const qsizetype slash = path.lastIndexOf(u'/');
    const QStringView name = path.sliced(slash + 1);
    const auto same = [](QStringView left, QStringView right) {
        return left.compare(right, Qt::CaseInsensitive) == 0;
    };
    if (slash < 0) {
        if (same(name, QStringView(u"logic.gsbp"))) {
            return gs::bp::AssetKind::Profile;
        }
        if (same(name, QStringView(u"library.gsbp"))) {
            return gs::bp::AssetKind::Library;
        }
        if (taskFolder && same(name, QStringView(u"task.gsbp"))) {
            return gs::bp::AssetKind::Task;
        }
        if (componentFolder && same(name, QStringView(u"component.gsbp"))) {
            return gs::bp::AssetKind::Component;
        }
        return gs::bp::AssetKind::Library;
    }
    if (slash == qsizetype{8} && same(path.first(8), QStringView(u"controls")) && !name.isEmpty()) {
        return gs::bp::AssetKind::Control;
    }
    if (gs::bp::roleOfFile(path.toString().toStdString()) == gs::bp::FileRole::Key && !name.isEmpty()) {
        return gs::bp::AssetKind::Control;
    }
    return gs::bp::AssetKind::Library;
}

std::vector<NewFileEntry> newFileEntries(const QString& folder, const std::vector<ProfileName>& controls,
                                         bool taskFolder, bool componentFolder)
{
    std::vector<NewFileEntry> entries;
    const QDir root(folder);
    const auto missing = [&root](const QString& path) { return !QFileInfo(root.filePath(path)).isFile(); };
    if (taskFolder) {
        if (missing(QStringLiteral("task.gsbp"))) {
            entries.push_back(NewFileEntry{.id = QStringLiteral("task"),
                                           .kind = QStringLiteral("blueprint"),
                                           .blueprint = gs::bp::AssetKind::Task,
                                           .path = QStringLiteral("task.gsbp"),
                                           .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                                                 "Task blueprint")),
                                           .detail = QStringLiteral("task.gsbp"),
                                           .icon = QStringLiteral("play")});
        }
    } else if (componentFolder) {
        if (missing(QStringLiteral("component.gsbp"))) {
            entries.push_back(NewFileEntry{.id = QStringLiteral("component"),
                                           .kind = QStringLiteral("blueprint"),
                                           .blueprint = gs::bp::AssetKind::Component,
                                           .path = QStringLiteral("component.gsbp"),
                                           .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                                                 "Component blueprint")),
                                           .detail = QStringLiteral("component.gsbp"),
                                           .icon = QStringLiteral("puzzle")});
        }
    } else {
        if (missing(QStringLiteral("logic.gsbp"))) {
            entries.push_back(NewFileEntry{.id = QStringLiteral("profile"),
                                           .kind = QStringLiteral("blueprint"),
                                           .blueprint = gs::bp::AssetKind::Profile,
                                           .path = QStringLiteral("logic.gsbp"),
                                           .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                                                 "Profile blueprint")),
                                           .detail = QStringLiteral("logic.gsbp"),
                                           .icon = QStringLiteral("workflow")});
        }
        if (missing(QStringLiteral("library.gsbp"))) {
            entries.push_back(NewFileEntry{.id = QStringLiteral("library"),
                                           .kind = QStringLiteral("blueprint"),
                                           .blueprint = gs::bp::AssetKind::Library,
                                           .path = QStringLiteral("library.gsbp"),
                                           .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                                                 "Blueprint library")),
                                           .detail = QStringLiteral("library.gsbp"),
                                           .icon = QStringLiteral("layers")});
        }
        for (const ProfileName& control : controls) {
            if (control.id.isEmpty() || control.id.contains(u'/') || forbiddenSegment(control.id)) {
                continue;
            }
            const QString path = QStringLiteral("controls/%1.gsbp").arg(control.id);
            const bool exists = !missing(path);
            const QString detail =
                exists ? translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "%1 · Already there")).arg(path)
                       : path;
            entries.push_back(NewFileEntry{
                .id = QStringLiteral("control:") + control.id,
                .kind = QStringLiteral("blueprint"),
                .blueprint = gs::bp::AssetKind::Control,
                .path = path,
                .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "Component blueprint: %1"))
                             .arg(control.detail.isEmpty() ? control.id : control.detail),
                .detail = detail,
                .icon = QStringLiteral("puzzle"),
                .existing = exists});
        }
    }
    entries.push_back(NewFileEntry{.id = QStringLiteral("code"),
                                   .kind = QStringLiteral("code"),
                                   .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "Code file…")),
                                   .detail = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                                          "A TypeScript file")),
                                   .icon = QStringLiteral("code-xml")});
    entries.push_back(NewFileEntry{.id = QStringLiteral("file"),
                                   .kind = QStringLiteral("file"),
                                   .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "File…")),
                                   .detail = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                                          "Any name and extension")),
                                   .icon = QStringLiteral("type")});
    return entries;
}

NewFileWrite writeNewFile(const QString& folder, const QString& path, const QString& contents)
{
    const QString file = QDir(folder).filePath(path);
    if (QFileInfo::exists(file)) {
        return NewFileWrite::Exists;
    }
    if (!QDir().mkpath(QFileInfo(file).absolutePath())) {
        return NewFileWrite::Failed;
    }
    switch (writeTextFile(file, contents, false, false)) {
    case TextWrite::Written:
        return NewFileWrite::Written;
    case TextWrite::Busy:
        return NewFileWrite::Busy;
    case TextWrite::Failed:
        break;
    }
    return NewFileWrite::Failed;
}

QByteArray encodedText(const QString& text, bool crlf, bool bom)
{
    QString written = text;
    if (crlf) {
        written.replace(u'\n', QStringLiteral("\r\n"));
    }
    QByteArray bytes = written.toUtf8();
    if (bom) {
        bytes.prepend(QByteArray(kBom.data(), static_cast<qsizetype>(kBom.size())));
    }
    return bytes;
}

TextWrite writeTextFile(const QString& file, const QString& text, bool crlf, bool bom)
{
    const QByteArray bytes = encodedText(text, crlf, bom);
    if (const std::error_code error =
            platform::writeFileAtomically(toPath(file), std::string_view(bytes.constData(),
                                                                       static_cast<std::size_t>(bytes.size())));
        error) {
        return platform::fileBusy(error) ? TextWrite::Busy : TextWrite::Failed;
    }
    return TextWrite::Written;
}

QString sharedVariablesPath()
{
    const std::string folder = bp::keyFolderOf(bp::FileRole::Variables);
    const std::string name = bp::roleFileName(bp::FileRole::Variables);
    if (folder.empty() || name.empty()) {
        return {};
    }
    return toQString(folder + "/" + name + std::string(bp::kExtension));
}

SharedVariableResult createSharedVariable(const QString& folder, const QVariantMap& spec)
{
    SharedVariableResult result;
    result.path = sharedVariablesPath();
    if (result.path.isEmpty()) {
        return result;
    }
    const QString file = QDir(folder).filePath(result.path);
    const std::shared_ptr<const bp::Context> environment = blueprintContext(folder, result.path);
    std::shared_ptr<const bp::Asset> base;
    if (QFileInfo(file).isFile()) {
        std::string bytes;
        if (const std::error_code error =
                platform::readFile(toPath(file), kMostBlueprintBytes, bytes, platform::WhenBusy::GiveUp);
            error) {
            result.write = platform::fileBusy(error) ? SharedVariableWrite::Busy : SharedVariableWrite::Failed;
            return result;
        }
        bp::ReadResult read = bp::readAsset(bytes);
        if (!read.asset) {
            result.problem = toQString(read.error);
            return result;
        }
        base = std::make_shared<const bp::Asset>(std::move(*read.asset));
    } else {
        bp::Asset starter = bp::Blueprint::starter(bp::AssetKind::Profile, *environment);
        starter.scope = bp::Scope::Global;
        starter.control.clear();
        starter.graphs.clear();
        base = std::make_shared<const bp::Asset>(std::move(starter));
    }
    if (base->scope != bp::Scope::Global) {
        result.write = SharedVariableWrite::Refused;
        result.problem = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles",
                                                      "The shared variables file is not a global blueprint"));
        return result;
    }
    const bp::Blueprint blueprint(base, environment);
    nlohmann::json payload = jsonOf(spec);
    payload["scope"] = "file";
    payload["local"] = false;
    payload["inClass"] = false;
    payload["public"] = true;
    payload["page"] = "";
    const bp::Outcome outcome = blueprint.createVariable(std::string_view(), payload);
    if (!outcome.ok()) {
        result.write = SharedVariableWrite::Refused;
        result.problem = toQString(outcome.reason);
        return result;
    }
    if (!QDir().mkpath(QFileInfo(file).absolutePath())) {
        return result;
    }
    switch (writeTextFile(file, toQString(bp::writeAsset(*outcome.asset)), false, false)) {
    case TextWrite::Written:
        result.write = SharedVariableWrite::Written;
        break;
    case TextWrite::Busy:
        result.write = SharedVariableWrite::Busy;
        break;
    case TextWrite::Failed:
        break;
    }
    return result;
}

}
