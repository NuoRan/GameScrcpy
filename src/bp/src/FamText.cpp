#include "Families.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

int appendCount(const Node& node)
{
    const int count = intData(node, "count", 2);
    return count >= 2 && count <= 8 ? count : 2;
}

bool appendCountOutOfRange(const Node& node)
{
    if (!node.data.is_object() || !node.data.contains("count")) {
        return false;
    }
    const nlohmann::json& given = node.data.at("count");
    const int count = given.is_number() ? static_cast<int>(given.get<double>()) : 0;
    return !given.is_number() || count < 2 || count > 8;
}

std::string appendCountRangeText(const Context& context)
{
    return fillTemplate(nodeText(context, "diag:countRange", "The count must be from %1 to %2"), "2", "8");
}

std::string letterAt(int index)
{
    return std::string(1, static_cast<char>('A' + std::clamp(index, 0, 25)));
}

bool ignoreCaseOf(const Node& node)
{
    return boolData(node, "ignoreCase", false);
}

bool searchingType(std::string_view type)
{
    return type == "text.startsWith" || type == "text.endsWith" || type == "text.contains";
}

Node block(std::string type)
{
    Node node;
    node.type = std::move(type);
    node.data = nlohmann::json::object();
    node.values = nlohmann::json::object();
    return node;
}

Node block(std::string type, nlohmann::json data)
{
    Node node = block(std::move(type));
    node.data = std::move(data);
    return node;
}

PinSpec textPin(const Asset& asset, const Context& context, std::string id, std::string label, std::string type,
                bool optional = false)
{
    return dataPinOf(std::move(id), std::move(label), std::move(type), optional, asset, context);
}

std::string pinValue(Build& b, const Graph& graph, const Node& node, std::string_view pin, const char* type,
                     std::string_view fallback)
{
    if (wireTo(graph, node.id, pin) != nullptr) {
        return inExpr(b, graph, node, pin);
    }
    if (node.values.is_object()) {
        const auto found = node.values.find(std::string(pin));
        if (found != node.values.end() && !found->is_null()) {
            return literalOf(b, type, *found);
        }
    }
    return std::string(fallback);
}

