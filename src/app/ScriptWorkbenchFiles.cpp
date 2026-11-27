#include "ScriptWorkbenchFiles.h"

#include "ComponentLibrary.h"
#include "ProblemText.h"
#include "QtConversions.h"

#include <gs/bp/Api.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>
#include <gs/bp/Folder.h>
#include <gs/bp/Starter.h>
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
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

constexpr std::size_t kMostTreeEntries = 2000;
constexpr std::size_t kMostTaskJsonBytes = std::size_t{1} << 16;
constexpr qint64 kMostKeyFileBytes = qint64{1} << 22;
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

QString localizedCheckMessage(const ScriptProblem& problem)
{
    const QString& code = problem.code;
    if (code == QStringLiteral("GS0100")) {
        return QCoreApplication::translate("ScriptCheck", "Syntax error: %1").arg(problem.message);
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

bool readKeyFile(const QString& folder, const QString& path, gs::bp::Asset& asset)
{
    QFile file(QDir(folder).filePath(path));
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray bytes = file.read(kMostKeyFileBytes);
    const std::string text(bytes.constData(), static_cast<std::size_t>(bytes.size()));
    const gs::bp::ReadResult read = gs::bp::readAsset(text);
    if (!read.asset || read.asset->kind != gs::bp::AssetKind::Control) {
        return false;
    }
    asset = *read.asset;
    return true;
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

KeyFileState stateOf(const QString& folder, const QString& path, const gs::bp::Context& environment)
{
    KeyFileState state{.path = path,
                       .control = toQString(gs::bp::controlOfKeyFile(toPath(folder), path.toStdString())),
                       .keyDefault = false,
                       .onDisk = true,
                       .blocks = 0,
                       .defaultBlocks = 0};
    if (state.control.isEmpty()) {
        return state;
    }
    gs::bp::Asset asset;
    if (readKeyFile(folder, path, asset)) {
        state.keyDefault = gs::bp::isControlStarter(asset, environment);
        state.blocks = blocksOf(asset);
    }
    state.defaultBlocks = blocksOf(gs::bp::controlStarter(environment, state.control.toStdString()));
    return state;
}

}

bool keyFileStateOf(const QString& folder, const QString& path, KeyFileState& state)
{
    if (gs::bp::roleOfFile(path.toStdString()) != gs::bp::FileRole::Key) {
        return false;
    }
    const std::shared_ptr<const gs::bp::Context> environment = blueprintContext(folder, QString());
    if (environment == nullptr) {
        return false;
    }
    state = stateOf(folder, path, *environment);
    return true;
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
        if (!file.control.empty()) {
            have.insert(file.control);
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
    for (ScriptFile& file : tree.files) {
        if (file.folder || gs::bp::roleOfFile(file.path.toStdString()) != gs::bp::FileRole::Key) {
            continue;
        }
        const KeyFileState state = stateOf(folder, file.path, *environment);
        file.keyFile = true;
        file.control = state.control;
        file.keyDefault = state.keyDefault;
        file.blocks = state.blocks;
        file.defaultBlocks = state.defaultBlocks;
    }
    std::vector<PendingKeyFile> pending = pendingKeyFiles(folder, profile);
    if (pending.empty()) {
        return;
    }
    const QString keyFolder = toQString(gs::bp::kKeyFolder);
    auto at = std::ranges::find_if(tree.files, [&keyFolder](const ScriptFile& file) {
        return file.folder && file.path == keyFolder;
    });
    if (at == tree.files.end()) {
        tree.files.push_back(ScriptFile{.path = keyFolder,
                                        .name = keyFolder,
                                        .depth = 0,
                                        .folder = true,
                                        .open = !collapsed.contains(keyFolder),
                                        .kind = ScriptFileKind::Other});
        at = std::prev(tree.files.end());
    }
    if (!at->open) {
        return;
    }
    const int depth = at->depth + 1;
    std::vector<ScriptFile> added;
    for (const PendingKeyFile& entry : pending) {
        const int defaultBlocks = blocksOf(gs::bp::controlStarter(*environment, entry.control.toStdString()));
        added.push_back(ScriptFile{.path = entry.path,
                                   .name = QFileInfo(entry.path).fileName(),
                                   .depth = depth,
                                   .folder = false,
                                   .open = true,
                                   .kind = ScriptFileKind::Blueprint,
                                   .keyFile = true,
                                   .control = entry.control,
                                   .keyDefault = true,
                                   .onDisk = false,
                                   .blocks = 0,
                                   .defaultBlocks = defaultBlocks});
    }
    tree.files.insert(std::next(at), added.begin(), added.end());
}

namespace {

   490|std::shared_ptr<const gs::bp::Api> plainApi()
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
    if (const std::error_code error = platform::writeFileAtomically(toPath(file), contents.toStdString()); error) {
        return platform::fileBusy(error) ? NewFileWrite::Busy : NewFileWrite::Failed;
    }
    return NewFileWrite::Written;
}

}
