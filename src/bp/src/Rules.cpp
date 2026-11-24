#include "gs/bp/Rules.h"

#include "CodeTypes.h"
#include "Families.h"
#include "MacroShared.h"
#include "TimelineShared.h"

#include "gs/bp/Api.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/Types.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {
namespace {

void replaceAll(std::string& text, std::string_view what, std::string_view with)
{
    if (what.empty()) {
        return;
    }
    std::size_t at = 0;
    while ((at = text.find(what, at)) != std::string::npos) {
        text.replace(at, what.size(), with);
        at += with.size();
    }
}

class Say
{
public:
    explicit Say(const Labels* labels) : m_labels(labels) {}

    [[nodiscard]] std::string text(std::string_view key, std::string_view english) const
    {
        if (m_labels != nullptr) {
            std::string found = m_labels->text(key);
            if (!found.empty()) {
                return found;
            }
        }
        return std::string(english);
    }

    [[nodiscard]] std::string fill(std::string_view key, std::string_view english, std::string_view first) const
    {
        std::string body = text(key, english);
        replaceAll(body, "%1", first);
        return body;
    }

    [[nodiscard]] std::string fill(std::string_view key, std::string_view english, std::string_view first,
                                   std::string_view second) const
    {
        std::string body = text(key, english);
        replaceAll(body, "%1", first);
        replaceAll(body, "%2", second);
        return body;
    }

