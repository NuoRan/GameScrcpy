#include "gs/bp/Nodes.h"

#include "Families.h"
#include "TimelineShared.h"

#include "gs/bp/Api.h"
#include "gs/bp/Asset.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

constexpr std::string_view kGroups[] = {"events",   "task",       "components", "touch",      "vision",   "flow",
                                        "wait",     "timers",     "vars",       "types",      "objects",  "device",
                                        "ui",       "mapping",    "math",       "points",     "time",     "text",
                                        "list",     "dict",       "set",        "log",        "functions", "macros",
                                        "interfaces", "extensions", "other"};

std::size_t groupIndex(std::string_view group)
{
    for (std::size_t index = 0; index < std::size(kGroups); ++index) {
        if (kGroups[index] == group) {
            return index;
        }
    }
    return std::size(kGroups);
}

std::string groupOf(std::string_view owner, std::string_view name)
{
    if (owner.starts_with("ext.") || owner.starts_with("ext[")) {
        return "extensions";
    }
    if (owner == "touch") {
        return "touch";
    }
    if (owner == "vision" || owner == "res") {
        return "vision";
    }
    if (owner == "device" || owner == "input") {
        return "device";
    }
    if (owner == "ui" || owner == "hints") {
        return "ui";
    }
    if (owner == "mapping" || owner == "profile") {
        return "mapping";
    }
    if (owner == "math") {
        return "math";
    }
    if (owner == "text" || owner == "list" || owner == "dict" || owner == "set") {
        return std::string(owner);
    }
    if (owner == "log") {
        return "log";
    }
    if (owner == "store") {
        return "vars";
    }
    if (owner.empty()) {
        if (name == "sleep" || name == "nextFrame" || name == "waitUntil" || name == "withTimeout" || name == "retry") {
            return "wait";
        }
        if (name == "every" || name == "after") {
            return "events";
        }
        if (name == "point") {
            return "math";
        }
        return "flow";
    }
    return "other";
}

std::string lower(std::string_view text)
{
    std::string made(text);
    for (char& c : made) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return made;
}

bool skippedMember(std::string_view name)
{
    static constexpr std::string_view kSkipped[] = {"setup", "event", "bind", "props", "inputs", "hint",
                                                    "id",    "type"};
    return std::find(std::begin(kSkipped), std::end(kSkipped), name) != std::end(kSkipped);
}

struct HiddenBlock {
    std::string_view shape;
    std::string_view label;
};

constexpr HiddenBlock kHiddenBlocks[] = {
    {"*", "Component.child"},        {"*", "Component.enable"},       {"*", "Component.disable"},
    {"*", "Component.toggle"},       {"*", "Component.touching"},     {"Tap", "Component.trigger"},
    {"Hold", "Component.hold"},      {"Hold", "Hold.onPressed"},      {"Hold", "Hold.onReleased"},
    {"LongPress", "Component.hold"}, {"LongPress", "Component.trigger"}, {"LongPress", "LongPress.onStart"},
    {"LongPress", "LongPress.onEnd"}, {"Turbo", "Component.hold"},    {"Turbo", "Component.trigger"},
    {"Swipe", "Component.hold"},     {"Swipe", "Component.trigger"},  {"Swipe", "Component.press"},
    {"Swipe", "Component.release"},  {"Swipe", "Swipe.onStart"},      {"Swipe", "Swipe.onEnd"},
    {"Pinch", "Component.hold"},     {"Pinch", "Component.trigger"},  {"Pinch", "Component.press"},
    {"Pinch", "Component.release"},  {"Wasd", "Component.hold"},      {"Wasd", "Component.trigger"},
    {"Wasd", "Component.press"},     {"PadStick", "Component.hold"},  {"PadStick", "Component.trigger"},
    {"PadStick", "Component.press"}, {"PadStick", "Component.active"}, {"PadStick", "Component.pressedAt"},
    {"PadStick", "Component.heldMs"}, {"PadStick", "Component.onPress"}, {"PadStick", "Component.onRelease"},
    {"PadStick", "Component.whileHeld"}, {"RightWalk", "Component.hold"}, {"RightWalk", "Component.trigger"},
    {"RightWalk", "Component.press"}, {"RightWalk", "Component.release"}, {"Camera", "Component.hold"},
    {"Camera", "Component.trigger"}, {"Camera", "Component.press"},  {"Camera", "Component.release"},
    {"Camera", "Component.active"},  {"Camera", "Component.key"},    {"Camera", "Component.pressedAt"},
    {"Camera", "Component.heldMs"},  {"Camera", "Component.onPress"}, {"Camera", "Component.onRelease"},
    {"Camera", "Component.whileHeld"}, {"Camera", "Component.onTouchStart"}, {"Camera", "Component.onTouchEnd"},
    {"PadCamera", "Component.hold"}, {"PadCamera", "Component.trigger"}, {"PadCamera", "Component.press"},
    {"PadCamera", "Component.release"}, {"PadCamera", "Component.active"}, {"PadCamera", "Component.key"},
    {"PadCamera", "Component.pressedAt"}, {"PadCamera", "Component.heldMs"}, {"PadCamera", "Component.onPress"},
    {"PadCamera", "Component.onRelease"}, {"PadCamera", "Component.whileHeld"},
    {"PadCamera", "Component.onTouchStart"}, {"PadCamera", "Component.onTouchEnd"}, {"FreeLook", "Component.hold"},
    {"FreeLook", "Component.trigger"}, {"FreeLook", "Component.press"}, {"FreeLook", "Component.release"},
    {"FreeLook", "FreeLook.onStart"}, {"FreeLook", "FreeLook.onEnd"}, {"Skill", "Component.hold"},
    {"Skill", "Component.trigger"},  {"Skill", "Component.press"},   {"Skill", "Component.release"},
    {"Dial", "Component.hold"},      {"Dial", "Component.trigger"},  {"Dial", "Component.press"},
    {"Dial", "Component.release"},   {"Dial", "Component.onTouchStart"}, {"Dial", "Component.onTouchEnd"},
    {"MultiPress", "Component.hold"}, {"MultiPress", "MultiPress.onPressed"},
    {"MultiPress", "MultiPress.onReleased"}, {"TempCursor", "Component.trigger"},
    {"TempCursor", "Component.onTouchStart"}, {"TempCursor", "Component.onTouchEnd"},
    {"ActionWheel", "Component.hold"}, {"ActionWheel", "Component.trigger"}, {"ActionWheel", "Component.press"},
    {"ActionWheel", "Component.release"}, {"ActionWheel", "Component.onTouchStart"},
    {"ActionWheel", "Component.onTouchEnd"},
};

