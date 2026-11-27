#include "gs/bp/Blueprint.h"

#include "gs/bp/Api.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/RuleText.h"
#include "gs/bp/Rules.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

using Ordered = nlohmann::ordered_json;

namespace {

constexpr std::string_view kDot = " \xC2\xB7 ";

constexpr std::string_view kHiddenMembers[] = {"setup",  "event",  "finger", "bind", "props",
                                               "inputs", "hint",   "id",     "name", "type"};

std::string fill(std::string text, std::string_view first, std::string_view second)
{
    if (const std::size_t at = text.find("%1"); at != std::string::npos) {
        text.replace(at, 2, first);
    }
    if (const std::size_t at = text.find("%2"); at != std::string::npos) {
        text.replace(at, 2, second);
    }
    return text;
}

std::string knownLabel(const Context& context, std::string_view key)
{
    const Labels* labels = context.labels;
    if (labels == nullptr) {
        return {};
    }
    std::string text = labels->text(key);
    if (!text.empty() && text != key) {
        return text;
    }
    text = labels->english(key);
    if (!text.empty() && text != key) {
        return text;
    }
    return {};
}

std::string label(const Context& context, std::string_view key)
{
    std::string found = knownLabel(context, key);
    if (!found.empty()) {
        return found;
    }
    const std::size_t colon = key.find(':');
    return std::string(colon == std::string_view::npos ? key : key.substr(colon + 1));
}

std::string numberText(double value)
{
    if (!std::isfinite(value)) {
        return "0";
    }
    if (std::floor(value) == value && std::fabs(value) < 1e15) {
        return std::to_string(static_cast<long long>(value));
    }
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.6g", value);
    std::string text = buffer;
    if (text.find('e') == std::string::npos && text.find('.') != std::string::npos) {
        while (!text.empty() && text.back() == '0') {
            text.pop_back();
        }
        if (!text.empty() && text.back() == '.') {
            text.pop_back();
        }
    }
    return text;
}

std::string percentText(double ratio)
{
    return numberText(std::round(ratio * 1000.0) / 10.0) + "%";
}

std::string lower(std::string_view text)
{
    std::string made(text);
    for (char& each : made) {
        each = static_cast<char>(std::tolower(static_cast<unsigned char>(each)));
    }
    return made;
}

std::string canvasType(std::string_view type)
{
    if (type == "exec") {
        return "exec";
    }
    const std::optional<Type> parsed = parseType(type);
    if (!parsed) {
        return "any";
    }
    if (isContainer(*parsed)) {
        return "list";
    }
    switch (parsed->base) {
    case Base::Bool:
        return "bool";
    case Base::Int:
    case Base::Float:
        return "number";
    case Base::Text:
        return "text";
    case Base::Point:
        return "point";
    case Base::Region:
        return "region";
    case Base::Image:
        return "image";
    case Base::Color:
        return "color";
    case Base::Key:
        return "key";
    case Base::Duration:
        return "duration";
    case Base::Component:
        return "component";
    case Base::Struct:
        return "struct";
    case Base::Enum:
        return "enum";
    case Base::Object:
        return "object";
    case Base::Any:
        break;
    }
    return "any";
}

std::string iconOfShape(std::string_view shape)
{
    if (shape == "Tap") {
        return "mouse-pointer-click";
    }
    if (shape == "Turbo") {
        return "zap";
    }
    if (shape == "Wasd" || shape == "PadStick" || shape == "RightWalk") {
        return "joystick-ring";
    }
    if (shape == "Camera" || shape == "PadCamera" || shape == "FreeLook") {
        return "crosshair";
    }
    if (shape == "Swipe") {
        return "swipe-path";
    }
    if (shape == "Skill") {
        return "target";
    }
    if (shape == "Dial") {
        return "dial-cells";
    }
    if (shape == "MultiPress") {
        return "multi-touch";
    }
    if (shape == "TempCursor") {
        return "cursor-arrow";
    }
    if (shape == "ActionWheel") {
        return "wheel-slices";
    }
    if (shape == "Pinch") {
        return "maximize-2";
    }
    return "pointer";
}

std::string stringMember(const nlohmann::json& object, std::string_view key)
{
    if (!object.is_object()) {
        return {};
    }
    const auto found = object.find(key);
    if (found == object.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

std::string choiceText(const std::vector<Choice>& choices, std::string_view value)
{
    for (const Choice& choice : choices) {
        if (choice.value == value) {
            return choice.text;
        }
    }
    return {};
}

std::string boolText(const Context& context, bool value)
{
    const std::string text = knownLabel(context, value ? "value:true" : "value:false");
    return text.empty() ? std::string(value ? "true" : "false") : text;
}

std::string secondsText(const Context& context, double milliseconds)
{
    std::string pattern = knownLabel(context, "unit:seconds");
    if (pattern.empty()) {
        pattern = "%1 s";
    }
    return fill(std::move(pattern), numberText(milliseconds / 1000.0), {});
}

std::string controlName(const Context& context, std::string_view id)
{
    for (const ControlInfo& control : context.controls) {
        if (control.id == id) {
            return control.name.empty() ? control.id : control.name;
        }
    }
    return std::string(id);
}

std::string regionText(double x, double y, double width, double height)
{
    return percentText(x) + ", " + percentText(y) + std::string(kDot) + percentText(width) + " \xC3\x97 "
        + percentText(height);
}

std::string literalShown(const Context& context, std::string_view type, const nlohmann::json& raw,
                         const std::vector<Choice>& choices)
{
    if (raw.is_null()) {
        return {};
    }
    if (raw.is_boolean()) {
        return boolText(context, raw.get<bool>());
    }
    if (raw.is_number()) {
        if (type == "duration") {
            return secondsText(context, raw.get<double>());
        }
        return numberText(raw.get<double>());
    }
    if (raw.is_string()) {
        const std::string text = raw.get<std::string>();
        const std::string choice = choiceText(choices, text);
        if (!choice.empty()) {
            return choice;
        }
        const std::optional<Type> parsed = parseType(type);
        if (parsed && parsed->container == Container::None) {
            if (parsed->base == Base::Key) {
                const std::string key = context.labels != nullptr ? context.labels->keyName(text) : std::string();
                return key.empty() ? text : key;
            }
            if (parsed->base == Base::Component) {
                return controlName(context, text);
            }
            if (parsed->base == Base::Image && text.starts_with("res/")) {
                return text.substr(4);
            }
        }
        return text;
    }
    if (raw.is_object()) {
        const std::string point = stringMember(raw, "point");
        if (!point.empty()) {
            return point;
        }
        const std::string region = stringMember(raw, "region");
        if (!region.empty()) {
            return region;
        }
        const bool hasX = raw.contains("x") && raw["x"].is_number();
        const bool hasY = raw.contains("y") && raw["y"].is_number();
        if (hasX && hasY) {
            const double x = raw["x"].get<double>();
            const double y = raw["y"].get<double>();
            const bool hasWidth = raw.contains("width") && raw["width"].is_number();
            const bool hasHeight = raw.contains("height") && raw["height"].is_number();
            if (hasWidth && hasHeight) {
                return regionText(x, y, raw["width"].get<double>(), raw["height"].get<double>());
            }
            return percentText(x) + ", " + percentText(y);
        }
    }
    return raw.dump();
}

std::string previewOf(const Context& context, const nlohmann::json& raw)
{
    if (!raw.is_string()) {
        return {};
    }
    std::string name = raw.get<std::string>();
    if (name.starts_with("res/")) {
        name = name.substr(4);
    }
    for (const ImageInfo& image : context.images) {
        if (image.name == name) {
            return image.preview;
        }
    }
    return {};
}

std::string pageKindOf(GraphKind kind)
{
    switch (kind) {
    case GraphKind::Event:
        return "events";
    case GraphKind::Function:
        return "function";
    case GraphKind::Machine:
        return "machine";
    case GraphKind::State:
        return "state";
    case GraphKind::Macro:
        return "macro";
    case GraphKind::Collapsed:
        return "collapsed";
    }
    return "events";
}

std::string graphTitle(const Context& context, const Graph& graph, int unnamed)
{
    if (!graph.name.empty()) {
        return graph.name;
    }
    std::string text;
    switch (graph.kind) {
    case GraphKind::Event:
        text = label(context, "page:events");
        break;
    case GraphKind::Function:
        text = label(context, "page:function");
        break;
    case GraphKind::Machine:
        text = label(context, "page:machine");
        break;
    case GraphKind::State:
        text = label(context, "page:state");
        break;
    case GraphKind::Macro:
        text = label(context, "page:macro");
        break;
    case GraphKind::Collapsed:
        text = label(context, "page:collapsed");
        break;
    }
    if (unnamed > 0) {
        text += " " + std::to_string(unnamed + 1);
    }
    return text;
}

std::string graphIcon(const Context& context, const Graph& graph)
{
    switch (graph.kind) {
    case GraphKind::Event: {
        for (const ControlInfo& control : context.controls) {
            if (control.id == context.ownControl) {
                return iconOfShape(control.type);
            }
        }
        return "workflow";
    }
    case GraphKind::Function:
        return graph.interfaceName.empty() ? "puzzle" : "plug";
    case GraphKind::Machine:
    case GraphKind::State:
        return "workflow";
    case GraphKind::Macro:
        return "layout-grid";
    case GraphKind::Collapsed:
        return "shade-tiles";
    }
    return "workflow";
}

std::string typeBadge(const Asset& asset, const Context& context, std::string_view type)
{
    const std::string title = typeTitle(asset, context, type);
    return title.empty() ? std::string(type) : title;
}

std::string iconOfType(std::string_view type)
{
    const std::optional<Type> parsed = parseType(type);
    if (!parsed) {
        return "sliders-horizontal";
    }
    if (isContainer(*parsed)) {
        return "layers";
    }
    switch (parsed->base) {
    case Base::Bool:
        return "power";
    case Base::Int:
    case Base::Float:
        return "gauge";
    case Base::Text:
        return "type";
    case Base::Point:
        return "pin";
    case Base::Region:
        return "square";
    case Base::Image:
        return "image";
    case Base::Color:
        return "palette";
    case Base::Key:
        return "keyboard";
    case Base::Duration:
        return "timer";
    case Base::Component:
        return "pointer";
    case Base::Struct:
    case Base::Enum:
        return "layers";
    case Base::Object:
        return "puzzle";
    case Base::Any:
        break;
    }
    return "sliders-horizontal";
}

std::string memberKindOf(const Api& api, const ApiMember& member)
{
    if (isEventMember(api, member)) {
        return "event";
    }
    if (!member.property) {
        return "function";
    }
    return member.readonly ? "state" : "property";
}

std::string titleOfGraph(const Asset& asset, const Context& context, const Graph& wanted)
{
    int unnamed = 0;
    for (const Graph& graph : asset.graphs) {
        const bool numbered = graph.kind == GraphKind::Event && graph.name.empty();
        const int ordinal = numbered ? unnamed : 0;
        if (&graph == &wanted) {
            return graphTitle(context, graph, ordinal);
        }
        if (numbered) {
            ++unnamed;
        }
    }
    return graphTitle(context, wanted, 0);
}

std::optional<PinRef> parsePinRef(std::string_view text)
{
    const std::size_t colon = text.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 >= text.size()) {
        return std::nullopt;
    }
    return PinRef{std::string(text.substr(0, colon)), std::string(text.substr(colon + 1))};
}

}

std::string wireKey(const Wire& wire)
{
    return wire.from.node + ":" + wire.from.pin + ">" + wire.to.node + ":" + wire.to.pin;
}

std::optional<PinRef> wireFrom(std::string_view key)
{
    const std::size_t arrow = key.find('>');
    if (arrow == std::string_view::npos) {
        return std::nullopt;
    }
    return parsePinRef(key.substr(0, arrow));
}

std::optional<PinRef> wireTo(std::string_view key)
{
    const std::size_t arrow = key.find('>');
    if (arrow == std::string_view::npos) {
        return std::nullopt;
    }
    return parsePinRef(key.substr(arrow + 1));
}

std::string literalText(const Context& context, std::string_view type, const nlohmann::json& raw,
                        const std::vector<Choice>& choices)
{
    return literalShown(context, type, raw, choices);
}

Ordered Blueprint::pages() const
{
    Ordered list = Ordered::array();
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    int unnamed = 0;
    for (const Graph& graph : asset.graphs) {
        if (graph.kind == GraphKind::State || graph.kind == GraphKind::Collapsed) {
            continue;
        }
        const bool numbered = graph.kind == GraphKind::Event && graph.name.empty();
        const int ordinal = numbered ? unnamed : 0;
        if (numbered) {
            ++unnamed;
        }
        list.push_back({{"key", graph.id},
                        {"title", graphTitle(context, graph, ordinal)},
                        {"icon", graphIcon(context, graph)},
                        {"kind", pageKindOf(graph.kind)}});
    }
    return list;
}

Ordered Blueprint::graph(std::string_view page, const ViewState& state) const
{
    Ordered missing{{"key", std::string(page)},
                    {"kind", ""},
                    {"title", std::string(page)},
                    {"readOnly", true},
                    {"nodes", Ordered::array()},
                    {"wires", Ordered::array()},
                    {"comments", Ordered::array()},
                    {"problem", ""},
                    {"problemLine", 0}};
    if (awaitsControl()) {
        missing["awaitingComponent"] = true;
    }
    const Graph* found = findGraph(*m_asset, page);
    if (found == nullptr) {
        return missing;
    }
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    const Graph& graph = *found;
    const Analysis analysis = analyse(asset, graph, context);
    const std::vector<Diagnostic>& problems = diagnostics();
    const MachineView* machine = nullptr;
    if (graph.kind == GraphKind::Machine) {
        if (const auto at = state.machines.find(graph.id); at != state.machines.end()) {
            machine = &at->second;
        }
    }

    std::map<std::string, NodeSpec, std::less<>> specs;
    for (const Node& node : graph.nodes) {
        specs.emplace(node.id, specOf(asset, graph, node, context));
    }

    std::set<std::string, std::less<>> fed;
    std::set<std::string, std::less<>> taken;
    for (const Wire& wire : graph.wires) {
        fed.insert(wire.to.node + "\n" + wire.to.pin);
        taken.insert(wire.from.node + "\n" + wire.from.pin);
    }

    const auto choicesJson = [](const std::vector<Choice>& choices) {
        Ordered list = Ordered::array();
        for (const Choice& choice : choices) {
            list.push_back({{"value", choice.value}, {"text", choice.text}});
        }
        return list;
    };
    const auto problemOf = [&problems, &context](std::string_view id) -> std::string {
        for (const Diagnostic& each : problems) {
            if (each.severity == Severity::Error && each.node == id) {
                return ruleText(context.labels, each.code, each.args);
            }
        }
        return {};
    };
    const auto pinned = [&](const Node& node, const PinSpec& pin, bool isInput) -> Ordered {
        nlohmann::json raw;
        if (isInput && !pin.exec) {
            bool given = false;
            if (node.values.is_object()) {
                const auto at = node.values.find(pin.id);
                if (at != node.values.end()) {
                    raw = *at;
                    given = true;
                }
            }
            if (!given && !pin.optional) {
                raw = pin.defaultValue;
                if (raw.is_null() && !pin.type.empty()) {
                    raw = defaultValue(asset, pin.type, &context);
                }
            }
        }
        std::string shown = literalText(context, pin.type, raw, pin.choices);
        if (const auto at = state.pinValues.find(node.id + "." + pin.id); at != state.pinValues.end()) {
            shown = at->second;
        }
        Ordered entry{{"name", pin.id},
                      {"label", pin.label},
                      {"type", pin.exec ? std::string("exec") : canvasType(pin.type)},
                      {"connected", isInput ? fed.contains(node.id + "\n" + pin.id) : taken.contains(node.id + "\n" + pin.id)},
                      {"optional", pin.optional},
                      {"alwaysShown", pin.alwaysShown},
                      {"value", shown},
                      {"editor", pin.editor},
                      {"raw", raw},
                      {"choices", choicesJson(pin.choices)},
                      {"preview", previewOf(context, raw)}};
        if (pin.min) {
            entry["min"] = *pin.min;
        }
        if (pin.max) {
            entry["max"] = *pin.max;
        }
        if (pin.step) {
            entry["step"] = *pin.step;
        }
        if (pin.unit.empty()) {
            entry["unit"] = pin.unit;
        }
        return entry;
    };

    Ordered nodes = Ordered::array();
    for (const Node& node : graph.nodes) {
        const NodeSpec& spec = specs.at(node.id);
        const bool hidesUnconnected =
            (node.type == "struct.break" || node.type == "struct.setMembers" || node.type == "break.object")
            && node.data.is_object() && node.data.contains("hideUnconnected")
            && node.data["hideUnconnected"].is_boolean() && node.data["hideUnconnected"].get<bool>();
        Ordered inputs = Ordered::array();
        for (const PinSpec& pin : spec.inputs) {
            if (hidesUnconnected && !pin.exec && !fed.contains(node.id + "\n" + pin.id)) {
                continue;
            }
            inputs.push_back(pinned(node, pin, true));
        }
        Ordered outputs = Ordered::array();
        for (const PinSpec& pin : spec.outputs) {
            if (hidesUnconnected && !pin.exec && !taken.contains(node.id + "\n" + pin.id)) {
                continue;
            }
            outputs.push_back(pinned(node, pin, false));
        }
        std::string breakpoint;
        if (state.breakpoints.contains(node.id)) {
            breakpoint = "on";
        } else if (state.disabledBreakpoints.contains(node.id)) {
            breakpoint = "off";
        }
        bool start = false;
        if (node.data.is_object()) {
            const auto at = node.data.find("start");
            if (at != node.data.end() && at->is_boolean()) {
                start = at->get<bool>();
            }
        }
        const std::string stateId = stringMember(node.data, "state");
        const bool active = machine != nullptr && !stateId.empty() && machine->state == stateId;
        const bool visited = machine != nullptr && !stateId.empty() && machine->visited.contains(stateId);
        nodes.push_back({{"key", node.id},
                         {"kind", nodeKindOf(spec, node.type)},
                         {"type", node.type},
                         {"tone", toneName(spec.tone)},
                         {"icon", spec.icon},
                         {"title", spec.title},
                         {"badge", spec.badge},
                         {"subtitle", spec.subtitle},
                         {"note", node.comment},
                         {"x", node.x},
                         {"y", node.y},
                         {"inputs", std::move(inputs)},
                         {"outputs", std::move(outputs)},
                         {"breakpoint", breakpoint},
                         {"breakpointReason", ""},
                         {"problem", problemOf(node.id)},
                         {"fix", ""},
                         {"fixControl", ""},
                         {"start", start},
                         {"active", active},
                         {"activeSince", active ? machine->since : 0.0},
                         {"visited", visited},
                         {"latent", spec.latent},
                         {"pure", spec.pure},
                         {"fixed", spec.fixed},
                         {"deprecated", spec.deprecated},
                         {"deprecatedNote", spec.deprecatedNote},
                         {"ghost", isGhost(node)}});
    }

    Ordered wires = Ordered::array();
    for (const Wire& wire : graph.wires) {
        std::string type;
        if (graph.kind == GraphKind::Machine && wire.from.pin == "out" && wire.to.pin == "in") {
            type = "transition";
        } else {
            const auto at = specs.find(wire.from.node);
            const PinSpec* pin = at == specs.end() ? nullptr : outputPin(at->second, wire.from.pin);
            const Node* source = findNode(graph, wire.from.node);
            if (pin == nullptr || source == nullptr) {
                type = "any";
            } else if (pin->exec) {
                type = "exec";
            } else {
                type = canvasType(resolvedType(asset, graph, *source, wire.from.pin, context));
            }
        }
        const auto key = wireKey(wire);
        wires.push_back({{"key", key},
                         {"from", wire.from.node},
                         {"fromPin", wire.from.pin},
                         {"to", wire.to.node},
                         {"toPin", wire.to.pin},
                         {"type", type},
                         {"label", wire.label},
                         {"active", machine != nullptr && machine->wire == key},
                         {"walked", machine != nullptr && machine->walked.contains(key)},
                         {"dashed", false}});
    }

    std::string commentTitleOf(const Comment& box, const Context& context)
    {
        if (box.extra.is_object()) {
            const std::string titleKey = stringMember(box.extra, "titleKey");
            const std::string titleName = stringMember(box.extra, "titleName");
            if (!titleKey.empty() && !titleName.empty()) {
                const std::string pattern = knownLabel(context, titleKey);
                if (!pattern.empty()) {
                    return fill(pattern, titleName, {});
                }
            }
        }
        return box.title;
    }

    Ordered comments = Ordered::array();
    for (const Comment& box : graph.comments) {
        comments.push_back({{"key", box.id},
                            {"x", box.x},
                            {"y", box.y},
                            {"width", box.width},
                            {"height", box.height},
                            {"title", commentTitleOf(box, context)},
                            {"color", box.color}});
    }

    Ordered made{{"key", graph.id},
                 {"kind", pageKindOf(graph.kind)},
                 {"title", titleOfGraph(asset, context, graph)},
                 {"readOnly", context.readOnly},
                 {"nodes", std::move(nodes)},
                 {"wires", std::move(wires)},
                 {"comments", std::move(comments)},
                 {"problem", ""},
                 {"problemLine", 0}};
    if (awaitsControl()) {
        made["awaitingComponent"] = true;
    }
    if (state.view) {
        made["view"] = *state.view;
    }
    return made;
}

Ordered Blueprint::crumbs(std::string_view page) const
{
    Ordered list = Ordered::array();
    const Graph* found = findGraph(*m_asset, page);
    if (found == nullptr) {
        return list;
    }
    if (found->kind == GraphKind::State && !found->machine.empty()) {
        if (const Graph* machine = findGraph(*m_asset, found->machine)) {
            list.push_back({{"key", machine->id}, {"title", titleOfGraph(*m_asset, *m_context, *machine)}});
        }
    }
    if (found->kind == GraphKind::Collapsed) {
        std::vector<const Graph*> chain;
        const Graph* current = found;
        for (int guard = 0; guard < 32 && current->kind == GraphKind::Collapsed && !current->owner.empty(); ++guard) {
            const Graph* parent = nullptr;
            if (findNode(*m_asset, current->owner, &parent) == nullptr || parent == nullptr) {
                break;
            }
            chain.push_back(parent);
            current = parent;
        }
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            list.push_back({{"key", (*it)->id}, {"title", titleOfGraph(*m_asset, *m_context, **it)}});
        }
    }
    list.push_back({{"key", found->id}, {"title", titleOfGraph(*m_asset, *m_context, *found)}});
    return list;
}

