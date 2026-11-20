#include "McpBlueprint.h"

#include "BlueprintApi.h"
#include "BlueprintLabels.h"
#include "QtConversions.h"
#include "ScriptWorkbenchFiles.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/platform/AtomicFile.h>

#include <nlohmann/json.hpp>

#include <QDir>
#include <QJsonDocument>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMostBlueprintBytes = std::size_t{8} << 20;
constexpr qsizetype kMostCatalog = 60;
constexpr qsizetype kMostOperations = 200;
constexpr double kFirstX = 40.0;
constexpr double kFirstY = 40.0;

class EnglishLabels final : public bp::Labels
{
public:
    [[nodiscard]] std::string text(std::string_view key) const override { return m_labels.english(key); }
    [[nodiscard]] std::string english(std::string_view key) const override { return m_labels.english(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }

private:
    BlueprintLabels m_labels;
};

const EnglishLabels& englishLabels()
{
    static const EnglishLabels labels;
    return labels;
}

QString qs(std::string_view text)
{
    return toQString(text);
}

fs::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

template <typename Json>
QJsonValue jsonValueOf(const Json& value)
{
    const std::string text = "[" + value.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) + "]";
    const QJsonArray wrapped = QJsonDocument::fromJson(QByteArray::fromStdString(text)).array();
    return wrapped.isEmpty() ? QJsonValue() : wrapped.at(0);
}

nlohmann::json jsonOf(const QJsonValue& value)
{
    const QByteArray text = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    const nlohmann::json parsed = nlohmann::json::parse(text.toStdString(), nullptr, false);
    return parsed.is_array() && !parsed.empty() ? parsed.front() : nlohmann::json();
}

bool starterKindOf(const QString& file, bp::AssetKind& kind)
{
    if (file == u"logic.gsbp") {
        kind = bp::AssetKind::Profile;
        return true;
    }
    if (file == u"task.gsbp") {
        kind = bp::AssetKind::Task;
        return true;
    }
    if (file == u"component.gsbp") {
        kind = bp::AssetKind::Component;
        return true;
    }
    if (file == u"library.gsbp") {
        kind = bp::AssetKind::Library;
        return true;
    }
    const QStringList segments = file.split(u'/');
    if (segments.size() == 2 && segments.front() == u"controls" && segments.back().endsWith(u".gsbp") &&
        segments.back().size() > 5) {
        kind = bp::AssetKind::Control;
        return true;
    }
    return false;
}

bool exists(const fs::path& folder, const QString& file)
{
    std::error_code error;
    return fs::is_regular_file(folder / toPath(file), error);
}

bool hiddenSegment(const QString& segment)
{
    return segment.isEmpty() || segment == u"." || segment == u".." || !shownInTree(segment);
}

QString ownBlueprintOf(const fs::path& folder)
{
    if (exists(folder, QStringLiteral("profile.json"))) {
        return QStringLiteral("logic.gsbp");
    }
    if (exists(folder, QStringLiteral("task.json"))) {
        return QStringLiteral("task.gsbp");
    }
    if (exists(folder, QStringLiteral("component.json"))) {
        return QStringLiteral("component.gsbp");
    }
    return {};
}

struct Opened {
    std::shared_ptr<const bp::Asset> asset;
    std::shared_ptr<const bp::Context> context;
    QString problem;
};

Opened openBlueprint(const fs::path& folder, const QString& file)
{
    Opened opened;
    opened.context = bp::readContext(folder, file.toStdString(), blueprintApi(), &englishLabels());
    bp::AssetKind kind = bp::AssetKind::Profile;
    const bool starter = starterKindOf(file, kind);
    std::string contents;
    const std::error_code error =
        platform::readFile(folder / toPath(file), kMostBlueprintBytes, contents, platform::WhenBusy::GiveUp);
    if (!error) {
        bp::ReadResult read = bp::readAsset(contents);
        if (!read.asset) {
            opened.problem = QStringLiteral("%1 cannot be read as a blueprint: %2").arg(file, qs(read.error));
            return opened;
        }
        opened.asset = std::make_shared<const bp::Asset>(std::move(*read.asset));
        return opened;
    }
    if (starter && platform::fileMissing(error)) {
        opened.asset = std::make_shared<const bp::Asset>(bp::Blueprint::starter(kind, *opened.context));
        return opened;
    }
    opened.problem = QStringLiteral("%1 cannot be read").arg(file);
    return opened;
}