bool hiddenBlock(std::string_view shape, std::string_view label)
{
    return std::any_of(std::begin(kHiddenBlocks), std::end(kHiddenBlocks), [shape, label](const HiddenBlock& hidden) {
        return (hidden.shape == "*" || hidden.shape == shape) && hidden.label == label;
    });
}

std::string text(const Context& context, std::string_view key, std::string_view english)
{
    if (context.labels != nullptr) {
        std::string made = context.labels->text(key);
        if (!made.empty()) {
            return made;
        }
    }
    return std::string(english);
}

std::string earlierNames(const Context& context, std::string_view name)
{
    if (context.labels == nullptr || name.empty()) {
        return {};
    }
    const std::string names = context.labels->earlierNames(name);
    return names.empty() ? std::string() : " " + names;
}

std::string fill(std::string text, std::string_view first, std::string_view second = {})
{
    if (const std::size_t at = text.find("%1"); at != std::string::npos) {
        text.replace(at, 2, first);
    }
    if (const std::size_t at = text.find("%2"); at != std::string::npos) {
        text.replace(at, 2, second);
    }
    return text;
}

Node made(std::string type)
{
    Node node;
    node.type = std::move(type);
    node.data = nlohmann::json::object();
    node.values = nlohmann::json::object();
    return node;
}

Node made(std::string type, nlohmann::json data)
{
    Node node = made(std::move(type));
    node.data = std::move(data);
    return node;
}

Node madeWithValues(std::string type, nlohmann::json values)
{
    Node node = made(std::move(type));
    node.values = std::move(values);
    return node;
}

void applyStartOverload(Node& node, const ApiMember& member)
{
    if (member.owner != "touch" || (member.name != "tap" && member.name != "longPress" && member.name != "swipe")) {
        return;
    }
    std::size_t best = 0;
    bool found = false;
    for (std::size_t index = 0; index < member.overloads.size(); ++index) {
        const std::vector<TypeParam>& params = member.overloads[index];
        if (params.empty() || !isName(params[0].type, "PicturePoint")) {
            continue;
        }
        if (!found || params.size() < member.overloads[best].size()) {
            best = index;
            found = true;
        }
    }
    if (found) {
        node.data["overload"] = static_cast<int>(best);
    }
}

}
namespace {

std::string dataText(const Node& node, std::string_view key, std::string fallback = {})
{
    if (!node.data.is_object()) {
        return fallback;
    }
    const auto found = node.data.find(std::string(key));
    return found != node.data.end() && found->is_string() ? found->get<std::string>() : fallback;
}

struct Item {
    CatalogEntry entry;
    NodeSpec spec;
    std::string english;
    std::string keywords;
    std::string kind;
};

std::string pageTitle(const ControlInfo& control)
{
    const std::string name = control.name.empty() ? control.id : control.name;
    return control.key.empty() ? name : name + " · " + control.key;
}

std::string categoryTail(std::string_view category)
{
    const std::size_t bar = category.rfind('|');
    std::string_view tail = bar == std::string_view::npos ? category : category.substr(bar + 1);
    while (!tail.empty() && (tail.front() == ' ' || tail.front() == '\t')) {
        tail.remove_prefix(1);
    }
    while (!tail.empty() && (tail.back() == ' ' || tail.back() == '\t')) {
        tail.remove_suffix(1);
    }
    return std::string(tail);
}

class Builder
{
public:
    Builder(const Asset& asset, const Graph& graph, const Context& context)
        : a(asset), g(graph), c(context)
    {
    }

    std::vector<Item> items;

    void build()
    {
        events();
        flows();
        families();
        api();
        controlMembers();
        ownMembers();
        variables();
        functions();
        macros();
        interfaces();
        types();
        dispatchers();
        externals();
    }

private:
    const Asset& a;
    const Graph& g;
    const Context& c;

