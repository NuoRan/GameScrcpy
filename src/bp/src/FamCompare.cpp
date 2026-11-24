#include "Families.h"

#include "CodeTypes.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::array<std::string_view, 6> kComparisons{"compare.equal",   "compare.notEqual", "compare.less",
                                                       "compare.lessEqual", "compare.greater",  "compare.greaterEqual"};

constexpr std::array<std::string_view, 6> kBooleans{"bool.and", "bool.or", "bool.not", "bool.xor", "bool.nand", "bool.nor"};

constexpr std::string_view kValueGroup = "value";

bool isComparison(std::string_view type)
{
    return std::find(kComparisons.begin(), kComparisons.end(), type) != kComparisons.end();
}

bool isOrdering(std::string_view type)
{
    return type == "compare.less" || type == "compare.lessEqual" || type == "compare.greater"
        || type == "compare.greaterEqual";
}

bool isBoolean(std::string_view type)
{
    return std::find(kBooleans.begin(), kBooleans.end(), type) != kBooleans.end();
}

bool isArity(std::string_view type)
{
    return type == "bool.and" || type == "bool.or";
}

std::string padTitle(const Context& context, std::string_view type)
{
    if (type == "compare.equal") {
        return nodeText(context, "node:compareEqual", "Equal");
    }
    if (type == "compare.notEqual") {
        return nodeText(context, "node:compareNotEqual", "Not Equal");
    }
    if (type == "compare.less") {
        return nodeText(context, "node:compareLess", "Less Than");
    }
    if (type == "compare.lessEqual") {
        return nodeText(context, "node:compareLessEqual", "Less or Equal");
    }
    if (type == "compare.greater") {
        return nodeText(context, "node:compareGreater", "Greater Than");
    }
    if (type == "compare.greaterEqual") {
        return nodeText(context, "node:compareGreaterEqual", "Greater or Equal");
    }
    if (type == "compare.nearlyEqual") {
        return nodeText(context, "node:compareNearly", "Nearly Equal");
    }
    return nodeText(context, "node:compareInRange", "In Range");
}

std::string booleanTitle(const Context& context, std::string_view type)
{
    if (type == "bool.and") {
        return nodeText(context, "node:boolAnd", "AND");
    }
    if (type == "bool.or") {
        return nodeText(context, "node:boolOr", "OR");
    }
    if (type == "bool.not") {
        return nodeText(context, "node:boolNot", "NOT");
    }
    if (type == "bool.xor") {
        return nodeText(context, "node:boolXor", "XOR");
    }
    if (type == "bool.nand") {
        return nodeText(context, "node:boolNand", "NAND");
    }
    return nodeText(context, "node:boolNor", "NOR");
}

int countOf(const Node& node, int fallback)
{
    const int count = static_cast<int>(numberData(node, "count", fallback));
    return count >= 2 && count <= 8 ? count : fallback;
}

bool countOutOfRange(const Node& node)
{
    const bool counted =
        isArity(node.type) || (node.type == "compare.select" && textData(node, "on", "int") == "int");
    if (!counted || !node.data.is_object() || !node.data.contains("count")) {
        return false;
    }
    const nlohmann::json& given = node.data.at("count");
    const int count = given.is_number() ? static_cast<int>(given.get<double>()) : 0;
    return !given.is_number() || count < 2 || count > 8;
}

std::string countRangeText(const Context& context)
{
    return fillTemplate(nodeText(context, "diag:countRange", "The count must be from %1 to %2"), "2", "8");
}

std::string letterOf(int index)
{
    return std::string(1, static_cast<char>('a' + index));
}

std::string caseText(const nlohmann::json& data)
{
    std::string text;
    if (!data.is_object()) {
        return text;
    }
    const auto found = data.find("cases");
    if (found == data.end() || !found->is_array()) {
        return text;
    }
    for (const nlohmann::json& entry : *found) {
        if (!entry.is_string() || entry.get<std::string>().empty()) {
            continue;
        }
        if (!text.empty()) {
            text += ", ";
        }
        text += entry.get<std::string>();
    }
    return text;
}

