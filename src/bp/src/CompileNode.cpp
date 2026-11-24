#include "CompileShared.h"
#include "CodeTypes.h"
#include "Families.h"

#include "gs/bp/Context.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

std::string jsonLiteral(const nlohmann::json& value)
{
    if (value.is_null()) {
        return "null";
    }
    if (value.is_boolean()) {
        return value.get<bool>() ? "true" : "false";
    }
    if (value.is_number()) {
        return numberText(value.get<double>());
    }
    if (value.is_string()) {
        return jsString(value.get<std::string>());
    }
    if (value.is_array() || value.is_object()) {
        return value.dump();
    }
    return "null";
}

std::string elementText(const Type& type)
{
    return formatType(elementOf(type));
}

std::string containers(Build& b, const Type& type, const nlohmann::json& value, std::string_view open,
                       std::string_view close)
{
    if (!value.is_array()) {
        return std::string(open) + std::string(close);
    }
    std::string out(open);
    bool first = true;
    for (const nlohmann::json& item : value) {
        if (!first) {
            out += ", ";
        }
        first = false;
        out += literalOf(b, elementText(type), item);
    }
    out += close;
    return out;
}

std::string pointLiteral(const nlohmann::json& value)
{
    if (value.is_object() && value.contains("point") && value["point"].is_string()) {
        return "globalThis.res.point(" + jsString(value["point"].get<std::string>()) + ")";
    }
    const double x = value.is_object() ? value.value("x", 0.5) : 0.5;
    const double y = value.is_object() ? value.value("y", 0.5) : 0.5;
    return "{ x: " + numberText(x) + ", y: " + numberText(y) + " }";
}

std::string regionLiteral(const nlohmann::json& value)
{
    if (value.is_object() && value.contains("region") && value["region"].is_string()) {
        return "globalThis.res.region(" + jsString(value["region"].get<std::string>()) + ")";
    }
    const double x = value.is_object() ? value.value("x", 0.0) : 0.0;
    const double y = value.is_object() ? value.value("y", 0.0) : 0.0;
    const double width = value.is_object() ? value.value("width", 1.0) : 1.0;
    const double height = value.is_object() ? value.value("height", 1.0) : 1.0;
    return "{ x: " + numberText(x) + ", y: " + numberText(y) + ", width: " + numberText(width)
         + ", height: " + numberText(height) + " }";
}

std::string structLiteral(Build& b, const StructDef& def, const nlohmann::json& value)
{
    std::string out = "{ ";
    for (const Param& field : def.fields) {
        out += jsString(field.name) + ": ";
        if (value.is_object() && value.contains(field.name)) {
            out += literalOf(b, field.type, value[field.name]);
        } else {
            out += defaultOf(b, field.type);
        }
        out += ", ";
    }
    return out + "}";
}

std::string enumLiteral(const EnumDef* def, const nlohmann::json& value)
{
    if (def == nullptr) {
        return value.is_string() ? jsString(value.get<std::string>()) : "\"\"";
    }
    if (isCodeEnum(*def) && enumHasValue(*def, value)) {
        for (const std::string& option : def->options) {
            if (enumValueOf(*def, option) == value) {
                return enumValueText(*def, option);
            }
        }
    }
    if (value.is_string()) {
        const std::string option = value.get<std::string>();
        if (std::find(def->options.begin(), def->options.end(), option) != def->options.end()) {
            return enumValueText(*def, option);
        }
        if (!isCodeEnum(*def)) {
            return jsString(option);
        }
    }
    if (value.is_number_integer()) {
        const int index = std::max(0, value.get<int>());
        if (static_cast<std::size_t>(index) < def->options.size()) {
            return enumValueText(*def, def->options[static_cast<std::size_t>(index)]);
        }
    }
    if (!def->options.empty()) {
        return enumValueText(*def, def->options.front());
    }
    return "\"\"";
}

std::string tsObject(Build& b, const StructDef& def)
{
    if (def.fields.empty()) {
        return "Record<string, never>";
    }
    std::string out = "{ ";
    for (const Param& field : def.fields) {
        out += field.name + ": " + tsType(b, field.type) + "; ";
    }
    return out + "}";
}

const External* externalOf(Build& b, std::string_view file, std::string_view name)
{
    for (const External& external : b.context.external) {
        if (std::string_view(external.file) == file && std::string_view(external.name) == name) {
            return &external;
        }
    }
    return nullptr;
}

std::string outputTypeOf(Build& b, const Graph& graph, const PinRef& ref)
{
    const Node* source = findNode(graph, ref.node);
    if (source == nullptr) {
        return "any";
    }
    if (source->type == "function.entry") {
        for (const Param& param : graph.inputs) {
            if (std::string_view(param.id) == ref.pin) {
                return param.type;
            }
        }
        return "any";
    }
    const PinSpec* pin = outputPin(specOfNode(b, graph, *source), ref.pin);
    return pin == nullptr ? "any" : pin->type;
}

std::string inputTypeOf(Build& b, const Graph& graph, const Node& node, std::string_view pin)
{
    const PinSpec* spec = inputPin(specOfNode(b, graph, node), pin);
    return spec == nullptr ? "any" : spec->type;
}

std::string nodePinType(Build& b, const Graph& graph, const Node& node, std::string_view pin)
{
    const NodeSpec& spec = specOfNode(b, graph, node);
    if (const PinSpec* out = outputPin(spec, pin)) {
        return out->type;
    }
    if (const PinSpec* in = inputPin(spec, pin)) {
        return in->type;
    }
    return "any";
}

std::string eventRef(Build& b, std::string_view node)
{
    return b.instance ? "__f.self." + eventName(node) : eventName(node);
}

std::string dispatcherRef(Build& b, std::string_view dispatcher)
{
    return b.instance ? "__f.self." + dispatcherName(dispatcher) : dispatcherName(dispatcher);
}

std::string sourceExpr(Build& b, const Graph& graph, const PinRef& ref, int depth)
{
    const Node* source = findNode(graph, ref.node);
    if (source == nullptr || depth > 32) {
        return "null";
    }
    if (source->type == "reroute" && ref.pin == "out") {
        const Wire* inner = wireTo(graph, source->id, "in");
        if (inner == nullptr) {
            return defaultOf(b, outputTypeOf(b, graph, ref));
        }
        return sourceExpr(b, graph, inner->from, depth + 1);
    }
    if (ref.pin == "delegate" && source->type == "event.custom") {
        return eventRef(b, source->id);
    }
    if (source->type == "function.entry") {
        for (const Param& param : graph.inputs) {
            if (std::string_view(param.id) == ref.pin) {
                return param.name;
            }
        }
        return "null";
    }
    if (specOfNode(b, graph, *source).pure) {
        return "__bp.pure(__f, __e, " + jsString(source->id) + ", " + pureName(source->id) + ")["
             + jsString(ref.pin) + "]";
    }
    return "__bp.out(__f, " + jsString(source->id) + ", " + jsString(ref.pin) + ", "
         + defaultOf(b, outputTypeOf(b, graph, ref)) + ")";
}

std::string localInit(Build& b, const Variable& local)
{
    std::string init = local.defaultValue.is_null() ? defaultOf(b, local.type)
                                                    : literalOf(b, local.type, local.defaultValue);
    if (local.keep) {
        init = "(globalThis.store.get(" + jsString(local.name) + ") ?? " + init + ")";
    }
    return init;
}

const Node* entryOf(const Graph& graph)
{
    for (const Node& node : graph.nodes) {
        if ((graph.kind == GraphKind::Function && node.type == "function.entry")
            || (graph.kind == GraphKind::State && node.type == "state.entry")) {
            return &node;
        }
    }
    return nullptr;
}

std::string stateNameOf(Build& b, const Graph& graph, std::string_view state)
{
    const Graph* machine = graph.kind == GraphKind::Machine ? &graph : findGraph(b.asset, graph.machine);
    if (machine == nullptr) {
        return std::string();
    }
    for (const Node& node : machine->nodes) {
        if (node.type != "machine.state" || std::string_view(textData(node, "state")) != state) {
            continue;
        }
        const Graph* target = findGraph(b.asset, state);
        return target == nullptr || target->name.empty() ? std::string(state) : target->name;
    }
    return std::string();
}

std::string stateRunnerName(std::string_view id)
{
    return "__bpS" + std::string(id);
}

struct Plan {
    bool valid = false;
    bool latent = false;
    bool result = false;
    std::string expression;
    std::vector<std::string> outputs;
};