    void add(std::string id, std::string group, Node node, std::string english, std::string keywords,
             std::string kind = {})
    {
        const NodeSpec spec = specOf(a, g, node, c);
        Item item;
        item.entry.id = std::move(id);
        item.entry.group = std::move(group);
        item.entry.icon = spec.icon;
        item.entry.tone = spec.tone;
        item.entry.api = spec.apiMember;
        item.entry.latent = spec.latent;
        item.entry.groupTitle = groupTitle(item.entry.group);
        if (node.type == "event.key") {
            const std::string trigger = dataText(node, "trigger", "onPress");
            item.entry.title = text(c, "type:Key", "Key") + " · " + text(c, "Key." + trigger, trigger);
        } else {
            item.entry.title = spec.title;
        }
        if (node.data.is_object()) {
            const auto control = node.data.find("control");
            if (control != node.data.end() && control->is_string()) {
                for (const ControlInfo& entry : c.controls) {
                    if (entry.id == control->get<std::string>()) {
                        item.entry.controlTitle = pageTitle(entry);
                        break;
                    }
                }
            }
        }
        item.english = std::move(english);
        item.keywords = std::move(keywords);
        if (!spec.subtitle.empty()) {
            item.keywords += " " + spec.subtitle;
        }
        item.keywords += earlierNames(c, item.entry.title) + earlierNames(c, item.english);
        item.kind = std::move(kind);
        item.entry.node = std::move(node);
        item.spec = spec;
        items.push_back(std::move(item));
    }

    [[nodiscard]] std::string groupTitle(const std::string& group) const
    {
        return text(c, "group:" + group, group);
    }

    void families()
    {
        std::vector<detail::FamilyEntry> entries;
        detail::familyCatalog(a, g, c, entries);
        for (detail::FamilyEntry& entry : entries) {
            const std::string title = entry.groupTitle;
            add(std::move(entry.id), std::move(entry.group), std::move(entry.node), std::move(entry.english),
                std::move(entry.keywords));
            if (!title.empty()) {
                items.back().entry.groupTitle = title;
            }
        }
    }

