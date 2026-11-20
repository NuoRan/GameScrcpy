#include "BlueprintModel.h"

#include "AppSettings.h"
#include "BlueprintApi.h"
#include "DraftDiff.h"
#include "KeyLabels.h"
#include "NativeExtensions.h"
#include "QtConversions.h"
#include "ScriptWorkbenchApi.h"

#include <gs/bp/Api.h>
#include <gs/blueprint/Instrument.h>
#include <gs/input/Profile.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>
#include <gs/script/Resources.h>

#include <nlohmann/json.hpp>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJSValue>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <utility>
#include <variant>

namespace gs::app {

namespace {

constexpr std::size_t kMostProfileBytes = std::size_t{1} << 20;
constexpr std::size_t kMostPersonalBytes = std::size_t{4} << 20;
constexpr std::size_t kMostLibraryBytes = std::size_t{4} << 20;
constexpr std::string_view kPersonalFile = "blueprints/state.json";
constexpr std::string_view kPersonalFormat = "gamescrcpy.blueprint-state";

QString qs(std::string_view text)
{
    return toQString(text);
}

std::string utf8(const QString& text)
{
    return text.toStdString();
}

std::filesystem::path toPath(const QString& text)
{
    return std::filesystem::path(text.toStdWString());
}

QString say(const char* english)
{
    return QCoreApplication::translate("Blueprint", english);
}

QString label(const BlueprintLabels& labels, std::string_view key, const char* fallback)
{
    const std::string text = labels.text(key);
    return text.empty() ? say(fallback) : qs(text);
}

template <class Json>
QVariant variantOf(const Json& value)
{
    using Type = nlohmann::json::value_t;
    switch (value.type()) {
    case Type::boolean:
        return value.template get<bool>();
    case Type::number_integer:
        return static_cast<double>(value.template get<std::int64_t>());
    case Type::number_unsigned:
        return static_cast<double>(value.template get<std::uint64_t>());
    case Type::number_float:
        return value.template get<double>();
    case Type::string:
        return qs(value.template get_ref<const std::string&>());
    case Type::array: {
        QVariantList list;
        list.reserve(static_cast<qsizetype>(value.size()));
        for (const auto& item : value) {
            list.push_back(variantOf(item));
        }
        return list;
    }
    case Type::object: {
        QVariantMap map;
        for (auto it = value.begin(); it != value.end(); ++it) {
            map.insert(qs(it.key()), variantOf(it.value()));
        }
        return map;
    }
    case Type::null:
    case Type::binary:
    case Type::discarded:
        break;
    }
    return {};
}

nlohmann::json jsonOf(const QVariant& value)
{
    if (value.metaType() == QMetaType::fromType<QJSValue>()) {
        return jsonOf(value.value<QJSValue>().toVariant());
    }
    switch (value.typeId()) {
    case QMetaType::UnknownType:
    case QMetaType::Nullptr:
        return nullptr;
    case QMetaType::Bool:
        return value.toBool();
    case QMetaType::Int:
    case QMetaType::LongLong:
    case QMetaType::UInt:
    case QMetaType::ULongLong:
        return value.toLongLong();
    case QMetaType::Double:
    case QMetaType::Float:
        return value.toDouble();
    case QMetaType::QString:
        return utf8(value.toString());
    case QMetaType::QStringList:
    case QMetaType::QVariantList: {
        nlohmann::json list = nlohmann::json::array();
        for (const QVariant& item : value.toList()) {
            list.push_back(jsonOf(item));
        }
        return list;
    }
    case QMetaType::QVariantMap: {
        nlohmann::json map = nlohmann::json::object();
        const QVariantMap entries = value.toMap();
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
            map[utf8(it.key())] = jsonOf(it.value());
        }
        return map;
    }
    default:
        break;
    }
    if (value.canConvert<QVariantMap>()) {
        return jsonOf(QVariant(value.toMap()));
    }
    if (value.canConvert<QVariantList>()) {
        return jsonOf(QVariant(value.toList()));
    }
    return utf8(value.toString());
}

std::vector<std::string> keysOf(const QStringList& keys)
{
    std::vector<std::string> list;
    list.reserve(static_cast<std::size_t>(keys.size()));
    for (const QString& key : keys) {
        list.push_back(utf8(key));
    }
    return list;
}

struct ApiTexts {
    std::string report;
    std::string declarations;
};

const ApiTexts& apiTexts()
{
    static const ApiTexts texts = [] {
        ApiTexts found;
        for (const script::ApiFile& file : script::apiFiles()) {
            if (file.path.ends_with("api-report.json")) {
                found.report = file.contents;
            } else if (file.path.ends_with("gamescrcpy.d.ts")) {
                found.declarations = file.contents;
            }
        }
        return found;
    }();
    return texts;
}

std::vector<script::NodeInfo> installedNodes()
{
    const NativeExtensions* native = NativeExtensions::instance();
    return native != nullptr ? native->nodes() : std::vector<script::NodeInfo>{};
}

nlohmann::json nodeSpaces(const std::vector<script::NodeInfo>& nodes)
{
    nlohmann::json spaces = nlohmann::json::array();
    for (const script::NodeInfo& node : nodes) {
        const std::string path = script::nodePath(node.extension, node.name);
        const std::string owner = path.substr(0, path.rfind('.'));
        auto space = std::find_if(spaces.begin(), spaces.end(),
                                  [&owner](const nlohmann::json& each) { return each.at("name") == owner; });
        if (space == spaces.end()) {
            spaces.push_back({{"name", owner}, {"functions", nlohmann::json::array()}});
            space = std::prev(spaces.end());
        }
        (*space)["functions"].push_back({{"name", node.name}, {"signature", script::nodeSignature(node)}});
    }
    return spaces;
}

std::string reportWithExtensions()
{
    const nlohmann::json spaces = nodeSpaces(installedNodes());
    std::string report = apiTexts().report;
    if (!spaces.empty()) {
        nlohmann::json root = nlohmann::json::parse(report, nullptr, false);
        if (root.is_object() && root["namespaces"].is_array()) {
            for (const nlohmann::json& space : spaces) {
                root["namespaces"].push_back(space);
            }
            report = root.dump();
        }
    }
    return report;
}

std::shared_ptr<const blueprint::Api> oldApi()
{
    static std::mutex mutex;
    static std::string cachedNodes;
    static std::shared_ptr<const blueprint::Api> cached;
    const nlohmann::json spaces = nodeSpaces(installedNodes());
    const std::string key = spaces.dump();
    const std::scoped_lock lock(mutex);
    if (cached == nullptr || key != cachedNodes) {
        cached = blueprint::loadApi(reportWithExtensions(), apiTexts().declarations);
        cachedNodes = key;
    }
    return cached;
}

std::vector<bp::ExtensionInfo> extensionEntries()
{
    std::vector<bp::ExtensionInfo> entries;
    for (const script::NodeInfo& node : installedNodes()) {
        const std::string path = script::nodePath(node.extension, node.name);
        std::string owner = path.substr(0, path.rfind('.'));
        if (std::ranges::find(entries, owner, &bp::ExtensionInfo::owner) == entries.end()) {
            entries.push_back({std::move(owner), node.extensionName.empty() ? node.extension : node.extensionName});
        }
    }
    return entries;
}

class KeyFinder
{
public:
    QString found;

