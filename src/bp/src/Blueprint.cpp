#include "gs/bp/Blueprint.h"

#include "gs/bp/Nodes.h"
#include "gs/bp/References.h"
#include "gs/bp/Starter.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

std::string dataText(const Node& node, std::string_view field)
{
    if (!node.data.is_object()) {
        return {};
    }
    const auto found = node.data.find(std::string(field));
    return found != node.data.end() && found->is_string() ? found->get<std::string>() : std::string();
}

bool codeFile(std::string_view file)
{
    return file.ends_with(".ts") || file.ends_with(".js");
}

const Node* customEvent(const Asset& asset, std::string_view key)
{
    if (key.empty()) {
        return nullptr;
    }
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type != "event.custom") {
                continue;
            }
            if (node.id == key || dataText(node, "name") == key) {
                return &node;
            }
        }
    }
    return nullptr;
}

std::vector<std::string> ghostEvents(const Asset& asset, const Graph& canvas, const Context& environment)
{
    std::vector<std::string> events;
    if (environment.ownControl.empty() || environment.api == nullptr) {
        return events;
    }
    constexpr std::size_t kMostGhosts = 3;
    const std::string prefix = "event.control:" + environment.ownControl + ":";
    for (const CatalogEntry& entry : catalog(asset, canvas, environment, {}, {}, {})) {
        if (events.size() == kMostGhosts) {
            break;
        }
        if (entry.node.type != "event.control" || !entry.id.starts_with(prefix)) {
            continue;
        }
        const std::string name = dataText(entry.node, "event");
        if (!name.empty() && std::ranges::find(events, name) == events.end()) {
            events.push_back(name);
        }
    }
    return events;
}

void pushNode(Graph& canvas, const char* id, const char* type, double x, double y)
{
    Node node;
    node.id = id;
    node.type = type;
    node.x = x;
    node.y = y;
    node.extra = nlohmann::json::object();
    canvas.nodes.push_back(std::move(node));
}

void pushWire(Graph& canvas, const char* fromNode, const char* fromPin, const char* toNode, const char* toPin)
{
    Wire wire;
    wire.from = PinRef{.node = fromNode, .pin = fromPin};
    wire.to = PinRef{.node = toNode, .pin = toPin};
    wire.extra = nlohmann::json::object();
    canvas.wires.push_back(std::move(wire));
}

bool emptyStarter(const Asset& asset)
{
    if (asset.kind != AssetKind::Control || !asset.variables.empty() || !asset.structs.empty() ||
        !asset.enums.empty() || !asset.dispatchers.empty() || !asset.interfaces.empty() ||
        asset.graphs.size() != 1) {
        return false;
    }
    const Graph& graph = asset.graphs.front();
    return graph.kind == GraphKind::Event && graph.nodes.empty() && graph.wires.empty() &&
           graph.comments.empty() && graph.locals.empty() && graph.inputs.empty() && graph.outputs.empty();
}

bool controlInfoMissing(const Asset& asset, const Context& environment)
{
    if (asset.kind != AssetKind::Control || environment.ownControl.empty()) {
        return false;
    }
    return std::ranges::none_of(environment.controls, [&environment](const ControlInfo& control) {
        return control.id == environment.ownControl;
    });
}

std::string controlNotReadyText(const Context& environment)
{
    if (environment.labels != nullptr) {
        std::string made = environment.labels->text("diag:controlNotReady");
        if (!made.empty()) {
            return made;
        }
    }
    return "The details of this component have not arrived yet; the blueprint shows its events once they do";
}

}