    [[nodiscard]] std::string fill(std::string_view key, std::string_view english, std::string_view first,
                                   std::string_view second, std::string_view third) const
    {
        std::string body = text(key, english);
        replaceAll(body, "%1", first);
        replaceAll(body, "%2", second);
        replaceAll(body, "%3", third);
        return body;
    }

private:
    const Labels* m_labels;
};

[[nodiscard]] std::string textField(const nlohmann::json& data, std::string_view key)
{
    if (!data.is_object()) {
        return {};
    }
    const auto found = data.find(std::string(key));
    if (found == data.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

[[nodiscard]] bool flagField(const nlohmann::json& data, std::string_view key)
{
    if (!data.is_object()) {
        return false;
    }
    const auto found = data.find(std::string(key));
    return found != data.end() && found->is_boolean() && found->get<bool>();
}

[[nodiscard]] bool hasValue(const Node& node, std::string_view pin)
{
    if (!node.values.is_object()) {
        return false;
    }
    const auto found = node.values.find(std::string(pin));
    return found != node.values.end() && !found->is_null();
}

[[nodiscard]] bool isEntryType(std::string_view type)
{
    return type == "function.entry" || type == "state.entry" || type == "macro.entry" || type == "tunnel.entry"
        || type == "macro.exit" || type == "tunnel.exit";
}

[[nodiscard]] bool isImpure(const NodeSpec& spec, const Node& node)
{
    if (!spec.known || spec.pure || spec.event) {
        return false;
    }
    return !isEntryType(node.type);
}

[[nodiscard]] bool execPin(const NodeSpec& spec, std::string_view pin, bool input)
{
    const PinSpec* found = input ? inputPin(spec, pin) : outputPin(spec, pin);
    return found != nullptr && found->exec;
}

[[nodiscard]] bool isLoopType(std::string_view type)
{
    return type == "flow.forEach" || type == "flow.forLoop" || type == "flow.while";
}

[[nodiscard]] std::string titleOf(const NodeSpec& spec, const Node& node)
{
    return spec.title.empty() ? node.type : spec.title;
}

[[nodiscard]] bool hasWireInto(const Graph& graph, std::string_view node, std::string_view pin)
{
    return std::any_of(graph.wires.begin(), graph.wires.end(), [node, pin](const Wire& item) {
        return std::string_view(item.to.node) == node && std::string_view(item.to.pin) == pin;
    });
}

struct Facts
{
    std::map<std::string, NodeSpec, std::less<>> specs;
    std::map<std::string, std::vector<std::string>, std::less<>> out;
    std::set<std::string, std::less<>> roots;
    std::set<std::string, std::less<>> reachable;
    std::map<std::string, std::set<std::string>, std::less<>> events;
};

[[nodiscard]] bool dataWire(const Facts& facts, const Graph& graph, const Wire& wire)
{
    const Node* source = findNode(graph, wire.from.node);
    const Node* target = findNode(graph, wire.to.node);
    if (source == nullptr || target == nullptr) {
        return false;
    }
    const auto sourceSpec = facts.specs.find(source->id);
    const auto targetSpec = facts.specs.find(target->id);
    if (sourceSpec == facts.specs.end() || targetSpec == facts.specs.end()) {
        return false;
    }
    const PinSpec* out = outputPin(sourceSpec->second, wire.from.pin);
    const PinSpec* in = inputPin(targetSpec->second, wire.to.pin);
    return out != nullptr && in != nullptr && !out->exec && !in->exec;
}

[[nodiscard]] bool execWire(const Facts& facts, const Graph& graph, const Wire& wire)
{
    const Node* source = findNode(graph, wire.from.node);
    const Node* target = findNode(graph, wire.to.node);
    if (source == nullptr || target == nullptr) {
        return false;
    }
    const auto sourceSpec = facts.specs.find(source->id);
    const auto targetSpec = facts.specs.find(target->id);
    if (sourceSpec == facts.specs.end() || targetSpec == facts.specs.end()) {
        return false;
    }
    return execPin(sourceSpec->second, wire.from.pin, false) && execPin(targetSpec->second, wire.to.pin, true);
}

void add(std::vector<Diagnostic>& list, Severity severity, std::string_view code, std::string_view graph,
         std::string_view node, std::string_view pin, std::string body)
{
    list.push_back(Diagnostic{severity, std::string(code), std::string(graph), std::string(node), std::string(pin),
                              std::move(body)});
}

[[nodiscard]] Facts gather(const Asset& asset, const Graph& graph, const Context& context)
{
    Facts facts;
    for (const Node& node : graph.nodes) {
        facts.specs.emplace(node.id, specOf(asset, graph, node, context));
    }
    for (const Wire& wire : graph.wires) {
        if (!execWire(facts, graph, wire)) {
            continue;
        }
        facts.out[wire.from.node].push_back(wire.to.node);
    }
    for (const Node& node : graph.nodes) {
        const auto spec = facts.specs.find(node.id);
        if (spec == facts.specs.end()) {
            continue;
        }
        bool root = false;
        switch (graph.kind) {
        case GraphKind::Event:
            root = spec->second.event;
            break;
        case GraphKind::Function:
            root = node.type == "function.entry";
            break;
        case GraphKind::State:
            root = node.type == "state.entry";
            break;
        case GraphKind::Machine:
            root = node.type == "machine.state" && flagField(node.data, "start");
            break;
        case GraphKind::Macro:
            root = node.type == "macro.entry";
            break;
        case GraphKind::Collapsed:
            root = node.type == "tunnel.entry";
            break;
        }
        if (root) {
            facts.roots.insert(node.id);
        }
    }
    if (graph.kind == GraphKind::Machine && facts.roots.empty()) {
        for (const Node& node : graph.nodes) {
            if (node.type == "machine.state") {
                facts.roots.insert(node.id);
            }
        }
    }
    std::vector<std::string> queue(facts.roots.begin(), facts.roots.end());
    facts.reachable.insert(facts.roots.begin(), facts.roots.end());
    for (std::size_t at = 0; at < queue.size(); ++at) {
        const std::string current = queue[at];
        const auto found = facts.out.find(current);
        if (found == facts.out.end()) {
            continue;
        }
        for (const std::string& next : found->second) {
            if (facts.reachable.insert(next).second) {
                queue.push_back(next);
            }
        }
    }
    for (const Node& node : graph.nodes) {
        facts.events.emplace(node.id, std::set<std::string>{});
    }
    for (const std::string& root : facts.roots) {
        std::vector<std::string> walk{root};
        std::set<std::string, std::less<>> seen{root};
        facts.events[root].insert(root);
        for (std::size_t at = 0; at < walk.size(); ++at) {
            const std::string current = walk[at];
            const auto found = facts.out.find(current);
            if (found == facts.out.end()) {
                continue;
            }
            for (const std::string& next : found->second) {
                facts.events[next].insert(root);
                if (seen.insert(next).second) {
                    walk.push_back(next);
                }
            }
        }
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (const Node& node : graph.nodes) {
            const auto spec = facts.specs.find(node.id);
            if (spec == facts.specs.end() || !spec->second.pure) {
                continue;
            }
            std::set<std::string, std::less<>> gathered;
            for (const Wire& wire : graph.wires) {
                if (!dataWire(facts, graph, wire)) {
                    continue;
                }
                std::string_view other;
                if (wire.from.node == node.id) {
                    other = wire.to.node;
                } else if (wire.to.node == node.id) {
                    other = wire.from.node;
                } else {
                    continue;
                }
                const auto found = facts.events.find(other);
                if (found == facts.events.end()) {
                    continue;
                }
                gathered.insert(found->second.begin(), found->second.end());
            }
            std::set<std::string>& target = facts.events[node.id];
            const std::size_t before = target.size();
            target.insert(gathered.begin(), gathered.end());
            if (target.size() != before) {
                changed = true;
            }
        }
    }
    return facts;
}

}

Analysis analyse(const Asset& asset, const Graph& graph, const Context& context)
{
    Facts facts = gather(asset, graph, context);
    Analysis analysis;
    analysis.eventsOf = std::move(facts.events);
    analysis.reachable = std::move(facts.reachable);
    return analysis;
}

Connection checkConnection(const Asset& asset, const Graph& graph, const Context& context, const PinRef& a,
                           const PinRef& b)
{
    Connection result;
    const Say say(context.labels);
    const Node* nodeA = findNode(graph, a.node);
    const Node* nodeB = findNode(graph, b.node);
    if (nodeA == nullptr || nodeB == nullptr) {
        result.reason = say.text("reason:notFound", "That block is no longer there");
        return result;
    }
    const NodeSpec specA = specOf(asset, graph, *nodeA, context);
    const NodeSpec specB = specOf(asset, graph, *nodeB, context);
    result.from = a;
    result.to = b;
    if (!specA.known || !specB.known) {
        result.reason = say.text("reason:unknownNode", "This version does not know this node");
        return result;
    }
    const PinSpec* outA = outputPin(specA, a.pin);
    const PinSpec* inA = inputPin(specA, a.pin);
    const PinSpec* outB = outputPin(specB, b.pin);
    const PinSpec* inB = inputPin(specB, b.pin);
    const PinSpec* outPin = nullptr;
    const PinSpec* inPin = nullptr;
    const Node* fromNode = nullptr;
    const Node* toNode = nullptr;
    if (outA != nullptr && inB != nullptr) {
        outPin = outA;
        inPin = inB;
        fromNode = nodeA;
        toNode = nodeB;
    } else if (outB != nullptr && inA != nullptr) {
        outPin = outB;
        inPin = inA;
        fromNode = nodeB;
        toNode = nodeA;
        result.from = b;
        result.to = a;
    } else {
        result.reason = say.text("reason:noPin", "Those pins cannot be connected");
        return result;
    }
    if (fromNode->id == toNode->id) {
        result.reason = say.text("reason:self", "A pin cannot connect to itself");
        return result;
    }
    for (const Wire& wire : graph.wires) {
        if (wire.from == result.from && wire.to == result.to) {
            result.reason = say.text("reason:alreadyConnected", "Those two pins are already connected");
            return result;
        }
    }
    if (outPin->exec != inPin->exec) {
        result.reason = say.text("reason:kind", "A value pin cannot connect to an execution pin");
        return result;
    }
    if (outPin->exec) {
        const Wire* existing = nullptr;
        for (const Wire& wire : graph.wires) {
            if (wire.from == result.from) {
                existing = &wire;
                break;
            }
        }
        result.join = Join::Plain;
        if (existing != nullptr) {
            result.replaced = *existing;
            result.notice = say.text("notice:replaced", "The old wire was replaced");
        }
        return result;
    }
    std::string fromType = resolvedType(asset, graph, *fromNode, result.from.pin, context);
    if (fromType.empty()) {
        fromType = outPin->type;
    }
    std::string toType = resolvedType(asset, graph, *toNode, result.to.pin, context);
    if (toType.empty()) {
        toType = inPin->type;
    }
    result.fromType = fromType;
    result.toType = toType;
    const Fit relation = fit(fromType, toType, context.api.get());
    if (relation == Fit::None) {
        result.reason = say.fill("reason:typeMismatch", "Types differ: %1 cannot connect to %2",
                                 typeTitle(asset, context, fromType), typeTitle(asset, context, toType));
        return result;
    }
    for (const Wire& wire : graph.wires) {
        if (wire.to == result.to) {
            result.replaced = wire;
            break;
        }
    }
    if (relation == Fit::Convert) {
        result.join = Join::Convert;
        result.notice = say.fill("notice:convert", "The types differ (%1 → %2), so a %3 node was inserted",
                                 typeTitle(asset, context, fromType), typeTitle(asset, context, toType),
                                 say.text("node:convert", "Convert"));
    } else {
        result.join = Join::Plain;
    }
    if (result.replaced.has_value()) {
        const std::string replacedNotice = say.text("notice:replaced", "The old wire was replaced");
        result.notice = result.notice.empty() ? replacedNotice : result.notice + " " + replacedNotice;
    }
    return result;
}

namespace {

[[nodiscard]] bool controlExists(const Context& context, std::string_view id)
{
    for (const ControlInfo& control : context.controls) {
        if (std::string_view(control.id) == id) {
            return true;
        }
    }
    for (const ControlInfo& control : context.gone) {
        if (std::string_view(control.id) == id) {
            return false;
        }
    }
    return !context.ownControl.empty() && id == std::string_view(context.ownControl);
}

[[nodiscard]] std::string controlShape(const Context& context, std::string_view id)
{
    for (const ControlInfo& control : context.controls) {
        if (std::string_view(control.id) == id) {
            if (context.api != nullptr && context.api->interfaces.contains(control.type)) {
                return control.type;
            }
            return "Component";
        }
    }
    return "Component";
}

[[nodiscard]] bool memberExists(const Context& context, std::string_view shape, std::string_view name)
{
    if (context.api == nullptr) {
        return true;
    }
    if (name.empty()) {
        return false;
    }
    if (context.api->member(shape, name) != nullptr) {
        return true;
    }
    if (context.api->find(name) != nullptr) {
        return true;
    }
    const std::size_t dot = name.rfind('.');
    if (dot != std::string_view::npos) {
        const std::string_view leaf = name.substr(dot + 1);
        if (context.api->member(shape, leaf) != nullptr) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool apiMemberExists(const Context& context, std::string_view member)
{
    if (context.api == nullptr) {
        return true;
    }
    if (member.starts_with("vars.")) {
        const std::string_view rest = member.substr(5);
        const std::size_t dot = rest.find('.');
        if (dot == std::string_view::npos) {
            return false;
        }
        const std::string_view id = rest.substr(0, dot);
        for (const ProfileVariable& item : context.vars) {
            if (std::string_view(item.id) == id) {
                return true;
            }
        }
        return false;
    }
    if (member.starts_with("keys.")) {
        return true;
    }
    if (eventMemberOf(*context.api, member) != nullptr) {
        return true;
    }
    return member.starts_with("globals.") && member.ends_with(".onChange") && member.size() > 17U;
}

[[nodiscard]] bool assetHasMember(const Asset& asset, std::string_view name)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.kind == GraphKind::Function && graph.isPublic && std::string_view(graph.name) == name) {
            return true;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom" && flagField(node.data, "public")
                && std::string_view(textField(node.data, "name")) == name) {
                return true;
            }
        }
    }
    return false;
}

void checkReferences(const Asset& asset, const Graph& graph, const Node& node, const Context& context, const Say& say,
                     std::vector<Diagnostic>& out)
{
    const std::string& type = node.type;
    const nlohmann::json& data = node.data;
    const std::string graphId = graph.id;
    const std::string nodeId = node.id;
    const auto missing = [&out, &graphId, &nodeId](std::string_view code, std::string body) {
        add(out, Severity::Error, code, graphId, nodeId, {}, std::move(body));
    };

    if (type == "event.control" || type == "call.control" || type == "get.control" || type == "set.control") {
        const std::string control = textField(data, "control");
        const std::string controlId = control.empty() ? context.ownControl : control;
        const bool own = control.empty() && asset.kind == AssetKind::Component;
        if (controlId.empty() && !own) {
            missing("bp.missingControl", say.text("diag:noControl", "Choose the component this block works on"));
            return;
        }
        if (!own && !controlExists(context, controlId)) {
            missing("bp.missingControl",
                    say.fill("diag:missingControl", "The component “%1” does not exist", controlId));
            return;
        }
        const std::string shape = own ? baseShapeOf(context) : controlShape(context, controlId);
        const std::string prop = textField(data, "prop");
        if (type == "get.control" && !prop.empty()) {
            bool found = false;
            if (own) {
                for (const Variable& variable : asset.variables) {
                    if (variable.editable && variable.name == prop) {
                        found = true;
                    }
                }
            } else {
                for (const ControlInfo& info : context.controls) {
                    if (info.id != controlId) {
                        continue;
                    }
                    if (info.settings.empty()) {
                        found = true;
                    }
                    for (const ControlSetting& setting : info.settings) {
                        if (setting.name == prop) {
                            found = true;
                        }
                    }
                }
            }
            if (!found) {
                missing("bp.missingMember", say.fill("diag:missingMember", "“%1” does not exist", prop));
            }
            return;
        }
        const std::string member = type == "event.control" ? textField(data, "event") : textField(data, "member");
        if (member.empty()) {
            missing("bp.missingExternal", say.text("diag:noChoice", "Choose a value"));
        } else if (!memberExists(context, shape, member)) {
            missing("bp.missingExternal", say.fill("diag:missingExternal", "“%1” does not exist", member));
        }
        return;
    }
    if (type == "event.override") {
        const std::string name = textField(data, "event");
        if (name.empty()) {
            missing("bp.missingEvent", say.text("diag:noChoice", "Choose a value"));
            return;
        }
        if (const CodeMethod* method = findCodeMethod(context, name); method != nullptr) {
            if (!method->returnType.empty()) {
                add(out, Severity::Error, "bp.overrideReturns", graphId, nodeId, {},
                    say.fill("diag:overrideReturns", "“%1” returns a value, so it is overridden as a function page",
                             name));
            }
            return;
        }
        if (context.api == nullptr) {
            return;
        }
        if (context.api->member(baseShapeOf(context), name) == nullptr
            && context.api->member("Component", name) == nullptr) {
            missing("bp.missingExternal", say.fill("diag:missingExternal", "“%1” does not exist", name));
        }
        return;
    }
    if (type == "call.super") {
        const std::string name = textField(data, "method");
        const CodeMethod* method = name.empty() ? nullptr : findCodeMethod(context, name);
        if (method == nullptr) {
            missing("bp.missingExternal",
                    name.empty() ? say.text("diag:noChoice", "Choose a value")
                                 : say.fill("diag:missingExternal", "“%1” does not exist", name));
            return;
        }
        if (!method->hasDefault) {
            missing("bp.superNoDefault",
                    say.fill("diag:superNoDefault", "“%1” has no default implementation to call", name));
            return;
        }
        bool inside = graph.kind == GraphKind::Function && codeOverrideOf(graph) == name;
        if (graph.kind == GraphKind::Function && graph.name == name && !method->returnType.empty()) {
            inside = true;
        }
        for (const Node& candidate : graph.nodes) {
            if (candidate.type == "event.override" && textField(candidate.data, "event") == name) {
                inside = true;
            }
        }
        if (!inside) {
            add(out, Severity::Error, "bp.superOutsideOverride", graphId, nodeId, {},
                say.fill("diag:superOutsideOverride", "Call Parent works only inside an override of “%1”", name));
        }
        return;
    }
    if (type == "event.key") {
        const std::string variable = textField(data, "keyVariable");
        if (!variable.empty()) {
            const Variable* found = findVariable(asset, variable, nullptr);
            if (found == nullptr) {
                missing("bp.missingVariable", say.fill("diag:missingVariable", "The variable “%1” does not exist",
                                                       variable));
            } else if (found->type != "key") {
                missing("bp.missingVariable",
                        say.text("diag:keyVariable", "This event takes its key from a variable, and that variable is not "
                                                     "a variable of type Key"));
            }
        }
        return;
    }
    if (type == "var.get" || type == "var.set") {
        const std::string variable = textField(data, "variable");
        const std::string shared = textField(data, "blueprintVar");
        const std::string profile = textField(data, "profileVar");
        const std::string global = textField(data, "globalVar");
        if (!variable.empty()) {
            if (findVariable(asset, variable, nullptr) == nullptr) {
                missing("bp.missingVariable", say.fill("diag:missingVariable", "The variable “%1” does not exist",
                                                       variable));
            }
            return;
        }
        if (!shared.empty()) {
            const std::optional<std::pair<std::string, std::string>> ref = blueprintVariableOf(shared);
            const auto found = ref ? std::find_if(context.blueprintVars.begin(), context.blueprintVars.end(),
                                                  [&ref](const BlueprintVariable& item) {
                                                      return item.file == ref->first && item.id == ref->second;
                                                  })
                                   : context.blueprintVars.end();
            if (found == context.blueprintVars.end()) {
                missing("bp.missingBlueprintVariable",
                        say.fill("diag:missingBlueprintVariable", "The shared variable “%1” no longer exists", shared));
            }
            return;
        }
        if (!profile.empty()) {
            std::string id = profile;
            if (id.starts_with("vars.")) {
                id.erase(0, 5);
            }
            bool found = false;
            for (const ProfileVariable& item : context.vars) {
                if (item.id == id) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                missing("bp.missingVariable", say.fill("diag:missingVariable", "The variable “%1” does not exist",
                                                       profile));
            }
            return;
        }
        if (!global.empty()) {
            return;
        }
        missing("bp.missingVariable", say.text("diag:noChoice", "Choose a value"));
        return;
    }
    if (type == "call.interface" || type == "interface.implements") {
        const std::string name = textField(data, "interface");
        const InterfaceInfo* info = name.empty() ? nullptr : findInterface(context, name);
        if (info == nullptr) {
            missing("bp.missingInterface",
                    name.empty() ? say.text("diag:noChoice", "Choose a value")
                                 : say.fill("diag:missingInterface", "The blueprint interface “%1” does not exist", name));
            return;
        }
        if (type == "interface.implements") {
            return;
        }
        const std::string function = textField(data, "function");
        if (function.empty() || findInterfaceFunction(*info, function) == nullptr) {
            missing("bp.missingFunction",
                    function.empty() ? say.text("diag:noChoice", "Choose a value")
                                     : say.fill("diag:missingFunction", "The function “%1” does not exist", function));
        }
        return;
    }
    if (type == "call.function") {
        const std::string id = textField(data, "function");
        const Graph* target = id.empty() ? nullptr : findGraph(asset, id);
        if (target == nullptr || target->kind != GraphKind::Function) {
            missing("bp.missingFunction",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingFunction", "The function “%1” does not exist", id));
        }
        return;
    }
    if (type == "call.macro") {
        const std::string id = textField(data, "macro");
        const std::string file = textField(data, "file");
        const Graph* target = id.empty() ? nullptr : detail::nestedGraphOf(asset, context, node);
        if (target == nullptr || target->kind != GraphKind::Macro) {
            missing("bp.missingMacro",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingMacro", "The macro “%1” does not exist",
                                          file.empty() ? id : file + " · " + id));
        }
        return;
    }
    if (type == "graph.collapsed") {
        const std::string id = textField(data, "graph");
        const Graph* target = id.empty() ? nullptr : findGraph(asset, id);
        if (target == nullptr || target->kind != GraphKind::Collapsed) {
            missing("bp.missingCollapsed",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingCollapsed", "The collapsed graph “%1” does not exist", id));
        }
        return;
    }
    if (type == "call.event") {
        const std::string id = textField(data, "event");
        const Node* target = id.empty() ? nullptr : findNode(asset, id);
        if (target == nullptr || target->type != "event.custom") {
            missing("bp.missingEvent",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingEvent", "The event “%1” does not exist", id));
        }
        return;
    }
    if (type.starts_with("dispatcher.")) {
        const std::string id = textField(data, "dispatcher");
        if (id.empty()) {
            missing("bp.missingDispatcher", say.text("diag:noChoice", "Choose a value"));
        } else if (findDispatcher(asset, id) == nullptr) {
            missing("bp.missingDispatcher",
                    say.fill("diag:missingDispatcher", "The event dispatcher “%1” does not exist", id));
        }
        return;
    }
    if (type == "struct.make" || type == "struct.break") {
        const std::string id = textField(data, "struct");
        if (id.empty()) {
            missing("bp.missingType", say.text("diag:noChoice", "Choose a value"));
        } else if (findStruct(context, asset, id) == nullptr) {
            missing("bp.missingType", say.fill("diag:missingType", "The type “%1” does not exist", id));
        }
        return;
    }
    if (type == "enum.value") {
        const std::string id = textField(data, "enum");
        const EnumDef* found = id.empty() ? nullptr : findEnum(context, asset, id);
        if (found == nullptr) {
            missing("bp.missingType",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingType", "The type “%1” does not exist", id));
            return;
        }
        const std::string option = textField(data, "option");
        if (option.empty()) {
            missing("bp.missingType", say.text("diag:noChoice", "Choose a value"));
        } else if (std::find(found->options.begin(), found->options.end(), option) == found->options.end()) {
            missing("bp.missingType", say.fill("diag:missingOption", "The option “%1” does not exist", option));
        }
        return;
    }
    if (type == "flow.machine") {
        const std::string id = textField(data, "machine");
        const Graph* target = id.empty() ? nullptr : findGraph(asset, id);
        if (target == nullptr || target->kind != GraphKind::Machine) {
            missing("bp.missingMachine",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingMachine", "The state machine “%1” does not exist", id));
        }
        return;
    }
    if (type == "state.goto" || type == "machine.state") {
        const std::string id = textField(data, "state");
        const Graph* target = id.empty() ? nullptr : findGraph(asset, id);
        if (target == nullptr || target->kind != GraphKind::State) {
            missing("bp.missingState",
                    id.empty() ? say.text("diag:noChoice", "Choose a value")
                               : say.fill("diag:missingState", "The state “%1” does not exist", id));
        }
        return;
    }
    if (type == "call.library" || type == "call.blueprint") {
        const std::string file = textField(data, "file");
        const std::string name = textField(data, "name");
        if (name.empty()) {
            missing("bp.missingExternal", say.text("diag:noChoice", "Choose a value"));
            return;
        }
        bool found = false;
        const External* hit = nullptr;
        for (const External& item : context.external) {
            if (std::string_view(item.name) != name) {
                continue;
            }
            if (!file.empty()) {
                if (item.file == file) {
                    found = true;
                    hit = &item;
                    break;
                }
                continue;
            }
            if (item.file == "library.ts" || item.file == "library.gsbp"
                || std::string_view(item.file).starts_with(std::string(kLibraryFolder) + "/")) {
                found = true;
                hit = &item;
                break;
            }
        }
        if (!found && type == "call.blueprint") {
            found = assetHasMember(asset, name);
        }
        if (!found) {
            missing("bp.missingExternal", say.fill("diag:missingExternal", "“%1” does not exist", name));
            return;
        }
        if (hit != nullptr) {
            const std::string shown = hit->signature.displayName.empty() ? hit->name : hit->signature.displayName;
            if (hit->signature.deprecated) {
                const std::string note =
                    hit->signature.deprecatedNote.empty()
                        ? say.fill("diag:deprecatedNoNote", "“%1” is deprecated", shown)
                        : say.fill("diag:deprecated", "“%1” is deprecated: %2", shown,
                                   hit->signature.deprecatedNote);
                add(out, Severity::Warning, "bp.deprecated", graphId, nodeId, {}, note);
            }
            if (hit->signature.pureIgnored) {
                add(out, Severity::Warning, "bp.pureLatent", graphId, nodeId, {},
                    say.fill("diag:pureLatent", "“%1” waits, so it cannot be pure", shown));
            }
        }
        return;
    }
    if (type == "call.api" || type == "get.api" || type == "set.api" || type == "event.api") {
        const std::string member = textField(data, "member");
        if (member.empty()) {
            missing("bp.missingExternal", say.text("diag:noChoice", "Choose a value"));
        } else if (!apiMemberExists(context, member)) {
            missing("bp.missingExternal", say.fill("diag:missingExternal", "“%1” does not exist", member));
        }
        return;
    }
    if (type == "flow.switch") {
        const std::string on = textField(data, "on");
        const std::optional<Type> parsed = parseType(on);
        if (parsed.has_value() && parsed->base == Base::Enum && findEnum(context, asset, parsed->name) == nullptr) {
            missing("bp.missingType", say.fill("diag:missingType", "The type “%1” does not exist", parsed->name));
        }
        return;
    }
}

void declareName(std::vector<Diagnostic>& out, const Say& say, std::set<std::string, std::less<>>& scope,
                 std::string_view name, std::string_view graphId, std::string_view nodeId)
{
    if (name.empty() || !validName(name)) {
        add(out, Severity::Error, "bp.badName", graphId, nodeId, {},
            say.fill("diag:badName", "“%1” is not a usable name", name));
    } else if (!scope.insert(std::string(name)).second) {
        add(out, Severity::Error, "bp.duplicateName", graphId, nodeId, {},
            say.fill("diag:duplicateName", "Something is already named “%1”", name));
    }
}

void checkAssetNames(const Asset& asset, const Say& say, std::set<std::string, std::less<>>& moduleNames,
                     std::vector<Diagnostic>& out)
{
    for (const Variable& variable : asset.variables) {
        declareName(out, say, moduleNames, variable.name, {}, {});
    }
    for (const StructDef& structure : asset.structs) {
        declareName(out, say, moduleNames, structure.name, {}, {});
        std::set<std::string, std::less<>> fields;
        for (const Param& field : structure.fields) {
            declareName(out, say, fields, field.name, {}, {});
        }
    }
    for (const EnumDef& enumeration : asset.enums) {
        declareName(out, say, moduleNames, enumeration.name, {}, {});
        std::set<std::string, std::less<>> options;
        for (const std::string& option : enumeration.options) {
            declareName(out, say, options, option, {}, {});
        }
    }
    for (const Dispatcher& dispatcher : asset.dispatchers) {
        declareName(out, say, moduleNames, dispatcher.name, {}, {});
        std::set<std::string, std::less<>> params;
        for (const Param& param : dispatcher.params) {
            declareName(out, say, params, param.name, {}, {});
        }
    }
}

void checkWires(const Asset& asset, const Graph& graph, const Facts& facts, const Context& context, const Say& say,
                std::vector<Diagnostic>& out)
{
    const std::string missingPin = say.text("diag:missingPin", "This wire is attached to a pin that does not exist");
    const std::string badWire = say.text("diag:badWire", "This wire joins pins that do not fit");
    for (const Wire& wire : graph.wires) {
        const Node* source = findNode(graph, wire.from.node);
        const Node* target = findNode(graph, wire.to.node);
        if (source == nullptr || target == nullptr) {
            const std::string& gone = source == nullptr ? wire.from.node : wire.to.node;
            add(out, Severity::Error, "bp.missingPin", graph.id, gone, {}, missingPin);
            continue;
        }
        if (source->id == target->id) {
            add(out, Severity::Error, "bp.badWire", graph.id, target->id, {}, badWire);
            continue;
        }
        const auto sourceSpec = facts.specs.find(source->id);
        const auto targetSpec = facts.specs.find(target->id);
        if (sourceSpec == facts.specs.end() || targetSpec == facts.specs.end()) {
            continue;
        }
        if (!sourceSpec->second.known || !targetSpec->second.known) {
            continue;
        }
        const PinSpec* outPin = outputPin(sourceSpec->second, wire.from.pin);
        const PinSpec* inPin = inputPin(targetSpec->second, wire.to.pin);
        if (outPin == nullptr || inPin == nullptr) {
            const bool reversed = inputPin(sourceSpec->second, wire.from.pin) != nullptr
                               || outputPin(targetSpec->second, wire.to.pin) != nullptr;
            if (reversed) {
                add(out, Severity::Error, "bp.badWire", graph.id, target->id, {}, badWire);
            } else if (outPin == nullptr) {
                add(out, Severity::Error, "bp.missingPin", graph.id, source->id, wire.from.pin, missingPin);
            } else {
                add(out, Severity::Error, "bp.missingPin", graph.id, target->id, wire.to.pin, missingPin);
            }
            continue;
        }
        if (outPin->exec != inPin->exec) {
            add(out, Severity::Error, "bp.badWire", graph.id, target->id, wire.to.pin, badWire);
            continue;
        }
        if (outPin->exec) {
            continue;
        }
        std::string fromType = resolvedType(asset, graph, *source, wire.from.pin, context);
        if (fromType.empty()) {
            fromType = outPin->type;
        }
        std::string toType = resolvedType(asset, graph, *target, wire.to.pin, context);
        if (toType.empty()) {
            toType = inPin->type;
        }
        if (fit(fromType, toType, context.api.get()) == Fit::None) {
            add(out, Severity::Error, "bp.typeMismatch", graph.id, target->id, wire.to.pin,
                say.fill("diag:typeMismatch", "The types of this wire differ: %1 and %2",
                         typeTitle(asset, context, fromType), typeTitle(asset, context, toType)));
        }
    }
}

void checkGraph(const Asset& asset, const Graph& graph, const Context& context, const Say& say,
                std::set<std::string, std::less<>>& moduleNames, std::vector<Diagnostic>& out)
{
    Facts facts = gather(asset, graph, context);
    if (graph.kind == GraphKind::Function || graph.kind == GraphKind::State || graph.kind == GraphKind::Macro
        || graph.kind == GraphKind::Collapsed) {
        const std::string_view entryType = graph.kind == GraphKind::Function   ? "function.entry"
                                         : graph.kind == GraphKind::State      ? "state.entry"
                                         : graph.kind == GraphKind::Macro      ? "macro.entry"
                                                                               : "tunnel.entry";
        std::size_t count = 0;
        for (const Node& node : graph.nodes) {
            if (std::string_view(node.type) == entryType) {
                ++count;
            }
        }
        if (count != std::size_t{1}) {
            add(out, Severity::Error, "bp.entryCount", graph.id, {}, {},
                say.fill("diag:entryCount", "This graph needs exactly one entry block; it has %1",
                         std::to_string(count)));
        }
    }
    if (graph.kind == GraphKind::Macro) {
        const auto execPins = [](const std::vector<Param>& params) {
            return static_cast<std::size_t>(std::count_if(params.begin(), params.end(),
                                                          [](const Param& param) { return param.type == "exec"; }));
        };
        if (execPins(graph.inputs) == 0 || execPins(graph.outputs) == 0) {
            add(out, Severity::Error, "bp.macroShape", graph.id, {}, {},
                say.text("diag:macroShape", "A macro needs at least one execution input and one execution output"));
        }
    }
    if (graph.kind == GraphKind::Macro || graph.kind == GraphKind::Collapsed) {
        for (const Node& node : graph.nodes) {
            const auto spec = facts.specs.find(node.id);
            if (spec != facts.specs.end() && spec->second.event) {
                add(out, Severity::Error, "bp.eventInNested", graph.id, node.id, {},
                    say.text("diag:eventInNested", "A macro or a collapsed graph cannot hold events"));
            }
        }
    }
    if (graph.kind == GraphKind::Function) {
        declareName(out, say, moduleNames, graph.name, graph.id, {});
    }
    if (graph.kind == GraphKind::Function || graph.kind == GraphKind::Macro) {
        std::set<std::string, std::less<>> names;
        for (const Param& input : graph.inputs) {
            declareName(out, say, names, input.name, graph.id, {});
        }
        for (const Param& output : graph.outputs) {
            declareName(out, say, names, output.name, graph.id, {});
        }
        for (const Variable& local : graph.locals) {
            declareName(out, say, names, local.name, graph.id, {});
        }
    }
    std::set<std::string, std::less<>> body;
    std::vector<std::string> walk;
    for (const Node& node : graph.nodes) {
        if (!isLoopType(node.type)) {
            continue;
        }
        const auto spec = facts.specs.find(node.id);
        if (spec == facts.specs.end() || outputPin(spec->second, "body") == nullptr) {
            continue;
        }
        for (const Wire& wire : graph.wires) {
            if (wire.from.node != node.id || wire.from.pin != "body") {
                continue;
            }
            if (!execWire(facts, graph, wire)) {
                continue;
            }
            if (body.insert(wire.to.node).second) {
                walk.push_back(wire.to.node);
            }
        }
    }
    for (std::size_t at = 0; at < walk.size(); ++at) {
        const std::string current = walk[at];
        const auto found = facts.out.find(current);
        if (found == facts.out.end()) {
            continue;
        }
        for (const std::string& next : found->second) {
            if (body.insert(next).second) {
                walk.push_back(next);
            }
        }
    }
    for (const Node& node : graph.nodes) {
        const auto spec = facts.specs.find(node.id);
        if (spec == facts.specs.end()) {
            continue;
        }
        const NodeSpec& nodeSpec = spec->second;
        checkReferences(asset, graph, node, context, say, out);
        if (node.type == "event.custom") {
            declareName(out, say, moduleNames, textField(node.data, "name"), graph.id, node.id);
            std::set<std::string, std::less<>> params;
            if (node.data.is_object()) {
                const auto found = node.data.find("params");
                if (found != node.data.end() && found->is_array()) {
                    for (const nlohmann::json& item : *found) {
                        if (item.is_object()) {
                            declareName(out, say, params, textField(item, "name"), graph.id, node.id);
                        }
                    }
                }
            }
            const std::string exposed = textField(node.data, "name");
            if (asset.kind == AssetKind::Component && flagField(node.data, "public") && context.api != nullptr
                && !exposed.empty() && context.api->member(baseShapeOf(context), exposed) != nullptr) {
                add(out, Severity::Error, "bp.duplicateName", graph.id, node.id, {},
                    say.fill("diag:duplicateName", "Something is already named “%1”", exposed));
            }
        }
        if (!nodeSpec.known) {
            add(out, Severity::Error, "bp.unknownNode", graph.id, node.id, {},
                say.fill("diag:unknownNode", "This version does not know the node “%1”", node.type));
            continue;
        }
        for (const PinSpec& pin : nodeSpec.inputs) {
            if (pin.exec || pin.optional || asset.kind == AssetKind::Interface) {
                continue;
            }
            if (hasWireInto(graph, node.id, pin.id) || hasValue(node, pin.id)) {
                continue;
            }
            if (typeHasDefault(asset, pin.type, &context)) {
                continue;
            }
            const std::string label = pin.label.empty() ? pin.id : pin.label;
            add(out, Severity::Error, "bp.requiredPin", graph.id, node.id, pin.id,
                say.fill("diag:requiredPin", "“%1” needs a value or a wire", label));
        }
        if (node.type == "default.action") {
            const Node* source = nullptr;
            for (const Wire& wire : graph.wires) {
                if (wire.to.node == node.id && wire.to.pin == "exec") {
                    source = findNode(graph, wire.from.node);
                    break;
                }
            }
            if (source == nullptr || source->type != "event.control") {
                add(out, Severity::Error, "bp.defaultActionNotFirst", graph.id, node.id, {},
                    say.text("diag:defaultActionNotFirst", "Default Action must come right after its event"));
            }
        }
        const bool pureFunction = graph.kind == GraphKind::Function && graph.pure;
        if (pureFunction && node.type != "function.return" && isImpure(nodeSpec, node)) {
            add(out, Severity::Error, "bp.impureInPure", graph.id, node.id, {},
                say.fill("diag:impureInPure", "A pure function cannot contain “%1”", titleOf(nodeSpec, node)));
        }
        if (node.type == "flow.break" && !body.contains(node.id)) {
            add(out, Severity::Error, "bp.breakOutsideLoop", graph.id, node.id, {},
                say.text("diag:breakOutsideLoop", "Break is not inside a loop"));
        }
        if (node.type == "task.progress" && asset.kind != AssetKind::Task) {
            add(out, Severity::Error, "bp.taskOnly", graph.id, node.id, {},
                say.text("diag:taskOnly", "This block only works in a task"));
        }
        if (node.type == "flow.timeline") {
            if (!detail::timelineGraphAllowed(graph.kind)) {
                add(out, Severity::Error, "bp.timelineHere", graph.id, node.id, {},
                    say.text("diag:timelineHere", "A timeline works only in an event graph"));
            }
            if (const std::optional<TimelineIssue> problem = detail::timelineIssue(node.data)) {
                add(out, Severity::Error, "bp.timelineData", graph.id, node.id, {},
                    detail::timelineIssueText(context.labels, *problem));
            }
            const std::string name = node.data.is_object() && node.data.contains("name")
                                         && node.data["name"].is_string()
                                         ? node.data["name"].get<std::string>()
                                         : std::string();
            if (!name.empty() && detail::timelineNameUsed(asset, name, node.id)) {
                add(out, Severity::Error, "bp.timelineNameTwice", graph.id, node.id, {},
                    say.fill("diag:timelineNameTwice", "Another timeline is already called “%1”", name));
            }
        }
    }
    for (const Node& node : graph.nodes) {
        detail::familyCheck(asset, graph, node, context, out);
    }
    checkWires(asset, graph, facts, context, say, out);
}

void checkInterfaces(const Asset& asset, const Context& context, const Say& say, std::vector<Diagnostic>& out)
{
    if (asset.kind == AssetKind::Interface) {
        for (const Graph& graph : asset.graphs) {
            if (graph.kind != GraphKind::Function) {
                add(out, Severity::Error, "bp.interfaceBody", graph.id, {}, {},
                    say.text("diag:interfaceBody",
                             "A blueprint interface can hold only functions with an entry and a return"));
                continue;
            }
            for (const Node& node : graph.nodes) {
                if (node.type != "function.entry" && node.type != "function.return") {
                    add(out, Severity::Error, "bp.interfaceBody", graph.id, node.id, {},
                        say.text("diag:interfaceBody",
                                 "A blueprint interface can hold only functions with an entry and a return"));
                }
            }
        }
        return;
    }
    if (asset.interfaces.empty()) {
        return;
    }
    if (asset.kind != AssetKind::Control && asset.kind != AssetKind::Component) {
        add(out, Severity::Error, "bp.interfaceKind", {}, {}, {},
            say.text("diag:interfaceKind",
                     "Only a component blueprint or a control blueprint can implement blueprint interfaces"));
    }
    std::set<std::string, std::less<>> names;
    for (const std::string& name : asset.interfaces) {
        if (!validName(name)) {
            add(out, Severity::Error, "bp.badName", {}, {}, {},
                say.fill("diag:badName", "“%1” is not a usable name", name));
            continue;
        }
        if (!names.insert(name).second) {
            add(out, Severity::Error, "bp.duplicateName", {}, {}, {},
                say.fill("diag:duplicateName", "Something is already named “%1”", name));
            continue;
        }
        if (findInterface(context, name) == nullptr) {
            add(out, Severity::Error, "bp.missingInterface", {}, {}, {},
                say.fill("diag:missingInterface", "The blueprint interface “%1” does not exist", name));
        }
    }
    std::set<std::pair<std::string, std::string>> implementations;
    for (const Graph& graph : asset.graphs) {
        if (graph.interfaceName.empty() || graph.kind != GraphKind::Function) {
            continue;
        }
        if (!names.contains(graph.interfaceName)) {
            add(out, Severity::Error, "bp.missingInterface", graph.id, {}, {},
                say.fill("diag:missingInterface", "The blueprint interface “%1” does not exist",
                         graph.interfaceName));
            continue;
        }
        if (!implementations.emplace(graph.interfaceName, graph.name).second) {
            add(out, Severity::Error, "bp.duplicateImplementation", graph.id, {}, {},
                say.fill("diag:duplicateImplementation",
                         "“%2” of the blueprint interface “%1” is implemented twice", graph.interfaceName,
                         graph.name));
        }
    }
}

void checkGlobalScope(const Asset& asset, const Say& say, std::vector<Diagnostic>& out)
{
    if (asset.scope != Scope::Global) {
        return;
    }
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.key" || node.type == "event.control") {
                add(out, Severity::Error, "bp.globalKeyEvent", graph.id, node.id, {},
                    say.text("diag:globalKeyEvent",
                             "A global file cannot listen for a key or a component; put this in a key file"));
            }
        }
    }
}

}

std::vector<Diagnostic> validate(const Asset& source, const Context& context)
{
    const std::optional<Asset> plain = hasGhosts(source) ? std::optional<Asset>(withoutGhosts(source)) : std::nullopt;
    const Asset& asset = plain.has_value() ? *plain : source;
    std::vector<Diagnostic> out;
    const Say say(context.labels);
    if (asset.kind == AssetKind::Component && !context.baseProblem.empty()) {
        add(out, Severity::Error, "bp.unknownBase", {}, {}, {},
            say.fill("diag:unknownBase", "The base component “%1” does not exist", context.baseProblem));
    }
    std::set<std::string, std::less<>> moduleNames;
    checkAssetNames(asset, say, moduleNames, out);
    checkInterfaces(asset, context, say, out);
    checkGlobalScope(asset, say, out);
    for (const Graph& graph : asset.graphs) {
        checkGraph(asset, graph, context, say, moduleNames, out);
    }
    static_cast<void>(detail::expandNested(asset, context, out));
    return out;
}

bool hasErrors(const std::vector<Diagnostic>& diagnostics) noexcept
{
    return std::any_of(diagnostics.begin(), diagnostics.end(),
                       [](const Diagnostic& item) { return item.severity == Severity::Error; });
}
}