    template <typename... Args> void identifier(Args&&...) {}
    template <typename... Args> void optionalIdentifier(Args&&...) {}
    template <typename... Args> void text(Args&&...) {}
    template <typename... Args> void optionalText(Args&&...) {}
    template <typename... Args> void requiredText(Args&&...) {}
    template <typename... Args> void valueTable(Args&&...) {}
    template <typename... Args> void optionalVec2(Args&&...) {}
    template <typename... Args> void choice(Args&&...) {}
    template <typename... Args> void integer(Args&&...) {}
    template <typename... Args> void number(Args&&...) {}
    template <typename... Args> void boolean(Args&&...) {}
    template <typename... Args> void vec2(Args&&...) {}
    template <typename... Args> void points(Args&&...) {}
    template <typename... Args> void value(Args&&...) {}
    template <typename... Args> void list(Args&&...) {}
    template <typename... Args> void json(Args&&...) {}
    template <typename... Args> void flag(Args&&...) {}
    template <typename... Args> void condition(Args&&...) {}
    template <typename... Args> void constantText(Args&&...) {}
    template <typename... Args> void constantInteger(Args&&...) {}
    template <typename... Args> void object(Args&&...) {}

    template <typename Fn>
    void group(std::string_view, Fn&& visitFields)
    {
        if (found.isEmpty()) {
            visitFields(*this);
        }
    }

    void binding(std::string_view, const std::optional<input::Binding>& field, input::SlotKind,
                 input::Claim = input::Claim::Lock)
    {
        take(field);
    }

    void optionalChord(std::string_view, const std::optional<input::Chord>& field)
    {
        if (found.isEmpty() && field) {
            found = keyLabel(*field).text;
        }
    }

    void bindingTable(std::string_view, const std::vector<input::NamedBinding>& field)
    {
        for (const input::NamedBinding& entry : field) {
            take(entry.binding);
        }
    }

    void slotTable(std::string_view name, const std::vector<input::NamedBinding>& field) { bindingTable(name, field); }

    void extension(std::string_view, const std::string& component, const std::vector<input::NamedBinding>& keys,
                   const std::vector<input::NamedValue>&)
    {
        if (!component.empty()) {
            bindingTable("inputs", keys);
        }
    }

    template <typename... Alternatives, std::size_t N>
    void variant(std::string_view, const std::variant<Alternatives...>& field, const std::array<std::string_view, N>&)
    {
        std::visit([this](const auto& alternative) { std::decay_t<decltype(alternative)>::visit(*this, alternative); },
                   field);
    }

private:
    void take(const std::optional<input::Binding>& field)
    {
        if (found.isEmpty() && field && field->input) {
            found = keyLabel(*field->input).text;
        }
    }
};

std::string controlKey(const input::Control& control)
{
    KeyFinder finder;
    input::Control::visit(finder, control);
    return finder.found.toStdString();
}

void readProfileEntries(blueprint::Environment& environment, const QString& root)
{
    environment.controls.clear();
    environment.vars.clear();
    environment.images.clear();
    environment.regions.clear();
    environment.points.clear();
    if (root.isEmpty()) {
        return;
    }
    std::string contents;
    if (!platform::readFile(toPath(QDir(root).filePath(QStringLiteral("profile.json"))), kMostProfileBytes, contents,
                            platform::WhenBusy::GiveUp)) {
        const input::LoadResult loaded = input::loadProfile(contents);
        if (loaded.ok()) {
            for (const input::Control& control : loaded.profile.controls) {
                std::string type(input::kControlTypeNames[control.kind.index()]);
                if (!type.empty()) {
                    type[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(type[0])));
                }
                environment.controls.push_back({control.id, control.name, type, controlKey(control)});
            }
            for (const input::Variable& variable : loaded.profile.vars) {
                const char* kind = std::holds_alternative<bool>(variable.initial)     ? "toggle"
                                 : std::holds_alternative<double>(variable.initial) ? "number"
                                                                                     : "text";
                environment.vars.push_back({variable.id, variable.name, kind});
            }
        }
    }
    const script::LoadedResources resources =
        script::loadResources(toPath(QDir(root).filePath(qs(script::kResourcesFile))));
    if (resources) {
        for (const script::TemplateResource& image : resources->templates) {
            const QString file = QDir(QDir(root).filePath(QStringLiteral("res"))).filePath(qs(image.file));
            environment.images.push_back({image.name, utf8(QUrl::fromLocalFile(file).toString())});
        }
        for (const script::RegionResource& region : resources->regions) {
            environment.regions.push_back(region.name);
        }
        for (const script::PointResource& point : resources->points) {
            environment.points.push_back(point.name);
        }
    }
}

std::string ownControlOf(std::string_view fileName)
{
    constexpr std::string_view kFolder = "controls/";
    if (!fileName.starts_with(kFolder)) {
        return {};
    }
    const std::string_view rest = fileName.substr(kFolder.size());
    const std::size_t dot = rest.rfind('.');
    if (rest.find('/') != std::string_view::npos || dot == std::string_view::npos || dot == 0) {
        return {};
    }
    return std::string(rest.substr(0, dot));
}