QJsonArray pagesJson(const bp::Blueprint& view)
{
    QJsonArray pages;
    const QJsonArray listed = jsonValueOf(view.pages()).toArray();
    for (const QJsonValue& value : listed) {
        const QJsonObject page = value.toObject();
        pages.append(QJsonObject{{QStringLiteral("page"), page.value(QStringLiteral("key"))},
                                 {QStringLiteral("title"), page.value(QStringLiteral("title"))},
                                 {QStringLiteral("kind"), page.value(QStringLiteral("kind"))}});
    }
    return pages;
}

QJsonObject pinJson(const bp::Asset& asset, const bp::Graph& graph, const bp::Node& node, const bp::NodeSpec& spec,
                    const QJsonObject& pin, bool input, const bp::Context& context)
{
    const QString name = pin.value(QStringLiteral("name")).toString();
    const std::string id = name.toStdString();
    std::string precise = bp::resolvedType(asset, graph, node, id, context);
    if (precise.empty()) {
        const bp::PinSpec* known = input ? bp::inputPin(spec, id) : bp::outputPin(spec, id);
        if (known != nullptr) {
            precise = known->type;
        }
    }
    const QString shown = precise.empty() ? pin.value(QStringLiteral("type")).toString() : qs(precise);
    QJsonObject item{{QStringLiteral("name"), name}, {QStringLiteral("type"), shown}};
    const QString label = pin.value(QStringLiteral("label")).toString();
    if (!label.isEmpty() && label != name) {
        item.insert(QStringLiteral("label"), label);
    }
    const bool connected = pin.value(QStringLiteral("connected")).toBool(false);
    if (connected) {
        item.insert(QStringLiteral("connected"), true);
    }
    if (!input) {
        return item;
    }
    const bool execution = shown == u"exec";
    if (!connected && !execution) {
        const QJsonValue raw = pin.value(QStringLiteral("raw"));
        if (!raw.isUndefined() && !raw.isNull()) {
            item.insert(QStringLiteral("value"), raw);
        } else {
            const QString value = pin.value(QStringLiteral("value")).toString();
            if (!value.isEmpty()) {
                item.insert(QStringLiteral("value"), value);
            }
        }
    }
    if (pin.value(QStringLiteral("optional")).toBool(false)) {
        item.insert(QStringLiteral("optional"), true);
    }
    const QJsonArray choices = pin.value(QStringLiteral("choices")).toArray();
    if (!choices.isEmpty()) {
        QJsonArray values;
        for (const QJsonValue& choice : choices) {
            values.append(choice.toObject().value(QStringLiteral("value")));
        }
        item.insert(QStringLiteral("choices"), values);
    }
    const QString warning = pin.value(QStringLiteral("warning")).toString();
    if (!warning.isEmpty()) {
        item.insert(QStringLiteral("warning"), warning);
    }
    return item;
}

