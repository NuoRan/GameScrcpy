#include "ScriptWorkbenchFiles.h"

#include "BlueprintApi.h"
#include "ComponentLibrary.h"
#include "ProblemText.h"

#include <gs/bp/Api.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

constexpr std::size_t kMostTreeEntries = 2000;
constexpr std::size_t kMostTaskJsonBytes = std::size_t{1} << 16;
constexpr int kMostTreeDepth = 12;
constexpr qsizetype kMostWatchedFolders = 256;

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

void resolveBlueprintProblems(const QString& folder, std::vector<ScriptProblem>& problems);

QFileInfoList entriesOf(const QString& directory)
{
    return QDir(directory).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                                         QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
}

void listInto(std::vector<ScriptFile>& files, const QDir& root, const QString& relative, int depth,
              const QSet<QString>& collapsed)
{
    if (depth > kMostTreeDepth) {
        return;
    }
    for (const QFileInfo& info : entriesOf(relative.isEmpty() ? root.path() : root.filePath(relative))) {
        if (files.size() >= kMostTreeEntries) {
            return;
        }
        const QString name = info.fileName();
        if (!shownInTree(name)) {
            continue;
        }
        const QString path = relative.isEmpty() ? name : relative + u'/' + name;
        const bool folder = info.isDir();
        const bool open = folder && !collapsed.contains(path);
        files.push_back({.path = path,
                         .name = name,
                         .depth = depth,
                         .folder = folder,
                         .open = open,
                         .kind = folder ? ScriptFileKind::Other : fileKindOf(path)});
        if (open) {
            listInto(files, root, path, depth + 1, collapsed);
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

class RawLabels final : public gs::bp::Labels
{
public:
    [[nodiscard]] std::string text(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string english(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

const gs::bp::Labels& rawLabels()
{
    static const RawLabels labels;
    return labels;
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

std::vector<ScriptFile> scriptFiles(const QString& folder, const QSet<QString>& collapsed)
{
    std::vector<ScriptFile> files;
    listInto(files, QDir(folder), {}, 0, collapsed);
    return files;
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

CheckOutcome parseCheckOutput(const QByteArray& output, const QString& folder)
{
    CheckOutcome outcome;
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(output, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return outcome;
    }
    const QJsonObject root = document.object();
    if (const QJsonValue failure = root.value(QStringLiteral("error")); failure.isString()) {
        outcome.failure = failure.toString();
        return outcome;
    }
    const QJsonValue problems = root.value(QStringLiteral("problems"));
    if (!problems.isArray()) {
        return outcome;
    }
    outcome.ran = true;
    const QDir base(folder);
    for (const QJsonValue& value : problems.toArray()) {
        const QJsonObject object = value.toObject();
        ScriptProblem problem;
        const QString given = object.value(QStringLiteral("file")).toString();
        problem.line = std::max(0, object.value(QStringLiteral("line")).toInt());
        problem.column = std::max(0, object.value(QStringLiteral("column")).toInt());
        problem.severity = object.value(QStringLiteral("severity")).toString() == u"warning" ? QStringLiteral("warning")
                                                                                            : QStringLiteral("error");
        problem.code = object.value(QStringLiteral("code")).toString();
        problem.message = object.value(QStringLiteral("message")).toString().simplified();
        problem.source = object.value(QStringLiteral("source")).toString();
        problem.graph = object.value(QStringLiteral("graph")).toString();
        problem.node = object.value(QStringLiteral("node")).toString();
        problem.pin = object.value(QStringLiteral("pin")).toString();
        if (!given.isEmpty()) {
            const QString absolute = QDir::cleanPath(base.absoluteFilePath(QDir::fromNativeSeparators(given)));
            const QString relative = base.relativeFilePath(absolute);
            problem.inside = !relative.isEmpty() && relative != u".." && !relative.startsWith(QStringLiteral("../")) &&
                             !QDir::isAbsolutePath(relative);
            problem.file = problem.inside ? relative : given;
        }
        outcome.problems.push_back(std::move(problem));
    }
    std::vector<std::pair<QString, int>> erased;
    for (const ScriptProblem& problem : outcome.problems) {
        if (problem.source == u"erase") {
            erased.emplace_back(problem.file, problem.line);
        }
    }
    std::erase_if(outcome.problems, [&erased](const ScriptProblem& problem) {
        if (problem.source != u"types" || problem.code != u"TS1294") {
            return false;
        }
        return std::ranges::any_of(erased, [&problem](const std::pair<QString, int>& each) {
            return each.first == problem.file && each.second == problem.line;
        });
    });
    resolveBlueprintProblems(folder, outcome.problems);
    return outcome;
}

std::vector<ScriptProblem> mergedProblems(const std::vector<ScriptProblem>& checked,
                                          const std::vector<ScriptProblem>& run)
{
    std::vector<ScriptProblem> all = checked;
    for (const ScriptProblem& problem : run) {
        const bool known = std::ranges::any_of(all, [&problem](const ScriptProblem& other) {
            return !problem.file.isEmpty() && other.file == problem.file && other.line == problem.line;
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

QString localizedCheckMessage(const QString& code, const QString& message)
{
    struct Known {
        const char* code;
        const char* english;
    };
    static constexpr Known kKnown[] = {
        {"GS-CHECK-001", QT_TRANSLATE_NOOP("ScriptCheck", "the TypeScript compiler is missing next to gs.exe (typescript/tsc.exe); reinstall GameScrcpy")},
        {"GS-CHECK-001", QT_TRANSLATE_NOOP("ScriptCheck", "the TypeScript compiler did not start")},
        {"GS-CHECK-002", QT_TRANSLATE_NOOP("ScriptCheck", "the project has no tsconfig.json; run gs new in an empty folder to get one")},
        {"GS-CHECK-003", QT_TRANSLATE_NOOP("ScriptCheck", "cannot write the temporary type-check files")},
        {"GS-CHECK-004", QT_TRANSLATE_NOOP("ScriptCheck", "the file cannot be read")},
        {"GS-CHECK-006", QT_TRANSLATE_NOOP("ScriptCheck", "the profile folder has no logic.ts, logic.js or logic.gsbp")},
        {"GS-CHECK-006", QT_TRANSLATE_NOOP("ScriptCheck", "the project has no src/main.ts or src/main.js")},
        {"GS-CHECK-010",
         QT_TRANSLATE_NOOP("ScriptCheck", "This task has both task.gsbp and task.ts. Choose one of them as its entry "
                                          "in the task settings.")},
        {"GS-CHECK-101", QT_TRANSLATE_NOOP("ScriptCheck", "this loop never awaits, so it blocks the script until the watchdog stops it; await sleep() or nextFrame() inside it")},
        {"GS-CHECK-102", QT_TRANSLATE_NOOP("ScriptCheck", "a fixed sleep before looking for a picture waits too long or not long enough; wait for the picture with the action's .until(), such as await touch.tap(x, y).until(() => vision.find(\"res/next.png\"))")},
        {"GS0001", QT_TRANSLATE_NOOP("ScriptCheck", "enum cannot be used; use a const object or a union of literal types instead")},
        {"GS0002", QT_TRANSLATE_NOOP("ScriptCheck", "const enum cannot be used; use a const object or a union of literal types instead")},
        {"GS0003", QT_TRANSLATE_NOOP("ScriptCheck", "a namespace with runtime code is not erasable; use a module or a plain object instead")},
        {"GS0004", QT_TRANSLATE_NOOP("ScriptCheck", "parameter properties are not erasable; declare the field in the class body and assign it in the constructor")},
        {"GS0005", QT_TRANSLATE_NOOP("ScriptCheck", "import = require() is not erasable; use import ... from instead")},
        {"GS0006", QT_TRANSLATE_NOOP("ScriptCheck", "an import alias is not erasable; use const instead")},
        {"GS0007", QT_TRANSLATE_NOOP("ScriptCheck", "export = is not erasable; use export default instead")},
        {"GS0008", QT_TRANSLATE_NOOP("ScriptCheck", "decorators are not supported; call the function on the class or member instead")},
        {"GS0009", QT_TRANSLATE_NOOP("ScriptCheck", "JSX is not supported in scripts")},
        {"GS0010", QT_TRANSLATE_NOOP("ScriptCheck", "a line break follows this <T> assertion, so erasing it would change the meaning; use 'as T' instead")},
        {"GS0100", QT_TRANSLATE_NOOP("ScriptCheck", "syntax error")},
    };
    for (const Known& known : kKnown) {
        if (code == QLatin1String(known.code) && message == QLatin1String(known.english)) {
            return QCoreApplication::translate("ScriptCheck", known.english);
        }
    }
    if (code == QStringLiteral("GS0100")) {
        return QCoreApplication::translate("ScriptCheck", "Syntax error: %1").arg(message);
    }
    if (code == QStringLiteral("GS-CHECK-005") || code == QStringLiteral("GS-CHECK-007")) {
        const qsizetype colon = message.indexOf(QStringLiteral(": "));
        if (colon > 0) {
            return ProblemText::of(code.toStdString(), {message.left(colon), message.mid(colon + 2)}, message).summary;
        }
    }
    return message;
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

}

std::shared_ptr<const gs::bp::Context> blueprintContext(const QString& folder, const QString& module)
{
    std::shared_ptr<bp::Context> context = bp::readContext(toPath(folder), module.toStdString(), plainApi(), &rawLabels());
    if (ComponentLibrary* library = ComponentLibrary::instance()) {
        library->refineComponentContext(*context);
    }
    return context;
}

namespace {

QString blueprintKeyText(std::string_view key)
{
    const bp::Labels* labels = blueprintLabels();
    if (labels != nullptr) {
        const std::string text = labels->text(key);
        if (!text.empty()) {
            return QString::fromStdString(text);
        }
        const std::string english = labels->english(key);
        if (!english.empty()) {
            return QString::fromStdString(english);
        }
    }
    const std::size_t colon = key.find(':');
    return QString::fromStdString(std::string(colon == std::string_view::npos ? key : key.substr(colon + 1)));
}

bool labelKey(const QString& text)
{
    if (!text.contains(u':') || text.contains(u' ')) {
        return false;
    }
    for (const QChar letter : text) {
        if (!letter.isLetterOrNumber() && letter != u':' && letter != u'_' && letter != u'.') {
            return false;
        }
    }
    return true;
}

struct BlueprintDocument {
    std::optional<bp::Asset> asset;
    std::shared_ptr<const bp::Context> context;
};

void resolveBlueprintProblems(const QString& folder, std::vector<ScriptProblem>& problems)
{
    std::map<QString, BlueprintDocument> documents;
    for (ScriptProblem& problem : problems) {
        if (problem.source != QStringLiteral("blueprint") || problem.node.isEmpty() || problem.file.isEmpty()) {
            continue;
        }
        auto document = documents.find(problem.file);
        if (document == documents.end()) {
            BlueprintDocument made;
            QFile file(QDir(folder).absoluteFilePath(problem.file));
            if (file.open(QIODevice::ReadOnly)) {
                bp::ReadResult read = bp::readAsset(file.readAll().toStdString());
                if (read.asset) {
                    made.asset = std::move(*read.asset);
                    made.context =
                        bp::readContext(toPath(folder), problem.file.toStdString(), plainApi(), blueprintLabels());
                }
            }
            document = documents.emplace(problem.file, std::move(made)).first;
        }
        if (!document->second.asset || document->second.context == nullptr) {
            continue;
        }
        const bp::Asset& asset = *document->second.asset;
        const bp::Graph* graph =
            problem.graph.isEmpty() ? nullptr : bp::findGraph(asset, problem.graph.toStdString());
        const bp::Node* node = graph != nullptr ? bp::findNode(*graph, problem.node.toStdString()) : nullptr;
        if (graph == nullptr || node == nullptr) {
            continue;
        }
        const bp::NodeSpec spec = bp::specOf(asset, *graph, *node, *document->second.context);
        QString pinLabel;
        for (const bp::PinSpec& pin : spec.inputs) {
            if (pin.id == problem.pin.toStdString()) {
                pinLabel = QString::fromStdString(pin.label.empty() ? pin.id : pin.label);
            }
        }
        const QString title = QString::fromStdString(spec.title);
        const QString page = QString::fromStdString(graph->name);
        QString why = labelKey(problem.message) ? blueprintKeyText(problem.message.toStdString()) : problem.message;
        why.replace(QStringLiteral("%1"), pinLabel.isEmpty() ? title : pinLabel);
        QStringList parts;
        if (!why.isEmpty()) {
            parts << why;
        }
        if (!title.isEmpty()) {
            parts << title;
        }
        if (!page.isEmpty()) {
            parts << page;
        }
        problem.message = parts.join(QStringLiteral(" \u00B7 "));
    }
}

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
            entries.push_back(NewFileEntry{
                .id = QStringLiteral("control:") + control.id,
                .kind = QStringLiteral("blueprint"),
                .blueprint = gs::bp::AssetKind::Control,
                .path = path,
                .title = translated(QT_TRANSLATE_NOOP("ScriptWorkbenchFiles", "Component blueprint: %1"))
                             .arg(control.detail.isEmpty() ? control.id : control.detail),
                .detail = path,
                .icon = QStringLiteral("puzzle")});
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
    if (const std::error_code error = platform::writeFileAtomically(toPath(file), contents.toStdString()); error) {
        return platform::fileBusy(error) ? NewFileWrite::Busy : NewFileWrite::Failed;
    }
    return NewFileWrite::Written;
}

}
