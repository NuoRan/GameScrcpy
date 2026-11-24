#include "Families.h"

#include "CodeTypes.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kLoopTypes[] = {"flow.forEachReverse", "flow.forEachMap", "flow.forEachEnum"};

[[nodiscard]] bool familyLoop(std::string_view type)
{
    return std::find(std::begin(kLoopTypes), std::end(kLoopTypes), type) != std::end(kLoopTypes);
}

[[nodiscard]] bool loopBodyLatent(const Asset& asset, const Graph& graph, std::string_view loop,
                                  const Context& context, int depth);

[[nodiscard]] bool nodeLatent(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                              int depth)
{
    if (familyLoop(node.type)) {
        return loopBodyLatent(asset, graph, node.id, context, depth + 1);
    }
    return specOf(asset, graph, node, context).latent;
}

[[nodiscard]] bool loopBodyLatent(const Asset& asset, const Graph& graph, std::string_view loop,
                                  const Context& context, int depth)
{
    if (depth > 8) {
        return false;
    }
    static thread_local int active = 0;
    if (active > 8) {
        return false;
    }
    struct Leave {
        int& count;
        ~Leave() { --count; }
    };
    [[maybe_unused]] const Leave left{active};
    ++active;
    std::set<std::string, std::less<>> seen;
    std::vector<std::string> pending;
    for (const Wire& wire : graph.wires) {
        if (wire.from.node == loop && wire.from.pin == "body") {
            pending.push_back(wire.to.node);
        }
    }
    while (!pending.empty()) {
        const std::string id = pending.back();
        pending.pop_back();
        if (!seen.insert(id).second) {
            continue;
        }
        const Node* node = findNode(graph, id);
        if (node == nullptr) {
            continue;
        }
        if (nodeLatent(asset, graph, *node, context, depth)) {
            return true;
        }
        const NodeSpec spec = specOf(asset, graph, *node, context);
        for (const Wire& wire : graph.wires) {
            if (wire.from.node != id) {
                continue;
            }
            const PinSpec* pin = outputPin(spec, wire.from.pin);
            if (pin != nullptr && pin->exec) {
                pending.push_back(wire.to.node);
            }
        }
    }
    return false;
}