Blueprint::Blueprint(std::shared_ptr<const Asset> asset, std::shared_ptr<const Context> context, Sizes sizes)
    : m_asset(asset != nullptr ? std::move(asset) : std::make_shared<const Asset>()),
      m_context(context != nullptr ? std::move(context) : std::make_shared<const Context>()),
      m_sizes(std::move(sizes))
{
    if (emptyStarter(*m_asset)) {
        m_asset = std::make_shared<const Asset>(starter(AssetKind::Control, *m_context));
    }
    const bool heals = !m_asset->interfaces.empty() || std::ranges::any_of(m_asset->graphs, [](const Graph& graph) {
        return !graph.interfaceName.empty();
    });
    if (heals) {
        m_asset = std::make_shared<const Asset>(syncInterfaces(*m_asset, *m_context, &m_interfaceProblems));
    }
}

bool Blueprint::awaitsControl() const
{
    return controlInfoMissing(*m_asset, *m_context);
}

Asset Blueprint::starter(AssetKind kind, const Context& environment)
{
    Asset asset;
    asset.kind = kind;
    if (kind == AssetKind::Library || kind == AssetKind::Interface) {
        return asset;
    }
    if (kind == AssetKind::Control) {
        asset.control = environment.ownControl;
    }
    Graph canvas;
    canvas.id = "g1";
    canvas.kind = GraphKind::Event;
    switch (kind) {
    case AssetKind::Profile:
        pushNode(canvas, "n1", "event.load", 40, 60);
        break;
    case AssetKind::Task:
        pushNode(canvas, "n1", "event.task", 40, 60);
        break;
    case AssetKind::Component:
        pushNode(canvas, "n1", "event.ready", 40, 60);
        break;
    case AssetKind::Control: {
        const Asset made = controlStarter(environment, environment.ownControl);
        if (!made.graphs.empty()) {
            asset = made;
            return asset;
        }
        const bool known = std::ranges::any_of(environment.controls, [&environment](const ControlInfo& control) {
            return control.id == environment.ownControl;
        });
        const std::vector<std::string> ghosts =
            known ? ghostEvents(asset, canvas, environment) : std::vector<std::string>();
        for (std::size_t index = 0; index < ghosts.size(); ++index) {
            const std::string eventId = "n" + std::to_string(index + 1);
            pushNode(canvas, eventId.c_str(), "event.control", 40, 60 + static_cast<double>(index) * 180);
            Node& event = canvas.nodes.back();
            event.data = nlohmann::json::object();
            event.data["event"] = ghosts[index];
            event.data["ghost"] = true;
        }
        break;
    }
    case AssetKind::Library:
        break;
    case AssetKind::Interface:
        break;
    }
    asset.graphs.push_back(std::move(canvas));
    return asset;
}

const std::vector<Diagnostic>& Blueprint::diagnostics() const
{
    if (!m_diagnostics) {
        m_diagnostics = validate(asset(), context());
        m_diagnostics->insert(m_diagnostics->end(), m_interfaceProblems.begin(), m_interfaceProblems.end());
        if (emptyStarter(*m_asset) && awaitsControl()) {
            m_diagnostics->push_back(Diagnostic{.severity = Severity::Warning,
                                                .code = "bp.controlNotReady",
                                                .graph = mainPage(),
                                                .node = {},
                                                .pin = {},
                                                .text = controlNotReadyText(context())});
        }
    }
    return *m_diagnostics;
}

bool Blueprint::hasPage(std::string_view page) const
{
    return findGraph(asset(), page) != nullptr;
}

bool Blueprint::isDefault() const
{
    return isControlStarter(asset(), context());
}

bool Blueprint::canRestoreDefault() const
{
    return asset().kind == AssetKind::Control && asset().scope == Scope::Local
        && !context().ownControl.empty() && !controlStarter(context(), context().ownControl).graphs.empty();
}

std::string Blueprint::mainPage() const
{
    for (const Graph& canvas : asset().graphs) {
        if (canvas.kind == GraphKind::Event) {
            return canvas.id;
        }
    }
    return asset().graphs.empty() ? std::string() : asset().graphs.front().id;
}