Ordered Blueprint::sidebar(std::string_view page) const
{
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    const auto section = [](std::string key, std::string title, std::string action, std::string actionKind,
                            Ordered items) {
        const std::size_t count = items.size();
        return Ordered{{"key", std::move(key)},
                       {"title", std::move(title)},
                       {"count", std::to_string(count)},
                       {"addable", !action.empty()},
                       {"action", std::move(action)},
                       {"actionKind", std::move(actionKind)},
                       {"items", std::move(items)}};
    };
    const auto entry = [](std::string key, std::string icon, std::string title, std::string badge, std::string dot) {
        return Ordered{{"key", std::move(key)},
                       {"icon", std::move(icon)},
                       {"title", std::move(title)},
                       {"badge", std::move(badge)},
                       {"dot", std::move(dot)},
                       {"category", ""},
                       {"description", ""},
                       {"place", ""},
                       {"placeSet", ""},
                       {"members", Ordered::array()}};
    };
    const auto variableEntry = [&entry](std::string key, std::string icon, std::string title, std::string badge,
                                        std::string dot, std::string category, std::string description,
                                        std::string place, std::string setPlace) {
        Ordered item = entry(std::move(key), std::move(icon), std::move(title), std::move(badge), std::move(dot));
        item["category"] = std::move(category);
        item["description"] = std::move(description);
        item["place"] = std::move(place);
        item["placeSet"] = std::move(setPlace);
        return item;
    };
    const auto hasFile = [&context](std::string_view path) {
        return std::ranges::find(context.files, path) != context.files.end();
    };

    std::vector<const Node*> events;
    std::set<std::string, std::less<>> globals;
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom") {
                events.push_back(&node);
            }
            if (node.type == "var.get" || node.type == "var.set") {
                const std::string name = stringMember(node.data, "globalVar");
                if (!name.empty()) {
                    globals.insert(name);
                }
            }
        }
    }

    Ordered sections = Ordered::array();

    Ordered graphs = Ordered::array();
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event && graph.kind != GraphKind::Machine) {
            continue;
        }
        Ordered item = entry(graph.id, graphIcon(context, graph), titleOfGraph(asset, context, graph), "", "");
        item["kind"] = pageKindOf(graph.kind);
        graphs.push_back(std::move(item));
    }
    sections.push_back(section("graphs", label(context, "section:graphs"), "addType", "graph", std::move(graphs)));

    Ordered functions = Ordered::array();
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Function) {
            continue;
        }
        Ordered item = entry(graph.id, "puzzle", titleOfGraph(asset, context, graph), "", "");
        item["place"] = "call.function:" + graph.id;
        item["kind"] = "function";
        functions.push_back(std::move(item));
    }
    if (asset.kind == AssetKind::Component) {
        for (const CodeMethod& method : context.codeMethods) {
            if (method.returnType.empty()) {
                continue;
            }
            const bool exists = std::ranges::any_of(asset.graphs, [&method](const Graph& graph) {
                return graph.kind == GraphKind::Function
                    && (graph.name == method.name || codeOverrideOf(graph) == method.name);
            });
            if (exists) {
                continue;
            }
            Ordered item = entry("override:" + method.name, "puzzle", method.name, label(context, "badge:override"), "");
            item["kind"] = "function";
            item["place"] = "override:" + method.name;
            functions.push_back(std::move(item));
        }
    }
    if (asset.kind == AssetKind::Control || asset.kind == AssetKind::Component) {
        Ordered interfaces = Ordered::array();
        for (const std::string& name : asset.interfaces) {
            const InterfaceInfo* info = findInterface(context, name);
            const std::string badge =
                info == nullptr ? label(context, "badge:interfaceMissing") : label(context, "badge:interface");
            Ordered item = entry("interface:" + name, "plug", name, badge, "");
            item["kind"] = "interface";
            item["file"] = info == nullptr ? std::string() : info->file;
            if (info != nullptr && !info->functions.empty()) {
                item["place"] = "call.interface:" + name + ":" + info->functions.front().name;
            }
            for (const Graph& graph : asset.graphs) {
                if (graph.kind != GraphKind::Function || graph.interfaceName != name || graph.name.empty()) {
                    continue;
                }
                item["members"].push_back({{"key", graph.id},
                                           {"title", graph.name},
                                           {"kind", "function"},
                                           {"badge", ""},
                                           {"place", ""},
                                           {"placeSet", ""}});
            }
            interfaces.push_back(std::move(item));
        }
        sections.push_back(
            section("interfaces", label(context, "section:interfaces"), "addInterface", "", std::move(interfaces)));
    }
    sections.push_back(
        section("functions", label(context, "section:functions"), "addType", "function", std::move(functions)));

    Ordered macros = Ordered::array();
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Macro) {
            continue;
        }
        Ordered item = entry("macro:" + graph.id, "layout-grid", titleOfGraph(asset, context, graph), "", "");
        item["place"] = "call.macro:" + graph.id;
        item["kind"] = "macro";
        macros.push_back(std::move(item));
    }
    for (const Macro& macro : context.macros) {
        Ordered item = entry("libmacro:" + macro.file + ":" + macro.graph.id, "layout-grid",
                             macro.graph.name.empty() ? macro.graph.id : macro.graph.name,
                             label(context, "badge:library"), "");
        item["place"] = "call.macro:" + macro.file + ":" + macro.graph.id;
        item["kind"] = "macro";
        item["file"] = macro.file;
        macros.push_back(std::move(item));
    }
    sections.push_back(section("macros", label(context, "section:macros"), "addType", "macro", std::move(macros)));

    Ordered vars = Ordered::array();
    for (const Variable& variable : asset.variables) {
        vars.push_back(variableEntry("variable:" + variable.id, iconOfType(variable.type), variable.name,
                                     typeBadge(asset, context, variable.type), "variable", variable.category,
                                     variable.description, "var.get:" + variable.id, "var.set:" + variable.id));
    }
    if (const Graph* current = findGraph(asset, page); current != nullptr && current->kind == GraphKind::Function) {
        for (const Variable& local : current->locals) {
            vars.push_back(variableEntry("local:" + local.id, iconOfType(local.type), local.name,
                                         typeBadge(asset, context, local.type), "local", local.category,
                                         local.description, "var.get:" + local.id, "var.set:" + local.id));
        }
    }
    for (const ProfileVariable& variable : context.vars) {
        const std::string badge = knownLabel(context, "variable:type:" + variable.kind);
        vars.push_back(variableEntry("var:" + variable.id, "sliders-horizontal",
                                     variable.name.empty() ? variable.id : variable.name,
                                     badge.empty() ? variable.kind : badge, "var", "", "",
                                     "var.get:vars." + variable.id, "var.set:vars." + variable.id));
    }
    for (const std::string& name : globals) {
        const std::string bare = name.starts_with("globals.") ? name.substr(8) : name;
        vars.push_back(variableEntry("global:" + bare, "layers", bare, label(context, "badge:global"), "global", "",
                                     "", "var.get:globals." + bare, "var.set:globals." + bare));
    }
    sections.push_back(section("vars", label(context, "section:vars"), "newVariable", "", std::move(vars)));

    Ordered customEvents = Ordered::array();
    for (const Node* node : events) {
        std::string title = stringMember(node->data, "name");
        if (title.empty()) {
            title = label(context, "node:customEvent");
        }
        Ordered item = entry("event:" + node->id, "zap", title, "", "event");
        item["place"] = "call.event:" + node->id;
        item["kind"] = "event";
        if (node->data.is_object()) {
            const auto at = node->data.find("params");
            if (at != node->data.end() && at->is_array()) {
                for (const nlohmann::json& param : *at) {
                    if (!param.is_object()) {
                        continue;
                    }
                    const std::string name = stringMember(param, "name");
                    const std::string type = stringMember(param, "type");
                    item["members"].push_back({{"key", stringMember(param, "id")},
                                               {"title", name.empty() ? stringMember(param, "id") : name},
                                               {"kind", "field"},
                                               {"badge", typeBadge(asset, context, type)}});
                }
            }
        }
        customEvents.push_back(std::move(item));
    }
    if (asset.kind == AssetKind::Component) {
        for (const OverrideChoice& choice : overridableMembers(context)) {
            if (choice.returns) {
                continue;
            }
            const bool used = std::ranges::any_of(asset.graphs, [&choice](const Graph& graph) {
                return std::ranges::any_of(graph.nodes, [&choice](const Node& node) {
                    return node.type == "event.override" && stringMember(node.data, "event") == choice.name;
                });
            });
            if (used) {
                continue;
            }
            Ordered item =
                entry("override:" + choice.name, "pointer", choice.title, label(context, "badge:override"), "event");
            item["kind"] = "event";
            item["place"] = "event.override:" + choice.name;
            customEvents.push_back(std::move(item));
        }
    }
    sections.push_back(
        section("events", label(context, "section:events"), "addType", "event", std::move(customEvents)));

    Ordered dispatchers = Ordered::array();
    for (const Dispatcher& dispatcher : asset.dispatchers) {
        Ordered item = entry("dispatcher:" + dispatcher.id, "zap", dispatcher.name,
                             label(context, "badge:dispatcher"), "");
        item["place"] = "dispatcher.call:" + dispatcher.id;
        item["kind"] = "dispatcher";
        for (const Param& param : dispatcher.params) {
            item["members"].push_back({{"key", param.id},
                                       {"title", param.name.empty() ? param.id : param.name},
                                       {"kind", "field"},
                                       {"badge", typeBadge(asset, context, param.type)}});
        }
        dispatchers.push_back(std::move(item));
    }
    sections.push_back(
        section("dispatchers", label(context, "section:dispatchers"), "addType", "dispatcher", std::move(dispatchers)));

    Ordered structs = Ordered::array();
    for (const StructDef& definition : asset.structs) {
        Ordered item = entry("def:" + definition.name, "square", definition.name, label(context, "badge:struct"), "");
        item["kind"] = "struct";
        for (const Param& field : definition.fields) {
            item["members"].push_back({{"key", field.name},
                                       {"title", field.name},
                                       {"kind", "field"},
                                       {"badge", typeBadge(asset, context, field.type)}});
        }
        structs.push_back(std::move(item));
    }
    sections.push_back(section("structs", label(context, "section:structs"), "addType", "struct", std::move(structs)));

    Ordered enums = Ordered::array();
    for (const EnumDef& definition : asset.enums) {
        Ordered item = entry("def:" + definition.name, "layers", definition.name, label(context, "badge:enum"), "");
        item["kind"] = "enum";
        for (const std::string& option : definition.options) {
            item["members"].push_back(
                {{"key", "enum:" + definition.name + "." + option}, {"title", option}, {"kind", "option"}, {"badge", ""}});
        }
        enums.push_back(std::move(item));
    }
    sections.push_back(section("enums", label(context, "section:enums"), "addType", "enum", std::move(enums)));

    Ordered codeTypes = Ordered::array();
    for (const StructDef& definition : context.codeStructs) {
        Ordered item =
            entry("codeDef:struct:" + definition.id, "square", definition.name, label(context, "badge:struct"), "");
        item["kind"] = "struct";
        for (const Param& field : definition.fields) {
            item["members"].push_back({{"key", field.name},
                                       {"title", field.name},
                                       {"kind", "field"},
                                       {"badge", typeBadge(asset, context, field.type)}});
        }
        codeTypes.push_back(std::move(item));
    }
    for (const EnumDef& definition : context.codeEnums) {
        Ordered item =
            entry("codeDef:enum:" + definition.id, "layers", definition.name, label(context, "badge:enum"), "");
        item["kind"] = "enum";
        for (const std::string& option : definition.options) {
            item["members"].push_back({{"key", "enum:" + definition.id + "." + option}, {"title", option},
                                       {"kind", "option"}, {"badge", ""}});
        }
        codeTypes.push_back(std::move(item));
    }
    if (!codeTypes.empty()) {
        sections.push_back(section("codeTypes", label(context, "section:codeTypes"), "", "", std::move(codeTypes)));
    }

    if (!context.controls.empty()) {
        Ordered controls = Ordered::array();
        for (const ControlInfo& control : context.controls) {
            const std::string badge = knownLabel(context, "type:" + control.type);
            Ordered item = entry("control:" + control.id, iconOfShape(control.type),
                                 control.name.empty() ? control.id : control.name, badge.empty() ? control.type : badge, "");
            item["kind"] = "control";
            item["file"] = "controls/" + control.id + ".gsbp";
            item["blueprint"] = hasFile("controls/" + control.id + ".gsbp");
            item["code"] = hasFile("controls/" + control.id + ".ts");
            if (context.api != nullptr) {
                const std::string shape =
                    context.api->interfaces.contains(control.type) ? control.type : std::string("Component");
                for (const ApiMember* member : context.api->members(shape)) {
                    if (member == nullptr) {
                        continue;
                    }
                    if (std::ranges::find(kHiddenMembers, member->name) != std::end(kHiddenMembers)) {
                        continue;
                    }
                    const std::string kind = memberKindOf(*context.api, *member);
                    std::string title = knownLabel(context, member->label);
                    if (title.empty()) {
                        title = member->name;
                    }
                    const std::string memberBadge = knownLabel(context, "members:" + kind);
                    Ordered each{{"key", member->name},
                                 {"title", title},
                                 {"kind", kind},
                                 {"badge", memberBadge.empty() ? kind : memberBadge},
                                 {"place", ""},
                                 {"placeSet", ""}};
                    if (kind == "event") {
                        each["place"] = "event.control:" + control.id + ":" + member->name;
                    } else if (kind == "function") {
                        each["place"] = "call.control:" + control.id + ":" + member->name;
                    } else {
                        each["place"] = "get.control:" + control.id + ":" + member->name;
                        each["placeSet"] = "set.control:" + control.id + ":" + member->name;
                    }
                    item["members"].push_back(std::move(each));
                }
            }
            controls.push_back(std::move(item));
        }
        sections.push_back(section("controls", label(context, "section:controls"), "", "", std::move(controls)));
    }

    Ordered code = Ordered::array();
    for (const std::string& path : context.files) {
        if (!path.ends_with(".ts") && !path.ends_with(".js")) {
            continue;
        }
        if (path.ends_with(".d.ts")) {
            continue;
        }
        const std::size_t slash = path.find_last_of('/');
        const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        Ordered item = entry("file:" + path, path == kCodeLibrary ? "layers" : "code-xml", name, "", "");
        item["kind"] = "code";
        item["file"] = path;
        code.push_back(std::move(item));
    }
    sections.push_back(section("code", label(context, "section:code"), "", "", std::move(code)));

    return sections;
}