bool flowSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& s)
{
    const std::string& type = node.type;
    if (type == "flow.waitUntil") {
        s.tone = Tone::Wait;
        s.icon = "timer";
        s.latent = true;
        s.title = nodeText(context, "node:waitUntil", "Wait Until");
        s.inputs.push_back(execPinOf("exec", std::string()));
        s.inputs.push_back(dataPinOf("condition", nodeText(context, "pin:condition", "Condition"), "bool", false, asset,
                                     context));
        PinSpec interval = dataPinOf("interval", nodeText(context, "pin:interval", "Interval"), "duration", true,
                                     asset, context);
        interval.defaultValue = 100;
        interval.min = 1;
        interval.step = 10;
        s.inputs.push_back(std::move(interval));
        PinSpec timeout = dataPinOf("timeout", nodeText(context, "pin:timeout", "Timeout"), "duration", true, asset,
                                    context);
        timeout.min = 0;
        timeout.step = 10;
        s.inputs.push_back(std::move(timeout));
        s.outputs.push_back(execPinOf("then", std::string()));
        s.outputs.push_back(dataPinOf("timedOut", nodeText(context, "pin:timedOut", "Timed out"), "bool", false, asset,
                                      context));
        return true;
    }
    if (type == "flow.nextFrame") {
        s.tone = Tone::Wait;
        s.icon = "activity";
        s.latent = true;
        s.title = nodeText(context, "node:nextFrame", "Delay Until Next Frame");
        s.inputs.push_back(execPinOf("exec", std::string()));
        s.outputs.push_back(execPinOf("then", std::string()));
        return true;
    }
    if (type == "flow.fail") {
        s.tone = Tone::Flow;
        s.icon = "triangle-alert";
        s.title = nodeText(context, "node:fail", "Fail");
        s.inputs.push_back(execPinOf("exec", std::string()));
        s.inputs.push_back(dataPinOf("message", nodeText(context, "pin:message", "Message"), "text", true, asset,
                                     context));
        return true;
    }
    if (type == "flow.forEachReverse") {
        s.tone = Tone::Flow;
        s.icon = "rotate-ccw";
        s.title = nodeText(context, "node:forEachReverse", "For Each Loop (Reverse)");
        s.inputs.push_back(execPinOf("exec", std::string()));
        s.inputs.push_back(dataPinOf("list", nodeText(context, "pin:list", "List"), "list<any>", true, asset,
                                     context));
        s.outputs.push_back(execPinOf("body", nodeText(context, "pin:body", "Body")));
        s.outputs.push_back(dataPinOf("item", nodeText(context, "pin:item", "Item"), "any", false, asset, context));
        s.outputs.push_back(dataPinOf("index", nodeText(context, "pin:index", "Index"), "int", false, asset, context));
        s.outputs.push_back(execPinOf("done", nodeText(context, "pin:done", "Done")));
        s.latent = loopBodyLatent(asset, graph, node.id, context, 0);
        return true;
    }
    if (type == "flow.forEachMap") {
        s.tone = Tone::Flow;
        s.icon = "layers";
        s.title = nodeText(context, "node:forEachMap", "For Each Map");
        s.inputs.push_back(execPinOf("exec", std::string()));
        s.inputs.push_back(dataPinOf("map", nodeText(context, "pin:map", "Map"), "dict<text,any>", true, asset,
                                     context));
        s.outputs.push_back(execPinOf("body", nodeText(context, "pin:body", "Body")));
        s.outputs.push_back(dataPinOf("key", nodeText(context, "pin:key", "Key"), "text", false, asset, context));
        s.outputs.push_back(dataPinOf("value", nodeText(context, "pin:value", "Value"), "any", false, asset, context));
        s.outputs.push_back(execPinOf("completed", nodeText(context, "pin:completed", "Completed")));
        s.latent = loopBodyLatent(asset, graph, node.id, context, 0);
        return true;
    }
    if (type == "flow.forEachEnum") {
        const EnumDef* def = findEnum(context, asset, textData(node, "enum"));
        s.tone = Tone::Flow;
        s.icon = "layers";
        s.title = nodeText(context, "node:forEachEnum", "For Each Enum");
        s.subtitle = def != nullptr ? def->name : textData(node, "enum");
        s.inputs.push_back(execPinOf("exec", std::string()));
        s.outputs.push_back(execPinOf("body", nodeText(context, "pin:body", "Body")));
        s.outputs.push_back(dataPinOf("value", nodeText(context, "pin:value", "Value"),
                                      def != nullptr ? "enum:" + def->id : std::string("any"), false, asset, context));
        s.outputs.push_back(dataPinOf("index", nodeText(context, "pin:index", "Index"), "int", false, asset, context));
        s.outputs.push_back(execPinOf("completed", nodeText(context, "pin:completed", "Completed")));
        if (def == nullptr) {
            const std::string chosen = textData(node, "enum");
            s.problem = chosen.empty()
                            ? nodeText(context, "diag:noEnumChosen", "Choose the enum to loop over")
                            : fillTemplate(nodeText(context, "reason:unknownTarget", "“%1” does not exist"), chosen);
        }
        s.latent = loopBodyLatent(asset, graph, node.id, context, 0);
        return true;
    }
    return false;
}

void flowCatalog(const Asset& asset, const Graph&, const Context& context, std::vector<FamilyEntry>& entries)
{
    const auto put = [&entries](std::string id, std::string group, Node node, std::string english,
                                std::string keywords) {
        entries.push_back(FamilyEntry{std::move(id), std::move(group), std::move(node), std::move(english),
                                      std::move(keywords)});
    };
    const auto make = [](std::string type) {
        Node node;
        node.type = std::move(type);
        node.data = nlohmann::json::object();
        node.values = nlohmann::json::object();
        return node;
    };
    Node wait = make("flow.waitUntil");
    wait.values["interval"] = 100;
    put("flow.waitUntil", "wait", std::move(wait), "Wait Until", "wait until condition interval timeout poll");
    put("flow.nextFrame", "wait", make("flow.nextFrame"), "Delay Until Next Frame", "next frame tick delay");
    put("flow.fail", "flow", make("flow.fail"), "Fail", "fail error throw stop run");
    put("flow.forEachReverse", "flow", make("flow.forEachReverse"), "For Each Loop (Reverse)",
        "loop list each reverse backward");
    put("flow.forEachMap", "flow", make("flow.forEachMap"), "For Each Map", "loop map dict each key value");
    Node eachEnum = make("flow.forEachEnum");
    if (!asset.enums.empty()) {
        eachEnum.data["enum"] = asset.enums.front().id;
    } else if (!context.codeEnums.empty()) {
        eachEnum.data["enum"] = context.codeEnums.front().id;
    }
    put("flow.forEachEnum", "flow", std::move(eachEnum), "For Each Enum", "loop enum each option");
}