    void events();
    void flows();
    void api();
    void controlMembers();
    void ownMembers();
    void variables();
    void functions();
    void macros();
    void interfaces();
    void types();
    void dispatchers();
    void externals();
};

void Builder::events()
{
    add("event.load", "events", made("event.load"), "On Logic Loaded", "load start");
    if (a.kind == AssetKind::Task) {
        add("event.task", "events", made("event.task"), "On Task Started", "task start");
        add("task.progress", "task", made("task.progress"), "Set Task Progress", "task progress status");
    }
    if (a.kind == AssetKind::Component) {
        add("event.ready", "events", made("event.ready"), "On Component Ready", "ready setup");
        const std::string overrideTitle = text(c, "node:override", "Override");
        for (const OverrideChoice& choice : overridableMembers(c)) {
            if (choice.returns) {
                continue;
            }
            add("event.override:" + choice.name, "events", made("event.override", {{"event", choice.name}}),
                overrideTitle + " · " + choice.title, "override base " + choice.name);
        }
    }
    add("event.custom", "events", made("event.custom", {{"name", ""}, {"params", nlohmann::json::array()},
                                                       {"public", false}}),
        "On Custom Event", "custom event");
    if (c.api != nullptr) {
        for (const ApiMember* member : c.api->members("Key")) {
            if (!isEventMember(*c.api, *member)) {
                continue;
            }
            add("event.key:" + member->name, "events",
                made("event.key", {{"key", ""}, {"trigger", member->name}}),
                text(c, "badge:Key." + member->name, member->name), "key keys " + member->name);
        }
        for (const ApiMember& member : c.api->globals) {
            if (!isEventMember(*c.api, member)) {
                continue;
            }
            add("event.api:" + member.label, "events", made("event.api", {{"member", member.label}}),
                text(c, member.label, member.label), "event " + member.label);
        }
        for (const ApiNamespace& space : c.api->namespaces) {
            if (space.name == "prop" || space.name == "param") {
                continue;
            }
            for (const ApiMember& member : space.functions) {
                if (!isEventMember(*c.api, member)) {
                    continue;
                }
                add("event.api:" + member.label, "events", made("event.api", {{"member", member.label}}),
                    text(c, member.label, member.label), "event " + member.label);
            }
        }
        Node menu = made("event.api", {{"member", "ui.menu.on"}});
        menu.values["type"] = "select";
        add("event.api:ui.menu.on", "events", std::move(menu), text(c, "ui.menu.on", "ui.menu.on"),
            "event menu item picked");
        add("event.api:globals.onChange", "events", made("event.api", {{"member", "globals.onChange"}}),
            text(c, "Globals.onChange", "globals.onChange"), "event global value changed");
    }
    for (const ProfileVariable& variable : c.vars) {
        const std::string name = variable.name.empty() ? variable.id : variable.name;
        add("event.api:vars." + variable.id + ".onChange", "events",
            made("event.api", {{"member", "vars." + variable.id + ".onChange"}}),
            text(c, "Variable.onChange", "On Value Changed"), name + " variable changed");
    }
}

void Builder::flows()
{
    add("flow.branch", "flow", made("flow.branch"), "Branch", "if condition true false");
    add("select", "flow", made("select"), "Select", "select choose true false");
    add("flow.sequence", "flow", made("flow.sequence", {{"count", 2}}), "Sequence", "sequence order");
    add("flow.forEach", "flow", made("flow.forEach"), "For Each Loop", "loop list each");
    add("flow.forLoop", "flow", made("flow.forLoop"), "For Loop", "loop range index");
    add("flow.while", "flow", made("flow.while"), "While Loop", "loop while condition");
    add("flow.break", "flow", made("flow.break"), "Break", "break loop");
    add("flow.doOnce", "flow", made("flow.doOnce", {{"startClosed", false}}), "Do Once", "once");
    add("flow.doN", "flow", made("flow.doN"), "Do N", "times counter");
    add("flow.flipFlop", "flow", made("flow.flipFlop"), "Flip Flop", "alternate a b");
    add("flow.gate", "flow", made("flow.gate", {{"startClosed", false}}), "Gate", "gate open close");
    add("flow.multiGate", "flow", made("flow.multiGate", {{"count", 2}, {"random", false}, {"loop", false},
                                                          {"startIndex", 0}}),
        "MultiGate", "multi gate order");
    add("flow.switch", "flow", made("flow.switch", {{"on", "int"}, {"cases", nlohmann::json::array({1, 2})}}),
        "Switch on Value", "switch case");
    add("flow.delay", "wait", madeWithValues("flow.delay", {{"duration", 100}}), "Wait", "wait sleep timer delay");
    if (g.kind == GraphKind::Event) {
        nlohmann::json keys = nlohmann::json::array();
        keys.push_back(nlohmann::json{{"t", 0}, {"v", 0}, {"interp", "linear"}});
        keys.push_back(nlohmann::json{{"t", 1}, {"v", 1}, {"interp", "linear"}});
        nlohmann::json tracks = nlohmann::json::array();
        tracks.push_back(
            nlohmann::json{{"id", "k1"}, {"name", text(c, "name:track", "Track")}, {"kind", "float"}, {"keys", keys}});
        add("flow.timeline", "flow",
            made("flow.timeline", {{"name", detail::nextTimelineName(a)}, {"length", 1}, {"loop", false},
                                   {"autoPlay", false}, {"tracks", tracks}}),
            "Timeline", "timeline animate curve track");
    }
    add("flow.retriggerableDelay", "wait", madeWithValues("flow.retriggerableDelay", {{"duration", 100}}),
        "Retriggerable Wait", "retriggerable wait restart timer");
    add("flow.stop", "flow", made("flow.stop"), "Stop", "stop end");
    add("flow.machine", "flow", made("flow.machine", {{"machine", ""}}), "State Machine", "state machine");
    add("function.return", "flow", made("function.return"), "Return", "return result");
    add("reroute", "flow", made("reroute"), "Reroute", "reroute knot");
    add("convert", "flow", made("convert", {{"from", "any"}, {"to", "any"}}), "Convert", "convert type");
    add("math.expression", "math", made("math.expression", {{"expression", ""}}), "Expression", "expression math");
    for (const CodeMethod& method : c.codeMethods) {
        if (!method.hasDefault) {
            continue;
        }
        add("call.super:" + method.name, "flow", made("call.super", {{"method", method.name}}),
            fill(text(c, "node:super", "Call Parent · %1"), method.name), "call parent super " + method.name);
    }
    for (const EnumDef& choices : a.enums) {
        add("flow.switch:" + choices.id, "types",
            made("flow.switch", {{"on", "enum:" + choices.id}, {"cases", nlohmann::json::array()}}),
            choices.name, "switch enum " + choices.name);
    }
    for (const EnumDef& choices : c.codeEnums) {
        add("flow.switch:" + choices.id, "types",
            made("flow.switch", {{"on", "enum:" + choices.id}, {"cases", nlohmann::json::array()}}),
            choices.name, "switch enum code " + choices.name);
    }
}

void Builder::api()
{
    if (c.api == nullptr) {
        return;
    }
    const auto skipped = [](std::string_view name) {
        static constexpr std::string_view kFlow[] = {"sequence", "multiGate", "parallel", "race",
                                                     "doOnce", "resetOnce", "doN",  "resetDoN",
                                                     "gate",   "flipFlop"};
        return std::find(std::begin(kFlow), std::end(kFlow), name) != std::end(kFlow);
    };
    for (const ApiMember& member : c.api->globals) {
        if (skipped(member.name) || isEventMember(*c.api, member) || detail::familyHidesApi(member.label)) {
            continue;
        }
        Node node = made("call.api", {{"member", member.label}});
        applyStartOverload(node, member);
        add("call.api:" + member.label, groupOf({}, member.name), std::move(node), member.label,
            "call " + member.label);
    }
    for (const ApiNamespace& space : c.api->namespaces) {
        if (space.name == "prop" || space.name == "param") {
            continue;
        }
        for (const ApiMember& member : space.functions) {
            if (isEventMember(*c.api, member) || detail::familyHidesApi(member.label)) {
                continue;
            }
            Node node = made("call.api", {{"member", member.label}});
            applyStartOverload(node, member);
            add("call.api:" + member.label, groupOf(space.name, member.name), std::move(node), member.label,
                "call " + member.label);
        }
    }
}

void Builder::controlMembers()
{
    if (c.api == nullptr) {
        return;
    }
    for (const ControlInfo& control : c.controls) {
        const std::string shape = c.api->interfaces.contains(control.type) ? control.type : "Component";
        const std::string name = control.name.empty() ? control.id : control.name;
        for (const ApiMember* member : c.api->members(shape)) {
            if (skippedMember(member->name) || member->construct || hiddenBlock(shape, member->label)
                || (member->name == "finger" && control.component.empty())) {
                continue;
            }
            const std::string memberTitle = text(c, member->label, member->name);
            const std::string path = control.id + ":" + member->name;
            const std::string pair = name.empty() ? memberTitle : name + " · " + memberTitle;
            if (isEventMember(*c.api, *member)) {
                add("event.control:" + path, "events",
                    made("event.control", {{"control", control.id}, {"event", member->name}}),
                    pair, control.id + " " + control.name + " " + member->name, "event");
                continue;
            }
            if (!member->property) {
                add("call.control:" + path, "components",
                    made("call.control", {{"control", control.id}, {"member", member->name}}),
                    pair, control.id + " " + control.name + " " + member->name, "function");
                continue;
            }
            add("get.control:" + path, "components",
                made("get.control", {{"control", control.id}, {"member", member->name}}),
                fill(text(c, "node:get", "Get %1"), pair), control.id + " " + control.name + " " + member->name,
                member->readonly ? "state" : "property");
            if (!member->readonly) {
                add("set.control:" + path, "components",
                    made("set.control", {{"control", control.id}, {"member", member->name}}),
                    fill(text(c, "node:set", "Set %1"), pair),
                    control.id + " " + control.name + " " + member->name, "function");
            }
        }
        for (const ControlSetting& setting : control.settings) {
            if (!detail::readableSetting(setting.kind)) {
                continue;
            }
            const std::string title = setting.label.empty() ? setting.name : setting.label;
            add("get.control:prop:" + control.id + ":" + setting.name, "components",
                made("get.control", {{"control", control.id}, {"prop", setting.name}}),
                fill(text(c, "node:get", "Get %1"), name.empty() ? title : name + " · " + title),
                control.id + " " + control.name + " " + setting.name, "property");
        }
    }
}

void Builder::ownMembers()
{
    if (a.kind != AssetKind::Component || c.api == nullptr) {
        return;
    }
    const std::string shape = baseShapeOf(c);
    const std::string name = a.component.name.empty() ? shape : a.component.name;
    for (const ApiMember* member : c.api->members(shape)) {
        if (skippedMember(member->name) || member->construct || hiddenBlock(shape, member->label)) {
            continue;
        }
        const std::string memberTitle = text(c, member->label, member->name);
        const std::string path = "@this:" + member->name;
        const std::string pair = name.empty() ? memberTitle : name + " · " + memberTitle;
        if (isEventMember(*c.api, *member)) {
            add("event.control:" + path, "events", made("event.control", {{"event", member->name}}),
                pair, "this " + member->name, "event");
            continue;
        }
        if (!member->property) {
            add("call.control:" + path, "components", made("call.control", {{"member", member->name}}),
                pair, "this " + member->name, "function");
            continue;
        }
        add("get.control:" + path, "components", made("get.control", {{"member", member->name}}),
            fill(text(c, "node:get", "Get %1"), pair), "this " + member->name,
            member->readonly ? "state" : "property");
        if (!member->readonly) {
            add("set.control:" + path, "components", made("set.control", {{"member", member->name}}),
                fill(text(c, "node:set", "Set %1"), pair), "this " + member->name, "function");
        }
    }
    for (const Variable& variable : a.variables) {
        if (!variable.editable || !validName(variable.name)) {
            continue;
        }
        const std::string kind = detail::settingKindOf(variable.type);
        if (!detail::readableSetting(kind)) {
            continue;
        }
        std::string title = variable.name;
        if (variable.extra.is_object()) {
            const auto shown = variable.extra.find("label");
            if (shown != variable.extra.end() && shown->is_string() && !shown->get<std::string>().empty()) {
                title = shown->get<std::string>();
            }
        }
        add("get.control:prop:@this:" + variable.name, "components",
            made("get.control", {{"prop", variable.name}}),
            fill(text(c, "node:get", "Get %1"), name.empty() ? title : name + " · " + title),
            "this " + variable.name, "property");
    }
}

void Builder::variables()
{
    for (const Variable& variable : a.variables) {
        const std::string name = variable.name.empty() ? variable.id : variable.name;
        add("var.get:" + variable.id, "vars", made("var.get", {{"variable", variable.id}}),
            fill(text(c, "node:varGet", "Get Variable %1"), name), name + " variable");
        add("var.set:" + variable.id, "vars", made("var.set", {{"variable", variable.id}}),
            fill(text(c, "node:setVar", "Set Variable %1"), name), name + " variable");
    }
    if (g.kind == GraphKind::Function) {
        for (const Variable& local : g.locals) {
            const std::string name = local.name.empty() ? local.id : local.name;
            add("var.get:" + local.id, "vars", made("var.get", {{"variable", local.id}}),
                fill(text(c, "node:get", "Get %1"), name), name + " local");
            add("var.set:" + local.id, "vars", made("var.set", {{"variable", local.id}}),
                fill(text(c, "node:set", "Set %1"), name), name + " local");
        }
    }
    for (const ProfileVariable& variable : c.vars) {
        const std::string name = variable.name.empty() ? variable.id : variable.name;
        add("var.get:" + variable.id, "vars", made("var.get", {{"profileVar", variable.id}}),
            fill(text(c, "node:varGet", "Get Variable %1"), name), name + " variable");
        add("var.set:" + variable.id, "vars", made("var.set", {{"profileVar", variable.id}}),
            fill(text(c, "node:setVar", "Set Variable %1"), name), name + " variable");
    }
    for (const BlueprintVariable& variable : c.blueprintVars) {
        const std::string ref = blueprintVariableRef(variable.file, variable.id);
        add("var.get:" + ref, "vars", made("var.get", {{"blueprintVar", ref}}),
            fill(text(c, "node:varGet", "Get Variable %1"), variable.name), variable.name + " shared variable");
        add("var.set:" + ref, "vars", made("var.set", {{"blueprintVar", ref}}),
            fill(text(c, "node:setVar", "Set Variable %1"), variable.name), variable.name + " shared variable");
    }
}

void Builder::functions()
{
    for (const Graph& graph : a.graphs) {
        if (graph.kind != GraphKind::Function || graph.name.empty()) {
            continue;
        }
        add("call.function:" + graph.id, "functions", made("call.function", {{"function", graph.id}}), graph.name,
            "call function " + graph.name);
    }
    if (a.kind == AssetKind::Component) {
        const std::string overrideTitle = text(c, "node:override", "Override");
        for (const OverrideChoice& choice : overridableMembers(c)) {
            if (!choice.code || !choice.returns) {
                continue;
            }
            const bool exists = std::ranges::any_of(a.graphs, [&choice](const Graph& graph) {
                return graph.kind == GraphKind::Function
                    && (graph.name == choice.name || codeOverrideOf(graph) == choice.name);
            });
            if (exists) {
                continue;
            }
            add("override:" + choice.name, "functions", made("override", {{"event", choice.name}}), choice.title,
                "override function " + choice.name, "function");
            items.back().entry.title = overrideTitle + " · " + choice.title;
            items.back().entry.icon = "puzzle";
        }
    }
    for (const Graph& graph : a.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type != "event.custom" || !node.data.is_object()) {
                continue;
            }
            const std::string name = dataText(node, "name");
            if (name.empty()) {
                continue;
            }
            add("call.event:" + node.id, "events", made("call.event", {{"event", node.id}}),
                fill(text(c, "node:callEvent", "Call Event %1"), name), "call event " + name);
        }
    }
}