QJsonObject graphJson(const bp::Blueprint& view, std::string_view page)
{
    const nlohmann::ordered_json made = view.graph(page, bp::ViewState{});
    const QJsonObject source = jsonValueOf(made).toObject();
    const bp::Asset& asset = view.asset();
    const bp::Context& context = view.context();
    const bp::Graph* graph = bp::findGraph(asset, page);
    QJsonArray nodes;
    for (const QJsonValue& value : source.value(QStringLiteral("nodes")).toArray()) {
        const QJsonObject node = value.toObject();
        const QString key = node.value(QStringLiteral("key")).toString();
        const bp::Node* found = graph != nullptr ? bp::findNode(*graph, key.toStdString()) : nullptr;
        QJsonObject item{{QStringLiteral("key"), key},
                         {QStringLiteral("kind"), node.value(QStringLiteral("kind"))},
                         {QStringLiteral("title"), node.value(QStringLiteral("title"))},
                         {QStringLiteral("type"), found != nullptr ? qs(found->type) : QString()},
                         {QStringLiteral("x"), node.value(QStringLiteral("x"))},
                         {QStringLiteral("y"), node.value(QStringLiteral("y"))}};
        if (found != nullptr && graph != nullptr && found->data.is_object() && !found->data.empty()) {
            item.insert(QStringLiteral("data"), jsonValueOf(found->data));
        }
        for (const char* name : {"badge", "subtitle", "note", "problem"}) {
            const QString text = node.value(QLatin1StringView(name)).toString();
            if (!text.isEmpty()) {
                item.insert(QLatin1StringView(name), text);
            }
        }
        for (const char* name : {"latent", "pure", "fixed", "dead", "start"}) {
            if (node.value(QLatin1StringView(name)).toBool(false)) {
                item.insert(QLatin1StringView(name), true);
            }
        }
        QJsonArray inputs;
        QJsonArray outputs;
        if (found != nullptr && graph != nullptr) {
            const bp::NodeSpec spec = bp::specOf(asset, *graph, *found, context);
            for (const QJsonValue& pin : node.value(QStringLiteral("inputs")).toArray()) {
                inputs.append(pinJson(asset, *graph, *found, spec, pin.toObject(), true, context));
            }
            for (const QJsonValue& pin : node.value(QStringLiteral("outputs")).toArray()) {
                outputs.append(pinJson(asset, *graph, *found, spec, pin.toObject(), false, context));
            }
        }
        item.insert(QStringLiteral("inputs"), inputs);
        item.insert(QStringLiteral("outputs"), outputs);
        nodes.append(item);
    }
    QJsonArray wires;
    for (const QJsonValue& value : source.value(QStringLiteral("wires")).toArray()) {
        const QJsonObject wire = value.toObject();
        QJsonObject item{{QStringLiteral("key"), wire.value(QStringLiteral("key"))},
                         {QStringLiteral("from"), wire.value(QStringLiteral("from"))},
                         {QStringLiteral("fromPin"), wire.value(QStringLiteral("fromPin"))},
                         {QStringLiteral("to"), wire.value(QStringLiteral("to"))},
                         {QStringLiteral("toPin"), wire.value(QStringLiteral("toPin"))},
                         {QStringLiteral("type"), wire.value(QStringLiteral("type"))}};
        const QString label = wire.value(QStringLiteral("label")).toString();
        if (!label.isEmpty()) {
            item.insert(QStringLiteral("label"), label);
        }
        wires.append(item);
    }
    QJsonArray comments;
    for (const QJsonValue& value : source.value(QStringLiteral("comments")).toArray()) {
        const QJsonObject box = value.toObject();
        comments.append(QJsonObject{{QStringLiteral("key"), box.value(QStringLiteral("key"))},
                                    {QStringLiteral("x"), box.value(QStringLiteral("x"))},
                                    {QStringLiteral("y"), box.value(QStringLiteral("y"))},
                                    {QStringLiteral("width"), box.value(QStringLiteral("width"))},
                                    {QStringLiteral("height"), box.value(QStringLiteral("height"))},
                                    {QStringLiteral("title"), box.value(QStringLiteral("title"))},
                                    {QStringLiteral("color"), box.value(QStringLiteral("color"))}});
    }
    QJsonObject result{{QStringLiteral("page"), qs(page)},
                       {QStringLiteral("kind"), source.value(QStringLiteral("kind"))},
                       {QStringLiteral("title"), source.value(QStringLiteral("title"))},
                       {QStringLiteral("nodes"), nodes},
                       {QStringLiteral("wires"), wires},
                       {QStringLiteral("comments"), comments}};
    if (source.value(QStringLiteral("readOnly")).toBool(false)) {
        result.insert(QStringLiteral("readOnly"), true);
    }
    return result;
}

QJsonArray paramsJson(const std::vector<bp::Param>& params)
{
    QJsonArray list;
    for (const bp::Param& param : params) {
        list.append(QJsonObject{{QStringLiteral("name"), qs(param.name)}, {QStringLiteral("type"), qs(param.type)}});
    }
    return list;
}