std::string argumentList(Build& b, const Graph& graph, const Node& node, const std::vector<TypeParam>& params,
                         const Api& api, const NodeSpec& spec)
{
    std::vector<std::string> parts;
    for (const TypeParam& param : params) {
        if (isFunctionType(api, param.type)) {
            const bool wired = wireTo(graph, node.id, param.name) != nullptr || node.values.contains(param.name);
            if (!wired) {
                parts.emplace_back();
                continue;
            }
            parts.push_back("__bp.callable(" + inExpr(b, graph, node, param.name) + ")");
            continue;
        }
        const PinSpec* pin = inputPin(spec, param.name);
        if (pin == nullptr) {
            parts.emplace_back();
            continue;
        }
        const bool given = wireTo(graph, node.id, param.name) != nullptr || node.values.contains(param.name);
        if (!given && (param.optional || param.rest)) {
            parts.emplace_back();
            continue;
        }
        std::string value = inExpr(b, graph, node, param.name);
        if (param.rest) {
            value = "..." + value;
        }
        parts.push_back(std::move(value));
    }
    while (!parts.empty() && parts.back().empty()) {
        parts.pop_back();
    }
    std::string text;
    for (const std::string& part : parts) {
        if (!text.empty()) {
            text += ", ";
        }
        text += part.empty() ? std::string("undefined") : part;
    }
    return text;
}

std::string propertyPath(Build& b, const Graph& graph, const Node& node, std::string_view label)
{
    const Api* api = b.context.api.get();
    const ApiMember* member = api == nullptr || label.empty() ? nullptr : api->find(label);
    if (member == nullptr) {
        errorAt(b, "bp.missingMember", graph.id, node.id, "", "Cannot find “%1”",
                std::string(label));
        return std::string();
    }
    if (!member->owner.empty()) {
        if (api->space(member->owner) == nullptr) {
            errorAt(b, "bp.needReceiver", graph.id, node.id, "",
                    "“{0}” belongs to an object, and a blueprint cannot hold that object yet", member->label);
            return std::string();
        }
        return "globalThis." + member->owner + "." + member->name;
    }
    return "globalThis." + member->name;
}

std::string controlPath(Build& b, const Graph& graph, const Node& node, std::string_view member)
{
    std::string control = textData(node, "control");
    if (control.empty()) {
        control = b.context.ownControl;
    }
    if (control.empty()) {
        if (b.asset.kind == AssetKind::Component) {
            return "__f.self." + std::string(member);
        }
        errorAt(b, "bp.needControl", graph.id, node.id, "", "This block has no component yet");
        return std::string();
    }
    return "globalThis.controls[" + jsString(control) + "]." + std::string(member);
}

std::string callArguments(Build& b, const Graph& graph, const Node& node)
{
    std::string text;
    for (const PinSpec& pin : specOfNode(b, graph, node).inputs) {
        if (pin.exec) {
            continue;
        }
        if (!text.empty()) {
            text += ", ";
        }
        const std::string value = inExpr(b, graph, node, pin.id);
        text += pin.type == "object:Delegate" ? "__bp.callable(" + value + ")" : value;
    }
    return text;
}

std::vector<std::string> extraOutputs(Build& b, const Graph& graph, const Node& node)
{
    std::vector<std::string> outputs;
    bool primary = true;
    for (const PinSpec& pin : specOfNode(b, graph, node).outputs) {
        if (pin.exec) {
            continue;
        }
        if (primary) {
            primary = false;
            continue;
        }
        outputs.push_back(pin.id);
    }
    return outputs;
}

Plan planApi(Build& b, const Graph& graph, const Node& node)
{
    Plan plan;
    const std::string label = textData(node, "member");
    const Api* api = b.context.api.get();
    const ApiMember* member = api == nullptr || label.empty() ? nullptr : api->find(label);
    if (member == nullptr) {
        errorAt(b, "bp.missingMember", graph.id, node.id, "", "Cannot find “%1”", label);
        return plan;
    }
    std::string callee;
    if (!member->owner.empty()) {
        if (api->space(member->owner) == nullptr) {
            errorAt(b, "bp.needReceiver", graph.id, node.id, "",
                    "“{0}” belongs to an object, and a blueprint cannot hold that object yet", member->label);
            return plan;
        }
        callee = "globalThis." + member->owner + "." + member->name;
    } else {
        callee = "globalThis." + member->name;
    }
    std::vector<TypeParam> params = member->params;
    const auto overload = node.data.find("overload");
    if (overload != node.data.end() && overload->is_number_integer()) {
        const int index = overload->get<int>();
        if (index >= 0 && static_cast<std::size_t>(index) < member->overloads.size()) {
            params = member->overloads[static_cast<std::size_t>(index)];
        }
    }
    plan.expression = callee + "(" + argumentList(b, graph, node, params, *api, specOfNode(b, graph, node)) + ")";
    plan.latent = awaitable(member->returns);
    const TypeRef bare = withoutEmpty(member->returns);
    plan.result = bare != nullptr && !isName(bare, "void");
    if (member->property) {
        plan.expression = callee;
        plan.latent = false;
        plan.result = true;
    }
    plan.outputs = extraOutputs(b, graph, node);
    plan.valid = true;
    return plan;
}

Plan planProperty(Build& b, const Graph& graph, const Node& node)
{
    Plan plan;
    plan.expression = propertyPath(b, graph, node, textData(node, "member"));
    if (plan.expression.empty()) {
        return plan;
    }
    plan.result = true;
    plan.outputs = extraOutputs(b, graph, node);
    plan.valid = true;
    return plan;
}

Plan planControl(Build& b, const Graph& graph, const Node& node)
{
    Plan plan;
    const std::string callee = controlPath(b, graph, node, textData(node, "member"));
    if (callee.empty()) {
        return plan;
    }
    plan.expression = callee + "(" + callArguments(b, graph, node) + ")";
    plan.latent = specOfNode(b, graph, node).latent;
    plan.result = outputPin(specOfNode(b, graph, node), "result") != nullptr;
    plan.outputs = extraOutputs(b, graph, node);
    plan.valid = true;
    return plan;
}

bool graphAsync(Build& b, const Graph& graph, std::set<std::string, std::less<>>& visiting);

bool nodeAsync(Build& b, const Graph& graph, const Node& node, std::set<std::string, std::less<>>& visiting)
{
    if (specOfNode(b, graph, node).latent) {
        return true;
    }
    if (node.type == "flow.sequence"
        || node.type == "flow.forEach" || node.type == "flow.forLoop" || node.type == "flow.while"
        || node.type == "flow.machine" || node.type == "flow.delay") {
        return true;
    }
    if (node.type == "call.function") {
        const Graph* target = findGraph(b.asset, textData(node, "function"));
        return target != nullptr && target->kind == GraphKind::Function && graphAsync(b, *target, visiting);
    }
    if (node.type == "call.library" || node.type == "call.blueprint" || node.type == "call.event"
        || node.type == "dispatcher.call") {
        return !specOfNode(b, graph, node).pure;
    }
    if (node.type == "call.api") {
        const Api* api = b.context.api.get();
        const ApiMember* member = api == nullptr ? nullptr : api->find(textData(node, "member"));
        return member != nullptr && awaitable(member->returns);
    }
    if (node.type == "call.super") {
        const CodeMethod* method = findCodeMethod(b.context, textData(node, "method"));
        return method != nullptr && method->latent;
    }
    return false;
}

bool graphAsync(Build& b, const Graph& graph, std::set<std::string, std::less<>>& visiting)
{
    if (graph.kind != GraphKind::Function || graph.pure) {
        return false;
    }
    if (!visiting.insert(graph.id).second) {
        return false;
    }
    bool async = false;
    for (const Node& node : graph.nodes) {
        if (nodeAsync(b, graph, node, visiting)) {
            async = true;
            break;
        }
    }
    visiting.erase(graph.id);
    return async;
}

}

bool graphWaits(Build& b, const Graph& graph)
{
    std::set<std::string, std::less<>> visiting;
    return graphAsync(b, graph, visiting);
}