void readLibrary(blueprint::Environment& environment, const QString& root, const QVariantMap& open)
{
    environment.libraryImport = blueprint::libraryImportFor(environment.fileName);
    environment.library.clear();
    if (environment.libraryImport.empty()) {
        return;
    }
    const QString name = qs(blueprint::kLibraryFile);
    if (const auto found = open.constFind(name); found != open.constEnd()) {
        environment.library = blueprint::libraryFunctions(utf8(found.value().toString()));
        return;
    }
    std::string contents;
    if (root.isEmpty()
        || platform::readFile(toPath(QDir(root).filePath(name)), kMostLibraryBytes, contents, platform::WhenBusy::GiveUp)) {
        return;
    }
    environment.library = blueprint::libraryFunctions(contents);
}

}

std::optional<std::string> instrumentModule(const std::filesystem::path& folder, const std::string& module,
                                            const std::string& typescript)
{
    static const BlueprintLabels labels;
    blueprint::Environment environment;
    environment.api = oldApi();
    environment.labels = &labels;
    for (const bp::ExtensionInfo& entry : extensionEntries()) {
        environment.extensions.push_back({entry.owner, entry.name});
    }
    environment.fileName = module;
    environment.ownControl = ownControlOf(module);
    readProfileEntries(environment, QString::fromStdWString(folder.wstring()));
    readLibrary(environment, QString::fromStdWString(folder.wstring()), {});
    const blueprint::Instrumented made = blueprint::instrument(typescript, environment);
    if (!made.problems.empty()) {
        return std::nullopt;
    }
    return "const __gs=__gsFor(" + nlohmann::json(module).dump() + ");" + made.javascript;
}

blueprint::Environment blueprintEnvironment(const std::filesystem::path& folder, const std::string& fileName,
                                            const blueprint::Labels* labels)
{
    blueprint::Environment environment;
    environment.api = oldApi();
    environment.labels = labels;
    environment.fileName = fileName;
    environment.ownControl = ownControlOf(fileName);
    for (const bp::ExtensionInfo& entry : extensionEntries()) {
        environment.extensions.push_back({entry.owner, entry.name});
    }
    readProfileEntries(environment, QString::fromStdWString(folder.wstring()));
    readLibrary(environment, QString::fromStdWString(folder.wstring()), {});
    return environment;
}

BlueprintModel::BlueprintModel(QObject* parent)
    : QObject(parent)
{
    m_api = blueprintApi();
    refreshEnvironment();
}

BlueprintModel::~BlueprintModel() = default;

BlueprintText* BlueprintModel::text() const
{
    return m_documentObject != nullptr ? qobject_cast<BlueprintText*>(m_documentObject.data()) : nullptr;
}

QString BlueprintModel::documentPath() const
{
    return m_documentObject != nullptr ? m_documentObject->property("path").toString() : QString();
}

QString BlueprintModel::folder() const
{
    return m_bench != nullptr ? m_bench->property("folder").toString() : QString();
}

QString BlueprintModel::documentFolder() const
{
    const QString own = m_documentObject != nullptr ? m_documentObject->property("folder").toString() : QString();
    return own.isEmpty() ? folder() : own;
}

QString BlueprintModel::fileKey() const
{
    const QString path = documentPath();
    if (path.isEmpty()) {
        return {};
    }
    const QString root = documentFolder();
    return root.isEmpty() ? path : QDir::cleanPath(root + u'/' + path);
}

const BlueprintModel::FileState* BlueprintModel::savedState() const
{
    const QString key = fileKey();
    if (key.isEmpty()) {
        return nullptr;
    }
    const auto found = m_personal.find(utf8(key));
    return found != m_personal.end() ? &found->second : nullptr;
}

BlueprintModel::FileState& BlueprintModel::fileState()
{
    return m_personal[utf8(fileKey())];
}

void BlueprintModel::loadPersonalState()
{
    if (m_personalLoaded) {
        return;
    }
    m_personalLoaded = true;
    std::string contents;
    const std::filesystem::path file = dataDirectory() / std::filesystem::path(std::string(kPersonalFile));
    if (platform::readFile(file, kMostPersonalBytes, contents, platform::WhenBusy::GiveUp)) {
        return;
    }
    const nlohmann::json root = nlohmann::json::parse(contents, nullptr, false);
    if (root.is_discarded() || !root.is_object()
        || root.value("format", std::string()) != std::string(kPersonalFormat)) {
        return;
    }
    const auto files = root.find("files");
    if (files == root.end() || !files->is_object()) {
        return;
    }
    for (auto it = files->begin(); it != files->end(); ++it) {
        if (!it.value().is_object()) {
            continue;
        }
        FileState state;
        state.page = it.value().value("page", std::string());
        if (const auto views = it.value().find("views"); views != it.value().end() && views->is_object()) {
            for (auto view = views->begin(); view != views->end(); ++view) {
                if (!view.value().is_object()) {
                    continue;
                }
                state.views[view.key()] = PageView{view.value().value("x", 0.0), view.value().value("y", 0.0),
                                                   view.value().value("zoom", 1.0)};
            }
        }
        if (const auto points = it.value().find("breakpoints"); points != it.value().end() && points->is_array()) {
            for (const nlohmann::json& point : *points) {
                if (point.is_string()) {
                    state.breakpoints.insert(point.get<std::string>());
                }
            }
        }
        if (const auto points = it.value().find("disabled"); points != it.value().end() && points->is_array()) {
            for (const nlohmann::json& point : *points) {
                if (point.is_string()) {
                    state.disabled.insert(point.get<std::string>());
                }
            }
        }
        m_personal[it.key()] = std::move(state);
    }
}