std::string trimmed(std::string_view text)
{
    std::size_t first = 0;
    std::size_t last = text.size();
    const auto space = [](char character) {
        return character == ' ' || character == '\t' || character == '\r' || character == '\n';
    };
    while (first < last && space(text[first])) {
        ++first;
    }
    while (last > first && space(text[last - 1])) {
        --last;
    }
    return std::string(text.substr(first, last - first));
}

std::vector<std::string> splitCases(std::string_view text)
{
    std::vector<std::string> result;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t comma = text.find(',', at);
        const std::size_t end = comma == std::string_view::npos ? text.size() : comma;
        std::string piece = trimmed(text.substr(at, end - at));
        if (!piece.empty()) {
            result.push_back(std::move(piece));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        at = comma + 1;
    }
    return result;
}

std::vector<std::string> optionKeys(const Context& context, const Asset& asset, const nlohmann::json& data)
{
    std::vector<std::string> keys;
    std::string on = "int";
    if (data.is_object()) {
        const auto found = data.find("on");
        if (found != data.end() && found->is_string()) {
            on = found->get<std::string>();
        }
    }
    if (on.starts_with("enum:")) {
        const EnumDef* def = findEnum(context, asset, on.substr(5));
        if (def != nullptr) {
            keys = def->options;
        }
        return keys;
    }
    if (on == "text") {
        if (data.is_object()) {
            const auto found = data.find("cases");
            if (found != data.end() && found->is_array()) {
                for (const nlohmann::json& entry : *found) {
                    if (entry.is_string() && !entry.get<std::string>().empty()) {
                        keys.push_back(entry.get<std::string>());
                    }
                }
            }
        }
        return keys;
    }
    int count = 2;
    if (data.is_object()) {
        const auto found = data.find("count");
        if (found != data.end() && found->is_number()) {
            const int given = static_cast<int>(found->get<double>());
            if (given >= 2 && given <= 8) {
                count = given;
            }
        }
    }
    for (int index = 0; index < count; ++index) {
        keys.push_back(std::to_string(index));
    }
    return keys;
}

void pruneWires(Graph& graph, const Node& node, const NodeSpec& spec)
{
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
    for (const PinSpec& pin : spec.inputs) {
        inputs.push_back(pin.id);
    }
    for (const PinSpec& pin : spec.outputs) {
        outputs.push_back(pin.id);
    }
    const std::string id = node.id;
    std::erase_if(graph.wires, [&id, &inputs, &outputs](const Wire& wire) {
        if (wire.from.node == id) {
            return std::find(outputs.begin(), outputs.end(), wire.from.pin) == outputs.end();
        }
        if (wire.to.node == id) {
            return std::find(inputs.begin(), inputs.end(), wire.to.pin) == inputs.end();
        }
        return false;
    });
}

void remapOptionWires(Graph& graph, const std::string& nodeId, const std::vector<std::string>& before,
                      const std::vector<std::string>& after)
{
    for (Wire& wire : graph.wires) {
        if (wire.to.node != nodeId || !wire.to.pin.starts_with('c')) {
            continue;
        }
        const std::string digits = wire.to.pin.substr(1);
        if (digits.empty() || digits.size() > 6 || digits.find_first_not_of("0123456789") != std::string::npos) {
            continue;
        }
        const std::size_t index = static_cast<std::size_t>(std::stoul(digits));
        if (index >= before.size()) {
            wire.to.pin.clear();
            continue;
        }
        const auto found = std::find(after.begin(), after.end(), before[index]);
        wire.to.pin = found == after.end() ? std::string() : "c" + std::to_string(found - after.begin());
    }
    std::erase_if(graph.wires, [](const Wire& wire) { return wire.to.pin.empty(); });
}

