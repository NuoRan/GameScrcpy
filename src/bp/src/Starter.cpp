#include "gs/bp/Starter.h"

#include "gs/bp/Api.h"
#include "gs/bp/Nodes.h"

#include <algorithm>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

constexpr double kEventX = 40;
constexpr double kActionX = 300;
constexpr double kRowGap = 180;
constexpr std::string_view kEnglishDefaultLogicTitle = "%1 · Default logic";

std::string templateFilled(std::string_view pattern, std::string_view value)
{
    std::string made(pattern);
    if (const std::size_t at = made.find("%1"); at != std::string::npos) {
        made.replace(at, 2, value);
    }
    return made;
}

const ControlInfo* controlOf(const Context& environment, std::string_view id)
{
    for (const ControlInfo& control : environment.controls) {
        if (control.id == id) {
            return &control;
        }
    }
    return nullptr;
}

std::vector<std::string_view> preferredEvents(std::string_view shape)
{
    if (shape == "Wasd") {
        return {"onDirectionChange"};
    }
    if (shape == "Camera" || shape == "PadCamera") {
        return {"onTurnStart", "onTurnEnd"};
    }
    if (shape == "FreeLook") {
        return {"onStart", "onEnd"};
    }
    if (shape == "Skill") {
        return {"onAimStart", "onCast", "onCancel"};
    }
    if (shape == "Hold" || shape == "Turbo" || shape == "MultiPress") {
        return {"onPress", "onRelease"};
    }
    if (shape == "Tap" || shape == "LongPress" || shape == "Swipe") {
        return {"onPress"};
    }
    return {};
}

std::set<std::string, std::less<>> eventMembersOf(const Context& environment, std::string_view shape)
{
    std::set<std::string, std::less<>> names;
    if (environment.api == nullptr) {
        return names;
    }
    for (const ApiMember* member : environment.api->members(shape)) {
        if (member != nullptr && isEventMember(*environment.api, *member)) {
            names.insert(member->name);
        }
    }
    return names;
}

bool wantsPosition(std::string_view shape)
{
    return shape == "Tap" || shape == "Hold" || shape == "LongPress" || shape == "Turbo" || shape == "Swipe"
        || shape == "MultiPress";
}

Node makeNode(std::string id, std::string type, double x, double y)
{
    Node node;
    node.id = std::move(id);
    node.type = std::move(type);
    node.x = x;
    node.y = y;
    node.data = nlohmann::json::object();
    node.values = nlohmann::json::object();
    node.extra = nlohmann::json::object();
    return node;
}

void connect(Graph& graph, const std::string& from, const std::string& to)
{
    Wire wire;
    wire.from = PinRef{.node = from, .pin = "then"};
    wire.to = PinRef{.node = to, .pin = "exec"};
    wire.extra = nlohmann::json::object();
    graph.wires.push_back(std::move(wire));
}

}

std::vector<std::string> controlEventsOf(const Context& environment, std::string_view shape)
{
    if (shape.empty() || environment.api == nullptr) {
        return {};
    }
    const std::set<std::string, std::less<>> known = eventMembersOf(environment, shape);
    std::vector<std::string> chosen;
    for (const std::string_view name : preferredEvents(shape)) {
        if (known.contains(name) && std::ranges::find(chosen, name) == chosen.end()) {
            chosen.emplace_back(name);
        }
    }
    return chosen;
}

