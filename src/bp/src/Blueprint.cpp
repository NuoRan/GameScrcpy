#include "gs/bp/Blueprint.h"

#include "gs/bp/References.h"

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

std::vector<std::string> controlEvents(std::string_view type)
{
    if (type == "Tap" || type == "LongPress" || type == "Swipe") {
        return {"onPress"};
    }
    if (type == "Hold" || type == "Turbo" || type == "MultiPress") {
        return {"onPress", "onRelease"};
    }
    return {};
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

}

Blueprint::Blueprint(std::shared_ptr<const Asset> asset, std::shared_ptr<const Context> context, Sizes sizes)
    : m_asset(asset != nullptr ? std::move(asset) : std::make_shared<const Asset>()),
      m_context(context != nullptr ? std::move(context) : std::make_shared<const Context>()),
      m_sizes(std::move(sizes))
{
    const bool heals = !m_asset->interfaces.empty() || std::ranges::any_of(m_asset->graphs, [](const Graph& graph) {
        return !graph.interfaceName.empty();
    });
    if (heals) {
        m_asset = std::make_shared<const Asset>(syncInterfaces(*m_asset, *m_context, &m_interfaceProblems));
    }
    if (!m_context->codeMethods.empty()) {
        m_asset = std::make_shared<const Asset>(syncCodeOverrides(*m_asset, *m_context, &m_interfaceProblems));
    }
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
        std::string type;
        for (const ControlInfo& control : environment.controls) {
            if (!environment.ownControl.empty() && control.id == environment.ownControl) {
                type = control.type;
            }
        }
        const std::vector<std::string> events = controlEvents(type);
        for (std::size_t index = 0; index < events.size(); ++index) {
            const std::string eventId = "n" + std::to_string(index * 2 + 1);
            const std::string actionId = "n" + std::to_string(index * 2 + 2);
            const double y = 60 + static_cast<double>(index) * 180;
            pushNode(canvas, eventId.c_str(), "event.control", 40, y);
            Node& event = canvas.nodes.back();
            event.data = nlohmann::json::object();
            event.data["event"] = events[index];
            pushNode(canvas, actionId.c_str(), "default.action", 300, y);
            pushWire(canvas, eventId.c_str(), "then", actionId.c_str(), "exec");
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
    }
    return *m_diagnostics;
}

bool Blueprint::hasPage(std::string_view page) const
{
    return findGraph(asset(), page) != nullptr;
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

std::string Blueprint::open(std::string_view node) const
{
    const Node* found = findNode(asset(), node);
    if (found == nullptr) {
        return {};
    }
    if (found->type == "call.function") {
        return dataText(*found, "function");
    }
    if (found->type == "flow.machine") {
        return dataText(*found, "machine");
    }
    if (found->type == "machine.state") {
        return dataText(*found, "state");
    }
    if (found->type == "graph.collapsed") {
        return dataText(*found, "graph");
    }
    if (found->type == "call.macro") {
        if (!dataText(*found, "file").empty()) {
            return {};
        }
        return dataText(*found, "macro");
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