Ordered Blueprint::catalog(std::string_view page, std::string_view node, std::string_view pin,
                           std::string_view query, const DocLookup& doc) const
{
    Ordered list = Ordered::array();
    const Graph* found = findGraph(*m_asset, page);
    if (found == nullptr) {
        return list;
    }
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    for (const CatalogEntry& item : gs::bp::catalog(asset, *found, context, node, pin, query, doc)) {
        if (asset.kind == AssetKind::Interface && item.node.type != "function.return") {
            continue;
        }
        std::string group = item.groupTitle;
        if (group.empty()) {
            const std::string known = knownLabel(context, "group:" + item.group);
            group = known.empty() ? item.group : known;
        }
        Ordered inputs = Ordered::array();
        for (const HintPin& hint : item.inputs) {
            inputs.push_back({{"name", hint.name}, {"type", hint.type}, {"typeName", hint.typeName},
                              {"exec", hint.exec}});
        }
        Ordered outputs = Ordered::array();
        for (const HintPin& hint : item.outputs) {
            outputs.push_back({{"name", hint.name}, {"type", hint.type}, {"typeName", hint.typeName},
                               {"exec", hint.exec}});
        }
        list.push_back({{"id", item.id},
                        {"title", item.title},
                        {"english", ""},
                        {"subtitle", ""},
                        {"group", group},
                        {"groupTitle", item.groupTitle},
                        {"icon", item.icon},
                        {"tone", toneName(item.tone)},
                        {"keywords", ""},
                        {"control", item.controlTitle},
                        {"controlTitle", item.controlTitle},
                        {"api", item.api},
                        {"latent", item.latent},
                        {"deprecated", item.deprecated},
                        {"pin", item.pin},
                        {"description", item.description},
                        {"kind", item.kind},
                        {"inputs", std::move(inputs)},
                        {"outputs", std::move(outputs)}});
    }
    return list;
}