namespace {

Plan planFunction(Build& b, const Graph& graph, const Node& node)
{
    Plan plan;
    const Graph* target = findGraph(b.asset, textData(node, "function"));
    if (target == nullptr || target->kind != GraphKind::Function) {
        errorAt(b, "bp.missingFunction", graph.id, node.id, "", "This function no longer exists");
        return plan;
    }
    std::set<std::string, std::less<>> visiting;
    plan.latent = graphAsync(b, *target, visiting);
    std::string text = functionName(target->id) + "(" + (target->pure ? "__f" : "__bp.child(__f)");
    for (const Param& param : target->inputs) {
        text += ", " + inExpr(b, graph, node, param.id);
    }
    plan.expression = text + ")";
    plan.result = !target->outputs.empty();
    for (const Param& param : target->outputs) {
        plan.outputs.push_back(param.id);
    }
    plan.valid = true;
    return plan;
}

bool codeLibraryFile(std::string_view file)
{
    return file.ends_with(".ts") || file.ends_with(".js");
}

Plan planExternal(Build& b, const Graph& graph, const Node& node)
{
    Plan plan;
    const std::string file = textData(node, "file");
    const std::string name = textData(node, "name");
    const External* external = externalOf(b, file, name);
    if (external == nullptr) {
        errorAt(b, "bp.missingMember", graph.id, node.id, "",
                "“{0}” is not a member of “{1}” this version can see", name, file);
        return plan;
    }
    const auto found = b.imports.find(file);
    if (found == b.imports.end()) {
        errorAt(b, "bp.missingMember", graph.id, node.id, "", "“{0}” cannot be imported", file);
        return plan;
    }
    std::string text = found->second + "[" + jsString(name) + "](";
    bool given = false;
    for (const Param& param : external->signature.inputs) {
        if (given) {
            text += ", ";
        }
        text += inExpr(b, graph, node, param.id);
        given = true;
    }
    plan.expression = text + ")";
    plan.latent = true;
    plan.valid = true;
    if (external->kind == ExternalKind::Event) {
        return plan;
    }
    plan.result = !external->signature.outputs.empty();
    if (!codeLibraryFile(file)) {
        for (const Param& param : external->signature.outputs) {
            plan.outputs.push_back(param.id);
        }
    }
    return plan;
}

Plan planOf(Build& b, const Graph& graph, const Node& node)
{
    if (node.type == "call.api") {
        return planApi(b, graph, node);
    }
    if (node.type == "get.api") {
        return planProperty(b, graph, node);
    }
    if (node.type == "call.control") {
        return planControl(b, graph, node);
    }
    if (node.type == "get.control") {
        const std::string prop = textData(node, "prop");
        if (!prop.empty()) {
            Plan plan;
            std::string control = textData(node, "control");
            if (control.empty()) {
                control = b.context.ownControl;
            }
            std::string holder;
            if (control.empty()) {
                if (b.asset.kind != AssetKind::Component) {
                    errorAt(b, "bp.needControl", graph.id, node.id, "", "This block has no component yet");
                    return plan;
                }
                holder = "__f.self.props";
            } else {
                holder = "globalThis.controls[" + jsString(control) + "].props";
            }
            plan.expression = holder + "[" + jsString(prop) + "]";
            plan.result = true;
            plan.outputs = extraOutputs(b, graph, node);
            plan.valid = true;
            return plan;
        }
        Plan plan;
        plan.expression = controlPath(b, graph, node, textData(node, "member"));
        plan.result = !plan.expression.empty();
        plan.outputs = extraOutputs(b, graph, node);
        plan.valid = plan.result;
        return plan;
    }
    if (node.type == "call.function") {
        return planFunction(b, graph, node);
    }
    if (node.type == "call.library" || node.type == "call.blueprint") {
        return planExternal(b, graph, node);
    }
    return Plan{};
}

struct Part {
    std::string text;
    bool logic = false;
};

class MathParser
{
public:
    MathParser(Build& b, const Graph& graph, const Node& node, std::string_view text)
        : m_b(b)
        , m_graph(graph)
        , m_node(node)
        , m_text(text)
    {
    }

    [[nodiscard]] bool parse(Part& out)
    {
        out = expression();
        skip();
        return !m_failed && m_at == m_text.size();
    }

private:
    void skip()
    {
        while (m_at < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_at])) != 0) {
            ++m_at;
        }
    }

    bool accept(std::string_view token)
    {
        skip();
        if (!m_text.substr(m_at).starts_with(token)) {
            return false;
        }
        m_at += token.size();
        return true;
    }

    bool word(std::string& name)
    {
        skip();
        const std::size_t start = m_at;
        while (m_at < m_text.size()) {
            const char c = m_text[m_at];
            const bool part = std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '$'
                           || static_cast<unsigned char>(c) >= 0x80;
            if (!part) {
                break;
            }
            ++m_at;
        }
        if (start == m_at) {
            return false;
        }
        name = std::string(m_text.substr(start, m_at - start));
        return true;
    }

    Part expression() { return orExpr(); }

    Part orExpr()
    {
        Part left = andExpr();
        while (accept("||")) {
            Part right = andExpr();
            left = {"(" + left.text + " || " + right.text + ")", true};
        }
        return left;
    }

    Part andExpr()
    {
        Part left = equality();
        while (accept("&&")) {
            Part right = equality();
            left = {"(" + left.text + " && " + right.text + ")", true};
        }
        return left;
    }

    Part equality()
    {
        Part left = compare();
        for (;;) {
            if (accept("==")) {
                Part right = compare();
                left = {"(" + left.text + " === " + right.text + ")", true};
            } else if (accept("!=")) {
                Part right = compare();
                left = {"(" + left.text + " !== " + right.text + ")", true};
            } else {
                return left;
            }
        }
    }

    Part compare()
    {
        Part left = additive();
        for (;;) {
            if (accept("<=")) {
                Part right = additive();
                left = {"(" + left.text + " <= " + right.text + ")", true};
            } else if (accept(">=")) {
                Part right = additive();
                left = {"(" + left.text + " >= " + right.text + ")", true};
            } else if (accept("<")) {
                Part right = additive();
                left = {"(" + left.text + " < " + right.text + ")", true};
            } else if (accept(">")) {
                Part right = additive();
                left = {"(" + left.text + " > " + right.text + ")", true};
            } else {
                return left;
            }
        }
    }

    Part additive()
    {
        Part left = term();
        for (;;) {
            if (accept("+")) {
                Part right = term();
                left = {"(" + left.text + " + " + right.text + ")", false};
            } else if (accept("-")) {
                Part right = term();
                left = {"(" + left.text + " - " + right.text + ")", false};
            } else {
                return left;
            }
        }
    }

    Part term()
    {
        Part left = unary();
        for (;;) {
            if (accept("*")) {
                Part right = unary();
                left = {"(" + left.text + " * " + right.text + ")", false};
            } else if (accept("/")) {
                Part right = unary();
                left = {"(" + left.text + " / " + right.text + ")", false};
            } else if (accept("%")) {
                Part right = unary();
                left = {"(" + left.text + " % " + right.text + ")", false};
            } else {
                return left;
            }
        }
    }

    Part unary()
    {
        skip();
        if (accept("!")) {
            Part inner = unary();
            return {"(!" + inner.text + ")", true};
        }
        if (accept("-")) {
            Part inner = unary();
            return {"(-" + inner.text + ")", false};
        }
        if (accept("+")) {
            return unary();
        }
        return power();
    }

    Part power()
    {
        Part base = primary();
        if (accept("^")) {
            Part exponent = unary();
            return {"(" + base.text + " ** " + exponent.text + ")", false};
        }
        return base;
    }

    Part primary()
    {
        skip();
        if (accept("(")) {
            Part inner = expression();
            if (!accept(")")) {
                m_failed = true;
            }
            return {"(" + inner.text + ")", inner.logic};
        }
        const std::size_t start = m_at;
        bool number = false;
        while (m_at < m_text.size()) {
            const char c = m_text[m_at];
            if (std::isdigit(static_cast<unsigned char>(c)) != 0 || c == '.') {
                number = true;
                ++m_at;
                continue;
            }
            break;
        }
        if (number) {
            return {std::string(m_text.substr(start, m_at - start)), false};
        }
        m_at = start;
        std::string name;
        if (!word(name)) {
            m_failed = true;
            return {"0", false};
        }
        if (accept("(")) {
            std::vector<std::string> args;
            if (!accept(")")) {
                for (;;) {
                    Part arg = expression();
                    args.push_back(arg.text);
                    if (accept(",")) {
                        continue;
                    }
                    if (!accept(")")) {
                        m_failed = true;
                    }
                    break;
                }
            }
            return call(name, args);
        }
        return {inExpr(m_b, m_graph, m_node, name), false};
    }

    Part call(const std::string& name, const std::vector<std::string>& args)
    {
        const auto count = [&args](std::size_t want) { return args.size() == want; };
        if (name == "clamp" && count(3)) {
            return {"Math.min(Math.max(" + args[0] + ", " + args[1] + "), " + args[2] + ")", false};
        }
        if (name == "lerp" && count(3)) {
            return {"(" + args[0] + " + (" + args[1] + " - " + args[0] + ") * " + args[2] + ")", false};
        }
        if (name == "random" && args.empty()) {
            return {"Math.random()", false};
        }
        for (const std::string_view plain : {"abs", "min", "max", "floor", "ceil", "round", "sqrt", "sin", "cos",
                                             "tan", "atan2", "pow", "exp", "log", "sign", "trunc", "asin", "acos",
                                             "atan"}) {
            if (name == plain && !args.empty()) {
                std::string text = "Math." + name + "(";
                for (std::size_t i = 0; i < args.size(); ++i) {
                    if (i > 0) {
                        text += ", ";
                    }
                    text += args[i];
                }
                return {text + ")", false};
            }
        }
        m_failed = true;
        return {"0", false};
    }

    Build& m_b;
    const Graph& m_graph;
    const Node& m_node;
    std::string_view m_text;
    std::size_t m_at = 0;
    bool m_failed = false;
};

std::string boolText(bool value)
{
    return value ? "true" : "false";
}