bool compareSpec(const Asset& asset, const Graph&, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (!isComparison(type) && !isBoolean(type) && type != "compare.nearlyEqual" && type != "compare.inRange"
        && type != "compare.select") {
        return false;
    }
    spec.tone = Tone::Pure;
    spec.pure = true;
    spec.icon = "sliders-horizontal";
    if (isComparison(type)) {
        spec.title = padTitle(context, type);
        PinSpec one = dataPinOf("a", nodeText(context, "pin:a", "A"), "any", false, asset, context);
        one.group = std::string(kValueGroup);
        spec.inputs.push_back(std::move(one));
        PinSpec two = dataPinOf("b", nodeText(context, "pin:b", "B"), "any", false, asset, context);
        two.group = std::string(kValueGroup);
        spec.inputs.push_back(std::move(two));
        spec.outputs.push_back(
            dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset, context));
        return true;
    }
    if (type == "compare.nearlyEqual") {
        spec.icon = "target";
        spec.title = padTitle(context, type);
        spec.inputs.push_back(dataPinOf("a", nodeText(context, "pin:a", "A"), "float", false, asset, context));
        spec.inputs.push_back(dataPinOf("b", nodeText(context, "pin:b", "B"), "float", false, asset, context));
        PinSpec tolerance =
            dataPinOf("tolerance", nodeText(context, "pin:tolerance", "Tolerance"), "float", true, asset, context);
        tolerance.defaultValue = 0.0001;
        tolerance.min = 0.0;
        tolerance.step = 0.001;
        spec.inputs.push_back(std::move(tolerance));
        spec.outputs.push_back(
            dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset, context));
        return true;
    }
    if (type == "compare.inRange") {
        spec.icon = "target";
        spec.title = padTitle(context, type);
        spec.inputs.push_back(
            dataPinOf("value", nodeText(context, "pin:value", "Value"), "float", true, asset, context));
        spec.inputs.push_back(dataPinOf("min", nodeText(context, "pin:min", "Min"), "float", true, asset, context));
        spec.inputs.push_back(dataPinOf("max", nodeText(context, "pin:max", "Max"), "float", true, asset, context));
        spec.outputs.push_back(
            dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset, context));
        return true;
    }
    if (isBoolean(type)) {
        spec.icon = "workflow";
        spec.title = booleanTitle(context, type);
        int count = 2;
        if (isArity(type)) {
            count = countOf(node, 2);
            if (countOutOfRange(node)) {
                spec.problem = countRangeText(context);
            }
        } else if (type == "bool.not") {
            count = 1;
        }
        for (int index = 0; index < count; ++index) {
            const std::string letter = letterOf(index);
            std::string upper = letter;
            upper.front() = static_cast<char>(upper.front() - 'a' + 'A');
            spec.inputs.push_back(
                dataPinOf(letter, nodeText(context, "pin:" + letter, upper), "bool", true, asset, context));
        }
        spec.outputs.push_back(
            dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset, context));
        return true;
    }
    if (type != "compare.select") {
        return false;
    }
    spec.icon = "layers";
    const std::string on = textData(node, "on", "int");
    std::string indexType = "int";
    std::string mode = nodeText(context, "mode:int", "Int");
    std::vector<std::string> keys = optionKeys(context, asset, node.data);
    if (countOutOfRange(node)) {
        spec.problem = countRangeText(context);
    }
    if (on.starts_with("enum:")) {
        const EnumDef* def = findEnum(context, asset, on.substr(5));
        if (def == nullptr) {
            spec.problem = fillTemplate(nodeText(context, "reason:unknownTarget", "“%1” does not exist"), on.substr(5));
            mode = on.substr(5);
        } else {
            indexType = on;
            mode = def->name;
            keys = def->options;
        }
    } else if (on == "text") {
        indexType = "text";
        mode = nodeText(context, "mode:text", "Text");
    }
    spec.title = fillTemplate(nodeText(context, "node:selectValue", "Select %1"), mode);
    spec.subtitle = mode;
    spec.inputs.push_back(dataPinOf("index", nodeText(context, "pin:index", "Index"), indexType, false, asset, context));
    for (std::size_t index = 0; index < keys.size(); ++index) {
        PinSpec option = dataPinOf("c" + std::to_string(index), keys[index], "any", true, asset, context);
        option.group = std::string(kValueGroup);
        spec.inputs.push_back(std::move(option));
    }
    PinSpec fallback = dataPinOf("default", nodeText(context, "pin:default", "Default"), "any", true, asset, context);
    fallback.group = std::string(kValueGroup);
    spec.inputs.push_back(std::move(fallback));
    PinSpec result = dataPinOf("result", nodeText(context, "pin:result", "Result"), "any", false, asset, context);
    result.group = std::string(kValueGroup);
    spec.outputs.push_back(std::move(result));
    return true;
}