bool textSpec(const Asset& asset, const Graph&, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (type == "text.append") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textAppend", "Append");
        if (appendCountOutOfRange(node)) {
            spec.problem = appendCountRangeText(context);
        }
        const int count = appendCount(node);
        for (int index = 0; index < count; ++index) {
            spec.inputs.push_back(textPin(asset, context, "s" + std::to_string(index), letterAt(index), "text"));
        }
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.left" || type == "text.right") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        const bool left = type == "text.left";
        spec.title = left ? nodeText(context, "node:textLeft", "Left Part")
                          : nodeText(context, "node:textRight", "Right Part");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(
            textPin(asset, context, "count", nodeText(context, "pin:count", "Count"), "int"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.mid") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textMid", "Middle Part");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(textPin(asset, context, "start", nodeText(context, "pin:start", "Start"), "int"));
        spec.inputs.push_back(
            textPin(asset, context, "count", nodeText(context, "pin:count", "Count"), "int"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (searchingType(type)) {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        if (type == "text.startsWith") {
            spec.title = nodeText(context, "node:textStartsWith", "Starts With");
        } else if (type == "text.endsWith") {
            spec.title = nodeText(context, "node:textEndsWith", "Ends With");
        } else {
            spec.title = nodeText(context, "node:textContains", "Contains");
        }
        if (ignoreCaseOf(node)) {
            spec.badge = nodeText(context, "badge:ignoreCase", "Ignore case");
        }
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(
            textPin(asset, context, "part", nodeText(context, "pin:part", "Looking For"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "bool"));
        return true;
    }
    if (type == "text.toInt" || type == "text.toFloat") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        const bool whole = type == "text.toInt";
        spec.title = whole ? nodeText(context, "node:textToInt", "To Integer")
                           : nodeText(context, "node:textToFloat", "To Decimal");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"),
                                       whole ? "int" : "float"));
        spec.outputs.push_back(textPin(asset, context, "valid", nodeText(context, "pin:valid", "Valid"), "bool"));
        return true;
    }
    if (type == "text.digits") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textDigits", "Digits Only");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.padLeft") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textPadLeft", "Pad Left");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(textPin(asset, context, "width", nodeText(context, "pin:width", "Width"), "int"));
        spec.inputs.push_back(textPin(asset, context, "fill", nodeText(context, "pin:fill", "Fill"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.repeat") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textRepeat", "Repeat");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        PinSpec times = textPin(asset, context, "times", nodeText(context, "pin:times", "Times"), "int", true);
        times.defaultValue = 2;
        times.min = 0.0;
        spec.inputs.push_back(std::move(times));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.reverse") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textReverse", "Reverse");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.isEmpty") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textIsEmpty", "Is Empty");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "bool"));
        return true;
    }
    if (type == "text.equalsIgnoreCase") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textEqualsIgnoreCase", "Equals Ignoring Case");
        spec.inputs.push_back(textPin(asset, context, "a", nodeText(context, "pin:a", "A"), "text"));
        spec.inputs.push_back(textPin(asset, context, "b", nodeText(context, "pin:b", "B"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "bool"));
        return true;
    }
    if (type == "text.charAt") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textCharAt", "Get Character");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(textPin(asset, context, "index", nodeText(context, "pin:index", "Index"), "int"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.findLast") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textFindLast", "Find Last");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(textPin(asset, context, "part", nodeText(context, "pin:part", "Looking For"), "text"));
        spec.outputs.push_back(textPin(asset, context, "index", nodeText(context, "pin:index", "Index"), "int"));
        return true;
    }
    if (type == "text.padRight") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textPadRight", "Pad Right");
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        spec.inputs.push_back(textPin(asset, context, "width", nodeText(context, "pin:width", "Width"), "int"));
        spec.inputs.push_back(textPin(asset, context, "fill", nodeText(context, "pin:fill", "Fill"), "text"));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.fromNumber") {
        spec.tone = Tone::Pure;
        spec.pure = true;
        spec.icon = "type";
        spec.title = nodeText(context, "node:textFromNumber", "Number to Text");
        spec.inputs.push_back(textPin(asset, context, "value", nodeText(context, "pin:value", "Value"), "float"));
        PinSpec decimals =
            textPin(asset, context, "decimals", nodeText(context, "pin:decimals", "Decimals"), "int", true);
        decimals.defaultValue = 2;
        decimals.min = 0.0;
        decimals.max = 20.0;
        decimals.step = 1.0;
        spec.inputs.push_back(std::move(decimals));
        PinSpec grouping =
            textPin(asset, context, "grouping", nodeText(context, "pin:grouping", "Group Digits"), "bool", true);
        grouping.defaultValue = false;
        spec.inputs.push_back(std::move(grouping));
        spec.outputs.push_back(textPin(asset, context, "result", nodeText(context, "pin:result", "Result"), "text"));
        return true;
    }
    if (type == "text.print") {
        spec.tone = Tone::Action;
        spec.icon = "terminal";
        spec.title = nodeText(context, "node:printString", "Print Text");
        spec.inputs.push_back(execPinOf("exec", ""));
        spec.inputs.push_back(textPin(asset, context, "text", nodeText(context, "pin:text", "Text"), "text"));
        PinSpec screenPin =
            textPin(asset, context, "toScreen", nodeText(context, "pin:toScreen", "To Screen"), "bool", true);
        screenPin.defaultValue = true;
        spec.inputs.push_back(std::move(screenPin));
        PinSpec logPin = textPin(asset, context, "toLog", nodeText(context, "pin:toLog", "To Log"), "bool", true);
        logPin.defaultValue = true;
        spec.inputs.push_back(std::move(logPin));
        PinSpec duration =
            textPin(asset, context, "duration", nodeText(context, "pin:duration", "Duration"), "duration", true);
        duration.defaultValue = 2000;
        duration.max = 600000.0;
        duration.step = 100.0;
        spec.inputs.push_back(std::move(duration));
        spec.outputs.push_back(execPinOf("then", ""));
        return true;
    }
    return false;
}

std::string countReason(const Context& context)
{
    const std::string text =
        nodeText(context, "reason:textCount", "The count must be a whole number from %1 to %2");
    return fillTemplate(text, "2", "8");
}

bool storedBool(const Node& node, std::string_view pin, bool fallback)
{
    if (node.values.is_object()) {
        const auto found = node.values.find(std::string(pin));
        if (found != node.values.end() && found->is_boolean()) {
            return found->get<bool>();
        }
    }
    return fallback;
}