void emitAssign(Build& b, const Graph& graph, const Node& node, const std::string& value)
{
    const std::string variable = textData(node, "variable");
    if (variable.empty()) {
        const std::optional<std::pair<std::string, std::string>> shared =
            blueprintVariableOf(textData(node, "blueprintVar"));
        if (shared) {
            put(b, "const __v = " + value + ";");
            put(b, variableCellName(shared->first, shared->second) + ".value = __v;");
            return;
        }
    }
    if (!variable.empty()) {
        const Graph* owner = nullptr;
        const Variable* found = findVariable(b.asset, variable, &owner);
        const std::string target = varTarget(b, graph, node);
        if (target.empty()) {
            return;
        }
        put(b, "const __v = " + value + ";");
        put(b, target + " = __v;");
        if (found != nullptr && found->keep) {
            put(b, "globalThis.store.set(" + jsString(found->name) + ", __v);");
        }
        return;
    }
    const std::string profile = textData(node, "profileVar");
    if (!profile.empty()) {
        put(b, "const __v = " + value + ";");
        put(b, "globalThis.vars[" + jsString(profile) + "].value = __v;");
        return;
    }
    const std::string global = textData(node, "globalVar");
    if (!global.empty()) {
        put(b, "const __v = " + value + ";");
        put(b, "globalThis.globals.set(" + jsString(global) + ", __v);");
        return;
    }
    errorAt(b, "bp.missingVariable", graph.id, node.id, "", "Choose the variable to write");
    put(b, "const __v = " + value + ";");
}

void emitCallResult(Build& b, const Graph& graph, const Node& node, const Plan& plan)
{
    const std::string id = jsString(node.id);
    const std::string waited = plan.latent && b.awaiting ? "await " : "";
    if (!waited.empty()) {
        put(b, "__bp.wait(__r);");
    }
    if (!plan.result) {
        put(b, waited + plan.expression + ";");
        return;
    }
    std::string first = "result";
    for (const PinSpec& pin : specOfNode(b, graph, node).outputs) {
        if (!pin.exec) {
            first = pin.id;
            break;
        }
    }
    put(b, "const __v = " + waited + plan.expression + ";");
    const bool whole = std::find(plan.outputs.begin(), plan.outputs.end(), first) == plan.outputs.end();
    std::string text = "__f.out[" + id + "] = {";
    if (whole) {
        text += " " + (validName(first) ? first : jsString(first)) + ": __v";
    }
    bool any = whole;
    for (const std::string& out : plan.outputs) {
        text += (any ? ", " : " ") + jsString(out) + ": __v === null || __v === undefined ? "
              + defaultOf(b, nodePinType(b, graph, node, out)) + " : __v[" + jsString(out) + "]";
        any = true;
    }
    put(b, text + " };");
}

void emitPureCall(Build& b, const Graph& graph, const Node& node, const Plan& plan)
{
    if (!plan.valid) {
        put(b, "return {};");
        return;
    }
    if (!plan.result) {
        put(b, plan.expression + ";");
        put(b, "return {};");
        return;
    }
    std::string value = "result";
    for (const PinSpec& pin : specOfNode(b, graph, node).outputs) {
        if (!pin.exec) {
            value = pin.id;
            break;
        }
    }
    put(b, "const __v = " + plan.expression + ";");
    const bool whole = std::find(plan.outputs.begin(), plan.outputs.end(), value) == plan.outputs.end();
    std::string text = whole ? "return { " + jsString(value) + ": __v" : std::string("return { ");
    bool first = !whole;
    for (const std::string& out : plan.outputs) {
        text += (first ? "" : ", ") + jsString(out) + ": __v === null || __v === undefined ? "
              + defaultOf(b, nodePinType(b, graph, node, out)) + " : __v[" + jsString(out) + "]";
        first = false;
    }
    put(b, text + " };");
}

void emitEventPayload(Build& b, const Graph& graph, const Node& node)
{
    const NodeSpec& spec = specOfNode(b, graph, node);
    bool any = false;
    std::string text = "__f.out[" + jsString(node.id) + "] = {";
    const CodeMethod* method =
        node.type == "event.override" ? findCodeMethod(b.context, textData(node, "event")) : nullptr;
    if (method != nullptr) {
        int index = 0;
        for (const Param& param : method->params) {
            if (param.id.empty()) {
                ++index;
                continue;
            }
            text += " " + jsString(param.id) + ": __x === undefined || __x === null ? undefined : __x["
                  + std::to_string(index) + "],";
            ++index;
            any = true;
        }
    } else if (node.type == "event.custom") {
        const auto params = node.data.find("params");
        if (params != node.data.end() && params->is_array()) {
            int index = 0;
            for (const nlohmann::json& item : *params) {
                const std::string pin = item.is_object() ? item.value("id", std::string()) : std::string();
                if (pin.empty()) {
                    ++index;
                    continue;
                }
                text += " " + jsString(pin) + ": __x === undefined || __x === null ? undefined : __x[" + std::to_string(index)
                      + "],";
                ++index;
                any = true;
            }
        }
    } else {
        for (const PinSpec& pin : spec.outputs) {
            if (pin.exec) {
                continue;
            }
            text += " " + jsString(pin.id) + ": __x === undefined || __x === null ? undefined : __x["
                  + jsString(pin.id) + "],";
            any = true;
        }
    }
    if (!any) {
        return;
    }
    put(b, text + " };");
}

}

std::string literalOf(Build& b, std::string_view text, const nlohmann::json& value)
{
    const std::optional<Type> parsed = parseType(text);
    if (!parsed) {
        return jsonLiteral(value);
    }
    const Type& type = *parsed;
    switch (type.container) {
    case Container::List:
        return containers(b, type, value, "[", "]");
    case Container::Set:
        return "new Set(" + containers(b, type, value, "[", "]") + ")";
    case Container::Dict: {
        if (!value.is_object()) {
            return "new Map()";
        }
        std::string out = "new Map([";
        bool first = true;
        for (const auto& [key, item] : value.items()) {
            if (!first) {
                out += ", ";
            }
            first = false;
            out += "[" + jsString(key) + ", " + literalOf(b, elementText(type), item) + "]";
        }
        return out + "])";
    }
    case Container::None:
        break;
    }
    switch (type.base) {
    case Base::Bool:
        return value.is_boolean() && value.get<bool>() ? "true" : "false";
    case Base::Int:
    case Base::Float:
    case Base::Duration:
        return value.is_number() ? numberText(value.get<double>()) : "0";
    case Base::Text:
    case Base::Image:
    case Base::Key:
        return value.is_string() ? jsString(value.get<std::string>()) : "\"\"";
    case Base::Color:
        return value.is_string() ? jsString(value.get<std::string>()) : "\"#000000\"";
    case Base::Point:
        return pointLiteral(value);
    case Base::Region:
        return regionLiteral(value);
    case Base::Component:
        if (!value.is_string() || value.get<std::string>().empty()) {
            return "null";
        }
        return "globalThis.controls[" + jsString(value.get<std::string>()) + "]";
    case Base::Struct: {
        const StructDef* def = findStruct(b.context, b.asset, type.name);
        return def == nullptr ? "{}" : structLiteral(b, *def, value);
    }
    case Base::Enum:
        return enumLiteral(findEnum(b.context, b.asset, type.name), value);
    case Base::Any:
        return jsonLiteral(value);
    case Base::Object:
        return value.is_object() || value.is_array() ? jsonLiteral(value) : "null";
    }
    return "null";
}

std::string defaultOf(Build& b, std::string_view text)
{
    return literalOf(b, text, defaultValue(b.asset, text, &b.context));
}

std::string tsType(Build& b, std::string_view text)
{
    const std::optional<Type> parsed = parseType(text);
    if (!parsed) {
        return "unknown";
    }
    const Type& type = *parsed;
    switch (type.container) {
    case Container::List:
        return tsType(b, elementText(type)) + "[]";
    case Container::Set:
        return "Set<" + tsType(b, elementText(type)) + ">";
    case Container::Dict:
        return "Map<string, " + tsType(b, elementText(type)) + ">";
    case Container::None:
        break;
    }
    switch (type.base) {
    case Base::Bool:
        return "boolean";
    case Base::Int:
    case Base::Float:
    case Base::Duration:
        return "number";
    case Base::Text:
        return "string";
    case Base::Image:
        return "TemplateName";
    case Base::Color:
        return "HexColor";
    case Base::Key:
        return "InputName";
    case Base::Point:
        return "PicturePoint";
    case Base::Region:
        return "Region";
    case Base::Component:
        return "Component";
    case Base::Any:
        return "unknown";
    case Base::Object:
        return type.name.empty() ? "unknown" : type.name;
    case Base::Struct: {
        const StructDef* def = findStruct(b.context, b.asset, type.name);
        return def == nullptr ? "Record<string, unknown>" : tsObject(b, *def);
    }
    case Base::Enum: {
        const EnumDef* def = findEnum(b.context, b.asset, type.name);
        if (def == nullptr || def->options.empty()) {
            return "string";
        }
        std::string out;
        for (const std::string& option : def->options) {
            if (!out.empty()) {
                out += " | ";
            }
            out += isCodeEnum(*def) ? enumValueText(*def, option) : jsString(option);
        }
        return out;
    }
    }
    return "unknown";
}

