#include "BlueprintModel.h"

#include "BlueprintJson.h"

#include "AppSettings.h"
#include "BlueprintApi.h"
#include "ComponentLibrary.h"
#include "DraftDiff.h"
#include "KeyLabels.h"
#include "NativeExtensions.h"
#include "ProblemText.h"
#include "QtConversions.h"
#include "ScriptWorkbenchApi.h"

#include <gs/bp/Api.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/References.h>
#include <gs/codedebug/Instrument.h>
#include <gs/input/Profile.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/ApiFiles.h>
#include <gs/script/EventEntries.h>
#include <gs/script/Resources.h>

#include <nlohmann/json.hpp>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJSValue>
#include <QRegularExpression>
#include <QTextDocument>
#include <QUrl>
#include <QtConcurrent>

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

constexpr std::size_t kMostPersonalBytes = std::size_t{4} << 20;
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

QString numberedName(const QString& pattern, int number)
{
    QString text = pattern;
    text.replace(QStringLiteral("%1"), QString::number(number));
    return text;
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

namespace {

std::vector<std::string> keysOf(const QStringList& keys)
{
    std::vector<std::string> list;
    list.reserve(static_cast<std::size_t>(keys.size()));
    for (const QString& key : keys) {
        list.push_back(utf8(key));
    }
    return list;
}

std::vector<script::NodeInfo> installedNodes()
{
    const NativeExtensions* native = NativeExtensions::instance();
    return native != nullptr ? native->nodes() : std::vector<script::NodeInfo>{};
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

}

std::optional<std::string> instrumentModule(const std::string& module, const std::string& typescript,
                                            std::string& problem, bool namedSteps)
{
    const script::EventEntryNames names = script::eventEntryNames();
    const codedebug::Instrumented made =
        codedebug::instrument(typescript, {names.globals, names.members}, namedSteps);
    if (!made.problems.empty()) {
        problem = made.problems.front();
        return std::nullopt;
    }
    problem.clear();
    return "const __gs=__gsFor(" + nlohmann::json(module).dump() + ");" + made.javascript;
}

BlueprintModel::BlueprintModel(QObject* parent)
    : QObject(parent)
{
    m_modelClock.start();
    connect(&m_apiWatch, &QFutureWatcherBase::finished, this, &BlueprintModel::apiRead);
    connect(&m_environmentWatch, &QFutureWatcherBase::finished, this, &BlueprintModel::environmentRead);
}

void BlueprintModel::setAsynchronous(bool on)
{
    if (on == m_asynchronous) {
        return;
    }
    m_asynchronous = on;
    emit asynchronousChanged();
}

void BlueprintModel::setApiSource(ApiSource source)
{
    m_apiSource = source != nullptr ? source : &blueprintApiFor;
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

BlueprintModel::PageView BlueprintModel::currentPageView() const
{
    if (const FileState* state = savedState(); state != nullptr && !m_page.isEmpty()) {
        if (const auto found = state->views.find(utf8(m_page)); found != state->views.end()) {
            return found->second;
        }
    }
    PageView view;
    view.x = m_viewState.value(QStringLiteral("x")).toDouble();
    view.y = m_viewState.value(QStringLiteral("y")).toDouble();
    view.zoom = m_viewState.value(QStringLiteral("zoom"), 1.0).toDouble();
    return view;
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
    if (const auto favorites = root.find("favorites"); favorites != root.end() && favorites->is_array()) {
        for (const nlohmann::json& item : *favorites) {
            const QString name = item.is_string() ? qs(item.get<std::string>()) : QString();
            if (!name.isEmpty() && !m_favorites.contains(name)) {
                m_favorites.push_back(name);
            }
        }
        if (!m_favorites.isEmpty()) {
            emit favoritesChanged();
        }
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
        if (const auto marks = it.value().find("bookmarks"); marks != it.value().end() && marks->is_array()) {
            for (const nlohmann::json& mark : *marks) {
                if (!mark.is_object() || !mark.contains("page") || !mark["page"].is_string()) {
                    continue;
                }
                Bookmark bookmark;
                bookmark.id = mark.value("id", std::string());
                bookmark.number = std::clamp(mark.value("number", 0), 0, 9);
                bookmark.name = mark.value("name", std::string());
                bookmark.page = mark.value("page", std::string());
                bookmark.x = mark.value("x", 0.0);
                bookmark.y = mark.value("y", 0.0);
                bookmark.zoom = mark.value("zoom", 1.0);
                if (bookmark.id.empty()) {
                    int index = 1;
                    const auto taken = [&state](const std::string& candidate) {
                        return std::ranges::any_of(state.bookmarks, [&candidate](const Bookmark& each) {
                            return each.id == candidate;
                        });
                    };
                    while (taken("b" + std::to_string(index))) {
                        ++index;
                    }
                    bookmark.id = "b" + std::to_string(index);
                }
                state.bookmarks.push_back(std::move(bookmark));
            }
        }
        if (const auto watched = it.value().find("watches"); watched != it.value().end() && watched->is_array()) {
            for (const nlohmann::json& item : *watched) {
                if (!item.is_object()) {
                    continue;
                }
                Watch watch;
                watch.node = item.value("node", std::string());
                watch.pin = item.value("pin", std::string());
                watch.page = item.value("page", std::string());
                watch.label = item.value("label", std::string());
                if (!watch.node.empty() && !watch.pin.empty()) {
                    state.watches.push_back(std::move(watch));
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
        nlohmann::json marks = nlohmann::json::array();
        for (const Bookmark& bookmark : state.bookmarks) {
            marks.push_back({{"id", bookmark.id},
                             {"number", bookmark.number},
                             {"name", bookmark.name},
                             {"page", bookmark.page},
                             {"x", bookmark.x},
                             {"y", bookmark.y},
                             {"zoom", bookmark.zoom}});
        }
        nlohmann::json watched = nlohmann::json::array();
        for (const Watch& watch : state.watches) {
            watched.push_back({{"node", watch.node}, {"pin", watch.pin}, {"page", watch.page}, {"label", watch.label}});
        }
        files[path] = {{"page", state.page},
                       {"views", std::move(views)},
                       {"breakpoints", state.breakpoints},
                       {"disabled", state.disabled},
                       {"bookmarks", std::move(marks)},
                       {"watches", std::move(watched)}};
    }
    nlohmann::json root = nlohmann::json::object();
    root["format"] = kPersonalFormat;
    root["version"] = 1;
    nlohmann::json favorites = nlohmann::json::array();
    for (const QString& id : m_favorites) {
        favorites.push_back(utf8(id));
    }
    root["favorites"] = std::move(favorites);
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
    if (m_bench != nullptr && m_bench->metaObject()->indexOfSignal("sourcesChanged()") >= 0) {
        connect(m_bench.data(), SIGNAL(sourcesChanged()), this, SLOT(benchFilesChanged()));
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
    m_problemDetail.clear();
    m_problemLine = 0;
    m_selection.clear();
    m_references.clear();
    m_watchValues.clear();
    m_referenceWhat.clear();
    m_referenceName.clear();
    m_referenceProfile = false;
    m_page.clear();
    m_machines.clear();
    m_pendingPause = false;
    m_pendingPausePosition.clear();
    m_pendingPauseValues.clear();
    m_pendingMachineStates.clear();
    m_pendingFocus = false;
    m_pendingFocusNode.clear();
    m_pendingPage = false;
    m_pendingPageKey.clear();
    m_settling = false;
    m_details.clear();
    m_viewState.clear();
    m_view = gs::bp::ViewState{};
    emit machineRunChanged();
    if (m_documentObject != nullptr) {
        const QMetaObject* meta = m_documentObject->metaObject();
        if (meta->indexOfSignal("textChanged()") >= 0) {
            connect(m_documentObject.data(), SIGNAL(textChanged()), this, SLOT(textChanged()));
        }
        if (meta->indexOfSignal("keyControlChanged()") >= 0) {
            connect(m_documentObject.data(), SIGNAL(keyControlChanged()), this, SLOT(benchFilesChanged()));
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
    emit blueprintReferencesChanged();
    emit watchValuesChanged();
    parse();
}

void BlueprintModel::refreshEnvironment()
{
    if (m_asynchronous) {
        scheduleEnvironment();
        return;
    }
    m_environmentInFlight = true;
    EnvironmentRead read;
    QElapsedTimer timer;
    timer.start();
    ++m_environmentGeneration;
    if (m_api == nullptr) {
        nlohmann::json spaces = installedApiSpaces();
        std::string key = spaces.dump();
        if (!apiFailedFor(key)) {
            m_api = m_apiSource(spaces);
            m_apiFailed = m_api == nullptr;
            m_apiFailedSpaces = m_apiFailed ? std::move(key) : std::string();
        }
        m_apiMs = timer.restart();
    }
    read.context = readEnvironment();
    read.ms = timer.elapsed();
    applyEnvironment(read);
    m_environmentInFlight = false;
    if (m_environmentWanted) {
        m_environmentWanted = false;
        refreshEnvironment();
    }
}

void BlueprintModel::scheduleEnvironment()
{
    if (m_environmentInFlight) {
        m_environmentWanted = true;
        return;
    }
    m_environmentInFlight = true;
    requestEnvironment();
}

void BlueprintModel::requestApi()
{
    if (m_api != nullptr || m_apiQueued) {
        return;
    }
    nlohmann::json spaces = installedApiSpaces();
    std::string key = spaces.dump();
    if (apiFailedFor(key)) {
        return;
    }
    m_apiQueued = true;
    ++m_apiReads;
    const ApiSource source = m_apiSource;
    m_apiWatch.setFuture(QtConcurrent::run([spaces = std::move(spaces), key = std::move(key), source] {
        QElapsedTimer timer;
        timer.start();
        ApiRead read;
        read.spaces = key;
        read.api = source(spaces);
        read.failed = read.api == nullptr;
        read.ms = timer.elapsed();
        return read;
    }));
}

void BlueprintModel::requestEnvironment()
{
    if (m_api == nullptr) {
        m_environmentWaitingForApi = true;
        if (!m_environmentInFlight) {
            m_environmentInFlight = true;
        }
        requestApi();
        if (m_api == nullptr && !m_apiQueued) {
            m_environmentWaitingForApi = false;
        } else {
            return;
        }
    }
    m_environmentWaitingForApi = false;
    m_environmentWanted = false;
    const quint64 generation = ++m_environmentGeneration;
    const std::filesystem::path root = toPath(folder().isEmpty() ? documentFolder() : folder());
    const std::string module = utf8(documentPath());
    const std::shared_ptr<const gs::bp::Api> api = m_api;
    m_environmentWatch.setFuture(QtConcurrent::run([root, module, api, generation] {
        QElapsedTimer timer;
        timer.start();
        EnvironmentRead read;
        read.context = bp::readContext(root, module, api, nullptr);
        read.generation = generation;
        read.ms = timer.elapsed();
        read.deferred = true;
        return read;
    }));
}

void BlueprintModel::apiRead()
{
    m_apiQueued = false;
    const ApiRead read = m_apiWatch.result();
    m_api = read.api;
    m_apiFailed = read.failed;
    m_apiFailedSpaces = read.failed ? read.spaces : std::string();
    m_apiMs = read.ms;
    if (m_environmentWaitingForApi || m_context == nullptr) {
        requestEnvironment();
    }
}

void BlueprintModel::environmentRead()
{
    const EnvironmentRead read = m_environmentWatch.result();
    if (read.generation != m_environmentGeneration) {
        return;
    }
    m_environmentInFlight = false;
    applyEnvironment(read);
    if (!m_environmentWanted) {
        return;
    }
    m_environmentWanted = false;
    scheduleEnvironment();
}

std::shared_ptr<gs::bp::Context> BlueprintModel::readEnvironment() const
{
    const QString root = folder().isEmpty() ? documentFolder() : folder();
    std::shared_ptr<bp::Context> context = bp::readContext(toPath(root), utf8(documentPath()), m_api, &m_labels);
    return context != nullptr ? context : std::make_shared<bp::Context>();
}

void BlueprintModel::applyEnvironment(const EnvironmentRead& read)
{
    std::shared_ptr<bp::Context> context = read.context != nullptr ? read.context : std::make_shared<bp::Context>();
    if (read.context != nullptr) {
        if (ComponentLibrary* library = ComponentLibrary::instance()) {
            library->refineComponentContext(*context);
        }
    }
    context->api = m_api;
    context->labels = &m_labels;
    context->extensions = extensionEntries();
    context->readOnly = m_documentObject != nullptr && m_documentObject->property("readOnly").toBool();
    if (context->ownControl.empty() && m_documentObject != nullptr) {
        context->ownControl = utf8(m_documentObject->property("keyControl").toString());
    }
    if (m_bench != nullptr) {
        const QVariantMap gone = m_bench->property("goneControls").toMap();
        if (!gone.isEmpty()) {
            std::vector<bp::ControlInfo> entries;
            entries.reserve(static_cast<std::size_t>(gone.size()));
            for (auto it = gone.cbegin(); it != gone.cend(); ++it) {
                entries.push_back({utf8(it.key()), utf8(it.value().toString()), {}, {}});
            }
            context->gone = std::move(entries);
        }
    }
    m_context = std::move(context);
    m_environmentMs = read.ms;
    if (read.deferred) {
        if (m_parseQueued || (text() != nullptr && text()->text() != m_parsedText)) {
            parse();
        } else if (m_bp != nullptr) {
            rebuild(m_bp->shared());
        } else if (text() != nullptr) {
            parse();
        }
    }
    const bool wasLoading = m_loading;
    m_loading = false;
    if (wasLoading) {
        emit loadingChanged();
    }
    if (m_pendingPage || m_pendingFocus || m_pendingPause || !m_pendingMachineStates.isEmpty()
        || !m_replayMachines.isEmpty()) {
        settlePending();
    }
    if (!m_timingLogged) {
        m_timingLogged = true;
        qInfo("blueprint model for %s: api %lld ms in %d reads, environment %lld ms, usable %lld ms, asynchronous %s",
              qUtf8Printable(documentPath().isEmpty() ? folder() : documentPath()),
              static_cast<long long>(m_apiMs), m_apiReads, static_cast<long long>(m_environmentMs),
              static_cast<long long>(m_modelClock.elapsed()), m_asynchronous ? "yes" : "no");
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
    parse();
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

namespace {

QString machineStateKey(const bp::Asset& asset, const QString& machine, const QString& stateName)
{
    const bp::Graph* graph = nullptr;
    if (bp::findNode(asset, utf8(machine), &graph) == nullptr || graph == nullptr) {
        const bp::Graph* found = bp::findGraph(asset, utf8(machine));
        graph = found != nullptr && found->kind == bp::GraphKind::Machine ? found : nullptr;
    }
    if (graph == nullptr) {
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

bool BlueprintModel::loaded() const
{
    if (m_bp == nullptr || m_documentObject == nullptr) {
        return false;
    }
    if (m_asynchronous && (m_loading || m_context == nullptr)) {
        return false;
    }
    const BlueprintText* source = text();
    return source == nullptr || source->text() == m_parsedText;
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
        m_problemDetail.clear();
        m_problemLine = 0;
        publish();
        return;
    }
    const QString current = source->text();
    if (m_context == nullptr || (m_asynchronous && (m_environmentInFlight || m_environmentWaitingForApi))) {
        m_parseQueued = true;
        return;
    }
    if (m_bp != nullptr && current == m_parsedText) {
        return;
    }
    m_parsedText = current;
    bp::ReadResult read = bp::readAsset(utf8(current));
    if (!read.asset) {
        const QString english = qs(read.error);
        const ProblemText::Message message = ProblemText::of(read.code, {}, english);
        m_problem = message.summary;
        m_problemDetail = message.detail;
        m_problemLine = 0;
        publish();
        return;
    }
    m_problem.clear();
    m_problemDetail.clear();
    m_problemLine = 0;
    rebuild(std::make_shared<const bp::Asset>(std::move(*read.asset)));
}

void BlueprintModel::rebuild(std::shared_ptr<const bp::Asset> asset)
{
    m_bp = std::make_unique<bp::Blueprint>(std::move(asset), m_context, m_measured);
    publish();
    settlePending();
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
        if (!outcome.page.empty() && qs(outcome.page) != m_page) {
            setPage(qs(outcome.page));
        }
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
        m_problemDetail.clear();
        m_problemLine = 0;
        rebuild(outcome.asset);
        if (!outcome.page.empty() && qs(outcome.page) != m_page) {
            setPage(qs(outcome.page));
        }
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
    const QVariantMap beforeView = m_viewState;
    if (m_bp == nullptr) {
        m_pages.clear();
        m_crumbs.clear();
        m_graph.clear();
        if (!m_problem.isEmpty()) {
            m_graph.insert(QStringLiteral("problem"), m_problem);
            m_graph.insert(QStringLiteral("problemDetail"), m_problemDetail);
        }
        m_sidebar.clear();
        m_viewState.clear();
        m_results.clear();
        m_compileState = QStringLiteral("ok");
        m_diffRemoved.clear();
        m_errorCount = 0;
        m_warningCount = 0;
        emit graphChanged();
        emit watchesChanged();
        if (m_viewState != beforeView) {
            emit viewStateChanged();
        }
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
    nlohmann::ordered_json sidebar = m_bp->sidebar(page);
    if (documentPath().endsWith(QStringLiteral(".gsbp"))) {
        sidebar.push_back(bookmarkSection());
    }
    m_sidebar = variantOf(sidebar).toList();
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
    if (m_viewState != beforeView) {
        emit viewStateChanged();
    }
    publishDiff(page);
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
    for (QVariant& value : m_results) {
        QVariantMap row = value.toMap();
        row.insert(QStringLiteral("pageTitle"), referenceTitle(utf8(row.value(QStringLiteral("page")).toString())));
        value = row;
    }
    const QString apiProblem = blueprintApiProblem();
    if (!apiProblem.isEmpty()) {
        ++m_errorCount;
        m_results.prepend(QVariantMap{{QStringLiteral("severity"), QStringLiteral("error")},
                                      {QStringLiteral("code"), QStringLiteral("bp.api")},
                                      {QStringLiteral("page"), QString()},
                                      {QStringLiteral("node"), QString()},
                                      {QStringLiteral("pin"), QString()},
                                      {QStringLiteral("title"), QString()},
                                      {QStringLiteral("text"), apiProblem},
                                      {QStringLiteral("pageTitle"), QString()}});
    }
    m_compileState = m_errorCount > 0   ? QStringLiteral("errors")
                     : m_warningCount > 0 ? QStringLiteral("warnings")
                                          : QStringLiteral("ok");
    emit graphChanged();
    emit watchesChanged();
    if (selectionChangedNow) {
        emit selectionChanged();
    }
    publishDetails();
}

void BlueprintModel::publishDetails()
{
    QVariantMap made;
    bool owned = m_bp != nullptr && m_selection.size() == 1;
    if (m_bp != nullptr && m_selection.isEmpty() && !m_page.isEmpty()) {
        for (const bp::Graph& graph : m_bp->asset().graphs) {
            if ((graph.kind == bp::GraphKind::Function || graph.kind == bp::GraphKind::Macro
                 || graph.kind == bp::GraphKind::Collapsed)
                && qs(graph.id) == m_page) {
                owned = true;
            }
        }
    }
    if (owned) {
        const QString key = m_selection.isEmpty() ? QString() : m_selection.front();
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
    if (page == m_page && !m_pendingPage) {
        return;
    }
    if (!loaded()) {
        m_pendingPage = true;
        m_pendingPageKey = page;
        return;
    }
    m_pendingPage = false;
    m_pendingPageKey.clear();
    if (page == m_page) {
        return;
    }
    BlueprintText* source = text();
    if (m_bp == nullptr || (source != nullptr && source->text() != m_parsedText)) {
        parse();
    }
    if (m_bp == nullptr || !m_bp->hasPage(utf8(page))) {
        return;
    }
    m_page = page;
    m_selection.clear();
    emit pageChanged();
    emit selectionChanged();
    publish();
    emit machineRunChanged();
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
    return variantOf(m_bp->catalog(utf8(m_page), utf8(fromNode), utf8(fromPin), utf8(query), docLookup())).toList();
}

bp::DocLookup BlueprintModel::docLookup()
{
    return [](std::string_view label) {
        const ScriptApi& api = ScriptApi::installed();
        const QString shown = toQString(label);
        QString sentence = api.documentationOf(shown);
        if (!sentence.isEmpty()) {
            const qsizetype stop = sentence.indexOf(QRegularExpression(QStringLiteral("[.、。!?\\n]")));
            if (stop >= 0 && stop + 1 < sentence.size()) {
                sentence = sentence.left(stop + 1);
            }
        }
        return bp::DocText{.description = sentence.toStdString(),
                           .example = api.exampleOf(shown).toStdString()};
    };
}

QVariantMap BlueprintModel::add(const QString& id, double x, double y, const QString& fromNode, const QString& fromPin)
{
    QVariantMap result{{QStringLiteral("key"), QString()}, {QStringLiteral("problem"), QString()}};
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        result.insert(QStringLiteral("problem"), m_problem.isEmpty()
                                                      ? label(m_labels, "reason:notReady", "The blueprint is not ready")
                                                      : m_problem);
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
        result.insert(QStringLiteral("problem"), m_problem.isEmpty()
                                                      ? label(m_labels, "reason:notReady", "The blueprint is not ready")
                                                      : m_problem);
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

QVariantMap BlueprintModel::insertBlockOnWire(const QString& wire, const QString& block)
{
    QVariantMap result{{QStringLiteral("key"), QString()}, {QStringLiteral("problem"), QString()}};
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        result.insert(QStringLiteral("problem"), m_problem.isEmpty()
                                                      ? label(m_labels, "reason:notReady", "The blueprint is not ready")
                                                      : m_problem);
        return result;
    }
    const bp::Outcome outcome = edited->insertBlockOnWire(utf8(wire), utf8(block));
    const QString problem = apply(outcome);
    result.insert(QStringLiteral("problem"), problem);
    if (problem.isEmpty()) {
        result.insert(QStringLiteral("key"), qs(outcome.key));
    }
    return result;
}

QString BlueprintModel::removeAndReconnect(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->removeAndReconnect(utf8(m_page), keysOf(keys))) : QString();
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

QString BlueprintModel::collapseNodes(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->collapseNodes(utf8(m_page), keysOf(keys))) : QString();
}

QString BlueprintModel::expandNode(const QString& node)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->expandNode(utf8(node))) : QString();
}

QString BlueprintModel::collapseToMacro(const QStringList& keys)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->collapseToMacro(utf8(m_page), keysOf(keys))) : QString();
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

QString BlueprintModel::alignNodes(const QStringList& keys, const QString& mode)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->align(utf8(m_page), keysOf(keys), utf8(mode))) : QString();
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
        m_bp->setSizes(m_measured);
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
    const QVariantMap before = m_viewState;
    m_view.view = nlohmann::json{{"x", x}, {"y", y}, {"zoom", zoom}};
    m_viewState = QVariantMap{{QStringLiteral("x"), x},
                              {QStringLiteral("y"), y},
                              {QStringLiteral("zoom"), zoom}};
    if (m_viewState != before) {
        emit viewStateChanged();
    }
    savePersonalState();
}

namespace {

QVariantMap parentOfComponent(const QString& ref)
{
    QVariantMap made;
    if (ref.isEmpty()) {
        return made;
    }
    QString title = ref;
    if (ComponentLibrary* library = ComponentLibrary::instance(); library != nullptr) {
        if (const ComponentEntry* entry = library->find(ref); entry != nullptr && !entry->name.isEmpty()) {
            title = entry->name;
        }
    }
    made.insert(QStringLiteral("title"), title);
    made.insert(QStringLiteral("kind"), QStringLiteral("component"));
    made.insert(QStringLiteral("ref"), ref);
    return made;
}

void resolveAcrossFiles(const QString& root, bp::Definition& found)
{
    if (root.isEmpty() || found.file.empty()) {
        return;
    }
    QFile file(QDir(root).filePath(qs(found.file)));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray bytes = file.readAll();
    const bp::ReadResult read =
        bp::readAsset(std::string(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    if (!read.asset) {
        return;
    }
    for (const bp::Graph& graph : read.asset->graphs) {
        if (graph.kind == bp::GraphKind::Function && graph.name == found.symbol) {
            found.page = graph.id;
            return;
        }
        for (const bp::Node& node : graph.nodes) {
            if (node.type != "event.custom" || !node.data.is_object()) {
                continue;
            }
            const auto name = node.data.find("name");
            if (name != node.data.end() && name->is_string() && name->get<std::string>() == found.symbol) {
                found.page = graph.id;
                found.node = node.id;
                return;
            }
        }
    }
}

}

QVariantMap BlueprintModel::definition(const QString& node) const
{
    QVariantMap made;
    if (m_bp == nullptr) {
        return made;
    }
    bp::Definition found = m_bp->definition(utf8(node));
    if (found.kind.empty()) {
        return made;
    }
    if (found.kind == "file" && found.page.empty() && !found.symbol.empty()) {
        resolveAcrossFiles(folder().isEmpty() ? documentFolder() : folder(), found);
    }
    made.insert(QStringLiteral("kind"), qs(found.kind));
    made.insert(QStringLiteral("file"), qs(found.file));
    made.insert(QStringLiteral("page"), qs(found.page));
    made.insert(QStringLiteral("node"), qs(found.node));
    made.insert(QStringLiteral("symbol"), qs(found.symbol));
    made.insert(QStringLiteral("topic"), qs(found.topic));
    return made;
}

QVariantMap BlueprintModel::parentClass() const
{
    QVariantMap made;
    if (m_bp == nullptr || m_context == nullptr) {
        return made;
    }
    const auto shapeParent = [this](const QString& shape) {
        QVariantMap entry;
        if (shape.isEmpty() || shape == QStringLiteral("none")) {
            return entry;
        }
        QString title = qs(m_labels.text("type:" + utf8(shape)));
        if (title.isEmpty()) {
            title = shape;
        }
        entry.insert(QStringLiteral("title"), title);
        entry.insert(QStringLiteral("kind"), QStringLiteral("help"));
        entry.insert(QStringLiteral("topic"), QStringLiteral("keymap-editor"));
        return entry;
    };
    const bp::Asset& asset = m_bp->asset();
    if (asset.kind == bp::AssetKind::Component) {
        const QString base = qs(asset.component.base);
        if (base.startsWith(QStringLiteral("component:"))) {
            return parentOfComponent(base.mid(10));
        }
        if (base.startsWith(QStringLiteral("builtin:"))) {
            return shapeParent(base.mid(8));
        }
        return made;
    }
    if (asset.kind != bp::AssetKind::Control) {
        return made;
    }
    for (const bp::ControlInfo& control : m_context->controls) {
        if (control.id != m_context->ownControl) {
            continue;
        }
        if (!control.component.empty()) {
            return parentOfComponent(qs(control.component));
        }
        return shapeParent(qs(control.type));
    }
    return made;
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
    if (edited == nullptr || m_selection.size() > 1) {
        return {};
    }
    const QString key = m_selection.isEmpty() ? QString() : m_selection.front();
    return apply(edited->editDetail(utf8(m_page), utf8(key), utf8(name), jsonOf(value)));
}

QVariantMap BlueprintModel::timeline(const QString& node) const
{
    QVariantMap made;
    if (m_bp == nullptr) {
        return made;
    }
    const gs::bp::Node* found = gs::bp::findNode(m_bp->asset(), utf8(node));
    if (found == nullptr || found->type != "flow.timeline") {
        return made;
    }
    const QVariantMap data = variantOf(found->data).toMap();
    made.insert(QStringLiteral("known"), true);
    made.insert(QStringLiteral("name"), data.value(QStringLiteral("name"), QStringLiteral("Timeline")));
    made.insert(QStringLiteral("length"), data.value(QStringLiteral("length"), 1.0));
    made.insert(QStringLiteral("loop"), data.value(QStringLiteral("loop"), false));
    made.insert(QStringLiteral("autoPlay"), data.value(QStringLiteral("autoPlay"), false));
    made.insert(QStringLiteral("tracks"), data.value(QStringLiteral("tracks")).toList());
    return made;
}

QString BlueprintModel::editTimeline(const QString& node, const QString& field, const QVariant& value)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    const QString page = qs(edited->pageOf(utf8(node)));
    return apply(edited->editDetail(utf8(page.isEmpty() ? m_page : page), utf8(node), utf8(field), jsonOf(value)));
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
        for (const bp::StructDef& info : m_bp->context().codeStructs) {
            types.push_back(QVariantMap{{QStringLiteral("value"), qs("struct:" + info.id)},
                                        {QStringLiteral("text"), qs(info.name)},
                                        {QStringLiteral("code"), true}});
        }
        for (const bp::EnumDef& info : m_bp->context().codeEnums) {
            types.push_back(QVariantMap{{QStringLiteral("value"), qs("enum:" + info.id)},
                                        {QStringLiteral("text"), qs(info.name)},
                                        {QStringLiteral("code"), true}});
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
    QVariantList scopes;
    scopes.push_back(QVariantMap{{QStringLiteral("value"), QStringLiteral("file")},
                                 {QStringLiteral("text"), label(m_labels, "variable:scope:file", "This file")}});
    scopes.push_back(QVariantMap{{QStringLiteral("value"), QStringLiteral("global")},
                                 {QStringLiteral("text"), label(m_labels, "variable:scope:global", "Global")}});
    spec.insert(QStringLiteral("scopes"), scopes);
    spec.insert(QStringLiteral("scopeTitle"), label(m_labels, "variable:scopeTitle", "Scope"));
    QVariantList keyKinds;
    for (const std::pair<const char*, const char*> pair :
         {std::pair{"text", "variable:keyText"}, std::pair{"number", "variable:keyNumber"}}) {
        keyKinds.push_back(QVariantMap{{QStringLiteral("value"), QString::fromLatin1(pair.first)},
                                       {QStringLiteral("text"), qs(m_labels.text(pair.second))}});
    }
    spec.insert(QStringLiteral("keyKinds"), keyKinds);
    const QString scope = spec.value(QStringLiteral("scope")).toString();
    spec.insert(QStringLiteral("canBeEditable"),
                spec.value(QStringLiteral("canBeEditable")).toBool() && scope != QStringLiteral("local"));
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
    const QString key = spec.value(QStringLiteral("key")).toString();
    if (key.isEmpty() && spec.value(QStringLiteral("scope")).toString() == QStringLiteral("global")) {
        QString reason;
        if (m_bench == nullptr
            || !QMetaObject::invokeMethod(m_bench, "createGlobalVariable", Qt::DirectConnection,
                                          Q_RETURN_ARG(QString, reason), Q_ARG(QVariantMap, spec))) {
            return label(m_labels, "reason:readOnly", "The blueprint is read only");
        }
        if (reason.isEmpty()) {
            m_variableEditor.clear();
            emit variableEditorChanged();
        }
        return reason;
    }
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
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

namespace {

std::string memberIdOf(const QString& key)
{
    const qsizetype colon = key.indexOf(u':');
    return utf8(colon >= 0 ? key.mid(colon + 1) : key);
}

}

QString BlueprintModel::renameMember(const QString& key, const QString& name)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    const QString given = name.trimmed();
    if (key.startsWith(u"variable:") || key.startsWith(u"local:")) {
        nlohmann::json spec = nlohmann::json::object();
        spec["name"] = utf8(given);
        return apply(edited->saveVariable(utf8(m_page), memberIdOf(key), spec));
    }
    if (key.startsWith(u"event:")) {
        const QString page = qs(edited->pageOf(memberIdOf(key)));
        if (page.isEmpty()) {
            return {};
        }
        return apply(edited->editDetail(utf8(page), memberIdOf(key), "name", utf8(given)));
    }
    if (key.startsWith(u"fn:") || key.startsWith(u"macro:") || key.startsWith(u"def:")
        || key.startsWith(u"dispatcher:") || key.startsWith(u"graph:")) {
        return apply(edited->editType(memberIdOf(key), "name", utf8(given)));
    }
    return {};
}

QString BlueprintModel::deleteMember(const QString& key)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    if (key.startsWith(u"variable:") || key.startsWith(u"local:")) {
        return apply(edited->deleteVariable(utf8(m_page), memberIdOf(key)));
    }
    if (key.startsWith(u"event:")) {
        const QString page = qs(edited->pageOf(memberIdOf(key)));
        if (page.isEmpty()) {
            return {};
        }
        return apply(edited->remove(utf8(page), {memberIdOf(key)}));
    }
    if (key.startsWith(u"fn:") || key.startsWith(u"macro:") || key.startsWith(u"def:")
        || key.startsWith(u"dispatcher:") || key.startsWith(u"graph:")) {
        return apply(edited->editType(memberIdOf(key), "delete"));
    }
    return {};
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

QVariantList BlueprintModel::interfaces() const
{
    QVariantList list;
    if (m_context == nullptr) {
        return list;
    }
    QStringList done;
    if (m_bp != nullptr) {
        for (const std::string& name : m_bp->asset().interfaces) {
            done.push_back(qs(name));
        }
    }
    for (const bp::InterfaceInfo& info : m_context->interfaces) {
        list.push_back(QVariantMap{{QStringLiteral("name"), qs(info.name)},
                                   {QStringLiteral("functions"), static_cast<int>(info.functions.size())},
                                   {QStringLiteral("implemented"), done.contains(qs(info.name))},
                                   {QStringLiteral("file"), qs(info.file)}});
    }
    return list;
}

QString BlueprintModel::addInterface(const QString& name)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->addInterface(utf8(name))) : QString();
}

QString BlueprintModel::removeInterface(const QString& name)
{
    gs::bp::Blueprint* edited = blueprint();
    return edited != nullptr ? apply(edited->removeInterface(utf8(name))) : QString();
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
    m_applying = true;
    m_editor->undo();
    m_applying = false;
    afterHistoryStep();
    return true;
}

bool BlueprintModel::redo()
{
    syncEditor();
    if (m_editor == nullptr || !m_editor->isRedoAvailable()) {
        return false;
    }
    m_applying = true;
    m_editor->redo();
    m_applying = false;
    afterHistoryStep();
    return true;
}

void BlueprintModel::afterHistoryStep()
{
    m_parsedText.clear();
    m_parseQueued = false;
    parse();
    emit historyChanged();
}

QVariantList BlueprintModel::find(const QString& query)
{
    gs::bp::Blueprint* edited = blueprint();
    if (edited == nullptr) {
        return {};
    }
    QVariantList rows = variantOf(edited->find(utf8(query))).toList();
    for (QVariant& value : rows) {
        QVariantMap row = value.toMap();
        row.insert(QStringLiteral("pageTitle"), referenceTitle(utf8(row.value(QStringLiteral("page")).toString())));
        value = row;
    }
    return rows;
}

void BlueprintModel::focusNode(const QString& key)
{
    if (!loaded()) {
        m_pendingFocus = true;
        m_pendingFocusNode = key;
        return;
    }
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

QStringList BlueprintModel::referenceTargets(const QString& node) const
{
    QStringList list;
    if (m_bp == nullptr || m_context == nullptr || node.isEmpty()) {
        return list;
    }
    const bp::Node* found = bp::findNode(m_bp->asset(), utf8(node));
    if (found == nullptr) {
        return list;
    }
    for (const std::string& what : bp::referenceTargets(m_bp->asset(), *found, *m_context)) {
        list.push_back(qs(what));
    }
    return list;
}

QVariantMap BlueprintModel::nodeHint(const QString& node) const
{
    if (m_bp == nullptr || m_context == nullptr || node.isEmpty()) {
        return {};
    }
    return hintMap(m_bp->hintOf(utf8(node), docLookup()));
}

QVariantMap BlueprintModel::entryHint(const QString& id) const
{
    if (m_bp == nullptr || m_context == nullptr || id.isEmpty()) {
        return {};
    }
    return hintMap(m_bp->hintOfEntry(utf8(id), docLookup()));
}

QVariantMap BlueprintModel::hintMap(const bp::NodeHint& hint) const
{
    if (hint.title.empty()) {
        return {};
    }
    const auto pins = [this](const std::vector<bp::HintPin>& list) {
        QVariantList rows;
        for (const bp::HintPin& pin : list) {
            rows.push_back(QVariantMap{{QStringLiteral("name"), qs(pin.name)},
                                       {QStringLiteral("type"), qs(pin.type)},
                                       {QStringLiteral("typeName"), qs(pin.typeName)},
                                       {QStringLiteral("exec"), pin.exec}});
        }
        return rows;
    };
    return QVariantMap{{QStringLiteral("title"), qs(hint.title)},
                       {QStringLiteral("kind"), qs(hint.kind)},
                       {QStringLiteral("tone"), qs(hint.tone)},
                       {QStringLiteral("api"), qs(hint.api)},
                       {QStringLiteral("description"), qs(hint.description)},
                       {QStringLiteral("example"), qs(hint.example)},
                       {QStringLiteral("inputs"), pins(hint.inputs)},
                       {QStringLiteral("outputs"), pins(hint.outputs)}};
}

QVariantMap BlueprintModel::pinHint(const QString& node, const QString& pin) const
{
    QVariantMap made;
    if (m_bp == nullptr || m_context == nullptr || node.isEmpty() || pin.isEmpty()) {
        return made;
    }
    const bp::Graph* graph = nullptr;
    const bp::Node* found = bp::findNode(m_bp->asset(), utf8(node), &graph);
    if (found == nullptr || graph == nullptr) {
        return made;
    }
    const bp::NodeSpec spec = bp::specOf(m_bp->asset(), *graph, *found, *m_context);
    const bp::PinSpec* entry = bp::inputPin(spec, utf8(pin));
    if (entry == nullptr) {
        entry = bp::outputPin(spec, utf8(pin));
    }
    if (entry == nullptr) {
        return made;
    }
    made.insert(QStringLiteral("type"),
                entry->exec ? label(m_labels, "type:exec", "Exec")
                            : qs(bp::typeTitle(m_bp->asset(), *m_context, entry->type)));
    made.insert(QStringLiteral("required"),
                !entry->exec && !entry->optional && !bp::typeHasDefault(m_bp->asset(), entry->type, m_context.get()));
    if (!entry->exec && !entry->optional) {
        const std::string fallback = bp::literalText(*m_context, entry->type, entry->defaultValue, entry->choices);
        if (!fallback.empty()) {
            made.insert(QStringLiteral("fallback"), qs(fallback));
        }
    }
    QString documentation = ScriptApi::installed().documentationOf(qs(spec.apiMember));
    if (!documentation.isEmpty()) {
        const qsizetype stop = documentation.indexOf(QRegularExpression(QStringLiteral("[.、。!?\\n]")));
        if (stop >= 0 && stop + 1 < documentation.size()) {
            documentation = documentation.left(stop + 1);
        }
    }
    const bool codeCall = found->type == "call.library" || found->type == "call.blueprint";
    if (codeCall && found->data.is_object()) {
        std::string file;
        std::string name;
        if (const auto at = found->data.find("file"); at != found->data.end() && at->is_string()) {
            file = at->get<std::string>();
        }
        if (const auto at = found->data.find("name"); at != found->data.end() && at->is_string()) {
            name = at->get<std::string>();
        }
        const bool code = file.ends_with(".ts") || file.ends_with(".js");
        const bp::External* external = nullptr;
        if (code && !name.empty()) {
            for (const bp::External& item : m_context->external) {
                if (item.kind == bp::ExternalKind::Function && item.file == file && item.name == name) {
                    external = &item;
                    break;
                }
            }
        }
        if (external != nullptr) {
            QString note = qs(external->signature.description);
            const QString from = label(m_labels, "hint:fromCode", "From %1").arg(qs(external->file));
            if (note.isEmpty()) {
                note = from;
            } else {
                note += u'\n';
                note += from;
            }
            if (documentation.isEmpty()) {
                documentation = note;
            } else {
                documentation += u'\n';
                documentation += note;
            }
        }
    }
    made.insert(QStringLiteral("description"), documentation);
    return made;
}

void BlueprintModel::findReferences(const QString& what, bool profile)
{
    m_referenceWhat = utf8(what);
    m_referenceProfile = profile;
    m_referenceName = m_referenceWhat;
    if (m_bp != nullptr && m_context != nullptr) {
        m_referenceName = bp::referenceName(m_bp->asset(), *m_context, m_referenceWhat);
    }
    publishReferences();
    emit blueprintReferencesChanged();
}

QVariantMap BlueprintModel::findInProfile(const QString& query)
{
    QVariantMap made;
    made.insert(QStringLiteral("open"), true);
    made.insert(QStringLiteral("mode"), QStringLiteral("text"));
    made.insert(QStringLiteral("scope"), QStringLiteral("profile"));
    made.insert(QStringLiteral("query"), query);
    made.insert(QStringLiteral("name"), query);
    made.insert(QStringLiteral("what"), QString());
    QVariantList rows;
    if (m_bp != nullptr && !query.trimmed().isEmpty()) {
        const QString root = folder().isEmpty() ? documentFolder() : folder();
        bp::OpenTexts open;
        QVariantMap texts;
        if (m_bench != nullptr
            && QMetaObject::invokeMethod(m_bench, "openScriptTexts", Qt::DirectConnection,
                                         Q_RETURN_ARG(QVariantMap, texts))) {
            for (auto entry = texts.cbegin(); entry != texts.cend(); ++entry) {
                if (entry.key().endsWith(QStringLiteral(".gsbp"))) {
                    open.emplace(utf8(entry.key()), utf8(entry.value().toString()));
                }
            }
        }
        const nlohmann::ordered_json list = bp::findInFolder(toPath(root), utf8(query), m_api, &m_labels, open);
        for (const nlohmann::ordered_json& row : list) {
            const QString file = qs(row.value("file", std::string()));
            QVariantMap entry;
            entry.insert(QStringLiteral("page"), qs(row.value("page", std::string())));
            entry.insert(QStringLiteral("pageTitle"), qs(row.value("pageTitle", std::string())));
            entry.insert(QStringLiteral("node"), qs(row.value("node", std::string())));
            entry.insert(QStringLiteral("title"), qs(row.value("title", std::string())));
            entry.insert(QStringLiteral("detail"), qs(row.value("detail", std::string())));
            entry.insert(QStringLiteral("file"), file);
            entry.insert(QStringLiteral("fileName"), file.section(u'/', -1));
            entry.insert(QStringLiteral("here"), file == documentPath());
            rows.push_back(entry);
        }
    }
    made.insert(QStringLiteral("count"), static_cast<int>(rows.size()));
    made.insert(QStringLiteral("rows"), rows);
    m_references = made;
    emit blueprintReferencesChanged();
    return made;
}

void BlueprintModel::setReferenceScope(bool profile)
{
    if (profile == m_referenceProfile) {
        return;
    }
    m_referenceProfile = profile;
    publishReferences();
    emit blueprintReferencesChanged();
}

void BlueprintModel::showReferences()
{
    m_referenceWhat.clear();
    m_referenceName.clear();
    m_referenceProfile = false;
    m_references = QVariantMap{{QStringLiteral("open"), true},
                               {QStringLiteral("scope"), QStringLiteral("blueprint")},
                               {QStringLiteral("name"), QString()},
                               {QStringLiteral("what"), QString()}};
    emit blueprintReferencesChanged();
}

void BlueprintModel::closeReferences()
{
    if (m_references.isEmpty()) {
        return;
    }
    m_references.clear();
    emit blueprintReferencesChanged();
}

void BlueprintModel::publishReferences()
{
    QVariantMap made;
    made.insert(QStringLiteral("open"), true);
    made.insert(QStringLiteral("scope"), m_referenceProfile ? QStringLiteral("profile") : QStringLiteral("blueprint"));
    made.insert(QStringLiteral("name"), qs(m_referenceName));
    made.insert(QStringLiteral("what"), qs(m_referenceWhat));
    QVariantList rows;
    if (m_bp != nullptr && !m_referenceWhat.empty()) {
        const QString current = documentPath();
        if (m_referenceProfile) {
            const QString root = folder().isEmpty() ? documentFolder() : folder();
            bp::OpenTexts open;
            QVariantMap texts;
            if (m_bench != nullptr
                && QMetaObject::invokeMethod(m_bench, "openScriptTexts", Qt::DirectConnection,
                                             Q_RETURN_ARG(QVariantMap, texts))) {
                for (auto entry = texts.cbegin(); entry != texts.cend(); ++entry) {
                    if (entry.key().endsWith(QStringLiteral(".gsbp"))) {
                        open.emplace(utf8(entry.key()), utf8(entry.value().toString()));
                    }
                }
            }
            const nlohmann::ordered_json list = bp::referencesInFolder(
                toPath(root), utf8(documentPath()), m_referenceWhat, m_api, &m_labels, open);
            for (const nlohmann::ordered_json& row : list) {
                const QString file = qs(row.value("file", std::string()));
                QVariantMap entry;
                entry.insert(QStringLiteral("page"), qs(row.value("page", std::string())));
                entry.insert(QStringLiteral("pageTitle"), qs(row.value("pageTitle", std::string())));
                entry.insert(QStringLiteral("node"), qs(row.value("node", std::string())));
                entry.insert(QStringLiteral("title"), qs(row.value("title", std::string())));
                entry.insert(QStringLiteral("detail"), qs(row.value("detail", std::string())));
                entry.insert(QStringLiteral("file"), file);
                entry.insert(QStringLiteral("fileName"), file.section(u'/', -1));
                entry.insert(QStringLiteral("here"), file == current);
                rows.push_back(entry);
            }
        } else {
            const nlohmann::ordered_json list = m_bp->references(m_referenceWhat);
            for (const nlohmann::ordered_json& row : list) {
                QVariantMap entry;
                entry.insert(QStringLiteral("page"), qs(row.value("page", std::string())));
                entry.insert(QStringLiteral("pageTitle"), qs(row.value("pageTitle", std::string())));
                entry.insert(QStringLiteral("node"), qs(row.value("node", std::string())));
                entry.insert(QStringLiteral("title"), qs(row.value("title", std::string())));
                entry.insert(QStringLiteral("detail"), qs(row.value("detail", std::string())));
                entry.insert(QStringLiteral("file"), QString());
                entry.insert(QStringLiteral("fileName"), QString());
                entry.insert(QStringLiteral("here"), true);
                rows.push_back(entry);
            }
        }
    }
    made.insert(QStringLiteral("count"), static_cast<int>(rows.size()));
    made.insert(QStringLiteral("rows"), rows);
    m_references = made;
}

QVariantList BlueprintModel::bookmarks() const
{
    QVariantList list;
    const FileState* state = savedState();
    if (state == nullptr) {
        return list;
    }
    for (const Bookmark& bookmark : state->bookmarks) {
        const bool valid = m_bp != nullptr && m_bp->hasPage(bookmark.page);
        list.push_back(QVariantMap{{QStringLiteral("id"), qs(bookmark.id)},
                                   {QStringLiteral("number"), bookmark.number},
                                   {QStringLiteral("name"), qs(bookmark.name)},
                                   {QStringLiteral("page"), qs(bookmark.page)},
                                   {QStringLiteral("pageTitle"), valid ? referenceTitle(bookmark.page) : QString()},
                                   {QStringLiteral("x"), bookmark.x},
                                   {QStringLiteral("y"), bookmark.y},
                                   {QStringLiteral("zoom"), bookmark.zoom},
                                   {QStringLiteral("valid"), valid}});
    }
    return list;
}

QString BlueprintModel::referenceTitle(const std::string& page) const
{
    if (m_bp == nullptr) {
        return {};
    }
    const QString key = qs(page);
    for (const QVariant& value : m_pages) {
        const QVariantMap entry = value.toMap();
        if (entry.value(QStringLiteral("key")).toString() == key) {
            return entry.value(QStringLiteral("title")).toString();
        }
    }
    return key;
}

std::string BlueprintModel::freshBookmarkId() const
{
    const FileState* state = savedState();
    int index = 1;
    for (;;) {
        const std::string candidate = "b" + std::to_string(index);
        const bool taken =
            state != nullptr && std::ranges::any_of(state->bookmarks, [&candidate](const Bookmark& bookmark) {
                return bookmark.id == candidate;
            });
        if (!taken) {
            return candidate;
        }
        ++index;
    }
}

nlohmann::ordered_json BlueprintModel::bookmarkSection() const
{
    nlohmann::ordered_json items = nlohmann::ordered_json::array();
    const FileState* state = savedState();
    if (state != nullptr) {
        for (const Bookmark& bookmark : state->bookmarks) {
            const bool valid = m_bp != nullptr && m_bp->hasPage(bookmark.page);
            const std::string pageText = valid ? utf8(referenceTitle(bookmark.page))
                                               : utf8(label(m_labels, "bookmark:gone", "This page no longer exists"));
            const std::string badge =
                bookmark.number > 0 ? "Ctrl+" + std::to_string(bookmark.number) + " \xC2\xB7 " + pageText : pageText;
            items.push_back({{"key", "bookmark:" + bookmark.id},
                             {"icon", "pin"},
                             {"title", bookmark.name.empty() ? bookmark.id : bookmark.name},
                             {"badge", badge},
                             {"dot", ""},
                             {"category", ""},
                             {"description", pageText},
                             {"place", ""},
                             {"placeSet", ""},
                             {"members", nlohmann::ordered_json::array()},
                             {"disabled", !valid}});
        }
    }
    return nlohmann::ordered_json{{"key", "bookmarks"},
                                  {"title", utf8(label(m_labels, "section:bookmarks", "Bookmarks"))},
                                  {"count", std::to_string(items.size())},
                                  {"addable", true},
                                  {"action", "addBookmark"},
                                  {"actionKind", ""},
                                  {"items", std::move(items)}};
}

void BlueprintModel::setBookmark(int number)
{
    placeBookmark(number, currentPageView());
}

void BlueprintModel::setBookmarkAt(int number, double x, double y, double zoom)
{
    if (number < 1 || number > 9 || m_bp == nullptr || m_page.isEmpty() || fileKey().isEmpty()) {
        return;
    }
    setView(x, y, zoom);
    placeBookmark(number, currentPageView());
}

void BlueprintModel::placeBookmark(int number, const PageView& view)
{
    if (number < 1 || number > 9 || m_bp == nullptr || m_page.isEmpty() || fileKey().isEmpty()) {
        return;
    }
    const std::string page = utf8(m_page);
    const double x = view.x;
    const double y = view.y;
    const double zoom = view.zoom;
    FileState& state = fileState();
    for (Bookmark& bookmark : state.bookmarks) {
        if (bookmark.number != number) {
            continue;
        }
        bookmark.page = page;
        bookmark.x = x;
        bookmark.y = y;
        bookmark.zoom = zoom;
        if (bookmark.name.empty()) {
            bookmark.name = utf8(numberedName(label(m_labels, "bookmark:default", "Bookmark %1"), number));
        }
        savePersonalState();
        publish();
        emit bookmarksChanged();
        return;
    }
    Bookmark made;
    made.id = freshBookmarkId();
    made.number = number;
    made.name = utf8(numberedName(label(m_labels, "bookmark:default", "Bookmark %1"), number));
    made.page = page;
    made.x = x;
    made.y = y;
    made.zoom = zoom;
    state.bookmarks.push_back(std::move(made));
    savePersonalState();
    publish();
    emit bookmarksChanged();
}

bool BlueprintModel::jumpBookmark(int number)
{
    if (number < 1 || number > 9 || m_bp == nullptr) {
        return false;
    }
    const FileState* state = savedState();
    if (state == nullptr) {
        return false;
    }
    const Bookmark* target = nullptr;
    for (const Bookmark& bookmark : state->bookmarks) {
        if (bookmark.number == number) {
            target = &bookmark;
            break;
        }
    }
    return target != nullptr && applyBookmark(*target);
}

bool BlueprintModel::jumpBookmarkId(const QString& id)
{
    if (id.isEmpty() || m_bp == nullptr) {
        return false;
    }
    const FileState* state = savedState();
    if (state == nullptr) {
        return false;
    }
    const std::string wanted = utf8(id);
    const Bookmark* target = nullptr;
    for (const Bookmark& bookmark : state->bookmarks) {
        if (bookmark.id == wanted) {
            target = &bookmark;
            break;
        }
    }
    return target != nullptr && applyBookmark(*target);
}

bool BlueprintModel::applyBookmark(const Bookmark& bookmark)
{
    if (m_bp == nullptr || !m_bp->hasPage(bookmark.page)) {
        return false;
    }
    const QString page = qs(bookmark.page);
    const PageView view{bookmark.x, bookmark.y, bookmark.zoom};
    fileState().views[bookmark.page] = view;
    if (page != m_page) {
        setPage(page);
    } else {
        publish();
    }
    savePersonalState();
    return true;
}

QString BlueprintModel::addBookmark(const QString& name)
{
    if (m_bp == nullptr || m_page.isEmpty() || fileKey().isEmpty()) {
        return {};
    }
    FileState& state = fileState();
    Bookmark bookmark;
    bookmark.id = freshBookmarkId();
    bookmark.number = 0;
    const QString typed = name.trimmed();
    bookmark.name = typed.isEmpty()
                        ? utf8(numberedName(label(m_labels, "bookmark:default", "Bookmark %1"),
                                            static_cast<int>(state.bookmarks.size()) + 1))
                        : utf8(typed);
    bookmark.page = utf8(m_page);
    const PageView current = currentPageView();
    bookmark.x = current.x;
    bookmark.y = current.y;
    bookmark.zoom = current.zoom;
    state.bookmarks.push_back(std::move(bookmark));
    savePersonalState();
    publish();
    emit bookmarksChanged();
    return {};
}

QString BlueprintModel::renameBookmark(const QString& id, const QString& name)
{
    const QString typed = name.trimmed();
    if (id.isEmpty() || typed.isEmpty() || fileKey().isEmpty()) {
        return {};
    }
    FileState& state = fileState();
    for (Bookmark& bookmark : state.bookmarks) {
        if (bookmark.id != utf8(id)) {
            continue;
        }
        bookmark.name = utf8(typed);
        savePersonalState();
        publish();
        emit bookmarksChanged();
        break;
    }
    return {};
}

QString BlueprintModel::deleteBookmark(const QString& id)
{
    if (id.isEmpty() || fileKey().isEmpty()) {
        return {};
    }
    FileState& state = fileState();
    const auto at = std::ranges::find_if(state.bookmarks, [&id](const Bookmark& bookmark) {
        return bookmark.id == utf8(id);
    });
    if (at == state.bookmarks.end()) {
        return {};
    }
    state.bookmarks.erase(at);
    savePersonalState();
    publish();
    emit bookmarksChanged();
    return {};
}

bool BlueprintModel::isFavorite(const QString& id) const
{
    return !id.isEmpty() && m_favorites.contains(id);
}

void BlueprintModel::toggleFavorite(const QString& id)
{
    if (id.isEmpty()) {
        return;
    }
    if (const qsizetype at = m_favorites.indexOf(id); at >= 0) {
        m_favorites.removeAt(at);
    } else {
        m_favorites.push_back(id);
    }
    savePersonalState();
    emit favoritesChanged();
}

}