void textCatalog(const Asset&, const Graph&, const Context&, std::vector<FamilyEntry>& entries)
{
    entries.push_back(FamilyEntry{.id = "text.append",
                                  .group = "text",
                                  .node = block("text.append", {{"count", 2}}),
                                  .english = "Append",
                                  .keywords = "append join concat combine add text together"});
    entries.push_back(FamilyEntry{.id = "text.left",
                                  .group = "text",
                                  .node = block("text.left"),
                                  .english = "Left",
                                  .keywords = "left first start characters substring text"});
    entries.push_back(FamilyEntry{.id = "text.right",
                                  .group = "text",
                                  .node = block("text.right"),
                                  .english = "Right",
                                  .keywords = "right last end characters substring text"});
    entries.push_back(FamilyEntry{.id = "text.mid",
                                  .group = "text",
                                  .node = block("text.mid"),
                                  .english = "Mid",
                                  .keywords = "mid middle part substring characters slice text"});
    entries.push_back(FamilyEntry{.id = "text.startsWith",
                                  .group = "text",
                                  .node = block("text.startsWith", {{"ignoreCase", false}}),
                                  .english = "Starts With",
                                  .keywords = "starts with prefix begins text"});
    entries.push_back(FamilyEntry{.id = "text.endsWith",
                                  .group = "text",
                                  .node = block("text.endsWith", {{"ignoreCase", false}}),
                                  .english = "Ends With",
                                  .keywords = "ends with suffix text"});
    entries.push_back(FamilyEntry{.id = "text.contains",
                                  .group = "text",
                                  .node = block("text.contains", {{"ignoreCase", false}}),
                                  .english = "Contains",
                                  .keywords = "contains has includes substring text"});
    entries.push_back(FamilyEntry{.id = "text.toInt",
                                  .group = "text",
                                  .node = block("text.toInt"),
                                  .english = "To Int",
                                  .keywords = "to int whole number parse convert text string"});
    entries.push_back(FamilyEntry{.id = "text.toFloat",
                                  .group = "text",
                                  .node = block("text.toFloat"),
                                  .english = "To Float",
                                  .keywords = "to float number decimal parse convert text string"});
    entries.push_back(FamilyEntry{.id = "text.digits",
                                  .group = "text",
                                  .node = block("text.digits"),
                                  .english = "Digits Only",
                                  .keywords = "digits only numbers characters filter keep text"});
    entries.push_back(FamilyEntry{.id = "text.padLeft",
                                  .group = "text",
                                  .node = block("text.padLeft"),
                                  .english = "Pad Left",
                                  .keywords = "pad left zero fill width align text"});
    entries.push_back(FamilyEntry{.id = "text.repeat",
                                  .group = "text",
                                  .node = block("text.repeat"),
                                  .english = "Repeat",
                                  .keywords = "repeat times duplicate multiply text"});
    entries.push_back(FamilyEntry{.id = "text.reverse",
                                  .group = "text",
                                  .node = block("text.reverse"),
                                  .english = "Reverse",
                                  .keywords = "reverse backwards flip text 反转 倒过来"});
    entries.push_back(FamilyEntry{.id = "text.isEmpty",
                                  .group = "text",
                                  .node = block("text.isEmpty"),
                                  .english = "Is Empty",
                                  .keywords = "empty blank nothing length text 空 是否为空"});
    entries.push_back(FamilyEntry{.id = "text.equalsIgnoreCase",
                                  .group = "text",
                                  .node = block("text.equalsIgnoreCase"),
                                  .english = "Equal (Ignore Case)",
                                  .keywords = "equal equals same ignore case compare text 相等 相同 不区分大小写"});
    entries.push_back(FamilyEntry{.id = "text.charAt",
                                  .group = "text",
                                  .node = block("text.charAt"),
                                  .english = "Get Character",
                                  .keywords = "character char letter at index text 第几个 字符"});
    entries.push_back(FamilyEntry{.id = "text.findLast",
                                  .group = "text",
                                  .node = block("text.findLast"),
                                  .english = "Find Last",
                                  .keywords = "find last index search text 最后 查找"});
    entries.push_back(FamilyEntry{.id = "text.padRight",
                                  .group = "text",
                                  .node = block("text.padRight"),
                                  .english = "Right Pad",
                                  .keywords = "pad right fill width align text 右边 补齐"});
    entries.push_back(FamilyEntry{.id = "text.fromNumber",
                                  .group = "text",
                                  .node = block("text.fromNumber"),
                                  .english = "Number to Text",
                                  .keywords = "number to text format decimals grouping thousand 数字 转文字 千位分隔"});
    entries.push_back(FamilyEntry{.id = "text.print",
                                  .group = "log",
                                  .node = block("text.print"),
                                  .english = "Print String",
                                  .keywords = "print debug log toast screen console message show"});
}