void Builder::macros()
{
    for (const Graph& graph : a.graphs) {
        if (graph.kind != GraphKind::Macro || graph.name.empty()) {
            continue;
        }
        add("call.macro:" + graph.id, "macros", made("call.macro", {{"macro", graph.id}}), graph.name,
            "call macro " + graph.name);
    }
    for (const Macro& macro : c.macros) {
        const std::string name = macro.graph.name.empty() ? macro.graph.id : macro.graph.name;
        add("call.macro:" + macro.file + ":" + macro.graph.id, "macros",
            made("call.macro", {{"macro", macro.graph.id}, {"file", macro.file}}), name,
            "call macro " + name + " " + macro.file);
    }
}

void Builder::interfaces()
{
    for (const InterfaceInfo& info : c.interfaces) {
        for (const InterfaceFunction& function : info.functions) {
            Node node = made("call.interface", {{"interface", info.name}, {"function", function.name}});
            if (!c.ownControl.empty()) {
                node.values = nlohmann::json::object();
                node.values["target"] = c.ownControl;
            }
            add("call.interface:" + info.name + ":" + function.name, "interfaces", std::move(node), function.name,
                "interface " + info.name + " " + function.name);
        }
        add("interface.implements:" + info.name, "interfaces",
            made("interface.implements", {{"interface", info.name}}),
            fill(text(c, "node:implements", "Implements %1"), info.name), "implements interface " + info.name);
    }
}