void flowFields(const Asset& asset, const Graph&, const Node& node, const Context& context,
                nlohmann::ordered_json& fields, FamilyNames& named)
{
    if (node.type != "flow.forEachEnum") {
        return;
    }
    named.insert("enum");
    nlohmann::ordered_json made = detailField("enum", nodeText(context, "detail:enum", "Enum"), "choice",
                                              textData(node, "enum"));
    for (const EnumDef& def : asset.enums) {
        made["choices"].push_back(detailChoice(def.id, def.name.empty() ? def.id : def.name));
    }
    for (const EnumDef& def : context.codeEnums) {
        made["choices"].push_back(detailChoice(def.id, def.name.empty() ? def.id : def.name));
    }
    fields.push_back(std::move(made));
}

FamilyEdit flowEdit(Asset& asset, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                    const Context& context)
{
    FamilyEdit made;
    if (node.type != "flow.forEachEnum" || field != "enum") {
        return made;
    }
    made.handled = true;
    if (!value.is_string()) {
        made.reason = nodeText(context, "reason:noEnum", "Choose an enum");
        return made;
    }
    const std::string id = value.get<std::string>();
    if (!id.empty() && findEnum(context, asset, id) == nullptr) {
        made.reason = fillTemplate(nodeText(context, "reason:unknownTarget", "“%1” does not exist"), id);
        return made;
    }
    const std::string before = textData(node, "enum");
    if (id.empty()) {
        node.data.erase("enum");
    } else {
        node.data["enum"] = id;
    }
    if (before != id) {
        std::erase_if(graph.wires, [&node](const Wire& wire) {
            return wire.from.node == node.id && wire.from.pin == "value";
        });
    }
    return made;
}

void flowCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
               std::vector<Diagnostic>& out)
{
    const auto report = [&out, &graph, &node, &context](std::string code, std::string_view key,
                                                        std::string_view english, std::string_view first,
                                                        std::string_view second) {
        Diagnostic made;
        made.severity = Severity::Error;
        made.code = std::move(code);
        made.graph = graph.id;
        made.node = node.id;
        made.text = fillTemplate(fillTemplate(nodeText(context, key, english), first), second);
        out.push_back(std::move(made));
    };
    if (node.type == "flow.sequence" || node.type == "flow.multiGate") {
        if (node.data.is_object() && node.data.contains("count")) {
            const nlohmann::json& given = node.data.at("count");
            const int count = given.is_number() ? static_cast<int>(given.get<double>()) : 0;
            if (!given.is_number() || count < 2 || count > 16) {
                report("bp.countRange", "diag:countRange", "The count must be from %1 to %2", "2", "16");
            }
        }
    }
    if (node.type == "flow.multiGate") {
        if (node.data.is_object() && node.data.contains("startIndex")) {
            const nlohmann::json& given = node.data.at("startIndex");
            const int index = given.is_number() ? static_cast<int>(given.get<double>()) : -1;
            if (!given.is_number() || index < 0 || index > 15) {
                report("bp.startIndexRange", "diag:startIndexRange", "The start index must be from %1 to %2", "0",
                       "15");
            }
        }
    }
    if (node.type != "flow.forEachEnum") {
        return;
    }
    const std::string chosen = textData(node, "enum");
    Diagnostic made;
    made.severity = Severity::Error;
    made.graph = graph.id;
    made.node = node.id;
    if (chosen.empty()) {
        made.code = "bp.noEnumChosen";
        made.text = nodeText(context, "diag:noEnumChosen", "Choose the enum to loop over");
    } else if (findEnum(context, asset, chosen) == nullptr) {
        made.code = "bp.missingEnum";
        made.text = fillTemplate(nodeText(context, "diag:missingEnum", "The enum “%1” does not exist"), chosen);
    } else {
        return;
    }
    out.push_back(std::move(made));
}

void emitTurn(Build& b, const Wire& body, std::string_view runner)
{
    if (b.awaiting) {
        put(b, "const __t = await __bp.turn(__r, (__q) => " + std::string(runner) + "(__f, __q, "
                + jsString(body.to.node) + ", " + jsString(body.to.pin) + ", undefined));");
    } else {
        put(b, "const __t = __bp.path(__f, __r);");
        put(b, "__t.loop = __t;");
        put(b, std::string(runner) + "(__f, __t, " + jsString(body.to.node) + ", " + jsString(body.to.pin)
                + ", undefined);");
    }
    put(b, "if (__t.broken) {");
    ++b.depth;
    put(b, "break;");
    --b.depth;
    put(b, "}");
}

void emitEnumLoop(Build& b, std::string_view runner, const Wire& body, const EnumDef& def, const std::string& id,
                  const std::string& leave)
{
    if (def.options.empty()) {
        return;
    }
    std::string options = "[";
    for (const std::string& option : def.options) {
        options += enumValueText(def, option) + ", ";
    }
    options += "]";
    put(b, "const __options = " + options + ";");
    put(b, "for (let __i = 0; __i < __options.length; __i += 1) {");
    ++b.depth;
    put(b, "if (__bp.stopped(__r)) " + leave);
    put(b, "__f.out[" + id + "] = { value: __options[__i], index: __i };");
    emitTurn(b, body, runner);
    --b.depth;
    put(b, "}");
}