Node made(std::string type, nlohmann::json data)
{
    Node node;
    node.type = std::move(type);
    node.data = std::move(data);
    node.values = nlohmann::json::object();
    return node;
}

void compareCatalog(const Asset& asset, const Graph&, const Context& context, std::vector<FamilyEntry>& entries)
{
    entries.push_back({"compare.equal", "math", made("compare.equal", {{"ignoreCase", false}}), "Equal",
                       "compare equal == 相等 比较 一样"});
    entries.push_back({"compare.notEqual", "math", made("compare.notEqual", {{"ignoreCase", false}}), "Not Equal",
                       "compare not equal != 不等于 不相等"});
    entries.push_back({"compare.less", "math", made("compare.less", {{"ignoreCase", false}}), "Less Than",
                       "compare less < 小于"});
    entries.push_back({"compare.lessEqual", "math", made("compare.lessEqual", {{"ignoreCase", false}}), "Less or Equal",
                       "compare less equal <= 小于或等于"});
    entries.push_back({"compare.greater", "math", made("compare.greater", {{"ignoreCase", false}}), "Greater Than",
                       "compare greater > 大于"});
    entries.push_back({"compare.greaterEqual", "math", made("compare.greaterEqual", {{"ignoreCase", false}}),
                       "Greater or Equal", "compare greater equal >= 大于或等于"});
    entries.push_back({"compare.nearlyEqual", "math", made("compare.nearlyEqual", nlohmann::json::object()),
                       "Nearly Equal", "compare nearly almost tolerance 约等于"});
    entries.push_back({"compare.inRange", "math", made("compare.inRange", nlohmann::json::object()), "In Range",
                       "compare range between min max 在范围内"});
    entries.push_back({"bool.and", "math", made("bool.and", {{"count", 2}}), "AND", "bool and both true all 与 并且"});
    entries.push_back({"bool.or", "math", made("bool.or", {{"count", 2}}), "OR", "bool or either any 或 或者"});
    entries.push_back({"bool.not", "math", made("bool.not", nlohmann::json::object()), "NOT", "bool not invert 非 取反"});
    entries.push_back({"bool.xor", "math", made("bool.xor", nlohmann::json::object()), "XOR", "bool xor exclusive 异或"});
    entries.push_back({"bool.nand", "math", made("bool.nand", nlohmann::json::object()), "NAND",
                       "bool nand not and 与非"});
    entries.push_back({"bool.nor", "math", made("bool.nor", nlohmann::json::object()), "NOR", "bool nor not or 或非"});
    entries.push_back({"compare.select", "math", made("compare.select", {{"on", "int"}, {"count", 2}}), "Select",
                       "select index choose value 选择 挑选"});
    entries.push_back({"compare.select:text", "math",
                       made("compare.select", {{"on", "text"}, {"cases", nlohmann::json::array({"a", "b"})}}),
                       "Select Text", "select text case choose 选择 文本"});
    for (const EnumDef& def : asset.enums) {
        entries.push_back({"compare.select:enum:" + def.id, "types",
                           made("compare.select", {{"on", "enum:" + def.id}}), "Select " + def.name,
                           "select enum " + def.name});
    }
    for (const EnumDef& def : context.codeEnums) {
        entries.push_back({"compare.select:enum:" + def.id, "types",
                           made("compare.select", {{"on", "enum:" + def.id}}), "Select " + def.name,
                           "select enum code " + def.name});
    }
}