void Builder::types()
{
    for (const StructDef& shape : a.structs) {
        add("struct.make:" + shape.id, "types", made("struct.make", {{"struct", shape.id}}), shape.name,
            "make struct " + shape.name);
        add("struct.break:" + shape.id, "types", made("struct.break", {{"struct", shape.id}}),
            shape.name, "break split struct " + shape.name);
    }
    for (const StructDef& shape : c.codeStructs) {
        add("struct.make:" + shape.id, "types", made("struct.make", {{"struct", shape.id}}), shape.name,
            "make struct code " + shape.name);
        add("struct.break:" + shape.id, "types", made("struct.break", {{"struct", shape.id}}),
            shape.name, "break split struct code " + shape.name);
    }
    for (const EnumDef& choices : a.enums) {
        nlohmann::json data = {{"enum", choices.id}};
        if (!choices.options.empty()) {
            data["option"] = choices.options.front();
        }
        add("enum.value:" + choices.id, "types", made("enum.value", std::move(data)), choices.name,
            "enum " + choices.name);
    }
    for (const EnumDef& choices : c.codeEnums) {
        nlohmann::json data = {{"enum", choices.id}};
        if (!choices.options.empty()) {
            data["option"] = choices.options.front();
        }
        add("enum.value:" + choices.id, "types", made("enum.value", std::move(data)), choices.name,
            "enum code " + choices.name);
    }
}

