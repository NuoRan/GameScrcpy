#include "Families.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kIs = "valid.is";
constexpr std::string_view kBranch = "valid.branch";
constexpr std::string_view kOr = "valid.or";

bool isType(const Node& node, std::string_view type)
{
    return std::string_view(node.type) == type;
}

bool specValid(const Asset& asset, const Graph&, const Node& node, const Context& context, NodeSpec& spec)
{
    if (isType(node, kIs)) {
        spec.tone = Tone::Pure;
        spec.icon = "circle-check";
        spec.pure = true;
        spec.title = nodeText(context, "node:isValid", "Is Valid");
        spec.inputs.push_back(
            dataPinOf("value", nodeText(context, "pin:value", "Value"), "any", false, asset, context));
        spec.outputs.push_back(
            dataPinOf("valid", nodeText(context, "pin:valid", "Valid"), "bool", false, asset, context));
        return true;
    }
    if (isType(node, kBranch)) {
        spec.tone = Tone::Flow;
        spec.icon = "workflow";
        spec.title = nodeText(context, "node:validBranch", "Is Valid Branch");
        spec.inputs.push_back(execPinOf("exec", ""));
        spec.inputs.push_back(
            dataPinOf("value", nodeText(context, "pin:value", "Value"), "any", false, asset, context));
        spec.outputs.push_back(execPinOf("isValid", nodeText(context, "pin:isValid", "Is Valid")));
        spec.outputs.push_back(execPinOf("isNotValid", nodeText(context, "pin:isNotValid", "Is Not Valid")));
        return true;
    }
    if (isType(node, kOr)) {
        spec.tone = Tone::Pure;
        spec.icon = "circle-check";
        spec.pure = true;
        spec.title = nodeText(context, "node:validOr", "Value or Fallback");
        PinSpec value = dataPinOf("value", nodeText(context, "pin:value", "Value"), "any", false, asset, context);
        value.group = "value";
        spec.inputs.push_back(std::move(value));
        PinSpec fallback =
            dataPinOf("fallback", nodeText(context, "pin:fallback", "Fallback"), "any", false, asset, context);
        fallback.group = "value";
        spec.inputs.push_back(std::move(fallback));
        PinSpec result = dataPinOf("result", nodeText(context, "pin:result", "Result"), "any", false, asset, context);
        result.group = "value";
        spec.outputs.push_back(std::move(result));
        return true;
    }
    return false;
}

void catalogValid(const Asset&, const Graph&, const Context&, std::vector<FamilyEntry>& entries)
{
    FamilyEntry is;
    is.id = std::string(kIs);
    is.group = "flow";
    is.node.type = std::string(kIs);
    is.english = "Is Valid";
    is.keywords = "null undefined empty valid found 有没有 为空 找到";
    entries.push_back(std::move(is));
    FamilyEntry branch;
    branch.id = std::string(kBranch);
    branch.group = "flow";
    branch.node.type = std::string(kBranch);
    branch.english = "Is Valid Branch";
    branch.keywords = "is valid is not valid branch null 有没有 为空 有效 无效";
    entries.push_back(std::move(branch));
    FamilyEntry either;
    either.id = std::string(kOr);
    either.group = "flow";
    either.node.type = std::string(kOr);
    either.english = "Value or Fallback";
    either.keywords = "fallback default null empty 默认 为空 取值";
    entries.push_back(std::move(either));
}

bool pureValid(Build& b, const Graph& graph, const Node& node)
{
    if (isType(node, kIs)) {
        put(b, "return { valid: __bp.valid.is(" + inExpr(b, graph, node, "value") + ") };");
        return true;
    }
    if (isType(node, kOr)) {
        put(b, "return { result: __bp.valid.or(" + inExpr(b, graph, node, "value") + ", "
                + inExpr(b, graph, node, "fallback") + ") };");
        return true;
    }
    return false;
}

bool execValid(Build& b, const Graph& graph, const Node& node, std::string_view)
{
    if (!isType(node, kBranch)) {
        return false;
    }
    put(b, "if (__bp.valid.is(" + inExpr(b, graph, node, "value") + ")) {");
    ++b.depth;
    emitNext(b, graph, node, "isValid");
    --b.depth;
    put(b, "} else {");
    ++b.depth;
    emitNext(b, graph, node, "isNotValid");
    --b.depth;
    put(b, "}");
    return true;
}

void checkValid(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                std::vector<Diagnostic>& out)
{
    if (!isType(node, kOr)) {
        return;
    }
    const std::string value = resolvedType(asset, graph, node, "value", context);
    const std::string fallback = resolvedType(asset, graph, node, "fallback", context);
    if (value.empty() || fallback.empty() || value == "any" || fallback == "any") {
        return;
    }
    if (fit(value, fallback) != Fit::None || fit(fallback, value) != Fit::None) {
        return;
    }
    out.push_back(Diagnostic{.severity = Severity::Warning,
                             .code = "bp.validMismatch",
                             .graph = graph.id,
                             .node = node.id,
                             .pin = {},
                             .text = nodeText(context, "diag:validMismatch",
                                              "The value and the fallback are of different types")});
}

}

const Family& validFamily()
{
    static const Family family{.spec = &specValid,
                               .catalog = &catalogValid,
                               .fields = nullptr,
                               .edit = nullptr,
                               .pure = &pureValid,
                               .exec = &execValid,
                               .hidesApi = nullptr,
                               .check = &checkValid};
    return family;
}

}