void textFields(const Asset&, const Graph&, const Node& node, const Context& context,
                nlohmann::ordered_json& fields, FamilyNames& named)
{
    if (node.type == "text.append") {
        nlohmann::ordered_json count =
            detailField("count", nodeText(context, "param:count", "Count"), "number", appendCount(node));
        count["min"] = 2;
        count["max"] = 8;
        count["step"] = 1;
        fields.push_back(std::move(count));
        named.insert("count");
        return;
    }
    if (searchingType(node.type)) {
        fields.push_back(detailField("ignoreCase",
                                     nodeText(context, "detail:ignoreCase", "Ignore Case"), "toggle",
                                     ignoreCaseOf(node)));
        named.insert("ignoreCase");
    }
}

void pruneParts(Graph& graph, Node& node, int count)
{
    for (int index = count; index < 8; ++index) {
        const std::string pin = "s" + std::to_string(index);
        if (node.values.is_object()) {
            node.values.erase(pin);
        }
        graph.wires.erase(std::remove_if(graph.wires.begin(), graph.wires.end(),
                                         [&node, &pin](const Wire& wire) {
                                             return wire.to.node == node.id && wire.to.pin == pin;
                                         }),
                          graph.wires.end());
    }
}

FamilyEdit textEdit(Asset&, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                    const Context& context)
{
    if (node.type == "text.append" && field == "count") {
        if (!value.is_number()) {
            return {.handled = true, .reason = countReason(context)};
        }
        const double count = value.get<double>();
        if (!(count >= 2.0 && count <= 8.0)) {
            return {.handled = true, .reason = countReason(context)};
        }
        const int parts = static_cast<int>(count);
        node.data["count"] = parts;
        pruneParts(graph, node, parts);
        return {.handled = true};
    }
    if (searchingType(node.type) && field == "ignoreCase") {
        if (!value.is_boolean()) {
            return {.handled = true,
                    .reason = nodeText(context, "reason:textFlag", "This setting must be on or off")};
        }
        node.data["ignoreCase"] = value.get<bool>();
        return {.handled = true};
    }
    return {};
}

bool textPure(Build& b, const Graph& graph, const Node& node)
{
    const std::string& type = node.type;
    if (type == "text.append") {
        std::string parts;
        const int count = appendCount(node);
        for (int index = 0; index < count; ++index) {
            if (!parts.empty()) {
                parts += ", ";
            }
            parts += inExpr(b, graph, node, "s" + std::to_string(index));
        }
        put(b, std::string("return { result: __bp.text.append([") + parts + "]) };");
        return true;
    }
    if (type == "text.left" || type == "text.right") {
        const std::string helper = type == "text.left" ? "left" : "right";
        put(b, std::string("return { result: __bp.text.") + helper + "(" + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "count") + ") };");
        return true;
    }
    if (type == "text.mid") {
        put(b, std::string("return { result: __bp.text.mid(") + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "start") + ", " + inExpr(b, graph, node, "count") + ") };");
        return true;
    }
    if (searchingType(type)) {
        const std::string helper = type == "text.startsWith" ? "starts"
                                   : type == "text.endsWith" ? "ends"
                                                             : "contains";
        put(b, std::string("return { result: __bp.text.") + helper + "(" + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "part") + ", " + (ignoreCaseOf(node) ? "true" : "false") + ") };");
        return true;
    }
    if (type == "text.toInt" || type == "text.toFloat") {
        put(b, std::string("const __pn = __bp.text.number(") + inExpr(b, graph, node, "text") + ");");
        put(b, std::string("return { result: ") + (type == "text.toInt" ? "Math.trunc(__pn.value)" : "__pn.value")
                + ", valid: __pn.valid };");
        return true;
    }
    if (type == "text.digits") {
        put(b, std::string("return { result: __bp.text.digits(") + inExpr(b, graph, node, "text") + ") };");
        return true;
    }
    if (type == "text.padLeft") {
        put(b, std::string("return { result: __bp.text.padLeft(") + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "width") + ", " + inExpr(b, graph, node, "fill") + ") };");
        return true;
    }
    if (type == "text.repeat") {
        put(b, std::string("return { result: __bp.text.repeat(") + inExpr(b, graph, node, "text") + ", "
                + pinValue(b, graph, node, "times", "int", "2") + ") };");
        return true;
    }
    if (type == "text.reverse" || type == "text.isEmpty") {
        const std::string helper = type == "text.reverse" ? "reverse" : "isEmpty";
        put(b, std::string("return { result: __bp.text.") + helper + "(" + inExpr(b, graph, node, "text") + ") };");
        return true;
    }
    if (type == "text.equalsIgnoreCase") {
        put(b, std::string("return { result: __bp.text.equals(") + inExpr(b, graph, node, "a") + ", "
                + inExpr(b, graph, node, "b") + ") };");
        return true;
    }
    if (type == "text.charAt") {
        put(b, std::string("return { result: __bp.text.charAt(") + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "index") + ") };");
        return true;
    }
    if (type == "text.findLast") {
        put(b, std::string("return { index: __bp.text.findLast(") + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "part") + ") };");
        return true;
    }
    if (type == "text.padRight") {
        put(b, std::string("return { result: __bp.text.padRight(") + inExpr(b, graph, node, "text") + ", "
                + inExpr(b, graph, node, "width") + ", " + inExpr(b, graph, node, "fill") + ") };");
        return true;
    }
    if (type == "text.fromNumber") {
        put(b, std::string("return { result: __bp.text.fromNumber(") + inExpr(b, graph, node, "value") + ", "
                + pinValue(b, graph, node, "decimals", "int", "2") + ", "
                + pinValue(b, graph, node, "grouping", "bool", "false") + ") };");
        return true;
    }
    return false;
}