QJsonObject membersJson(const bp::Asset& asset)
{
    QJsonArray variables;
    for (const bp::Variable& variable : asset.variables) {
        QJsonObject item{{QStringLiteral("id"), qs(variable.id)},
                         {QStringLiteral("name"), qs(variable.name)},
                         {QStringLiteral("type"), qs(variable.type)},
                         {QStringLiteral("default"), jsonValueOf(variable.defaultValue)}};
        if (variable.isPublic) {
            item.insert(QStringLiteral("public"), true);
        }
        if (variable.editable) {
            item.insert(QStringLiteral("editable"), true);
        }
        if (variable.keep) {
            item.insert(QStringLiteral("keep"), true);
        }
        if (!variable.category.empty()) {
            item.insert(QStringLiteral("category"), qs(variable.category));
        }
        variables.append(item);
    }
    QJsonArray functions;
    for (const bp::Graph& graph : asset.graphs) {
        if (graph.kind != bp::GraphKind::Function) {
            continue;
        }
        QJsonObject item{{QStringLiteral("id"), qs(graph.id)},
                         {QStringLiteral("name"), qs(graph.name)},
                         {QStringLiteral("inputs"), paramsJson(graph.inputs)},
                         {QStringLiteral("outputs"), paramsJson(graph.outputs)}};
        if (graph.pure) {
            item.insert(QStringLiteral("pure"), true);
        }
        if (graph.isPublic) {
            item.insert(QStringLiteral("public"), true);
        }
        functions.append(item);
    }
    QJsonArray structs;
    for (const bp::StructDef& def : asset.structs) {
        structs.append(QJsonObject{{QStringLiteral("id"), qs(def.id)},
                                   {QStringLiteral("name"), qs(def.name)},
                                   {QStringLiteral("fields"), paramsJson(def.fields)}});
    }
    QJsonArray enums;
    for (const bp::EnumDef& def : asset.enums) {
        QJsonArray options;
        for (const std::string& option : def.options) {
            options.append(qs(option));
        }
        enums.append(QJsonObject{{QStringLiteral("id"), qs(def.id)},
                                 {QStringLiteral("name"), qs(def.name)},
                                 {QStringLiteral("options"), options}});
    }
    QJsonArray dispatchers;
    for (const bp::Dispatcher& dispatcher : asset.dispatchers) {
        dispatchers.append(QJsonObject{{QStringLiteral("id"), qs(dispatcher.id)},
                                       {QStringLiteral("name"), qs(dispatcher.name)},
                                       {QStringLiteral("params"), paramsJson(dispatcher.params)}});
    }
    return QJsonObject{{QStringLiteral("variables"), variables},
                       {QStringLiteral("functions"), functions},
                       {QStringLiteral("structs"), structs},
                       {QStringLiteral("enums"), enums},
                       {QStringLiteral("dispatchers"), dispatchers}};
}

QJsonArray diagnosticsJson(const bp::Blueprint& view)
{
    QJsonArray list;
    for (const bp::Diagnostic& diagnostic : view.diagnostics()) {
        QJsonObject item{
            {QStringLiteral("severity"),
             diagnostic.severity == bp::Severity::Error ? QStringLiteral("error") : QStringLiteral("warning")},
            {QStringLiteral("code"), qs(diagnostic.code)},
            {QStringLiteral("text"), qs(diagnostic.text)}};
        if (!diagnostic.graph.empty()) {
            item.insert(QStringLiteral("page"), qs(diagnostic.graph));
        }
        if (!diagnostic.node.empty()) {
            item.insert(QStringLiteral("node"), qs(diagnostic.node));
        }
        if (!diagnostic.pin.empty()) {
            item.insert(QStringLiteral("pin"), qs(diagnostic.pin));
        }
        list.append(item);
    }
    return list;
}

QJsonArray catalogJson(const bp::Blueprint& view, const QString& page, const QString& words)
{
    QJsonArray list;
    for (const QJsonValue& value :
         jsonValueOf(view.catalog(page.toStdString(), {}, {}, words.toStdString())).toArray()) {
        if (list.size() >= kMostCatalog) {
            break;
        }
        const QJsonObject entry = value.toObject();
        QJsonObject item{{QStringLiteral("id"), entry.value(QStringLiteral("id"))},
                         {QStringLiteral("title"), entry.value(QStringLiteral("title"))},
                         {QStringLiteral("group"), entry.value(QStringLiteral("group"))}};
        const QString call = entry.value(QStringLiteral("api")).toString();
        if (!call.isEmpty()) {
            item.insert(QStringLiteral("call"), call);
        }
        if (entry.value(QStringLiteral("latent")).toBool(false)) {
            item.insert(QStringLiteral("latent"), true);
        }
        list.append(item);
    }
    return list;
}

}