std::string enumOptionsArg(const Asset& asset, const Context& context, std::string_view from, std::string_view to)
{
    const std::optional<Type> source = parseType(from);
    const std::optional<Type> target = parseType(to);
    if (!source || !target) {
        return std::string();
    }
    const bool toText = source->base == Base::Enum && source->container == Container::None
                     && target->base == Base::Text && target->container == Container::None;
    if (!(target->base == Base::Enum || (source->base == Base::Enum && target->base == Base::Int) || toText)) {
        return std::string();
    }
    const EnumDef* def = findEnum(context, asset, target->base == Base::Enum ? target->name : source->name);
    if (def == nullptr || (toText && !isCodeEnum(*def))) {
        return std::string();
    }
    std::string text = ", [";
    for (const std::string& option : def->options) {
        if (isCodeEnum(*def)) {
            text += "[" + jsString(option) + ", " + enumValueText(*def, option) + "], ";
        } else {
            text += jsString(option) + ", ";
        }
    }
    return text + "]";
}

std::string inExpr(Build& b, const Graph& graph, const Node& node, std::string_view pin)
{
    const Wire* wire = wireTo(graph, node.id, pin);
    if (wire == nullptr) {
        const PinSpec* spec = inputPin(specOfNode(b, graph, node), pin);
        const std::string type = spec == nullptr ? "any" : spec->type;
        const auto found = node.values.find(std::string(pin));
        if (found != node.values.end() && !found->is_null()) {
            if (found->is_object() && found->contains("fromControl") && (*found)["fromControl"].is_string()) {
                std::string control = (*found)["fromControl"].get<std::string>();
                if (control.empty()) {
                    control = b.context.ownControl;
                }
                if (control.empty()) {
                    errorAt(b, "bp.needControl", graph.id, node.id, pin, "This block has no component yet");
                    return defaultOf(b, type);
                }
                return "globalThis.controls[" + jsString(control) + "].position";
            }
            return literalOf(b, type, *found);
        }
        if (spec != nullptr && !spec->defaultValue.is_null()) {
            return literalOf(b, type, spec->defaultValue);
        }
        return defaultOf(b, type);
    }
    const std::string expr = sourceExpr(b, graph, wire->from, 0);
    const std::string from = outputTypeOf(b, graph, wire->from);
    const std::string to = inputTypeOf(b, graph, node, pin);
    if (from != to && fit(from, to) == Fit::Convert) {
        return "__bp.convert(" + jsString(from) + ", " + jsString(to) + ", " + expr
             + enumOptionsArg(b.asset, b.context, from, to) + ")";
    }
    return expr;
}

std::string varRead(Build& b, const Graph& graph, const Node& node)
{
    const std::string variable = textData(node, "variable");
    if (variable.empty()) {
        const std::optional<std::pair<std::string, std::string>> shared =
            blueprintVariableOf(textData(node, "blueprintVar"));
        if (shared) {
            return variableCellName(shared->first, shared->second) + ".value";
        }
        const std::string profile = textData(node, "profileVar");
        if (!profile.empty()) {
            return "globalThis.vars[" + jsString(profile) + "].value";
        }
        const std::string global = textData(node, "globalVar");
        if (!global.empty()) {
            return "globalThis.globals.get(" + jsString(global) + ")";
        }
        errorAt(b, "bp.missingVariable", graph.id, node.id, "", "Choose the variable to read");
        return "null";
    }
    const Graph* owner = nullptr;
    const Variable* found = findVariable(b.asset, variable, &owner);
    if (found == nullptr || !validName(found->name)) {
        errorAt(b, "bp.missingVariable", graph.id, node.id, "", "This variable no longer exists");
        return "null";
    }
    if (b.instance && owner == nullptr) {
        return "__f.self.__bpv" + found->id;
    }
    return found->name;
}

std::string varTarget(Build& b, const Graph& graph, const Node& node)
{
    const std::string variable = textData(node, "variable");
    if (variable.empty()) {
        const std::optional<std::pair<std::string, std::string>> shared =
            blueprintVariableOf(textData(node, "blueprintVar"));
        if (shared) {
            return variableCellName(shared->first, shared->second) + ".value";
        }
        const std::string profile = textData(node, "profileVar");
        if (!profile.empty()) {
            return "globalThis.vars[" + jsString(profile) + "].value";
        }
        return std::string();
    }
    const Graph* owner = nullptr;
    const Variable* found = findVariable(b.asset, variable, &owner);
    if (found == nullptr || !validName(found->name)) {
        errorAt(b, "bp.missingVariable", graph.id, node.id, "", "This variable no longer exists");
        return std::string();
    }
    if (b.instance && owner == nullptr) {
        return "__f.self.__bpv" + found->id;
    }
    return found->name;
}

void emitEnd(Build& b)
{
    put(b, "__id = \"\";");
}

void emitNext(Build& b, const Graph& graph, const Node& node, std::string_view pin)
{
    const Wire* wire = wireFrom(graph, node.id, pin);
    if (wire == nullptr) {
        emitEnd(b);
        return;
    }
    put(b, "__id = " + jsString(wire->to.node) + ";");
    put(b, "__pin = " + jsString(wire->to.pin) + ";");
}

void emitProbe(Build& b, const Graph& graph, const Node& node)
{
    if (!b.debug) {
        return;
    }
    std::string probe = node.id;
    if (const std::size_t dot = probe.rfind('.'); dot != std::string::npos) {
        probe.erase(0, dot + 1);
    }
    const NodeSpec& spec = specOfNode(b, graph, node);
    std::string values = "{ ";
    for (const PinSpec& pin : spec.inputs) {
        if (pin.exec) {
            continue;
        }
        std::string expr = inExpr(b, graph, node, pin.id);
        const Wire* wire = wireTo(graph, node.id, pin.id);
        if (wire != nullptr) {
            PinRef ref = wire->from;
            for (int guard = 0; guard < 32; ++guard) {
                const Node* source = findNode(graph, ref.node);
                if (source == nullptr) {
                    break;
                }
                if (source->type == "reroute" && ref.pin == "out") {
                    const Wire* inner = wireTo(graph, source->id, "in");
                    if (inner == nullptr) {
                        break;
                    }
                    ref = inner->from;
                    continue;
                }
                if (source->type != "function.entry" && ref.pin != "delegate"
                    && !specOfNode(b, graph, *source).pure) {
                    expr = "__bp.raw(__f, " + jsString(ref.node) + ", " + jsString(ref.pin) + ")";
                }
                break;
            }
        }
        values += jsString(pin.id) + ": " + expr + ", ";
    }
    values += "}";
    if (b.awaiting) {
        put(b, "if (__gs.probe(" + jsString(probe) + ", " + values + ")) {");
        ++b.depth;
        put(b, "await __gs.pause(" + jsString(probe) + ");");
        --b.depth;
        put(b, "}");
        return;
    }
    put(b, "__gs.probe(" + jsString(probe) + ", " + values + ");");
}

void emitPureBody(Build& b, const Graph& graph, const Node& node)
{
    if (familyPure(b, graph, node)) {
        return;
    }
    if (node.type == "var.get") {
        put(b, "return { value: " + varRead(b, graph, node) + " };");
        return;
    }
    if (node.type == "convert") {
        const std::string from = textData(node, "from", "any");
        const std::string to = textData(node, "to", "any");
        put(b, "return { result: __bp.convert(" + jsString(from) + ", " + jsString(to) + ", "
                + inExpr(b, graph, node, "value") + enumOptionsArg(b.asset, b.context, from, to) + ") };");
        return;
    }
    if (node.type == "enum.value") {
        const EnumDef* def = findEnum(b.context, b.asset, textData(node, "enum"));
        const nlohmann::json option = node.data.contains("option") ? node.data["option"] : nlohmann::json();
        std::string text;
        if (def != nullptr && option.is_number_integer()) {
            const int index = std::max(0, option.get<int>());
            if (static_cast<std::size_t>(index) < def->options.size()) {
                text = def->options[static_cast<std::size_t>(index)];
            }
        } else if (option.is_string()) {
            text = option.get<std::string>();
        } else if (def != nullptr && !def->options.empty()) {
            text = def->options.front();
        }
        put(b, "return { value: " + (def != nullptr ? enumValueText(*def, text) : jsString(text)) + " };");
        return;
    }
    if (node.type == "struct.make") {
        const StructDef* def = findStruct(b.context, b.asset, textData(node, "struct"));
        if (def == nullptr) {
            errorAt(b, "bp.missingType", graph.id, node.id, "", "This struct no longer exists");
            put(b, "return {};");
            return;
        }
        std::string text = "return { value: { ";
        for (const Param& field : def->fields) {
            text += jsString(field.name) + ": " + inExpr(b, graph, node, field.id) + ", ";
        }
        put(b, text + "} };");
        return;
    }
    if (node.type == "struct.break") {
        const StructDef* def = findStruct(b.context, b.asset, textData(node, "struct"));
        if (def == nullptr) {
            errorAt(b, "bp.missingType", graph.id, node.id, "", "This struct no longer exists");
            put(b, "return {};");
            return;
        }
        put(b, "const __s = " + inExpr(b, graph, node, "value") + ";");
        std::string text = "return { ";
        for (const Param& field : def->fields) {
            text += jsString(field.id) + ": __s === null || __s === undefined || __s[" + jsString(field.name)
                  + "] === undefined ? " + defaultOf(b, field.type) + " : __s[" + jsString(field.name) + "], ";
        }
        put(b, text + "};");
        return;
    }
    if (node.type == "reroute") {
        put(b, "return { out: " + inExpr(b, graph, node, "in") + " };");
        return;
    }
    if (node.type == "interface.implements") {
        put(b, "return { result: __bp.implementsInterface(" + inExpr(b, graph, node, "target") + ", "
                + jsString(textData(node, "interface")) + ") };");
        return;
    }
    if (node.type == "select") {
        put(b, "return { result: (" + inExpr(b, graph, node, "condition") + " ? " + inExpr(b, graph, node, "whenTrue")
                + " : " + inExpr(b, graph, node, "whenFalse") + ") };");
        return;
    }
    if (node.type == "math.expression") {
        const std::string expression = textData(node, "expression");
        MathParser parser(b, graph, node, expression);
        Part result;
        if (!parser.parse(result)) {
            errorAt(b, "bp.badExpression", graph.id, node.id, "",
                    "This version does not understand the expression “{0}”", expression);
            put(b, "return { result: 0 };");
            return;
        }
        put(b, "return { result: " + result.text + " };");
        return;
    }
    if (node.type == "call.api" || node.type == "get.api" || node.type == "call.control" || node.type == "get.control"
        || node.type == "call.function" || node.type == "call.library" || node.type == "call.blueprint") {
        emitPureCall(b, graph, node, planOf(b, graph, node));
        return;
    }
    errorAt(b, "bp.unknownNode", graph.id, node.id, "", "This version cannot compile “{0}”", node.type);
    put(b, "return {};");
}