std::string Blueprint::pageOf(std::string_view key) const
{
    if (findGraph(asset(), key) != nullptr) {
        return std::string(key);
    }
    const Graph* owner = nullptr;
    if (findNode(asset(), key, &owner) != nullptr && owner != nullptr) {
        return owner->id;
    }
    for (const Graph& canvas : asset().graphs) {
        for (const Comment& comment : canvas.comments) {
            if (comment.id == key) {
                return canvas.id;
            }
        }
    }
    if (const std::optional<PinRef> from = wireFrom(key); from.has_value()) {
        if (findNode(asset(), from->node, &owner) != nullptr && owner != nullptr) {
            return owner->id;
        }
    }
    return {};
}

std::vector<std::string> Blueprint::keys(std::string_view page) const
{
    std::vector<std::string> list;
    const Graph* canvas = findGraph(asset(), page);
    if (canvas == nullptr) {
        return list;
    }
    list.reserve(canvas->nodes.size() + canvas->comments.size());
    for (const Node& node : canvas->nodes) {
        list.push_back(node.id);
    }
    for (const Comment& comment : canvas->comments) {
        list.push_back(comment.id);
    }
    return list;
}

Definition Blueprint::definition(std::string_view node) const
{
    Definition found;
    const Node* block = findNode(*m_asset, node);
    if (block == nullptr) {
        return found;
    }
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    const std::string& type = block->type;
    if (type == "call.function") {
        const std::string function = dataText(*block, "function");
        if (const Graph* graph = findGraph(asset, function); graph != nullptr && graph->kind == GraphKind::Function) {
            found.kind = "page";
            found.page = graph->id;
        }
        return found;
    }
    if (type == "flow.machine" || type == "machine.state" || type == "state.goto" || type == "graph.collapsed") {
        std::string page;
        if (type == "flow.machine") {
            page = dataText(*block, "machine");
        } else if (type == "graph.collapsed") {
            page = dataText(*block, "graph");
        } else {
            page = dataText(*block, "state");
        }
        if (findGraph(asset, page) != nullptr) {
            found.kind = "page";
            found.page = page;
        }
        return found;
    }
    if (type == "call.macro") {
        const std::string macro = dataText(*block, "macro");
        const std::string file = dataText(*block, "file");
        if (!file.empty()) {
            if (!macro.empty()) {
                found.kind = "file";
                found.file = file;
                found.page = macro;
            }
            return found;
        }
        if (const Graph* graph = findGraph(asset, macro); graph != nullptr && graph->kind == GraphKind::Macro) {
            found.kind = "page";
            found.page = macro;
        }
        return found;
    }
    if (type == "call.library" || type == "call.blueprint") {
        const std::string fallback = type == "call.library" ? std::string(kCodeLibrary) : std::string(kBlueprintLibrary);
        const std::string name = dataText(*block, "name");
        if (name.empty()) {
            return found;
        }
        found.file = dataText(*block, "file");
        if (found.file.empty()) {
            found.file = fallback;
        }
        found.symbol = name;
        found.kind = codeFile(found.file) ? "code" : "file";
        return found;
    }
    if (type == "call.event") {
        const std::string event = dataText(*block, "event");
        if (const Node* target = customEvent(asset, event); target != nullptr) {
            found.kind = "node";
            found.node = target->id;
        }
        return found;
    }
    if (type == "delegate.create") {
        const std::string target = dataText(*block, "target");
        if (target.starts_with("function:")) {
            const std::string id = target.substr(9);
            if (const Graph* graph = findGraph(asset, id); graph != nullptr && graph->kind == GraphKind::Function) {
                found.kind = "page";
                found.page = graph->id;
            }
            return found;
        }
        if (target.starts_with("event:")) {
            if (const Node* event = customEvent(asset, target.substr(6)); event != nullptr) {
                found.kind = "node";
                found.node = event->id;
            }
            return found;
        }
        if (target.starts_with("library:")) {
            const std::string rest = target.substr(8);
            const std::size_t colon = rest.rfind(':');
            if (colon == std::string::npos || colon == 0 || colon + 1 >= rest.size()) {
                return found;
            }
            found.file = rest.substr(0, colon);
            found.symbol = rest.substr(colon + 1);
            found.kind = codeFile(found.file) ? "code" : "file";
        }
        return found;
    }
    if (type == "call.interface") {
        const std::string name = dataText(*block, "interface");
        const std::string function = dataText(*block, "function");
        if (const InterfaceInfo* info = findInterface(context, name); info != nullptr && !function.empty()) {
            found.kind = "file";
            found.file = info->file;
            found.symbol = function;
        }
        return found;
    }
    if (type == "interface.implements") {
        const std::string name = dataText(*block, "interface");
        if (const InterfaceInfo* info = findInterface(context, name); info != nullptr) {
            found.kind = "file";
            found.file = info->file;
        }
        return found;
    }
    if (type == "var.get" || type == "var.set") {
        const std::string variable = dataText(*block, "variable");
        if (!variable.empty()) {
            const Graph* owner = nullptr;
            if (findVariable(asset, variable, &owner) != nullptr) {
                found.kind = "variable";
                found.node = (owner != nullptr ? "local:" : "variable:") + variable;
                found.symbol = variable;
            }
            return found;
        }
        const std::string shared = dataText(*block, "blueprintVar");
        if (!shared.empty()) {
            found.kind = "variable";
            found.node = "bpvar:" + shared;
            const std::optional<std::pair<std::string, std::string>> ref = blueprintVariableOf(shared);
            found.symbol = ref ? ref->second : shared;
            found.file = ref ? ref->first : std::string();
            return found;
        }
        const std::string profile = dataText(*block, "profileVar");
        if (profile.empty()) {
            return found;
        }
        found.kind = "variable";
        if (profile.starts_with("globals.")) {
            found.node = "global:" + profile.substr(8);
            found.symbol = profile.substr(8);
        } else if (profile.starts_with("vars.")) {
            found.node = "var:" + profile.substr(5);
            found.symbol = profile.substr(5);
        } else {
            found.node = "var:" + profile;
            found.symbol = profile;
        }
        return found;
    }
    if (type.starts_with("dispatcher.")) {
        const std::string id = dataText(*block, "dispatcher");
        if (findDispatcher(asset, id) != nullptr) {
            found.kind = "dispatcher";
            found.symbol = id;
        }
        return found;
    }
    if (type == "event.control" || type == "call.control" || type == "get.control" || type == "set.control") {
        std::string control = dataText(*block, "control");
        if (control.empty()) {
            control = context.ownControl;
        }
        if (control.empty()) {
            return found;
        }
        found.kind = "control";
        found.symbol = control;
        found.file = "controls/" + control + std::string(kExtension);
        for (const std::string& file : context.files) {
            if (std::string_view(file).starts_with(std::string(kKeyFolder) + "/")) {
                const auto entry = std::find_if(context.keyFiles.begin(), context.keyFiles.end(),
                                                [&file](const KeyFile& each) { return each.file == file; });
                if (entry != context.keyFiles.end() && entry->control == control) {
                    found.file = file;
                    break;
                }
                continue;
            }
            if (file == "controls/" + control + ".ts" || file == "controls/" + control + ".js") {
                found.file = file;
                break;
            }
        }
        return found;
    }
    if (type == "call.api" || type == "get.api" || type == "set.api" || type == "event.api") {
        const std::string member = dataText(*block, "member");
        if (!member.empty()) {
            found.kind = "help";
            found.symbol = member;
            found.topic = member;
        }
        return found;
    }
    if (type == "object.call" || type == "object.get" || type == "object.set" || type == "object.bind") {
        const std::string owner = dataText(*block, "owner");
        const std::string member = dataText(*block, type == "object.bind" ? "event" : "member");
        if (owner.empty() || member.empty()) {
            return found;
        }
        found.kind = "help";
        found.symbol = owner + "." + member;
        found.topic = found.symbol;
        return found;
    }
    return found;
}