QString mcpBlueprintFile(const std::filesystem::path& folder, const QString& given, QString& problem)
{
    QString file = QDir::fromNativeSeparators(given.trimmed());
    if (file.isEmpty()) {
        for (const QString& name : {QStringLiteral("logic.gsbp"), QStringLiteral("task.gsbp"),
                                    QStringLiteral("component.gsbp"), QStringLiteral("library.gsbp")}) {
            if (exists(folder, name)) {
                file = name;
                break;
            }
        }
        if (file.isEmpty()) {
            file = ownBlueprintOf(folder);
        }
        if (file.isEmpty()) {
            problem = QStringLiteral("the folder has no blueprint (logic.gsbp, task.gsbp, component.gsbp or "
                                     "library.gsbp); give file, such as logic.gsbp, to start one");
            return {};
        }
    }
    const QStringList segments = file.split(u'/');
    const bool unsafe = QDir::isAbsolutePath(file) || file.contains(u':') ||
                        std::ranges::any_of(segments, [](const QString& segment) { return hiddenSegment(segment); });
    if (unsafe || fileKindOf(file) != ScriptFileKind::Blueprint) {
        problem = QStringLiteral("%1 is not a blueprint file inside the folder").arg(given);
        return {};
    }
    bp::AssetKind kind = bp::AssetKind::Profile;
    if (!exists(folder, file) && !starterKindOf(file, kind)) {
        problem = QStringLiteral("there is no file %1 in the folder").arg(file);
        return {};
    }
    return file;
}

QJsonObject mcpReadBlueprint(const std::filesystem::path& folder, const QString& file, const QString& page,
                             const std::optional<QString>& catalog, QString& problem)
{
    const Opened opened = openBlueprint(folder, file);
    if (!opened.asset) {
        problem = opened.problem;
        return {};
    }
    const bp::Blueprint view(opened.asset, opened.context);
    if (!page.isEmpty() && !view.hasPage(page.toStdString())) {
        problem = QStringLiteral("there is no page %1 in %2; read the blueprint without page to list them")
                      .arg(page, file);
        return {};
    }
    const QJsonArray listed = pagesJson(view);
    QJsonObject result{{QStringLiteral("file"), file}, {QStringLiteral("pages"), listed}};
    QJsonArray graphs;
    if (page.isEmpty()) {
        for (const QJsonValue& entry : listed) {
            graphs.append(graphJson(view, entry.toObject().value(QStringLiteral("page")).toString().toStdString()));
        }
    } else {
        graphs.append(graphJson(view, page.toStdString()));
    }
    result.insert(QStringLiteral("graphs"), graphs);
    result.insert(QStringLiteral("members"), membersJson(view.asset()));
    result.insert(QStringLiteral("diagnostics"), diagnosticsJson(view));
    if (catalog) {
        const QString where = page.isEmpty() ? qs(view.mainPage()) : page;
        result.insert(QStringLiteral("catalog"), catalogJson(view, where, catalog->trimmed()));
    }
    return result;
}