Ordered Blueprint::results() const
{
    Ordered list = Ordered::array();
    for (const Diagnostic& each : diagnostics()) {
        std::string detail;
        for (const std::string* part : {&each.code, &each.graph, &each.node, &each.pin}) {
            if (!part->empty()) {
                detail += (detail.empty() ? "" : " · ") + *part;
            }
        }
        list.push_back({{"severity", each.severity == Severity::Error ? std::string("error") : std::string("warning")},
                        {"code", each.code},
                        {"page", each.graph},
                        {"pageTitle", each.pageTitle},
                        {"node", each.node},
                        {"pin", each.pin},
                        {"title", each.title},
                        {"detail", detail},
                        {"text", ruleText(m_context->labels, each.code, each.args)},
                        {"arguments", each.args}});
    }
    return list;
}

Ordered Blueprint::find(std::string_view query) const
{
    Ordered list = Ordered::array();
    const std::string needle = lower(query);
    if (needle.empty()) {
        return list;
    }
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    std::set<std::string, std::less<>> seen;
    const auto hits = [&needle](std::string_view text) {
        return !text.empty() && lower(text).find(needle) != std::string::npos;
    };
    const auto add = [&](const Graph& graph, std::string_view node, std::string title, std::string text) {
        const std::string id(graph.id + "\n" + std::string(node));
        if (text.empty() || !hits(text) || !seen.insert(id).second) {
            return;
        }
        list.push_back({{"page", graph.id}, {"node", std::string(node)}, {"title", std::move(title)},
                        {"text", std::move(text)}});
    };
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            const NodeSpec spec = specOf(asset, graph, node, context);
            add(graph, node.id, spec.title, spec.title);
            add(graph, node.id, spec.title, node.comment);
            for (const PinSpec& pin : spec.inputs) {
                if (pin.exec) {
                    continue;
                }
                nlohmann::json raw;
                bool given = false;
                if (node.values.is_object()) {
                    const auto at = node.values.find(pin.id);
                    if (at != node.values.end()) {
                        raw = *at;
                        given = true;
                    }
                }
                if (!given && !pin.optional) {
                    raw = pin.defaultValue;
                    if (raw.is_null() && !pin.type.empty()) {
                        raw = defaultValue(asset, pin.type, &context);
                    }
                }
                add(graph, node.id, spec.title, literalText(context, pin.type, raw, pin.choices));
            }
            const std::string variable = stringMember(node.data, "variable");
            if (!variable.empty()) {
                if (const Variable* found = findVariable(asset, variable)) {
                    add(graph, node.id, spec.title, found->name);
                }
            }
            const std::string profile = stringMember(node.data, "profileVar");
            if (!profile.empty()) {
                const std::string id = profile.starts_with("vars.") ? profile.substr(5) : profile;
                for (const ProfileVariable& each : context.vars) {
                    if (each.id == id) {
                        add(graph, node.id, spec.title, each.name.empty() ? each.id : each.name);
                    }
                }
            }
            add(graph, node.id, spec.title, stringMember(node.data, "globalVar"));
            const std::string function = stringMember(node.data, "function");
            if (!function.empty()) {
                if (const Graph* target = findGraph(asset, function)) {
                    add(graph, node.id, spec.title, target->name);
                }
            }
            if (node.type == "call.macro") {
                const std::string macroId = stringMember(node.data, "macro");
                if (const Graph* target = macroId.empty() ? nullptr : findGraph(asset, macroId)) {
                    add(graph, node.id, spec.title, target->name);
                }
            }
            if (node.type == "graph.collapsed") {
                const std::string nested = stringMember(node.data, "graph");
                if (const Graph* target = nested.empty() ? nullptr : findGraph(asset, nested)) {
                    add(graph, node.id, spec.title, target->name);
                }
            }
            const std::string event = stringMember(node.data, "event");
            if (node.type == "call.event" && !event.empty()) {
                std::string name = event;
                if (const Node* target = findNode(asset, event)) {
                    const std::string custom = stringMember(target->data, "name");
                    if (!custom.empty()) {
                        name = custom;
                    }
                }
                add(graph, node.id, spec.title, name);
            }
            const std::string dispatcher = stringMember(node.data, "dispatcher");
            if (!dispatcher.empty()) {
                if (const Dispatcher* target = findDispatcher(asset, dispatcher)) {
                    add(graph, node.id, spec.title, target->name);
                }
            }
            const std::string control = stringMember(node.data, "control");
            if (!control.empty()) {
                add(graph, node.id, spec.title, controlName(context, control));
            }
            const std::string key = stringMember(node.data, "key");
            if (!key.empty() && context.labels != nullptr) {
                add(graph, node.id, spec.title, context.labels->keyName(key));
            }
            const std::string custom = stringMember(node.data, "name");
            if (node.type == "event.custom" && !custom.empty()) {
                add(graph, node.id, spec.title, custom);
            }
        }
        for (const Comment& box : graph.comments) {
            add(graph, box.id, label(context, "node:comment"), box.title);
        }
    }
    return list;
}

}