void countDetail(const Context& context, int count, nlohmann::ordered_json& fields, FamilyNames& named)
{
    named.insert("count");
    nlohmann::ordered_json field =
        detailField("count", nodeText(context, "param:count", "Count"), "number", count);
    field["min"] = 2;
    field["max"] = 8;
    field["step"] = 1;
    fields.push_back(std::move(field));
}

void compareFields(const Asset& asset, const Graph&, const Node& node, const Context& context,
                   nlohmann::ordered_json& fields, FamilyNames& named)
{
    const std::string& type = node.type;
    if (isComparison(type)) {
        fields.push_back(detailField("ignoreCase", nodeText(context, "detail:ignoreCase", "Ignore Case"), "toggle",
                                     boolData(node, "ignoreCase", false)));
        return;
    }
    if (isArity(type)) {
        countDetail(context, countOf(node, 2), fields, named);
        return;
    }
    if (type == "compare.inRange") {
        fields.push_back(detailField("includeMin", nodeText(context, "detail:inclusiveMin", "Include Minimum"),
                                     "toggle", boolData(node, "includeMin", true)));
        fields.push_back(detailField("includeMax", nodeText(context, "detail:inclusiveMax", "Include Maximum"),
                                     "toggle", boolData(node, "includeMax", true)));
        return;
    }
    if (type != "compare.select") {
        return;
    }
    const std::string on = textData(node, "on", "int");
    named.insert("on");
    nlohmann::ordered_json choose =
        detailField("on", nodeText(context, "detail:selectOn", "Select By"), "choice", on);
    choose["choices"].push_back(detailChoice("int", nodeText(context, "mode:int", "Int")));
    choose["choices"].push_back(detailChoice("text", nodeText(context, "mode:text", "Text")));
    for (const EnumDef& def : asset.enums) {
        choose["choices"].push_back(detailChoice("enum:" + def.id, def.name));
    }
    for (const EnumDef& def : context.codeEnums) {
        choose["choices"].push_back(detailChoice("enum:" + def.id, def.name));
    }
    fields.push_back(std::move(choose));
    if (on == "text") {
        named.insert("cases");
        nlohmann::ordered_json cases =
            detailField("cases", nodeText(context, "detail:cases", "Cases"), "text", caseText(node.data));
        cases["caption"] = nodeText(context, "detail:selectCasesCaption",
                                    "The texts it chooses between, separated by commas. Spaces around a comma are "
                                    "ignored.");
        fields.push_back(std::move(cases));
        return;
    }
    if (!on.starts_with("enum:")) {
        countDetail(context, countOf(node, 2), fields, named);
    }
}

void refreshPins(const Asset& asset, Graph& graph, Node& node, const Context& context)
{
    NodeSpec spec;
    if (compareSpec(asset, graph, node, context, spec)) {
        pruneWires(graph, node, spec);
    }
}