void Builder::dispatchers()
{
    for (const Dispatcher& dispatcher : a.dispatchers) {
        const std::string name = dispatcher.name.empty() ? dispatcher.id : dispatcher.name;
        add("dispatcher.call:" + dispatcher.id, "events", made("dispatcher.call", {{"dispatcher", dispatcher.id}}),
            fill(text(c, "node:emit", "Call %1"), name), "dispatcher " + name);
        add("dispatcher.bind:" + dispatcher.id, "events", made("dispatcher.bind", {{"dispatcher", dispatcher.id}}),
            fill(text(c, "node:bind", "Bind Event to %1"), name), "bind " + name);
        add("dispatcher.unbind:" + dispatcher.id, "events",
            made("dispatcher.unbind", {{"dispatcher", dispatcher.id}}),
            fill(text(c, "node:unbind", "Unbind Event from %1"), name), "unbind " + name);
        add("dispatcher.unbindAll:" + dispatcher.id, "events",
            made("dispatcher.unbindAll", {{"dispatcher", dispatcher.id}}),
            fill(text(c, "node:unbindAll", "Unbind All Events from %1"), name), "unbind " + name);
    }
}

void Builder::externals()
{
    for (const External& external : c.external) {
        if (external.kind == ExternalKind::Dispatcher) {
            continue;
        }
        const bool library = external.file == kCodeLibrary || external.file == kBlueprintLibrary
                                     || std::string_view(external.file).starts_with(std::string(kLibraryFolder) + "/");
        const std::string type = library ? "call.library" : "call.blueprint";
        const std::string category = external.signature.category;
        const std::string group = category.empty() ? std::string("functions") : "category:" + categoryTail(category);
        const std::string shown =
            external.signature.displayName.empty() ? external.name : external.signature.displayName;
        std::string keywords = external.file + " " + external.name;
        if (shown != external.name) {
            keywords += " " + shown;
        }
        for (const std::string& word : external.signature.keywords) {
            keywords += " " + word;
        }
        if (!category.empty()) {
            keywords += " " + category;
        }
        if (!library && external.kind == ExternalKind::Event) {
            add("call.blueprint:" + external.file + ":" + external.name, "events",
                made("call.blueprint", {{"file", external.file}, {"name", external.name}}), shown, keywords);
            items.back().entry.description = external.signature.description;
            items.back().entry.deprecated = external.signature.deprecated;
            continue;
        }
        add(type + ":" + external.file + ":" + external.name, group,
            made(type, {{"file", external.file}, {"name", external.name}}), shown, keywords);
        items.back().entry.description = external.signature.description;
        items.back().entry.deprecated = external.signature.deprecated;
        if (!category.empty()) {
            items.back().entry.groupTitle = categoryTail(category);
        }
    }
}

}
namespace {

std::size_t kindRank(std::string_view kind)
{
    if (kind == "property") {
        return 0;
    }
    if (kind == "state") {
        return 1;
    }
    if (kind == "event") {
        return 2;
    }
    if (kind == "function") {
        return 3;
    }
    return 2;
}

const PinSpec* firstInput(const std::vector<PinSpec>& pins, bool exec)
{
    for (const PinSpec& pin : pins) {
        if (pin.exec == exec) {
            return &pin;
        }
    }
    return nullptr;
}

const PinSpec* fittingInput(const NodeSpec& spec, const PinSpec& from, const Api* api)
{
    const PinSpec* fallback = nullptr;
    for (const PinSpec& pin : spec.inputs) {
        if (pin.exec || fit(from.type, pin.type, api) == Fit::None) {
            continue;
        }
        if (!pin.optional) {
            return &pin;
        }
        if (fallback == nullptr) {
            fallback = &pin;
        }
    }
    return fallback;
}

const PinSpec* fittingOutput(const NodeSpec& spec, const PinSpec& into, const Api* api)
{
    for (const PinSpec& pin : spec.outputs) {
        if (!pin.exec && fit(pin.type, into.type, api) != Fit::None) {
            return &pin;
        }
    }
    return nullptr;
}

struct Row {
    CatalogEntry entry;
    std::string group;
    std::string kind;
    std::size_t match = 0;
};

std::size_t matchRank(std::string_view needle, const std::string& title, const std::string& english)
{
    if (needle.empty()) {
        return 0;
    }
    const std::string shown = lower(title);
    const std::string named = lower(english);
    if (shown == needle || named == needle) {
        return 0;
    }
    if (shown.starts_with(needle) || named.starts_with(needle)) {
        return 1;
    }
    if (shown.find(needle) != std::string::npos || named.find(needle) != std::string::npos) {
        return 2;
    }
    return 3;
}

}

namespace {

[[nodiscard]] std::vector<HintPin> hintPinsImpl(const Asset& asset, const Context& context, const NodeSpec& spec,
                                                bool inputs)
{
    std::vector<HintPin> made;
    for (const PinSpec& pin : inputs ? spec.inputs : spec.outputs) {
        HintPin entry;
        entry.name = pin.label.empty() ? pin.id : pin.label;
        entry.type = pin.exec ? std::string("exec") : std::string(pin.type);
        entry.typeName = typeTitle(asset, context, pin.exec ? std::string("exec") : pin.type);
        entry.exec = pin.exec;
        made.push_back(std::move(entry));
    }
    return made;
}

}