bool textExec(Build& b, const Graph& graph, const Node& node, std::string_view)
{
    if (node.type != "text.print") {
        return false;
    }
    const bool fixedScreen = wireTo(graph, node.id, "toScreen") == nullptr;
    const bool fixedLog = wireTo(graph, node.id, "toLog") == nullptr;
    const std::string screenExpr = pinValue(b, graph, node, "toScreen", "bool", "true");
    const std::string logExpr = pinValue(b, graph, node, "toLog", "bool", "true");
    const bool screenOff = fixedScreen && screenExpr == "false";
    const bool logOff = fixedLog && logExpr == "false";
    if (screenOff && logOff) {
        emitNext(b, graph, node, "then");
        return true;
    }
    put(b, "const __pt = " + inExpr(b, graph, node, "text") + ";");
    if (!logOff) {
        put(b, "if (" + logExpr + ") { globalThis.log.info(__pt); }");
    }
    if (!screenOff) {
        put(b, "if (" + screenExpr + ") { __bp.text.print(__pt, "
                + pinValue(b, graph, node, "duration", "duration", "2000") + "); }");
    }
    emitNext(b, graph, node, "then");
    return true;
}

bool textHidesApi(std::string_view member)
{
    return member == "text.has";
}

void textCheck(const Asset&, const Graph& graph, const Node& node, const Context& context,
               std::vector<Diagnostic>& out)
{
    if (node.type == "text.append" && appendCountOutOfRange(node)) {
        Diagnostic range;
        range.severity = Severity::Error;
        range.code = "bp.countRange";
        range.graph = graph.id;
        range.node = node.id;
        range.text = appendCountRangeText(context);
        out.push_back(std::move(range));
        return;
    }
    if (node.type != "text.print") {
        return;
    }
    const bool screenOn = wireTo(graph, node.id, "toScreen") != nullptr || storedBool(node, "toScreen", true);
    const bool logOn = wireTo(graph, node.id, "toLog") != nullptr || storedBool(node, "toLog", true);
    if (screenOn || logOn) {
        return;
    }
    out.push_back(Diagnostic{.severity = Severity::Warning,
                             .code = "bp.printSilent",
                             .graph = graph.id,
                             .node = node.id,
                             .pin = {},
                             .text = nodeText(context, "diag:printSilent",
                                              "This print shows nothing; turn on the screen or the log")});
}

}

const Family& textFamily()
{
    static const Family family{.spec = &textSpec,
                               .catalog = &textCatalog,
                               .fields = &textFields,
                               .edit = &textEdit,
                               .pure = &textPure,
                               .exec = &textExec,
                               .hidesApi = &textHidesApi,
                               .check = &textCheck};
    return family;
}

}