FamilyEdit compareEdit(Asset& asset, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                       const Context& context)
{
    FamilyEdit result;
    const std::string& type = node.type;
    if (isComparison(type) && field == "ignoreCase") {
        result.handled = true;
        if (!value.is_boolean()) {
            result.reason = nodeText(context, "reason:compareValue", "That value does not fit here");
            return result;
        }
        node.data["ignoreCase"] = value.get<bool>();
        return result;
    }
    if (type == "compare.inRange" && (field == "includeMin" || field == "includeMax")) {
        result.handled = true;
        if (!value.is_boolean()) {
            result.reason = nodeText(context, "reason:compareValue", "That value does not fit here");
            return result;
        }
        node.data[field] = value.get<bool>();
        return result;
    }
    const bool chosen = type == "compare.select" && textData(node, "on", "int") == "int";
    if ((isArity(type) || chosen) && field == "count") {
        result.handled = true;
        if (!value.is_number()) {
            result.reason = nodeText(context, "reason:compareValue", "That value does not fit here");
            return result;
        }
        const double count = value.get<double>();
        if (count < 2 || count > 8) {
            result.reason = fillTemplate(nodeText(context, "reason:compareCount", "Pick a count from %1 to %2"), "2",
                                         "8");
            return result;
        }
        node.data["count"] = static_cast<int>(count);
        refreshPins(asset, graph, node, context);
        return result;
    }
    if (type != "compare.select") {
        return result;
    }
    if (field == "on") {
        result.handled = true;
        const std::string on = value.is_string() ? value.get<std::string>() : std::string();
        const bool enums = on.starts_with("enum:") && findEnum(context, asset, on.substr(5)) != nullptr;
        if (on != "int" && on != "text" && !enums) {
            result.reason = fillTemplate(nodeText(context, "reason:unknownTarget", "“%1” does not exist"), on);
            return result;
        }
        const std::vector<std::string> before = optionKeys(context, asset, node.data);
        node.data["on"] = on;
        if (on == "text") {
            node.data.erase("count");
            if (!node.data.contains("cases")) {
                node.data["cases"] = nlohmann::json::array();
            }
        } else if (on == "int") {
            node.data.erase("cases");
            if (!node.data.contains("count")) {
                node.data["count"] = 2;
            }
        } else {
            node.data.erase("cases");
            node.data.erase("count");
        }
        remapOptionWires(graph, node.id, before, optionKeys(context, asset, node.data));
        refreshPins(asset, graph, node, context);
        return result;
    }
    if (field == "cases" && textData(node, "on", "int") == "text") {
        result.handled = true;
        if (!value.is_string()) {
            result.reason = nodeText(context, "reason:compareValue", "That value does not fit here");
            return result;
        }
        const std::vector<std::string> before = optionKeys(context, asset, node.data);
        nlohmann::json cases = nlohmann::json::array();
        for (const std::string& piece : splitCases(value.get<std::string>())) {
            bool seen = false;
            for (const nlohmann::json& entry : cases) {
                seen = seen || (entry.is_string() && entry.get<std::string>() == piece);
            }
            if (seen) {
                result.reason = fillTemplate(nodeText(context, "reason:compareCases", "“%1” is in the list twice"),
                                             piece);
                return result;
            }
            cases.push_back(piece);
        }
        node.data["cases"] = cases;
        remapOptionWires(graph, node.id, before, optionKeys(context, asset, node.data));
        refreshPins(asset, graph, node, context);
        return result;
    }
    return result;
}

std::string numberInput(Build& b, const Graph& graph, const Node& node, std::string_view pin, double fallback)
{
    if (wireTo(graph, node.id, pin) != nullptr) {
        return inExpr(b, graph, node, pin);
    }
    if (node.values.is_object()) {
        const auto found = node.values.find(std::string(pin));
        if (found != node.values.end() && !found->is_null()) {
            return literalOf(b, "float", *found);
        }
    }
    return numberText(fallback);
}