Asset controlStarter(const Context& environment, std::string_view control)
{
    Asset asset;
    asset.kind = AssetKind::Control;
    asset.control = std::string(control);
    if (control.empty()) {
        return asset;
    }
    const ControlInfo* info = controlOf(environment, control);
    if (info == nullptr) {
        return asset;
    }
    const std::vector<std::string> events = controlEventsOf(environment, info->type);
    Graph canvas;
    canvas.id = "g1";
    canvas.kind = GraphKind::Event;
    Comment box;
    box.id = "c1";
    box.x = 12;
    box.y = 12;
    box.width = 520;
    box.height = events.empty() ? 96 : 56 + kRowGap * static_cast<double>(events.size() - 1);
    const std::string displayName = info->name.empty() ? info->id : info->name;
    box.title = templateFilled(kEnglishDefaultLogicTitle, displayName);
    box.color = "neutral";
    box.extra = nlohmann::json::object();
    box.extra["titleKey"] = "starter:defaultLogicTitle";
    box.extra["titleName"] = displayName;
    canvas.comments.push_back(std::move(box));
    for (std::size_t index = 0; index < events.size(); ++index) {
        const std::string eventId = "n" + std::to_string(index * 2 + 1);
        const std::string actionId = "n" + std::to_string(index * 2 + 2);
        const double y = 60 + kRowGap * static_cast<double>(index);
        Node event = makeNode(eventId, "event.control", kEventX, y);
        event.data["control"] = std::string(control);
        event.data["event"] = events[index];
        canvas.nodes.push_back(std::move(event));
        Node action = makeNode(actionId, "default.action", kActionX, y);
        canvas.nodes.push_back(std::move(action));
        connect(canvas, eventId, actionId);
    }
    if (wantsPosition(info->type)) {
        Node place = makeNode("np", "get.control", kActionX + 260, 60);
        place.data["control"] = std::string(control);
        place.data["member"] = "position";
        canvas.nodes.push_back(std::move(place));
    }
    asset.graphs.push_back(std::move(canvas));
    return asset;
}

namespace {

bool sameNodeData(const Node& left, const Node& right, std::string_view control)
{
    if (left.type != "event.control" && left.type != "get.control") {
        return left.data.dump() == right.data.dump();
    }
    if (!left.data.is_object() || left.data.contains("control")) {
        return left.data.dump() == right.data.dump();
    }
    nlohmann::json filled = left.data;
    filled["control"] = std::string(control);
    return filled.dump() == right.data.dump();
}

}

bool isControlStarter(const Asset& asset, const Context& environment)
{
    if (asset.kind != AssetKind::Control || asset.scope != Scope::Local || !asset.variables.empty()
        || !asset.structs.empty() || !asset.enums.empty() || !asset.dispatchers.empty()
        || !asset.interfaces.empty() || asset.graphs.size() != 1) {
        return false;
    }
    const std::string control = asset.control.empty() ? environment.ownControl : asset.control;
    if (control.empty()) {
        return false;
    }
    const Asset wanted = controlStarter(environment, control);
    if (wanted.graphs.empty()) {
        return false;
    }
    const Graph& mine = asset.graphs.front();
    const Graph& theirs = wanted.graphs.front();
    if (mine.kind != theirs.kind || mine.name != theirs.name || mine.nodes.size() != theirs.nodes.size()
        || mine.wires.size() != theirs.wires.size() || mine.comments.size() != theirs.comments.size()
        || !mine.locals.empty() || !mine.inputs.empty() || !mine.outputs.empty()) {
        return false;
    }
    for (std::size_t index = 0; index < mine.nodes.size(); ++index) {
        const Node& left = mine.nodes[index];
        const Node& right = theirs.nodes[index];
        if (left.id != right.id || left.type != right.type || left.x != right.x || left.y != right.y
            || !sameNodeData(left, right, control) || left.values.dump() != right.values.dump()) {
            return false;
        }
    }
    for (std::size_t index = 0; index < mine.wires.size(); ++index) {
        const Wire& left = mine.wires[index];
        const Wire& right = theirs.wires[index];
        if (left.from.node != right.from.node || left.from.pin != right.from.pin || left.to.node != right.to.node
            || left.to.pin != right.to.pin) {
            return false;
        }
    }
    for (std::size_t index = 0; index < mine.comments.size(); ++index) {
        const Comment& left = mine.comments[index];
        const Comment& right = theirs.comments[index];
        if (left.id != right.id || left.x != right.x || left.y != right.y || left.width != right.width
            || left.height != right.height || left.title != right.title) {
            return false;
        }
    }
    return true;
}

}