void emitCase(Build& b, const Graph& graph, const Node& node, std::string_view runner)
{
    const std::string id = jsString(node.id);
    const std::string waited = b.awaiting ? "await " : "";
    put(b, "case " + id + ": {");
    ++b.depth;
    put(b, "__bp.step(__r, " + id + ", " + jsString(titleOf(b, graph, node)) + ");");
    put(b, "const __e = __bp.memo();");
    emitProbe(b, graph, node);
    const std::string& type = node.type;
    const std::string leave = graph.kind == GraphKind::Function ? "return __ret;" : "return;";
    if (familyExec(b, graph, node, runner)) {
    } else if (type.starts_with("event.") || type == "default.action") {
        emitEventPayload(b, graph, node);
        emitNext(b, graph, node, "then");
    } else if (type == "function.entry" || type == "state.entry") {
        emitNext(b, graph, node, "then");
    } else if (type == "function.return") {
        for (const PinSpec& pin : specOfNode(b, graph, node).inputs) {
            if (pin.exec) {
                continue;
            }
            put(b, "__ret[" + jsString(pin.id) + "] = " + inExpr(b, graph, node, pin.id) + ";");
        }
        put(b, "return __ret;");
    } else if (type == "flow.branch") {
        put(b, "if (" + inExpr(b, graph, node, "condition") + ") {");
        ++b.depth;
        emitNext(b, graph, node, "true");
        --b.depth;
        put(b, "} else {");
        ++b.depth;
        emitNext(b, graph, node, "false");
        --b.depth;
        put(b, "}");
    } else if (type == "flow.sequence") {
        const int given = intData(node, "count", 2);
        const int count = given >= 2 && given <= 16 ? given : 2;
        put(b, waited + "__bp.sequence(__r, [");
        ++b.depth;
        for (int index = 0; index < count; ++index) {
            const Wire* wire = wireFrom(graph, node.id, "o" + std::to_string(index));
            if (wire == nullptr) {
                put(b, "null,");
                continue;
            }
            put(b, "(__t) => " + std::string(runner) + "(__f, __t, " + jsString(wire->to.node) + ", "
                    + jsString(wire->to.pin) + ", undefined),");
        }
        --b.depth;
        put(b, "]);");
        put(b, leave);
    } else if (type == "flow.forEach" || type == "flow.forLoop" || type == "flow.while") {
        const Wire* body = wireFrom(graph, node.id, "body");
        if (type == "flow.forEach") {
            put(b, "const __l = " + inExpr(b, graph, node, "list") + ";");
            put(b, "const __items = Array.isArray(__l) ? __l : (__l !== null && __l !== undefined "
                    "&& typeof __l[Symbol.iterator] === \"function\" ? Array.from(__l) : []);");
            put(b, "for (let __i = 0; __i < __items.length; __i += 1) {");
        } else if (type == "flow.forLoop") {
            put(b, "const __first = Math.trunc(Number(" + inExpr(b, graph, node, "first") + ") || 0);");
            put(b, "const __last = Math.trunc(Number(" + inExpr(b, graph, node, "last") + ") || 0);");
            put(b, "for (let __i = __first; __i <= __last; __i += 1) {");
        } else {
            put(b, "for (;;) {");
        }
        ++b.depth;
        if (type == "flow.while") {
            put(b, "const __e = __bp.memo();");
            put(b, "if (!(" + inExpr(b, graph, node, "condition") + ")) {");
            ++b.depth;
            put(b, "break;");
            --b.depth;
            put(b, "}");
        }
        if (body == nullptr) {
            put(b, "break;");
        } else {
            put(b, "if (__bp.stopped(__r)) " + leave);
            if (type == "flow.forEach") {
                put(b, "__f.out[" + id + "] = { item: __items[__i], index: __i };");
            } else {
                put(b, "__f.out[" + id + "] = { index: __i };");
            }
            if (b.awaiting) {
                put(b, "const __t = await __bp.turn(__r, (__q) => " + std::string(runner) + "(__f, __q, "
                        + jsString(body->to.node) + ", " + jsString(body->to.pin) + ", undefined));");
            } else {
                put(b, "const __t = __bp.path(__f, __r);");
                put(b, "__t.loop = __t;");
                put(b, std::string(runner) + "(__f, __t, " + jsString(body->to.node) + ", "
                        + jsString(body->to.pin) + ", undefined);");
            }
            put(b, "if (__t.broken) {");
            ++b.depth;
            put(b, "break;");
            --b.depth;
            put(b, "}");
        }
        --b.depth;
        put(b, "}");
        emitNext(b, graph, node, "done");
    } else if (type == "flow.break") {
        put(b, "__bp.break(__r);");
        put(b, leave);
    } else if (type == "flow.stop") {
        put(b, "__bp.stop(__f);");
        put(b, leave);
    } else if (type == "task.progress") {
        put(b, "__bp.progress(" + inExpr(b, graph, node, "text") + ");");
        emitNext(b, graph, node, "then");
    } else if (type == "call.super") {
        const std::string method = textData(node, "method");
        const CodeMethod* found = method.empty() ? nullptr : findCodeMethod(b.context, method);
        if (found == nullptr) {
            errorAt(b, "bp.missingExternal", graph.id, node.id, "", "“%1” does not exist", method);
            emitEnd(b);
        } else {
            std::string arguments;
            for (const Param& param : found->params) {
                if (!arguments.empty()) {
                    arguments += ", ";
                }
                arguments += inExpr(b, graph, node, param.id);
            }
            const std::string call = "__f.self.__bpSuper." + method + "(" + arguments + ")";
            if (found->returnType.empty()) {
                put(b, std::string(found->latent ? "await " : "") + call + ";");
            } else {
                put(b, std::string("const __s = ") + (found->latent ? "await " : "") + call + ";");
                put(b, "__f.out[" + id + "] = { \"result\": __s };");
            }
            emitNext(b, graph, node, "then");
        }
    } else if (type == "flow.delay" || type == "flow.retriggerableDelay") {
        if (b.awaiting) {
            put(b, "const __w = __bp.delay(__f, " + id + ", " + inExpr(b, graph, node, "duration") + ", "
                    + (type == "flow.retriggerableDelay" ? "true" : "false") + ");");
            put(b, "if (__w === null) {");
            ++b.depth;
            emitEnd(b);
            --b.depth;
            put(b, "} else {");
            ++b.depth;
            put(b, "__bp.wait(__r);");
            put(b, "await __w;");
            put(b, "if (__bp.stopped(__r)) " + leave);
            emitNext(b, graph, node, "then");
            --b.depth;
            put(b, "}");
        } else {
            emitNext(b, graph, node, "then");
        }
    } else if (type == "flow.doOnce") {
        put(b, "if (__pin === \"reset\") {");
        ++b.depth;
        put(b, "__bp.resetOnce(__bpN, " + id + ");");
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        put(b, "if (__bp.doOnce(__bpN, " + id + ", " + boolText(boolData(node, "startClosed")) + ")) {");
        ++b.depth;
        emitNext(b, graph, node, "then");
        --b.depth;
        put(b, "} else {");
        ++b.depth;
        emitEnd(b);
        --b.depth;
        put(b, "}");
    } else if (type == "flow.doN") {
        put(b, "if (__pin === \"reset\") {");
        ++b.depth;
        put(b, "__bp.resetDoN(__bpN, " + id + ");");
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        put(b, "const __n = __bp.doN(__bpN, " + id + ", " + inExpr(b, graph, node, "n") + ");");
        put(b, "__f.out[" + id + "] = { counter: __n };");
        put(b, "if (__n > 0) {");
        ++b.depth;
        emitNext(b, graph, node, "then");
        --b.depth;
        put(b, "} else {");
        ++b.depth;
        emitEnd(b);
        --b.depth;
        put(b, "}");
    } else if (type == "flow.flipFlop") {
        put(b, "const __a = __bp.flipFlop(__bpN, " + id + ");");
        put(b, "__f.out[" + id + "] = { isA: __a };");
        put(b, "if (__a) {");
        ++b.depth;
        emitNext(b, graph, node, "a");
        --b.depth;
        put(b, "} else {");
        ++b.depth;
        emitNext(b, graph, node, "b");
        --b.depth;
        put(b, "}");
    } else if (type == "flow.gate") {
        put(b, "const __g = __bp.gate(__bpN, " + id + ", " + boolText(boolData(node, "startClosed")) + ");");
        put(b, "if (__pin === \"open\") {");
        ++b.depth;
        put(b, "__g.open = true;");
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        put(b, "if (__pin === \"close\") {");
        ++b.depth;
        put(b, "__g.open = false;");
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        put(b, "if (__pin === \"toggle\") {");
        ++b.depth;
        put(b, "__g.open = !__g.open;");
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        put(b, "if (__g.open) {");
        ++b.depth;
        emitNext(b, graph, node, "exit");
        --b.depth;
        put(b, "} else {");
        ++b.depth;
        emitEnd(b);
        --b.depth;
        put(b, "}");
    } else if (type == "flow.multiGate") {
        put(b, "if (__pin === \"reset\") {");
        ++b.depth;
        put(b, "delete __bpN[" + id + "];");
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        const int givenCount = intData(node, "count", 2);
        const int count = givenCount >= 2 && givenCount <= 16 ? givenCount : 2;
        put(b, "const __index = __bp.multiGate(__bpN, " + id + ", " + std::to_string(count) + ", "
                + boolText(boolData(node, "random")) + ", " + boolText(boolData(node, "loop")) + ", "
                + std::to_string(std::max(0, intData(node, "startIndex", 0))) + ");");
        put(b, "switch (__index) {");
        ++b.depth;
        for (int index = 0; index < count; ++index) {
            put(b, "case " + std::to_string(index) + ": {");
            ++b.depth;
            emitNext(b, graph, node, "o" + std::to_string(index));
            put(b, "break;");
            --b.depth;
            put(b, "}");
        }
        put(b, "default: {");
        ++b.depth;
        emitEnd(b);
        put(b, "break;");
        --b.depth;
        put(b, "}");
        --b.depth;
        put(b, "}");
    } else if (type == "flow.switch") {
        const std::string on = textData(node, "on", "int");
        const EnumDef* def = on.starts_with("enum:") ? findEnum(b.context, b.asset, on.substr(5)) : nullptr;
        put(b, "const __v = " + inExpr(b, graph, node, "value") + ";");
        const auto cases = node.data.find("cases");
        std::vector<std::string> texts;
        if (cases != node.data.end() && cases->is_array()) {
            for (const nlohmann::json& item : *cases) {
                if (item.is_string()) {
                    const std::string option = item.get<std::string>();
                    texts.push_back(def != nullptr ? enumValueText(*def, option) : jsString(option));
                } else if (item.is_number_integer() && def != nullptr) {
                    const int index = std::max(0, item.get<int>());
                    texts.push_back(index < static_cast<int>(def->options.size())
                                        ? enumValueText(*def, def->options[static_cast<std::size_t>(index)])
                                        : jsString(std::to_string(index)));
                } else if (item.is_number()) {
                    texts.push_back(numberText(item.get<double>()));
                } else {
                    texts.push_back("null");
                }
            }
        }
        if (texts.empty() && def != nullptr) {
            for (const std::string& option : def->options) {
                texts.push_back(enumValueText(*def, option));
            }
        }
        if (texts.empty()) {
            emitNext(b, graph, node, "default");
        } else {
            for (std::size_t index = 0; index < texts.size(); ++index) {
                put(b, std::string(index == 0 ? "if" : "} else if") + " (__v === " + texts[index] + ") {");
                ++b.depth;
                emitNext(b, graph, node, "c" + std::to_string(index));
                --b.depth;
            }
            put(b, "} else {");
            ++b.depth;
            emitNext(b, graph, node, "default");
            --b.depth;
            put(b, "}");
        }
    } else if (type == "flow.machine") {
        const std::string machineId = textData(node, "machine");
        const Graph* machine = findGraph(b.asset, machineId);
        if (machine == nullptr || machine->kind != GraphKind::Machine) {
            errorAt(b, "bp.missingMachine", graph.id, node.id, "", "This state machine no longer exists");
            emitEnd(b);
        } else {
            std::string start;
            std::vector<const Node*> states;
            for (const Node& each : machine->nodes) {
                if (each.type != "machine.state") {
                    continue;
                }
                states.push_back(&each);
                if (boolData(each, "start") && start.empty()) {
                    start = stateNameOf(b, *machine, textData(each, "state"));
                }
            }
            if (!states.empty() && start.empty()) {
                start = stateNameOf(b, *machine, textData(*states.front(), "state"));
            }
            if (states.empty()) {
                errorAt(b, "bp.missingMachine", graph.id, node.id, "", "This state machine has no states");
                emitEnd(b);
            } else {
                if (b.awaiting) {
                    put(b, "__bp.wait(__r);");
                }
                put(b, waited + "globalThis.machine({");
                ++b.depth;
                for (const Node* each : states) {
                    const std::string state = textData(*each, "state");
                    const Graph* target = findGraph(b.asset, state);
                    const Node* entry = target == nullptr ? nullptr : entryOf(*target);
                    if (target == nullptr || entry == nullptr) {
                        errorAt(b, "bp.missingState", machine->id, each->id, "", "This state no longer exists");
                        continue;
                    }
                    put(b, jsString(stateNameOf(b, *machine, state)) + ": (__to) => {");
                    ++b.depth;
                    put(b, "__f.to = __to;");
                    put(b, "return " + stateRunnerName(target->id) + "(__f, __bp.path(__f), " + jsString(entry->id)
                            + ", \"\", undefined);");
                    --b.depth;
                    put(b, "},");
                }
                --b.depth;
                put(b, "}, { start: " + jsString(start) + ", name: " + jsString(machine->name) + " });");
                put(b, "if (__bp.stopped(__r)) " + leave);
                emitNext(b, graph, node, "then");
            }
        }
    } else if (type == "state.goto") {
        const std::string state = textData(node, "state");
        const std::string name = stateNameOf(b, graph, state);
        if (name.empty() || findGraph(b.asset, state) == nullptr) {
            errorAt(b, "bp.missingState", graph.id, node.id, "", "This state no longer exists");
            put(b, leave);
        } else {
            put(b, "return __f.to[" + jsString(name) + "](" + inExpr(b, graph, node, "reason") + ");");
        }
    } else if (type == "state.finish") {
        put(b, leave);
    } else if (type == "var.set") {
        emitAssign(b, graph, node, inExpr(b, graph, node, "value"));
        put(b, "__f.out[" + id + "] = { result: __v };");
        emitNext(b, graph, node, "then");
    } else if (type == "set.api" || type == "set.control") {
        const std::string target = type == "set.api" ? propertyPath(b, graph, node, textData(node, "member"))
                                                     : controlPath(b, graph, node, textData(node, "member"));
        const std::string value = inExpr(b, graph, node, "value");
        if (target.empty()) {
            put(b, "const __v = " + value + ";");
        } else {
            put(b, "const __v = " + value + ";");
            put(b, target + " = __v;");
        }
        emitNext(b, graph, node, "then");
    } else if (type == "call.interface") {
        const std::string iface = textData(node, "interface");
        const std::string function = textData(node, "function");
        const InterfaceInfo* info = findInterface(b.context, iface);
        const InterfaceFunction* target = info != nullptr ? findInterfaceFunction(*info, function) : nullptr;
        if (target == nullptr) {
            errorAt(b, "bp.missingInterface", graph.id, node.id, "",
                    "Cannot find the blueprint interface “%1”", iface);
            emitEnd(b);
        } else {
            std::string call = "__bp.interfaceCall(";
            bool chosenMissing = false;
            const Wire* incoming = wireTo(graph, node.id, "target");
            if (incoming != nullptr) {
                call += inExpr(b, graph, node, "target");
            } else {
                std::string chosen;
                if (node.values.is_object()) {
                    const auto given = node.values.find("target");
                    if (given != node.values.end() && given->is_string()) {
                        chosen = given->get<std::string>();
                    }
                }
                if (chosen.empty()) {
                    chosen = interfaceTargetsOf(b.asset, b.context, iface).fallback;
                }
                if (chosen.empty()) {
                    errorAt(b, "bp.noInterfaceTarget", graph.id, node.id, "target",
                            "Choose the component this call works on, since nothing here implements “%1”", iface);
                    emitEnd(b);
                    chosenMissing = true;
                } else {
                    call += "globalThis.controls[" + jsString(chosen) + "]";
                }
            }
            if (!chosenMissing) {
                call += ", " + jsString(iface) + ", " + jsString(function) + ", [";
                for (const Param& param : target->inputs) {
                    call += inExpr(b, graph, node, param.id) + ", ";
                }
                call += "])";
                put(b, "const __ir = " + std::string(b.awaiting ? "await " : "") + call + ";");
                if (!target->outputs.empty()) {
                    put(b, "if (__ir !== null) {");
                    ++b.depth;
                    std::string text = "__f.out[" + id + "] = { ";
                    for (std::size_t index = 0; index < target->outputs.size(); ++index) {
                        text += jsString(target->outputs[index].id) + ": __ir[" + std::to_string(index) + "], ";
                    }
                    put(b, text + "};");
                    --b.depth;
                    put(b, "}");
                }
                emitNext(b, graph, node, "then");
            }
        }
    } else if (type == "call.event") {
        const std::string event = textData(node, "event");
        const Node* target = findNode(b.asset, event);
        if (target == nullptr || target->type != "event.custom") {
            errorAt(b, "bp.missingEvent", graph.id, node.id, "", "This event no longer exists");
            emitEnd(b);
        } else {
            std::string args = "[";
            const auto params = target->data.find("params");
            if (params != target->data.end() && params->is_array()) {
                bool first = true;
                for (const nlohmann::json& item : *params) {
                    const std::string pin = item.is_object() ? item.value("id", std::string()) : std::string();
                    if (pin.empty()) {
                        continue;
                    }
                    if (!first) {
                        args += ", ";
                    }
                    first = false;
                    args += inExpr(b, graph, node, pin);
                }
            }
            put(b, std::string(b.awaiting ? "await " : "") + eventRef(b, event) + ".start(" + args + "]);");
            emitNext(b, graph, node, "then");
        }
    } else if (type == "dispatcher.call") {
        const std::string dispatcher = textData(node, "dispatcher");
        std::string args = "[";
        bool first = true;
        for (const Dispatcher& each : b.asset.dispatchers) {
            if (each.id != dispatcher) {
                continue;
            }
            for (const Param& param : each.params) {
                if (!first) {
                    args += ", ";
                }
                first = false;
                args += inExpr(b, graph, node, param.id);
            }
        }
        put(b, std::string(b.awaiting ? "await " : "") + dispatcherRef(b, dispatcher) + ".emit(" + args + "]);");
        emitNext(b, graph, node, "then");
    } else if (type == "dispatcher.bind" || type == "dispatcher.unbind") {
        const std::string dispatcher = textData(node, "dispatcher");
        const std::string method = type == "dispatcher.bind" ? ".bind(" : ".unbind(";
        put(b, dispatcherRef(b, dispatcher) + method + inExpr(b, graph, node, "event") + ");");
        emitNext(b, graph, node, "then");
    } else if (type == "dispatcher.unbindAll") {
        put(b, dispatcherRef(b, textData(node, "dispatcher")) + ".unbindAll();");
        emitNext(b, graph, node, "then");
    } else if (type == "reroute") {
        emitNext(b, graph, node, "out");
    } else if (type == "flow.timeline") {
        emitTimelineEntry(b, graph, node);
    } else if (type == "call.api" || type == "get.api" || type == "call.control" || type == "get.control"
               || type == "call.function" || type == "call.library" || type == "call.blueprint") {
        const Plan plan = planOf(b, graph, node);
        if (!plan.valid) {
            emitEnd(b);
        } else {
            emitCallResult(b, graph, node, plan);
            emitNext(b, graph, node, "then");
        }
    } else {
        errorAt(b, "bp.unknownNode", graph.id, node.id, "", "This version cannot compile “{0}”", node.type);
        emitEnd(b);
    }
    --b.depth;
    put(b, "break;");
    put(b, "}");
}