std::vector<HintPin> hintPins(const Asset& asset, const Context& context, const NodeSpec& spec, bool inputs)
{
    return hintPinsImpl(asset, context, spec, inputs);
}

NodeHint nodeHint(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                  const DocLookup& doc)
{
    NodeHint made;
    const NodeSpec spec = specOf(asset, graph, node, context);
    made.title = spec.title;
    made.kind = nodeKindOf(spec, node.type);
    made.tone = toneName(spec.tone);
    made.api = spec.apiMember;
    if (doc && !spec.apiMember.empty()) {
        const DocText found = doc(spec.apiMember);
        made.description = found.description;
        made.example = found.example;
    }
    made.inputs = hintPins(asset, context, spec, true);
    made.outputs = hintPins(asset, context, spec, false);
    return made;
}

NodeHint catalogHint(const Asset& asset, const Graph& graph, const Context& context, std::string_view id,
                     const DocLookup& doc)
{
    NodeHint made;
    const std::optional<CatalogEntry> entry = catalogEntry(asset, graph, context, id);
    if (!entry) {
        return made;
    }
    made.title = entry->title;
    made.tone = toneName(entry->tone);
    made.api = entry->api;
    made.description = entry->description;
    if (doc && !entry->api.empty()) {
        const DocText found = doc(entry->api);
        if (made.description.empty()) {
            made.description = found.description;
        }
        made.example = found.example;
    }
    const NodeSpec spec = specOf(asset, graph, entry->node, context);
    made.kind = nodeKindOf(spec, entry->node.type);
    made.inputs = hintPins(asset, context, spec, true);
    made.outputs = hintPins(asset, context, spec, false);
    return made;
}

std::vector<CatalogEntry> catalog(const Asset& asset, const Graph& graph, const Context& context,
                                  std::string_view fromNode, std::string_view fromPin, std::string_view query,
                                  const DocLookup& doc)
{
    Builder builder(asset, graph, context);
    builder.build();
    const Node* from = fromNode.empty() ? nullptr : findNode(graph, fromNode);
    NodeSpec fromSpec;
    const PinSpec* output = nullptr;
    const PinSpec* input = nullptr;
    if (from != nullptr) {
        fromSpec = specOf(asset, graph, *from, context);
        output = outputPin(fromSpec, fromPin);
        if (output == nullptr) {
            input = inputPin(fromSpec, fromPin);
        }
    }
    const std::string needle = lower(query);
    std::vector<Row> rows;
    for (const Item& item : builder.items) {
        CatalogEntry entry = item.entry;
        if (doc && !entry.api.empty()) {
            const DocText found = doc(entry.api);
            if (entry.description.empty()) {
                entry.description = found.description;
            }
        }
        if (output != nullptr) {
            const PinSpec* wanted = output->exec ? firstInput(item.spec.inputs, true)
                                                 : fittingInput(item.spec, *output, context.api.get());
            if (wanted == nullptr) {
                continue;
            }
            entry.pin = wanted->id;
        } else if (input != nullptr) {
            const PinSpec* wanted = input->exec ? firstInput(item.spec.outputs, true)
                                                : fittingOutput(item.spec, *input, context.api.get());
            if (wanted == nullptr) {
                continue;
            }
            entry.pin = wanted->id;
        }
        if (!needle.empty()) {
            const bool hit = lower(entry.title).find(needle) != std::string::npos
                          || lower(item.english).find(needle) != std::string::npos
                          || lower(item.keywords).find(needle) != std::string::npos
                          || lower(entry.api).find(needle) != std::string::npos
                          || lower(entry.description).find(needle) != std::string::npos;
            if (!hit) {
                continue;
            }
        }
        const std::size_t match = matchRank(needle, entry.title, item.english);
        entry.kind = item.kind;
        entry.inputs = hintPins(asset, context, item.spec, true);
        entry.outputs = hintPins(asset, context, item.spec, false);
        rows.push_back({std::move(entry), item.entry.group, item.kind, match});
    }
    std::map<std::string, std::size_t> best;
    for (const Row& row : rows) {
        const auto found = best.find(row.group);
        if (found == best.end() || row.match < found->second) {
            best[row.group] = row.match;
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [&best](const Row& left, const Row& right) {
        const std::size_t leftBest = best.at(left.group);
        const std::size_t rightBest = best.at(right.group);
        if (leftBest != rightBest) {
            return leftBest < rightBest;
        }
        const std::size_t one = groupIndex(left.group);
        const std::size_t other = groupIndex(right.group);
        if (one != other) {
            return one < other;
        }
        if (left.group == right.group && left.entry.deprecated != right.entry.deprecated) {
            return !left.entry.deprecated;
        }
        if (left.match != right.match) {
            return left.match < right.match;
        }
        return kindRank(left.kind) < kindRank(right.kind);
    });
    std::vector<CatalogEntry> list;
    list.reserve(rows.size());
    for (Row& row : rows) {
        list.push_back(std::move(row.entry));
    }
    return list;
}

std::optional<CatalogEntry> catalogEntry(const Asset& asset, const Graph& graph, const Context& context,
                                         std::string_view id)
{
    Builder builder(asset, graph, context);
    builder.build();
    for (const Item& item : builder.items) {
        if (item.entry.id == id) {
            return item.entry;
        }
    }
    return std::nullopt;
}

}