void BlueprintModel::savePersonalState()
{
    if (m_documentObject != nullptr && m_documentObject->property("recorded").toBool()) {
        return;
    }
    const QString key = fileKey();
    if (m_bp != nullptr && !key.isEmpty()) {
        FileState& state = fileState();
        state.page = utf8(m_page);
        state.breakpoints = m_view.breakpoints;
        state.disabled = m_view.disabledBreakpoints;
    }
    if (!m_personalLoaded) {
        loadPersonalState();
    }
    nlohmann::json files = nlohmann::json::object();
    for (const auto& [path, state] : m_personal) {
        nlohmann::json views = nlohmann::json::object();
        for (const auto& [page, view] : state.views) {
            views[page] = {{"x", view.x}, {"y", view.y}, {"zoom", view.zoom}};
        }
        files[path] = {{"page", state.page},
                       {"views", std::move(views)},
                       {"breakpoints", state.breakpoints},
                       {"disabled", state.disabled}};
    }
    nlohmann::json root = nlohmann::json::object();
    root["format"] = kPersonalFormat;
    root["version"] = 1;
    root["files"] = std::move(files);
    const std::filesystem::path file = dataDirectory() / std::filesystem::path(std::string(kPersonalFile));
    std::error_code ignored;
    std::filesystem::create_directories(file.parent_path(), ignored);
    if (const std::error_code failed = platform::writeFileAtomically(file, root.dump(2) + "\n"); failed) {
        qWarning("blueprint editor state %s could not be saved: %s", file.string().c_str(), failed.message().c_str());
    }
}

void BlueprintModel::setBench(QObject* bench)
{
    if (bench == m_bench) {
        return;
    }
    if (m_bench != nullptr) {
        disconnect(m_bench.data(), nullptr, this, nullptr);
    }
    m_bench = bench;
    if (m_bench != nullptr && m_bench->metaObject()->indexOfSignal("filesChanged()") >= 0) {
        connect(m_bench.data(), SIGNAL(filesChanged()), this, SLOT(benchFilesChanged()));
    }
    refreshEnvironment();
    emit benchChanged();
    if (m_documentObject != nullptr) {
        m_bp.reset();
        parse();
    }
}

void BlueprintModel::setDocument(QObject* document)
{
    if (document == m_documentObject) {
        return;
    }
    if (m_bp != nullptr) {
        savePersonalState();
    }
    if (m_documentObject != nullptr) {
        disconnect(m_documentObject.data(), nullptr, this, nullptr);
    }
    if (m_editor != nullptr) {
        disconnect(m_editor.data(), nullptr, this, nullptr);
    }
    m_documentObject = document;
    m_editor = nullptr;
    m_bp.reset();
    m_parsedText.clear();
    m_problem.clear();
    m_problemLine = 0;
    m_selection.clear();
    m_page.clear();
    m_machines.clear();
    m_details.clear();
    m_viewState.clear();
    m_view = gs::bp::ViewState{};
    if (m_documentObject != nullptr) {
        const QMetaObject* meta = m_documentObject->metaObject();
        if (meta->indexOfSignal("textChanged()") >= 0) {
            connect(m_documentObject.data(), SIGNAL(textChanged()), this, SLOT(textChanged()));
        }
        if (meta->indexOfSignal("saved()") >= 0) {
            connect(m_documentObject.data(), SIGNAL(saved()), this, SLOT(documentSaved()));
        }
    }
    refreshEnvironment();
    loadPersonalState();
    if (const FileState* state = savedState()) {
        m_page = qs(state->page);
        m_view.breakpoints = state->breakpoints;
        m_view.disabledBreakpoints = state->disabled;
    }
    emit documentChanged();
    emit historyChanged();
    emit selectionChanged();
    emit pageChanged();
    emit detailsChanged();
    parse();
}

void BlueprintModel::refreshEnvironment()
{
    m_api = blueprintApi();
    const QString root = folder().isEmpty() ? documentFolder() : folder();
    m_context = bp::readContext(toPath(root), utf8(documentPath()), m_api, &m_labels);
    if (m_context == nullptr) {
        m_context = std::make_shared<bp::Context>();
    }
    m_context->api = m_api;
    m_context->labels = &m_labels;
    m_context->extensions = extensionEntries();
    m_context->readOnly = m_documentObject != nullptr && m_documentObject->property("readOnly").toBool();
    if (m_bench != nullptr) {
        const QVariantMap gone = m_bench->property("goneControls").toMap();
        if (!gone.isEmpty()) {
            std::vector<bp::ControlInfo> entries;
            entries.reserve(static_cast<std::size_t>(gone.size()));
            for (auto it = gone.cbegin(); it != gone.cend(); ++it) {
                entries.push_back({utf8(it.key()), utf8(it.value().toString()), {}, {}});
            }
            m_context->gone = std::move(entries);
        }
    }
}

void BlueprintModel::syncEditor()
{
    BlueprintText* source = text();
    QTextDocument* editor = source != nullptr ? source->editor() : nullptr;
    if (editor == m_editor) {
        return;
    }
    if (m_editor != nullptr) {
        disconnect(m_editor.data(), nullptr, this, nullptr);
    }
    m_editor = editor;
    if (m_editor != nullptr) {
        connect(m_editor.data(), &QTextDocument::undoAvailable, this, &BlueprintModel::historyChanged);
        connect(m_editor.data(), &QTextDocument::redoAvailable, this, &BlueprintModel::historyChanged);
    }
    emit historyChanged();
}

void BlueprintModel::textChanged()
{
    syncEditor();
    if (m_applying) {
        return;
    }
    scheduleParse();
}

void BlueprintModel::documentSaved()
{
    savePersonalState();
}

void BlueprintModel::benchFilesChanged()
{
    refreshEnvironment();
    if (m_bp != nullptr) {
        rebuild(m_bp->shared());
    }
}

void BlueprintModel::scheduleParse()
{
    if (m_parseQueued) {
        return;
    }
    m_parseQueued = true;
    QTimer::singleShot(0, this, [this] { parse(); });
}