namespace {

void emitPureHelpers(Build& b, const Graph& graph)
{
    for (const Node& node : graph.nodes) {
        if (!specOfNode(b, graph, node).pure) {
            continue;
        }
        put(b, "function " + pureName(node.id) + "(__f, __e) {");
        ++b.depth;
        emitPureBody(b, graph, node);
        --b.depth;
        put(b, "}");
    }
}

void emitSwitch(Build& b, const Graph& graph, std::string_view runner, bool declare)
{
    const std::string leave = graph.kind == GraphKind::Function ? "return __ret;" : "return;";
    if (declare) {
        put(b, "let __id = __start;");
        put(b, "let __pin = __startPin;");
    }
    put(b, "while (__id !== \"\") {");
    ++b.depth;
    put(b, "if (__bp.stopped(__r)) " + leave);
    put(b, "const __cur = __id;");
    put(b, "try {");
    ++b.depth;
    put(b, "switch (__cur) {");
    ++b.depth;
    for (const Node& node : graph.nodes) {
        if (specOfNode(b, graph, node).pure) {
            continue;
        }
        emitCase(b, graph, node, runner);
    }
    put(b, "default: {");
    ++b.depth;
    emitEnd(b);
    put(b, "break;");
    --b.depth;
    put(b, "}");
    --b.depth;
    put(b, "}");
    --b.depth;
    put(b, "} catch (__error) {");
    ++b.depth;
    put(b, "throw __bp.blame(__error, __cur);");
    --b.depth;
    put(b, "}");
    --b.depth;
    put(b, "}");
    if (graph.kind == GraphKind::Function) {
        put(b, "return __ret;");
    }
}

}