bool flowExec(Build& b, const Graph& graph, const Node& node, std::string_view runner)
{
    const std::string& type = node.type;
    const std::string id = jsString(node.id);
    const std::string leave = graph.kind == GraphKind::Function ? "return __ret;" : "return;";
    if (type == "flow.waitUntil") {
        if (!b.awaiting) {
            emitNext(b, graph, node, "then");
            return true;
        }
        std::string interval = inExpr(b, graph, node, "interval");
        if (wireTo(graph, node.id, "interval") == nullptr
            && (!node.values.is_object() || !node.values.contains("interval"))) {
            interval = "100";
        }
        put(b, "const __until = __bp.flow.waitUntil(__r, () => {");
        ++b.depth;
        put(b, "const __e = __bp.memo();");
        put(b, "return Boolean(" + inExpr(b, graph, node, "condition") + ");");
        --b.depth;
        put(b, "}, " + interval + ", " + inExpr(b, graph, node, "timeout") + ");");
        put(b, "__bp.wait(__r);");
        put(b, "const __timedOut = await __until;");
        put(b, "if (__bp.stopped(__r)) " + leave);
        put(b, "__f.out[" + id + "] = { timedOut: __timedOut };");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "flow.nextFrame") {
        if (!b.awaiting) {
            emitNext(b, graph, node, "then");
            return true;
        }
        put(b, "const __frame = __bp.flow.nextFrame(__r);");
        put(b, "__bp.wait(__r);");
        put(b, "await __frame;");
        put(b, "if (__bp.stopped(__r)) " + leave);
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "flow.fail") {
        put(b, "__bp.flow.fail(" + inExpr(b, graph, node, "message") + ");");
        put(b, leave);
        return true;
    }
    if (type == "flow.forEachEnum") {
        const EnumDef* def = findEnum(b.context, b.asset, textData(node, "enum"));
        if (def == nullptr) {
            const std::string chosen = textData(node, "enum");
            if (chosen.empty()) {
                errorAt(b, "bp.missingEnum", graph.id, node.id, "", "Choose the enum to loop over");
            } else {
                errorAt(b, "bp.missingEnum", graph.id, node.id, "", "The enum “{0}” does not exist", chosen);
            }
            emitEnd(b);
            return true;
        }
        const Wire* body = wireFrom(graph, node.id, "body");
        if (body != nullptr) {
            emitEnumLoop(b, runner, *body, *def, id, leave);
        }
        emitNext(b, graph, node, "completed");
        return true;
    }
    if (type == "flow.forEachReverse" || type == "flow.forEachMap") {
        const Wire* body = wireFrom(graph, node.id, "body");
        if (body == nullptr) {
            emitNext(b, graph, node, type == "flow.forEachReverse" ? "done" : "completed");
            return true;
        }
        if (type == "flow.forEachReverse") {
            put(b, "const __l = " + inExpr(b, graph, node, "list") + ";");
            put(b, "const __items = Array.isArray(__l) ? __l : (__l !== null && __l !== undefined "
                   "&& typeof __l[Symbol.iterator] === \"function\" ? Array.from(__l) : []);");
            put(b, "for (let __i = __items.length - 1; __i >= 0; __i -= 1) {");
            ++b.depth;
            put(b, "if (__bp.stopped(__r)) " + leave);
            put(b, "__f.out[" + id + "] = { item: __items[__i], index: __i };");
            emitTurn(b, *body, runner);
            --b.depth;
            put(b, "}");
            emitNext(b, graph, node, "done");
            return true;
        }
        put(b, "const __m = " + inExpr(b, graph, node, "map") + ";");
        put(b, "const __entries = __m instanceof Map ? Array.from(__m.entries()) "
               ": (__m !== null && typeof __m === \"object\" ? Object.entries(__m) : []);");
        put(b, "for (let __i = 0; __i < __entries.length; __i += 1) {");
        ++b.depth;
        put(b, "if (__bp.stopped(__r)) " + leave);
        put(b, "__f.out[" + id + "] = { key: __entries[__i][0], value: __entries[__i][1] };");
        emitTurn(b, *body, runner);
        --b.depth;
        put(b, "}");
        emitNext(b, graph, node, "completed");
        return true;
    }
    return false;
}

bool flowHidesApi(std::string_view member)
{
    return member == "sleep";
}

}

const Family& flowFamily()
{
    static const Family family{flowSpec, flowCatalog, flowFields, flowEdit, nullptr, flowExec, flowHidesApi, flowCheck};
    return family;
}

}