McpBlueprintEdit mcpEditBlueprint(const std::filesystem::path& folder, const QString& file,
                                  const QJsonArray& operations)
{
    McpBlueprintEdit edit;
    const auto refuse = [&edit](const QString& problem) {
        edit.code = QStringLiteral("GS-MCP-016");
        edit.problem = problem;
        return edit;
    };
    if (operations.isEmpty() || operations.size() > kMostOperations) {
        return refuse(QStringLiteral("operations must hold from 1 to %1 operations").arg(kMostOperations));
    }
    const Opened opened = openBlueprint(folder, file);
    if (!opened.asset) {
        return refuse(opened.problem);
    }
    auto view = std::make_unique<bp::Blueprint>(opened.asset, opened.context);
    std::vector<std::string> keys;
    QString shown;
    bool changed = false;
    for (qsizetype index = 0; index < operations.size(); ++index) {
        const QJsonObject operation = operations.at(index).toObject();
        const QString op = operation.value(QStringLiteral("op")).toString();
        QString wrong;
        const auto keyFrom = [&](const QString& given) -> std::string {
            if (!given.startsWith(u'$')) {
                return given.toStdString();
            }
            bool number = false;
            const qsizetype at = given.mid(1).toLongLong(&number);
            if (!number || at < 0 || at >= index || keys[static_cast<std::size_t>(at)].empty()) {
                wrong = QStringLiteral("%1 refers to no block made by an earlier operation").arg(given);
                return {};
            }
            return keys[static_cast<std::size_t>(at)];
        };
        const auto textOf = [&](const char* name) { return operation.value(QLatin1StringView(name)).toString(); };
        const auto keyOf = [&](const char* name) { return keyFrom(textOf(name)); };
        const auto keysOf = [&](const char* name) {
            std::vector<std::string> list;
            for (const QJsonValue& value : operation.value(QLatin1StringView(name)).toArray()) {
                list.push_back(keyFrom(value.toString()));
            }
            if (list.empty() && wrong.isEmpty()) {
                wrong = QStringLiteral("%1 must list one or more block keys").arg(QLatin1StringView(name));
            }
            return list;
        };
        const auto pageOf = [&](const QString& first) {
            const QString given = operation.value(QStringLiteral("page")).toString();
            if (!given.isEmpty()) {
                return given;
            }
            if (!first.isEmpty()) {
                const std::string found = view->pageOf(first.toStdString());
                if (!found.empty()) {
                    return qs(found);
                }
            }
            return qs(view->mainPage());
        };
        const auto problemAt = [&](const QString& what) {
            return refuse(QStringLiteral("operation %1 (%2): %3").arg(index).arg(op, what));
        };
        const auto refusedAt = [&](const QString& what) {
            return refuse(QStringLiteral("operation %1 (%2) was refused: %3").arg(index).arg(op, what));
        };
        bp::Outcome outcome;
        bool needsKey = false;
        QString usedPage;
        if (op == u"add") {
            const std::string from = keyOf("from");
            const QString page = wrong.isEmpty() ? pageOf(qs(from)) : QString();
            if (wrong.isEmpty()) {
                outcome = view->add(page.toStdString(), textOf("id").toStdString(),
                                    operation.value(QStringLiteral("x")).toDouble(kFirstX),
                                    operation.value(QStringLiteral("y")).toDouble(kFirstY), from,
                                    textOf("fromPin").toStdString());
                usedPage = page;
                needsKey = true;
            }
        } else if (op == u"remove") {
            const std::vector<std::string> list = keysOf("nodes");
            const QString page = wrong.isEmpty() ? pageOf(qs(list.front())) : QString();
            if (wrong.isEmpty()) {
                outcome = view->remove(page.toStdString(), list);
                usedPage = page;
            }
        } else if (op == u"connect") {
            const std::string from = keyOf("from");
            const std::string to = keyOf("to");
            if (wrong.isEmpty()) {
                outcome = view->connect(from, textOf("fromPin").toStdString(), to, textOf("toPin").toStdString());
            }
        } else if (op == u"disconnect") {
            if (operation.contains(QStringLiteral("wire"))) {
                const std::string wire = keyOf("wire");
                if (wrong.isEmpty()) {
                    outcome = view->removeWire(wire);
                }
            } else {
                const std::string node = keyOf("node");
                if (wrong.isEmpty()) {
                    outcome = view->disconnect(node, textOf("pin").toStdString());
                }
            }
        } else if (op == u"setValue") {
            const std::string node = keyOf("node");
            if (wrong.isEmpty()) {
                outcome = view->setValue(node, textOf("pin").toStdString(),
                                         jsonOf(operation.value(QStringLiteral("value"))));
            }
        } else if (op == u"setDetail") {
            const std::string node = keyOf("node");
            const QString page = wrong.isEmpty() ? pageOf(qs(node)) : QString();
            if (wrong.isEmpty()) {
                outcome = view->editDetail(page.toStdString(), node, textOf("name").toStdString(),
                                           jsonOf(operation.value(QStringLiteral("value"))));
                usedPage = page;
            }
        } else if (op == u"move") {
            const std::vector<std::string> list = keysOf("nodes");
            const QString page = wrong.isEmpty() ? pageOf(qs(list.front())) : QString();
            if (wrong.isEmpty()) {
                outcome = view->move(page.toStdString(), list, operation.value(QStringLiteral("dx")).toDouble(),
                                     operation.value(QStringLiteral("dy")).toDouble());
                usedPage = page;
            }
        } else if (op == u"comment") {
            const std::vector<std::string> list = keysOf("nodes");
            const QString page = wrong.isEmpty() ? pageOf(qs(list.front())) : QString();
            if (wrong.isEmpty()) {
                outcome = view->addComment(page.toStdString(), list);
                usedPage = page;
                needsKey = true;
            }
        } else if (op == u"editComment") {
            const std::string comment = keyOf("comment");
            const QString page = wrong.isEmpty() ? pageOf(qs(comment)) : QString();
            if (wrong.isEmpty()) {
                nlohmann::json changes = nlohmann::json::object();
                for (const char* name : {"title", "color"}) {
                    if (operation.value(QLatin1StringView(name)).isString()) {
                        changes[name] = textOf(name).toStdString();
                    }
                }
                for (const char* name : {"x", "y", "width", "height"}) {
                    if (operation.value(QLatin1StringView(name)).isDouble()) {
                        changes[name] = operation.value(QLatin1StringView(name)).toDouble();
                    }
                }
                outcome = view->editComment(page.toStdString(), comment, changes);
                usedPage = page;
            }
        } else if (op == u"arrange") {
            const QString page = pageOf(QString());
            outcome = view->arrange(page.toStdString());
            usedPage = page;
        } else if (op == u"variable") {
            const QString page = pageOf(QString());
            outcome = view->createVariable(page.toStdString(), jsonOf(operation));
            usedPage = page;
            needsKey = true;
        } else if (op == u"type") {
            const QString kind = textOf("kind");
            const bool known = kind == u"struct" || kind == u"enum" || kind == u"dispatcher" || kind == u"function" ||
                               kind == u"event" || kind == u"graph" || kind == u"machine";
            if (!known) {
                wrong = QStringLiteral("kind must be struct, enum, dispatcher, function, event, graph or machine");
            } else {
                outcome = view->addType(kind.toStdString(), textOf("name").toStdString());
                needsKey = true;
            }
        } else if (op == u"editType") {
            const nlohmann::json value = operation.contains(QStringLiteral("value"))
                                             ? jsonOf(operation.value(QStringLiteral("value")))
                                             : nlohmann::json();
            outcome = view->editType(textOf("name").toStdString(), textOf("field").toStdString(), value);
        } else if (op == u"state") {
            const QString page = pageOf(QString());
            outcome = view->addState(page.toStdString(),
                                     operation.value(QStringLiteral("x")).toDouble(kFirstX),
                                     operation.value(QStringLiteral("y")).toDouble(kFirstY));
            usedPage = page;
            needsKey = true;
        } else if (op == u"transition") {
            const std::string from = keyOf("from");
            const std::string to = keyOf("to");
            if (wrong.isEmpty()) {
                outcome = view->connectStates(from, to);
            }
        } else {
            return refuse(QStringLiteral("operation %1 (%2): op must be add, remove, connect, disconnect, setValue, "
                                         "setDetail, move, comment, editComment, arrange, variable, type, editType, "
                                         "state or transition")
                              .arg(index)
                              .arg(op));
        }
        if (!wrong.isEmpty()) {
            return problemAt(wrong);
        }
        if (!outcome.ok()) {
            return refusedAt(qs(outcome.reason));
        }
        if (needsKey && outcome.key.empty()) {
            return refuse(QStringLiteral("operation %1 (%2) changed nothing; check the id, the keys and the page")
                              .arg(index)
                              .arg(op));
        }
        keys.push_back(needsKey ? outcome.key : std::string());
        shown.clear();
        if (!outcome.page.empty()) {
            shown = qs(outcome.page);
        } else if (!usedPage.isEmpty()) {
            shown = usedPage;
        }
        if (outcome.asset) {
            changed = true;
            view = std::make_unique<bp::Blueprint>(outcome.asset, opened.context);
        }
        if (op == u"comment" && !outcome.key.empty()) {
            nlohmann::json changes = nlohmann::json::object();
            for (const char* name : {"title", "color"}) {
                if (operation.value(QLatin1StringView(name)).isString()) {
                    changes[name] = textOf(name).toStdString();
                }
            }
            if (!changes.empty()) {
                const bp::Outcome titled = view->editComment(shown.toStdString(), outcome.key, changes);
                if (!titled.ok()) {
                    return refusedAt(qs(titled.reason));
                }
                if (titled.asset) {
                    view = std::make_unique<bp::Blueprint>(titled.asset, opened.context);
                }
            }
        }
    }
    const QString graphPage =
        shown.isEmpty() || !view->hasPage(shown.toStdString()) ? qs(view->mainPage()) : shown;
    QJsonArray made;
    for (const std::string& key : keys) {
        made.append(key.empty() ? QJsonValue() : QJsonValue(qs(key)));
    }
    edit.changed = changed;
    edit.source = QByteArray::fromStdString(bp::writeAsset(view->asset()));
    edit.summary = QJsonObject{{QStringLiteral("file"), file},
                               {QStringLiteral("operations"), static_cast<int>(operations.size())},
                               {QStringLiteral("changed"), changed},
                               {QStringLiteral("keys"), made},
                               {QStringLiteral("graph"), graphJson(*view, graphPage.toStdString())},
                               {QStringLiteral("diagnostics"), diagnosticsJson(*view)}};
    return edit;
}

}