namespace {

QString machineStateKey(const bp::Asset& asset, const QString& machine, const QString& stateName)
{
    const bp::Graph* graph = nullptr;
    if (bp::findNode(asset, utf8(machine), &graph) == nullptr || graph == nullptr) {
        return {};
    }
    for (const bp::Node& node : graph->nodes) {
        if (node.type != "machine.state" || !node.data.is_object()) {
            continue;
        }
        const bp::Graph* state = bp::findGraph(asset, node.data.value("state", std::string()));
        if (state != nullptr && qs(state->name) == stateName) {
            return qs(node.id);
        }
    }
    return {};
}

void putLog(QVariantMap& details, const QVariantList& entries, const QString& title)
{
    QVariantList groups = details.value(QStringLiteral("groups")).toList();
    for (QVariant& groupValue : groups) {
        QVariantMap group = groupValue.toMap();
        QVariantList fields = group.value(QStringLiteral("fields")).toList();
        for (QVariant& fieldValue : fields) {
            QVariantMap field = fieldValue.toMap();
            if (field.value(QStringLiteral("name")).toString() != QStringLiteral("log")) {
                continue;
            }
            field.insert(QStringLiteral("entries"), entries);
            fieldValue = field;
            group.insert(QStringLiteral("fields"), fields);
            groupValue = group;
            details.insert(QStringLiteral("groups"), groups);
            return;
        }
    }
    const QVariantMap field{{QStringLiteral("name"), QStringLiteral("log")},
                            {QStringLiteral("label"), title},
                            {QStringLiteral("editor"), QStringLiteral("log")},
                            {QStringLiteral("value"), QVariant()},
                            {QStringLiteral("entries"), entries}};
    groups.push_back(QVariantMap{{QStringLiteral("title"), QString()},
                                 {QStringLiteral("fields"), QVariantList{field}}});
    details.insert(QStringLiteral("groups"), groups);
}

}

gs::bp::Blueprint* BlueprintModel::blueprint()
{
    BlueprintText* source = text();
    if (source == nullptr) {
        return nullptr;
    }
    if (m_parseQueued || m_bp == nullptr || source->text() != m_parsedText) {
        parse();
    }
    return m_problem.isEmpty() ? m_bp.get() : nullptr;
}

void BlueprintModel::parse()
{
    m_parseQueued = false;
    BlueprintText* source = text();
    if (source == nullptr) {
        m_bp.reset();
        m_parsedText.clear();
        m_problem.clear();
        m_problemLine = 0;
        publish();
        return;
    }
    const QString current = source->text();
    if (m_bp != nullptr && current == m_parsedText) {
        return;
    }
    m_parsedText = current;
    bp::ReadResult read = bp::readAsset(utf8(current));
    if (!read.asset) {
        m_problem = qs(read.error);
        m_problemLine = 0;
        publish();
        return;
    }
    m_problem.clear();
    m_problemLine = 0;
    rebuild(std::make_shared<const bp::Asset>(std::move(*read.asset)));
}

void BlueprintModel::rebuild(std::shared_ptr<const bp::Asset> asset)
{
    m_bp = std::make_unique<bp::Blueprint>(std::move(asset), m_context, m_measured);
    publish();
}

QString BlueprintModel::apply(const bp::Outcome& outcome)
{
    if (!outcome.ok()) {
        return qs(outcome.reason);
    }
    if (!outcome.notice.empty()) {
        emit toast(qs(outcome.notice));
    }
    if (outcome.asset == nullptr) {
        return {};
    }
    BlueprintText* target = text();
    if (target == nullptr || m_context->readOnly) {
        return label(m_labels, "reason:readOnly", "The blueprint is read only");
    }
    const QString next = qs(bp::writeAsset(*outcome.asset));
    const QString current = target->text();
    if (current == next) {
        m_parsedText = next;
        rebuild(outcome.asset);
        return {};
    }
    m_applying = true;
    const std::array changes{TextChange{0, static_cast<int>(current.size()), next}};
    const bool done = target->edit(changes);
    m_applying = false;
    if (!done) {
        return label(m_labels, "reason:readOnly", "The blueprint is read only");
    }
    emit historyChanged();
    if (target->text() == next) {
        m_parsedText = next;
        m_problem.clear();
        m_problemLine = 0;
        rebuild(outcome.asset);
    } else {
        m_parsedText.clear();
        parse();
    }
    return {};
}

void BlueprintModel::publishDiff(const std::string& page)
{
    DraftGraphChanges changes;
    if (!m_diffBase.isEmpty() && m_context != nullptr) {
        const bp::ReadResult base = bp::readAsset(utf8(m_diffBase));
        if (base.asset) {
            changes = draftGraphChanges(*base.asset, m_bp->asset(), page, *m_context);
        }
    }
    m_diffRemoved = changes.removed;
    QVariantList nodes = m_graph.value(QStringLiteral("nodes")).toList();
    for (QVariant& value : nodes) {
        QVariantMap node = value.toMap();
        const QString mark = changes.marks.value(node.value(QStringLiteral("key")).toString());
        if (mark.isEmpty()) {
            node.remove(QStringLiteral("diff"));
        } else {
            node.insert(QStringLiteral("diff"), mark);
        }
        value = node;
    }
    m_graph.insert(QStringLiteral("nodes"), nodes);
}