NodeHint Blueprint::hintOf(std::string_view node, const DocLookup& doc) const
{
    NodeHint made;
    const Node* block = findNode(*m_asset, node);
    if (block == nullptr) {
        return made;
    }
    const Graph* owner = nullptr;
    findNode(*m_asset, node, &owner);
    if (owner == nullptr) {
        return made;
    }
    return nodeHint(*m_asset, *owner, *block, *m_context, doc);
}

NodeHint Blueprint::hintOfEntry(std::string_view id, const DocLookup& doc) const
{
    const Graph* owner = nullptr;
    for (const Graph& graph : m_asset->graphs) {
        if (graph.kind == GraphKind::State || graph.kind == GraphKind::Collapsed) {
            continue;
        }
        owner = &graph;
        break;
    }
    if (owner == nullptr) {
        return {};
    }
    return catalogHint(*m_asset, *owner, *m_context, id, doc);
}

std::string Blueprint::open(std::string_view node) const
{
    const Definition found = definition(node);
    if (found.kind == "page") {
        return found.page;
    }
    if (found.kind == "file" && !found.file.empty()) {
        return "file:" + found.file;
    }
    return {};
}

std::string Blueprint::copy(const std::vector<std::string>& selection) const
{
    std::set<std::string, std::less<>> chosen;
    for (const std::string& key : selection) {
        if (findNode(asset(), key) != nullptr) {
            chosen.insert(key);
        }
    }
    nlohmann::ordered_json nodes = nlohmann::ordered_json::array();
    for (const Graph& canvas : asset().graphs) {
        for (const Node& node : canvas.nodes) {
            if (!chosen.contains(node.id)) {
                continue;
            }
            nlohmann::ordered_json item = nlohmann::ordered_json::object();
            item["id"] = node.id;
            item["type"] = node.type;
            item["x"] = std::round(node.x);
            item["y"] = std::round(node.y);
            item["data"] = node.data;
            item["values"] = node.values;
            item["comment"] = node.comment;
            if (node.extra.is_object()) {
                for (const auto& [name, value] : node.extra.items()) {
                    if (!item.contains(name)) {
                        item[name] = value;
                    }
                }
            }
            nodes.push_back(std::move(item));
        }
    }
    nlohmann::ordered_json wires = nlohmann::ordered_json::array();
    nlohmann::ordered_json refs = nlohmann::ordered_json::object();
    for (const Graph& canvas : asset().graphs) {
        for (const Node& node : canvas.nodes) {
            if (!chosen.contains(node.id)) {
                continue;
            }
            for (const std::string& what : referenceTargets(asset(), node, context())) {
                const std::string name = referenceName(asset(), context(), what);
                if (!name.empty() && name != what) {
                    refs[what] = name;
                }
            }
        }
    }
    for (const Graph& canvas : asset().graphs) {
        for (const Wire& wire : canvas.wires) {
            if (!chosen.contains(wire.from.node) || !chosen.contains(wire.to.node)) {
                continue;
            }
            nlohmann::ordered_json item = nlohmann::ordered_json::object();
            item["from"] = nlohmann::ordered_json::array({wire.from.node, wire.from.pin});
            item["to"] = nlohmann::ordered_json::array({wire.to.node, wire.to.pin});
            if (!wire.label.empty()) {
                item["label"] = wire.label;
            }
            if (wire.extra.is_object()) {
                for (const auto& [name, value] : wire.extra.items()) {
                    if (!item.contains(name)) {
                        item[name] = value;
                    }
                }
            }
            wires.push_back(std::move(item));
        }
    }
    nlohmann::ordered_json root = nlohmann::ordered_json::object();
    root["format"] = "gamescrcpy.blueprint.nodes";
    root["version"] = 1;
    root["nodes"] = std::move(nodes);
    root["wires"] = std::move(wires);
    root["refs"] = std::move(refs);
    return root.dump();
}

}