bool comparePure(Build& b, const Graph& graph, const Node& node)
{
    const std::string& type = node.type;
    if (isComparison(type)) {
        std::string callee = "equal";
        if (type == "compare.notEqual") {
            callee = "notEqual";
        } else if (type == "compare.less") {
            callee = "less";
        } else if (type == "compare.lessEqual") {
            callee = "lessEqual";
        } else if (type == "compare.greater") {
            callee = "greater";
        } else if (type == "compare.greaterEqual") {
            callee = "greaterEqual";
        }
        const std::string ignore = boolData(node, "ignoreCase", false) ? "true" : "false";
        put(b, "return { result: __bp.compare." + callee + "(" + inExpr(b, graph, node, "a") + ", "
                + inExpr(b, graph, node, "b") + ", " + ignore + ") };");
        return true;
    }
    if (type == "compare.nearlyEqual") {
        put(b, "return { result: __bp.compare.nearlyEqual(" + numberInput(b, graph, node, "a", 0)
                + ", " + numberInput(b, graph, node, "b", 0) + ", "
                + numberInput(b, graph, node, "tolerance", 0.0001) + ") };");
        return true;
    }
    if (type == "compare.inRange") {
        put(b, "return { result: __bp.compare.inRange(" + numberInput(b, graph, node, "value", 0)
                + ", " + numberInput(b, graph, node, "min", 0) + ", " + numberInput(b, graph, node, "max", 0)
                + ", " + (boolData(node, "includeMin", true) ? "true" : "false") + ", "
                + (boolData(node, "includeMax", true) ? "true" : "false") + ") };");
        return true;
    }
    if (isBoolean(type)) {
        std::string callee = "and";
        int count = 2;
        if (type == "bool.or") {
            callee = "or";
            count = countOf(node, 2);
        } else if (type == "bool.not") {
            callee = "not";
            count = 1;
        } else if (type == "bool.xor") {
            callee = "xor";
        } else if (type == "bool.nand") {
            callee = "nand";
        } else if (type == "bool.nor") {
            callee = "nor";
        } else {
            count = countOf(node, 2);
        }
        std::string args;
        for (int index = 0; index < count; ++index) {
            if (!args.empty()) {
                args += ", ";
            }
            args += inExpr(b, graph, node, letterOf(index));
        }
        put(b, "return { result: __bp.compare." + callee + "(" + args + ") };");
        return true;
    }
    if (type != "compare.select") {
        return false;
    }
    const std::vector<std::string> keys = optionKeys(b.context, b.asset, node.data);
    const std::string on = textData(node, "on", "int");
    const EnumDef* def = on.starts_with("enum:") ? findEnum(b.context, b.asset, on.substr(5)) : nullptr;
    std::string names = "[";
    std::string values = "[";
    for (std::size_t index = 0; index < keys.size(); ++index) {
        if (index > 0) {
            names += ", ";
            values += ", ";
        }
        names += def != nullptr ? enumValueText(*def, keys[index]) : jsString(keys[index]);
        values += inExpr(b, graph, node, "c" + std::to_string(index));
    }
    names += "]";
    values += "]";
    put(b, "return { result: __bp.compare.select(" + inExpr(b, graph, node, "index") + ", " + names + ", " + values
            + ", " + inExpr(b, graph, node, "default") + ") };");
    return true;
}

void compareCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                  std::vector<Diagnostic>& out)
{
    if (countOutOfRange(node)) {
        Diagnostic range;
        range.severity = Severity::Error;
        range.code = "bp.countRange";
        range.graph = graph.id;
        range.node = node.id;
        range.text = countRangeText(context);
        out.push_back(std::move(range));
        return;
    }
    if (!isOrdering(node.type)) {
        return;
    }
    const auto fielded = [](const std::string& type) {
        const std::optional<Type> parsed = parseType(type);
        return parsed.has_value() && parsed->container == Container::None
            && (parsed->base == Base::Point || parsed->base == Base::Region || parsed->base == Base::Color);
    };
    if (!fielded(resolvedType(asset, graph, node, "a", context))
        && !fielded(resolvedType(asset, graph, node, "b", context))) {
        return;
    }
    Diagnostic made;
    made.severity = Severity::Error;
    made.code = "bp.compareOnlyEqual";
    made.graph = graph.id;
    made.node = node.id;
    made.text = nodeText(context, "diag:compareOnlyEqual",
                         "Points, regions and colors can only be compared for equality");
    out.push_back(std::move(made));
}

}

const Family& compareFamily()
{
    static const Family family{.spec = &compareSpec,
                               .catalog = &compareCatalog,
                               .fields = &compareFields,
                               .edit = &compareEdit,
                               .pure = &comparePure,
                               .exec = nullptr,
                               .hidesApi = nullptr,
                               .check = &compareCheck};
    return family;
}

}