void emitGraph(Build& b, const Graph& graph)
{
    if (graph.kind == GraphKind::Machine) {
        return;
    }
    const bool isFunction = graph.kind == GraphKind::Function;
    if (isFunction && graph.pure) {
        std::string params = "__f";
        for (const Param& param : graph.inputs) {
            params += ", " + param.name;
        }
        put(b, "function " + functionName(graph.id) + "(" + params + ") {");
        ++b.depth;
        put(b, "const __e = __bp.memo();");
        for (const Variable& local : graph.locals) {
            if (validName(local.name)) {
                put(b, "let " + local.name + " = " + localInit(b, local) + ";");
            }
        }
        emitPureHelpers(b, graph);
        const Node* ret = nullptr;
        for (const Node& node : graph.nodes) {
            if (node.type == "function.return") {
                ret = &node;
                break;
            }
        }
        std::string text = "return {";
        for (const Param& param : graph.outputs) {
            text += " " + jsString(param.id) + ": "
                  + (ret == nullptr ? defaultOf(b, param.type) : inExpr(b, graph, *ret, param.id)) + ",";
        }
        put(b, text + " };");
        --b.depth;
        put(b, "}");
        return;
    }
    std::set<std::string, std::less<>> visiting;
    const bool async = isFunction ? graphAsync(b, graph, visiting) : true;
    b.awaiting = async;
    std::string params = "__f";
    if (isFunction) {
        for (const Param& param : graph.inputs) {
            params += ", " + param.name;
        }
    } else {
        params += ", __r, __id, __pin, __x";
    }
    const std::string name = isFunction ? functionName(graph.id)
                                        : graph.kind == GraphKind::State ? stateRunnerName(graph.id)
                                                                         : runnerName(graph.id);
    put(b, std::string(async ? "async " : "") + "function " + name + "(" + params + ") {");
    ++b.depth;
    if (b.debug) {
        put(b, "const __gsf = __gs.enter(" + jsString(graph.id) + ");");
        put(b, "try {");
        ++b.depth;
    }
    if (isFunction) {
        std::string text = "const __ret = {";
        for (const Param& param : graph.outputs) {
            text += " " + jsString(param.id) + ": " + defaultOf(b, param.type) + ",";
        }
        put(b, text + " };");
        for (const Variable& local : graph.locals) {
            if (validName(local.name)) {
                put(b, "let " + local.name + " = " + localInit(b, local) + ";");
            }
        }
    }
    emitPureHelpers(b, graph);
    if (isFunction) {
        put(b, std::string(async ? "async " : "") + "function __step(__r, __start, __startPin, __x) {");
        ++b.depth;
        emitSwitch(b, graph, "__step", true);
        --b.depth;
        put(b, "}");
        const Node* entry = entryOf(graph);
        const Wire* start = entry == nullptr ? nullptr : wireFrom(graph, entry->id, "then");
        put(b, "return __step(__bp.path(__f), "
                + (start == nullptr ? std::string("\"\"") : jsString(start->to.node)) + ", "
                + (start == nullptr ? std::string("\"\"") : jsString(start->to.pin)) + ", undefined);");
    } else {
        emitSwitch(b, graph, name, false);
    }
    if (b.debug) {
        --b.depth;
        put(b, "} finally {");
        ++b.depth;
        put(b, "__gs.exit(__gsf);");
        --b.depth;
        put(b, "}");
    }
    --b.depth;
    put(b, "}");
}

}