void BlueprintModel::publish()
{
    syncEditor();
    m_ready = m_bp != nullptr;
    if (m_bp == nullptr) {
        m_pages.clear();
        m_crumbs.clear();
        m_graph.clear();
        m_sidebar.clear();
        m_graphText = QStringLiteral("{}");
        m_sidebarText = QStringLiteral("[]");
        m_viewState.clear();
        m_results.clear();
        m_compileState = QStringLiteral("ok");
        m_diffRemoved.clear();
        m_errorCount = 0;
        m_warningCount = 0;
        emit graphChanged();
        publishDetails();
        return;
    }
    const QString before = m_page;
    if (m_page.isEmpty()) {
        if (const FileState* state = savedState(); state != nullptr) {
            const QString remembered = qs(state->page);
            if (!remembered.isEmpty() && m_bp->hasPage(utf8(remembered))) {
                m_page = remembered;
            }
        }
    }
    if (!m_page.isEmpty() && !m_bp->hasPage(utf8(m_page))) {
        m_page.clear();
    }
    if (m_page.isEmpty()) {
        m_page = qs(m_bp->mainPage());
    }
    m_pages = variantOf(m_bp->pages()).toList();
    if (m_page.isEmpty() || !m_bp->hasPage(utf8(m_page))) {
        for (const QVariant& value : m_pages) {
            const QString key = value.toMap().value(QStringLiteral("key")).toString();
            if (!key.isEmpty() && m_bp->hasPage(utf8(key))) {
                m_page = key;
                break;
            }
        }
    }
    if (m_page != before) {
        emit pageChanged();
    }
    const std::string page = utf8(m_page);
    m_crumbs = variantOf(m_bp->crumbs(page)).toList();
    const nlohmann::ordered_json sidebar = m_bp->sidebar(page);
    m_sidebar = variantOf(sidebar).toList();
    m_sidebarText = qs(sidebar.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
    PageView view;
    if (const FileState* state = savedState(); state != nullptr) {
        if (const auto found = state->views.find(page); found != state->views.end()) {
            view = found->second;
        }
    }
    m_view.view = nlohmann::json{{"x", view.x}, {"y", view.y}, {"zoom", view.zoom}};
    const nlohmann::ordered_json graph = m_bp->graph(page, m_view);
    m_graph = variantOf(graph).toMap();
    if (!m_problem.isEmpty() || m_context->readOnly) {
        m_graph.insert(QStringLiteral("readOnly"), true);
    }
    if (const auto found = graph.find("view"); found != graph.end() && found->is_object()) {
        m_viewState = variantOf(*found).toMap();
    } else {
        m_viewState = QVariantMap{{QStringLiteral("x"), view.x},
                                  {QStringLiteral("y"), view.y},
                                  {QStringLiteral("zoom"), view.zoom}};
    }
    publishDiff(page);
    m_graphText = QString::fromUtf8(QJsonDocument::fromVariant(m_graph).toJson(QJsonDocument::Compact));
    std::set<QString> present;
    for (const QVariant& value : m_graph.value(QStringLiteral("nodes")).toList()) {
        present.insert(value.toMap().value(QStringLiteral("key")).toString());
    }
    for (const QVariant& value : m_graph.value(QStringLiteral("comments")).toList()) {
        present.insert(value.toMap().value(QStringLiteral("key")).toString());
    }
    QStringList kept;
    for (const QString& key : m_selection) {
        if (present.contains(key)) {
            kept.push_back(key);
        }
    }
    const bool selectionChangedNow = kept != m_selection;
    m_selection = kept;
    m_errorCount = 0;
    m_warningCount = 0;
    for (const bp::Diagnostic& diagnostic : m_bp->diagnostics()) {
        if (diagnostic.severity == bp::Severity::Error) {
            ++m_errorCount;
        } else {
            ++m_warningCount;
        }
    }
    m_results = variantOf(m_bp->results()).toList();
    m_compileState = m_errorCount > 0   ? QStringLiteral("errors")
                     : m_warningCount > 0 ? QStringLiteral("warnings")
                                          : QStringLiteral("ok");
    emit graphChanged();
    if (selectionChangedNow) {
        emit selectionChanged();
    }
    publishDetails();
}

void BlueprintModel::publishDetails()
{
    QVariantMap made;
    if (m_bp != nullptr && m_selection.size() == 1) {
        const QString key = m_selection.front();
        made = variantOf(m_bp->details(utf8(m_page), utf8(key))).toMap();
        QVariantList entries;
        for (auto it = m_machines.cbegin(); it != m_machines.cend(); ++it) {
            for (const auto& [state, log] : it->second.log) {
                if (machineStateKey(m_bp->asset(), it->first, state) != key) {
                    continue;
                }
                for (const Transition& entry : log) {
                    entries.push_back(QVariantMap{{QStringLiteral("time"), entry.time},
                                                  {QStringLiteral("text"), entry.text},
                                                  {QStringLiteral("tone"), entry.tone}});
                }
            }
        }
        if (!entries.isEmpty()) {
            putLog(made, entries, label(m_labels, "detail:log", "Log"));
        }
    }
    if (made != m_details) {
        m_details = made;
        emit detailsChanged();
    }
}

bool BlueprintModel::canUndo() const
{
    BlueprintText* source = text();
    QTextDocument* editor = source != nullptr ? source->editor() : nullptr;
    return editor != nullptr && editor->isUndoAvailable();
}

bool BlueprintModel::canRedo() const
{
    BlueprintText* source = text();
    QTextDocument* editor = source != nullptr ? source->editor() : nullptr;
    return editor != nullptr && editor->isRedoAvailable();
}

void BlueprintModel::setPage(const QString& page)
{
    if (page == m_page) {
        return;
    }
    if (m_bp == nullptr || !m_bp->hasPage(utf8(page))) {
        return;
    }
    m_page = page;
    m_selection.clear();
    emit pageChanged();
    emit selectionChanged();
    publish();
    savePersonalState();
}

void BlueprintModel::setSelection(const QStringList& keys)
{
    if (keys == m_selection) {
        return;
    }
    m_selection = keys;
    emit selectionChanged();
    publishDetails();
}

void BlueprintModel::setDiffBase(const QString& base)
{
    if (base == m_diffBase) {
        return;
    }
    m_diffBase = base;
    emit diffBaseChanged();
    publish();
}

QVariantList BlueprintModel::controls() const
{
    QVariantList list;
    if (m_context != nullptr) {
        list.reserve(static_cast<qsizetype>(m_context->controls.size()));
        for (const bp::ControlInfo& entry : m_context->controls) {
            list.append(QVariantMap{{QStringLiteral("id"), qs(entry.id)},
                                    {QStringLiteral("name"), entry.name.empty() ? qs(entry.id) : qs(entry.name)},
                                    {QStringLiteral("type"), qs(entry.type)}});
        }
    }
    return list;
}

QString BlueprintModel::check(const QString& from, const QString& fromPin, const QString& to, const QString& toPin) const
{
    return m_bp != nullptr ? qs(m_bp->check(utf8(from), utf8(fromPin), utf8(to), utf8(toPin))) : QString();
}

QString BlueprintModel::connectPins(const QString& from, const QString& fromPin, const QString& to, const QString& toPin)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->connect(utf8(from), utf8(fromPin), utf8(to), utf8(toPin))) : QString();
}

QString BlueprintModel::rewire(const QString& node, const QString& pin, const QString& toNode, const QString& toPin)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->rewire(utf8(node), utf8(pin), utf8(toNode), utf8(toPin))) : QString();
}

QString BlueprintModel::disconnectPin(const QString& node, const QString& pin)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->disconnect(utf8(node), utf8(pin))) : QString();
}

QString BlueprintModel::removeWire(const QString& wire)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->removeWire(utf8(wire))) : QString();
}

QString BlueprintModel::setValue(const QString& node, const QString& pin, const QVariant& value)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->setValue(utf8(node), utf8(pin), jsonOf(value))) : QString();
}

QVariantList BlueprintModel::catalog(const QString& fromNode, const QString& fromPin, const QString& query) const
{
    if (m_bp == nullptr) {
        return {};
    }
    QVariantList list =
        variantOf(m_bp->catalog(utf8(m_page), utf8(fromNode), utf8(fromPin), utf8(query))).toList();
    const ScriptApi& api = ScriptApi::installed();
    for (QVariant& value : list) {
        QVariantMap item = value.toMap();
        const QString description = api.documentationOf(item.value(QStringLiteral("api")).toString());
        if (!description.isEmpty()) {
            item.insert(QStringLiteral("description"), description);
            value = item;
        }
    }
    return list;
}

QVariantMap BlueprintModel::add(const QString& id, double x, double y, const QString& fromNode, const QString& fromPin)
{
    QVariantMap result{{QStringLiteral("key"), QString()}, {QStringLiteral("problem"), QString()}};
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return result;
    }
    const bp::Outcome outcome = edited->add(utf8(m_page), utf8(id), x, y, utf8(fromNode), utf8(fromPin));
    const QString problem = apply(outcome);
    result.insert(QStringLiteral("problem"), problem);
    if (problem.isEmpty()) {
        result.insert(QStringLiteral("key"), qs(outcome.key));
    }
    return result;
}

QVariantMap BlueprintModel::drop(const QVariant& item, double x, double y, const QString& node, const QString& pin)
{
    QVariantMap result{{QStringLiteral("key"), QString()}, {QStringLiteral("problem"), QString()}};
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return result;
    }
    const bp::Outcome outcome = edited->drop(utf8(m_page), jsonOf(item), x, y, utf8(node), utf8(pin));
    const QString problem = apply(outcome);
    result.insert(QStringLiteral("problem"), problem);
    if (problem.isEmpty()) {
        result.insert(QStringLiteral("key"), qs(outcome.key));
    }
    return result;
}

QVariantMap BlueprintModel::insertOnWire(const QString& wire, const QString& node)
{
    QVariantMap result{{QStringLiteral("key"), QString()}, {QStringLiteral("problem"), QString()}};
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return result;
    }
    const bp::Outcome outcome = edited->insertOnWire(utf8(wire), utf8(node));
    const QString problem = apply(outcome);
    result.insert(QStringLiteral("problem"), problem);
    if (problem.isEmpty()) {
        result.insert(QStringLiteral("key"), qs(outcome.key));
    }
    return result;
}

QString BlueprintModel::remove(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->remove(utf8(m_page), keysOf(keys))) : QString();
}

QString BlueprintModel::duplicate(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->duplicate(utf8(m_page), keysOf(keys))) : QString();
}

QString BlueprintModel::copyText(const QStringList& keys) const
{
    return m_bp != nullptr ? qs(m_bp->copy(keysOf(keys))) : QString();
}

QString BlueprintModel::paste(const QString& textValue, double x, double y)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->paste(utf8(m_page), utf8(textValue), x, y)) : QString();
}

QString BlueprintModel::replaceControl(const QString& node, const QString& from, const QString& to)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->replaceControl(utf8(node), utf8(from), utf8(to))) : QString();
}

QString BlueprintModel::collapse(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->collapse(utf8(m_page), keysOf(keys))) : QString();
}

QString BlueprintModel::move(const QStringList& keys, double dx, double dy)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->move(utf8(m_page), keysOf(keys), dx, dy)) : QString();
}

QString BlueprintModel::addComment(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    const bp::Outcome outcome = edited->addComment(utf8(m_page), keysOf(keys));
    const QString problem = apply(outcome);
    if (problem.isEmpty() && !outcome.key.empty()) {
        setSelection({qs(outcome.key)});
    }
    return problem;
}

QString BlueprintModel::editComment(const QString& key, const QVariantMap& changes)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->editComment(utf8(m_page), utf8(key), jsonOf(changes))) : QString();
}

QString BlueprintModel::addReroute(const QString& wire, double x, double y)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->addReroute(utf8(m_page), utf8(wire), x, y)) : QString();
}

QString BlueprintModel::arrange()
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->arrange(utf8(m_page))) : QString();
}

void BlueprintModel::measured(const QVariantMap& sizes)
{
    bool changed = false;
    for (auto it = sizes.cbegin(); it != sizes.cend(); ++it) {
        const QVariantList size = it.value().toList();
        if (size.size() < 2) {
            continue;
        }
        const bp::Size entry{size.at(0).toDouble(), size.at(1).toDouble()};
        const std::string key = utf8(it.key());
        const auto found = m_measured.find(key);
        if (found != m_measured.end() && found->second.width == entry.width
            && found->second.height == entry.height) {
            continue;
        }
        m_measured[key] = entry;
        changed = true;
    }
    if (changed && m_bp != nullptr) {
        rebuild(m_bp->shared());
    }
}

void BlueprintModel::setView(double x, double y, double zoom)
{
    if (m_bp == nullptr || m_page.isEmpty()) {
        return;
    }
    PageView& view = fileState().views[utf8(m_page)];
    if (view.x == x && view.y == y && view.zoom == zoom) {
        return;
    }
    view = PageView{x, y, zoom};
    publish();
}

QString BlueprintModel::open(const QString& node)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    const QString page = qs(edited->open(utf8(node)));
    if (!page.isEmpty() && !page.startsWith(u"file:")) {
        setPage(page);
    }
    return page;
}

QString BlueprintModel::editDetail(const QString& name, const QVariant& value)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr || m_selection.size() != 1) {
        return {};
    }
    return apply(edited->editDetail(utf8(m_page), utf8(m_selection.front()), utf8(name), jsonOf(value)));
}

QVariantMap BlueprintModel::variableForm(QVariantMap spec) const
{
    QVariantList types;
    for (const char* base : {"bool", "int", "float", "text", "point", "region", "image", "color", "key", "duration",
                             "component", "any"}) {
        const QString name = QString::fromLatin1(base);
        const QString text = qs(m_labels.text("variable:type:" + utf8(name)));
        types.push_back(QVariantMap{{QStringLiteral("value"), name},
                                    {QStringLiteral("text"), text.isEmpty() ? name : text}});
    }
    if (m_bp != nullptr) {
        for (const bp::StructDef& info : m_bp->asset().structs) {
            types.push_back(QVariantMap{{QStringLiteral("value"), qs("struct:" + info.id)},
                                        {QStringLiteral("text"), qs(info.name)}});
        }
        for (const bp::EnumDef& info : m_bp->asset().enums) {
            types.push_back(QVariantMap{{QStringLiteral("value"), qs("enum:" + info.id)},
                                        {QStringLiteral("text"), qs(info.name)}});
        }
    }
    spec.insert(QStringLiteral("types"), types);
    QVariantList containers;
    for (const std::pair<const char*, const char*> pair :
         {std::pair{"single", "variable:single"}, std::pair{"list", "variable:list"},
          std::pair{"dict", "variable:dict"}, std::pair{"set", "variable:set"}}) {
        containers.push_back(QVariantMap{{QStringLiteral("value"), QString::fromLatin1(pair.first)},
                                         {QStringLiteral("text"), qs(m_labels.text(pair.second))}});
    }
    spec.insert(QStringLiteral("containers"), containers);
    QVariantList keyKinds;
    for (const std::pair<const char*, const char*> pair :
         {std::pair{"text", "variable:keyText"}, std::pair{"number", "variable:keyNumber"}}) {
        keyKinds.push_back(QVariantMap{{QStringLiteral("value"), QString::fromLatin1(pair.first)},
                                       {QStringLiteral("text"), qs(m_labels.text(pair.second))}});
    }
    spec.insert(QStringLiteral("keyKinds"), keyKinds);
    const QString scope = spec.value(QStringLiteral("scope")).toString();
    spec.insert(QStringLiteral("canBeEditable"),
                scope == QStringLiteral("class") || scope == QStringLiteral("component"));
    QString pageTitle = qs(m_labels.text("page:main"));
    for (const QVariant& entry : m_pages) {
        const QVariantMap page = entry.toMap();
        if (page.value(QStringLiteral("key")).toString() == m_page) {
            pageTitle = page.value(QStringLiteral("title")).toString();
        }
    }
    spec.insert(QStringLiteral("pageTitle"), pageTitle);
    return spec;
}

void BlueprintModel::newVariable()
{
    if (m_bp == nullptr) {
        return;
    }
    m_variableEditor = variableForm(variantOf(m_bp->newVariable(utf8(m_page))).toMap());
    emit variableEditorChanged();
}

void BlueprintModel::editVariable(const QString& key)
{
    if (m_bp == nullptr) {
        return;
    }
    const QVariantMap spec = variantOf(m_bp->variable(utf8(m_page), utf8(key))).toMap();
    if (spec.isEmpty()) {
        return;
    }
    m_variableEditor = variableForm(spec);
    emit variableEditorChanged();
}

void BlueprintModel::closeVariable()
{
    if (m_variableEditor.isEmpty()) {
        return;
    }
    m_variableEditor.clear();
    emit variableEditorChanged();
}

QString BlueprintModel::saveVariable(const QVariantMap& spec)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    const QString key = spec.value(QStringLiteral("key")).toString();
    const nlohmann::json payload = jsonOf(spec);
    const bp::Outcome outcome = key.isEmpty() ? edited->createVariable(utf8(m_page), payload)
                                              : edited->saveVariable(utf8(m_page), utf8(key), payload);
    const QString problem = apply(outcome);
    if (problem.isEmpty()) {
        m_variableEditor.clear();
        emit variableEditorChanged();
    }
    return problem;
}

QString BlueprintModel::removeVariable(const QString& key)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    const QString problem = apply(edited->deleteVariable(utf8(m_page), utf8(key)));
    if (problem.isEmpty()) {
        m_variableEditor.clear();
        emit variableEditorChanged();
    }
    return problem;
}

QString BlueprintModel::promoteToVariable(const QString& node, const QString& pin)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->promoteToVariable(utf8(m_page), utf8(node), utf8(pin))) : QString();
}

QVariantMap BlueprintModel::addType(const QString& kind, const QString& name)
{
    QVariantMap result{{QStringLiteral("key"), QString()},
                       {QStringLiteral("page"), QString()},
                       {QStringLiteral("problem"), QString()}};
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return result;
    }
    const bp::Outcome outcome = edited->addType(utf8(kind), utf8(name));
    const QString problem = apply(outcome);
    result.insert(QStringLiteral("problem"), problem);
    if (problem.isEmpty()) {
        result.insert(QStringLiteral("key"), qs(outcome.key));
        result.insert(QStringLiteral("page"), qs(outcome.page));
    }
    return result;
}

QString BlueprintModel::editType(const QString& name, const QString& field, const QVariant& value)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->editType(utf8(name), utf8(field), jsonOf(value))) : QString();
}

QVariantMap BlueprintModel::typeInfo(const QString& name) const
{
    if (m_bp == nullptr) {
        return {};
    }
    return variantOf(m_bp->typeInfo(utf8(name))).toMap();
}

QString BlueprintModel::addState(double x, double y)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->addState(utf8(m_page), x, y)) : QString();
}

QString BlueprintModel::connectStates(const QString& from, const QString& to)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->connectStates(utf8(from), utf8(to))) : QString();
}

QString BlueprintModel::setTransitionLabel(const QString& wire, const QString& text)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->setTransitionLabel(utf8(wire), utf8(text))) : QString();
}

QString BlueprintModel::renameState(const QString& node, const QString& name)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->renameState(utf8(node), utf8(name))) : QString();
}

QString BlueprintModel::setStart(const QString& node)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->setStart(utf8(node))) : QString();
}

bool BlueprintModel::undo()
{
    syncEditor();
    if (m_editor == nullptr || !m_editor->isUndoAvailable()) {
        return false;
    }
    m_editor->undo();
    return true;
}

bool BlueprintModel::redo()
{
    syncEditor();
    if (m_editor == nullptr || !m_editor->isRedoAvailable()) {
        return false;
    }
    m_editor->redo();
    return true;
}

QVariantList BlueprintModel::find(const QString& query)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? variantOf(edited->find(utf8(query))).toList() : QVariantList();
}

void BlueprintModel::focusNode(const QString& key)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return;
    }
    const QString page = qs(edited->pageOf(utf8(key)));
    if (!page.isEmpty() && page != m_page) {
        setPage(page);
    }
    setSelection({key});
    emit focusRequested(key);
}

}
