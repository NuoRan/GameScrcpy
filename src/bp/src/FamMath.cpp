#include "Families.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <iterator>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kMathIcon = "sliders-horizontal";

struct PinDef {
    std::string_view id;
    std::string_view labelKey;
    std::string_view labelEnglish;
    std::string_view type;
};

struct BlockDef {
    std::string_view type;
    std::string_view fn;
    std::string_view titleKey;
    std::string_view titleEnglish;
    std::string_view keywords;
    std::vector<PinDef> inputs;
    std::string_view outputType;
    bool numeric = false;
};

const std::vector<BlockDef>& blocks()
{
    static const std::vector<BlockDef> all{
        {"math.truncate", "trunc", "node:math.truncate", "Truncate", "number whole integer truncate cut",
         {{"value", "pin:value", "Value", "float"}}, "int"},
        {"math.round", "round", "node:math.round", "Round", "number nearest whole round integer",
         {{"value", "pin:value", "Value", "float"}}, "int"},
        {"math.floor", "floor", "node:math.floor", "Floor", "number down whole floor integer",
         {{"value", "pin:value", "Value", "float"}}, "int"},
        {"math.ceil", "ceil", "node:math.ceil", "Ceiling", "number up whole ceil integer",
         {{"value", "pin:value", "Value", "float"}}, "int"},
        {"math.clamp", "clamp", "node:math.clamp", "Clamp", "number limit range clamp between",
         {{"value", "pin:value", "Value", "any"}, {"min", "pin:min", "Min", "any"}, {"max", "pin:max", "Max", "any"}},
         "any", true},
        {"math.lerp", "lerp", "node:math.lerp", "Lerp", "number blend interpolate between alpha",
         {{"a", "pin:a", "A", "float"}, {"b", "pin:b", "B", "float"}, {"alpha", "pin:alpha", "Alpha", "float"}},
         "float"},
        {"math.mapRange", "mapRange", "node:math.mapRange", "Map Range", "number map range remap scale",
         {{"value", "pin:value", "Value", "float"},
          {"inMin", "pin:inMin", "In Min", "float"},
          {"inMax", "pin:inMax", "In Max", "float"},
          {"outMin", "pin:outMin", "Out Min", "float"},
          {"outMax", "pin:outMax", "Out Max", "float"}},
         "float"},
        {"math.wrap", "wrap", "node:math.wrap", "Wrap", "number wrap loop cycle range 环绕 循环",
         {{"value", "pin:value", "Value", "any"}, {"min", "pin:min", "Min", "any"}, {"max", "pin:max", "Max", "any"}},
         "any", true},
        {"math.fraction", "fraction", "node:math.fraction", "Fraction", "number fraction decimal part 小数部分",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.snap", "snap", "node:math.snap", "Snap to Grid", "number snap grid round align 网格 对齐",
         {{"value", "pin:value", "Value", "float"}, {"grid", "pin:grid", "Grid", "float"}}, "float"},
        {"math.interpTo", "interpTo", "node:math.interpTo", "Interp To",
         "number interpolate approach smooth speed 插值 平滑",
         {{"current", "pin:current", "Current", "float"},
          {"target", "pin:target", "Target", "float"},
          {"deltaTime", "pin:deltaTime", "Delta Time", "float"},
          {"speed", "pin:speed", "Speed", "float"}},
         "float"},
        {"math.ease", "ease", "node:math.ease", "Ease", "number ease curve smooth blend 缓动 曲线",
         {{"a", "pin:a", "A", "float"}, {"b", "pin:b", "B", "float"}, {"alpha", "pin:alpha", "Alpha", "float"}},
         "float"},
        {"math.square", "square", "node:math.square", "Square", "number square squared power two 平方",
         {{"value", "pin:value", "Value", "any"}}, "any", true},
        {"math.sign", "sign", "node:math.sign", "Sign", "number sign positive negative zero",
         {{"value", "pin:value", "Value", "any"}}, "any", true},
        {"math.abs", "abs", "node:math.abs", "Absolute Value", "number absolute positive abs",
         {{"value", "pin:value", "Value", "any"}}, "any", true},
        {"math.power", "power", "node:math.power", "Power", "number power exponent pow",
         {{"base", "pin:base", "Base", "float"}, {"exponent", "pin:exponent", "Exponent", "float"}}, "float"},
        {"math.sqrt", "sqrt", "node:math.sqrt", "Square Root", "number square root sqrt",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.sin", "sin", "node:math.sin", "Sin (Degrees)", "number sine sin angle degrees trigonometry",
         {{"degrees", "pin:degrees", "Degrees", "float"}}, "float"},
        {"math.cos", "cos", "node:math.cos", "Cos (Degrees)", "number cosine cos angle degrees trigonometry",
         {{"degrees", "pin:degrees", "Degrees", "float"}}, "float"},
        {"math.tan", "tan", "node:math.tan", "Tan (Degrees)", "number tangent tan angle degrees trigonometry",
         {{"degrees", "pin:degrees", "Degrees", "float"}}, "float"},
        {"math.asin", "asin", "node:math.asin", "Asin (Degrees)", "number arc sine asin angle degrees",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.acos", "acos", "node:math.acos", "Acos (Degrees)", "number arc cosine acos angle degrees",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.atan", "atan", "node:math.atan", "Atan (Degrees)", "number arc tangent atan angle degrees",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.atan2", "atan2", "node:math.atan2", "Atan2 (Degrees)", "number arc tangent atan2 angle degrees",
         {{"y", "pin:y", "Y", "float"}, {"x", "pin:x", "X", "float"}}, "float"},
        {"math.exp", "exp", "node:math.exp", "Exponential", "number exponential exp e",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.log", "log", "node:math.log", "Natural Log", "number natural logarithm log ln",
         {{"value", "pin:value", "Value", "float"}}, "float"},
        {"math.logBase", "logBase", "node:math.logBase", "Log (Base)", "number logarithm log base 对数 底数",
         {{"value", "pin:value", "Value", "float"}, {"base", "pin:base", "Base", "float"}}, "float"},
        {"math.degToRad", "degToRad", "node:math.degToRad", "Degrees to Radians",
         "number degrees radians angle convert 角度 弧度",
         {{"degrees", "pin:degrees", "Degrees", "float"}}, "float"},
        {"math.radToDeg", "radToDeg", "node:math.radToDeg", "Radians to Degrees",
         "number radians degrees angle convert 弧度 角度",
         {{"radians", "pin:radians", "Radians", "float"}}, "float"},
        {"math.subtract", "subtract", "node:math.subtract", "Subtract", "number minus subtract difference - 减",
         {{"a", "pin:a", "A", "any"}, {"b", "pin:b", "B", "any"}}, "any", true},
        {"math.divide", "divide", "node:math.divide", "Divide", "number divide quotient / 除",
         {{"a", "pin:a", "A", "any"}, {"b", "pin:b", "B", "any"}}, "any", true},
        {"math.modulo", "modulo", "node:math.modulo", "Modulo", "number remainder modulo mod",
         {{"a", "pin:a", "A", "any"}, {"b", "pin:b", "B", "any"}}, "any", true},
        {"math.intDivide", "intDivide", "node:math.intDivide", "Integer Division", "number divide integer division",
         {{"a", "pin:a", "A", "int"}, {"b", "pin:b", "B", "int"}}, "int"},
        {"math.bitAnd", "bitAnd", "node:math.bitAnd", "Bitwise AND", "number bit and bitwise 按位与",
         {{"a", "pin:a", "A", "int"}, {"b", "pin:b", "B", "int"}}, "int"},
        {"math.bitOr", "bitOr", "node:math.bitOr", "Bitwise OR", "number bit or bitwise 按位或",
         {{"a", "pin:a", "A", "int"}, {"b", "pin:b", "B", "int"}}, "int"},
        {"math.bitXor", "bitXor", "node:math.bitXor", "Bitwise XOR", "number bit xor bitwise 按位异或",
         {{"a", "pin:a", "A", "int"}, {"b", "pin:b", "B", "int"}}, "int"},
        {"math.bitNot", "bitNot", "node:math.bitNot", "Bitwise NOT", "number bit not invert bitwise 按位取反",
         {{"value", "pin:value", "Value", "int"}}, "int"},
        {"math.shiftLeft", "shiftLeft", "node:math.shiftLeft", "Shift Left", "number shift bits left 左移",
         {{"value", "pin:value", "Value", "int"}, {"shift", "pin:shift", "Shift", "int"}}, "int"},
        {"math.shiftRight", "shiftRight", "node:math.shiftRight", "Shift Right", "number shift bits right 右移",
         {{"value", "pin:value", "Value", "int"}, {"shift", "pin:shift", "Shift", "int"}}, "int"},
        {"math.randomIntInRange", "randomInt", "node:math.randomInt", "Random Integer in Range",
         "number random integer range dice", {{"min", "pin:min", "Min", "int"}, {"max", "pin:max", "Max", "int"}},
         "int"},
        {"math.randomFloatInRange", "randomFloat", "node:math.randomFloat", "Random Float in Range",
         "number random float range", {{"min", "pin:min", "Min", "float"}, {"max", "pin:max", "Max", "float"}},
         "float"},
        {"math.randomBool", "randomBool", "node:math.randomBool", "Random Boolean", "random bool chance coin", {}, "bool"},
    };
    return all;
}

constexpr std::string_view kInputIds[] = {"a", "b", "c", "d", "e", "f", "g", "h"};
constexpr std::string_view kInputLabels[] = {"A", "B", "C", "D", "E", "F", "G", "H"};

struct CountedDef {
    std::string_view type;
    std::string_view fn;
    std::string_view titleKey;
    std::string_view titleEnglish;
    std::string_view keywords;
};

const std::vector<CountedDef>& countedBlocks()
{
    static const std::vector<CountedDef> all{
        {"math.min", "min", "node:math.min", "Min", "number smallest minimum min"},
        {"math.max", "max", "node:math.max", "Max", "number largest maximum max"},
        {"math.add", "add", "node:math.add", "Add", "number plus add sum + 加"},
        {"math.multiply", "multiply", "node:math.multiply", "Multiply", "number times multiply product * 乘"},
    };
    return all;
}

const CountedDef* countedOf(std::string_view type)
{
    const std::vector<CountedDef>& all = countedBlocks();
    for (const CountedDef& block : all) {
        if (block.type == type) {
            return &block;
        }
    }
    return nullptr;
}

const BlockDef* blockOf(std::string_view type)
{
    const std::vector<BlockDef>& all = blocks();
    for (const BlockDef& block : all) {
        if (block.type == type) {
            return &block;
        }
    }
    return nullptr;
}

enum class MathNumber : std::uint8_t { Unknown, Integer, Float };

MathNumber pinNumber(const Asset& asset, const Graph& graph, const Node& node, std::string_view pin,
                     const Context& context)
{
    if (const Wire* wire = wireTo(graph, node.id, pin)) {
        const Node* source = findNode(graph, wire->from.node);
        if (source == nullptr) {
            return MathNumber::Unknown;
        }
        const std::string type = resolvedType(asset, graph, *source, wire->from.pin, context);
        if (type == "int") {
            return MathNumber::Integer;
        }
        return type == "float" ? MathNumber::Float : MathNumber::Unknown;
    }
    if (node.values.is_object()) {
        const auto found = node.values.find(std::string(pin));
        if (found != node.values.end() && found->is_number()) {
            return found->is_number_float() ? MathNumber::Float : MathNumber::Integer;
        }
    }
    return MathNumber::Unknown;
}

struct NumberKinds {
    bool integer = false;
    bool fractional = false;

    void add(MathNumber kind)
    {
        integer = integer || kind == MathNumber::Integer;
        fractional = fractional || kind == MathNumber::Float;
    }

    [[nodiscard]] std::string type() const
    {
        if (fractional) {
            return "float";
        }
        return integer ? "int" : "any";
    }
};

bool mathValueGiven(const Graph& graph, const Node& node, std::string_view pin)
{
    if (wireTo(graph, node.id, pin) != nullptr) {
        return true;
    }
    if (!node.values.is_object()) {
        return false;
    }
    const auto found = node.values.find(std::string(pin));
    return found != node.values.end() && !found->is_null();
}

NumberKinds countedKinds(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                         int count)
{
    NumberKinds kinds;
    for (int index = 0; index < count; ++index) {
        kinds.add(pinNumber(asset, graph, node, kInputIds[static_cast<std::size_t>(index)], context));
    }
    return kinds;
}

NumberKinds blockKinds(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                       const BlockDef& block)
{
    NumberKinds kinds;
    for (const PinDef& def : block.inputs) {
        kinds.add(pinNumber(asset, graph, node, def.id, context));
    }
    return kinds;
}

PinSpec mathInput(const PinDef& def, bool numeric, const Asset& asset, const Context& context)
{
    PinSpec pin = dataPinOf(std::string(def.id), nodeText(context, def.labelKey, def.labelEnglish),
                            std::string(def.type), true, asset, context);
    if (numeric) {
        pin.group = "value";
        pin.editor = "number";
        pin.defaultValue = 0;
        pin.alwaysShown = true;
    }
    return pin;
}

PinSpec mathOutput(std::string_view type, const Asset& asset, const Context& context)
{
    return dataPinOf("result", nodeText(context, "pin:result", "Result"), std::string(type), false, asset, context);
}

PinSpec mathResult(const Asset& asset, NumberKinds kinds, const Context& context)
{
    const std::string type = kinds.type();
    PinSpec pin = dataPinOf("result", nodeText(context, "pin:result", "Result"), type, false, asset, context);
    if (type == "any") {
        pin.group = "value";
    }
    return pin;
}

bool mathSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    const CountedDef* countedBlock = countedOf(node.type);
    const BlockDef* block = countedBlock != nullptr ? nullptr : blockOf(node.type);
    if (countedBlock == nullptr && block == nullptr) {
        return false;
    }
    spec.tone = Tone::Pure;
    spec.icon = kMathIcon;
    spec.pure = true;
    if (countedBlock != nullptr) {
        spec.title = nodeText(context, countedBlock->titleKey, countedBlock->titleEnglish);
        const int given = intData(node, "count", 2);
        const bool inRange = given >= 2 && given <= 8;
        const int count = inRange ? given : 2;
        if (!inRange) {
            spec.problem = fillTemplate(nodeText(context, "diag:countRange", "The count must be from %1 to %2"), "2",
                                        "8");
        }
        for (int index = 0; index < count; ++index) {
            const auto at = static_cast<std::size_t>(index);
            const std::string id(kInputIds[at]);
            PinSpec pin = dataPinOf(id, nodeText(context, "pin:" + id, std::string(kInputLabels[at])), "any", true,
                                    asset, context);
            pin.group = "value";
            pin.editor = "number";
            pin.defaultValue = 0;
            pin.alwaysShown = true;
            spec.inputs.push_back(std::move(pin));
        }
        spec.outputs.push_back(
            mathResult(asset, countedKinds(asset, graph, node, context, count), context));
        return true;
    }
    spec.title = nodeText(context, block->titleKey, block->titleEnglish);
    for (const PinDef& def : block->inputs) {
        spec.inputs.push_back(mathInput(def, block->numeric, asset, context));
    }
    if (block->numeric) {
        if (node.type == "math.divide" && spec.inputs.size() == 2) {
            spec.inputs[1].defaultValue = 1;
        }
        spec.outputs.push_back(mathResult(asset, blockKinds(asset, graph, node, context, *block), context));
        return true;
    }
    spec.outputs.push_back(mathOutput(block->outputType, asset, context));
    return true;
}

void mathCatalog(const Asset&, const Graph&, const Context&, std::vector<FamilyEntry>& entries)
{
    const auto add = [&entries](std::string type, nlohmann::json data, std::string english, std::string keywords) {
        FamilyEntry entry;
        entry.group = "math";
        entry.node.type = type;
        entry.node.data = std::move(data);
        entry.id = std::move(type);
        entry.english = std::move(english);
        entry.keywords = std::move(keywords);
        entries.push_back(std::move(entry));
    };
    for (const std::string_view id : {"math.add", "math.subtract", "math.multiply", "math.divide"}) {
        if (const CountedDef* block = countedOf(id)) {
            add(std::string(id), nlohmann::json{{"count", 2}}, std::string(block->titleEnglish),
                std::string(block->keywords));
            continue;
        }
        if (const BlockDef* block = blockOf(id)) {
            add(std::string(id), nlohmann::json::object(), std::string(block->titleEnglish),
                std::string(block->keywords));
        }
    }
    for (const BlockDef& block : blocks()) {
        if (block.type == "math.subtract" || block.type == "math.divide") {
            continue;
        }
        nlohmann::json data = nlohmann::json::object();
        if (block.type == "math.mapRange") {
            data["clamped"] = true;
        }
        if (block.type == "math.ease") {
            data["curve"] = "linear";
        }
        add(std::string(block.type), std::move(data), std::string(block.titleEnglish), std::string(block.keywords));
    }
    for (const CountedDef& block : countedBlocks()) {
        if (block.type == "math.add" || block.type == "math.multiply") {
            continue;
        }
        add(std::string(block.type), nlohmann::json{{"count", 2}}, std::string(block.titleEnglish),
            std::string(block.keywords));
    }
}

void mathFields(const Asset&, const Graph&, const Node& node, const Context& context, nlohmann::ordered_json& fields,
                FamilyNames& named)
{
    if (countedOf(node.type) != nullptr) {
        named.insert("count");
        nlohmann::ordered_json count = detailField("count", nodeText(context, "param:count", "Count"), "number",
                                                   intData(node, "count", 2));
        count["min"] = 2;
        count["max"] = 8;
        count["step"] = 1;
        fields.push_back(std::move(count));
    }
    if (node.type == "math.mapRange") {
        named.insert("clamped");
        fields.push_back(detailField("clamped", nodeText(context, "detail:clamped", "Clamped"), "toggle",
                                     boolData(node, "clamped", true)));
    }
    if (node.type == "math.ease") {
        named.insert("curve");
        nlohmann::ordered_json curve = detailField("curve", nodeText(context, "detail:easeCurve", "Curve"), "choice",
                                                   textData(node, "curve", "linear"));
        curve["choices"].push_back(detailChoice("linear", nodeText(context, "curve:linear", "Linear")));
        curve["choices"].push_back(detailChoice("sineIn", nodeText(context, "curve:sineIn", "Sine In")));
        curve["choices"].push_back(detailChoice("sineOut", nodeText(context, "curve:sineOut", "Sine Out")));
        curve["choices"].push_back(detailChoice("sineInOut", nodeText(context, "curve:sineInOut", "Sine In Out")));
        curve["choices"].push_back(detailChoice("easeIn", nodeText(context, "curve:easeIn", "Ease In")));
        curve["choices"].push_back(detailChoice("easeOut", nodeText(context, "curve:easeOut", "Ease Out")));
        curve["choices"].push_back(detailChoice("easeInOut", nodeText(context, "curve:easeInOut", "Ease In Out")));
        fields.push_back(std::move(curve));
    }
}

FamilyEdit mathEdit(Asset&, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                    const Context& context)
{
    if (countedOf(node.type) != nullptr && field == "count") {
        int count = 2;
        bool numbered = true;
        if (value.is_number()) {
            count = static_cast<int>(value.get<double>());
        } else if (value.is_string()) {
            const std::string text = value.get<std::string>();
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), count);
            numbered = parsed.ec == std::errc() && parsed.ptr == text.data() + text.size();
        } else {
            numbered = false;
        }
        if (!numbered || count < 2 || count > 8) {
            return FamilyEdit{true, fillTemplate(nodeText(context, "reason:count", "The count must be from %1 to %2"),
                                                 "2", "8")};
        }
        node.data["count"] = count;
        std::set<std::string, std::less<>> pins;
        for (int index = 0; index < count; ++index) {
            pins.insert(std::string(kInputIds[static_cast<std::size_t>(index)]));
        }
        const std::string id = node.id;
        std::erase_if(graph.wires, [&id, &pins](const Wire& wire) {
            return wire.to.node == id && !pins.contains(wire.to.pin);
        });
        if (node.values.is_object()) {
            for (auto entry = node.values.begin(); entry != node.values.end();) {
                if (pins.contains(entry.key())) {
                    ++entry;
                } else {
                    entry = node.values.erase(entry);
                }
            }
        }
        return FamilyEdit{true, {}};
    }
    if (node.type == "math.mapRange" && field == "clamped") {
        node.data["clamped"] = value.is_boolean() && value.get<bool>();
        return FamilyEdit{true, {}};
    }
    if (node.type == "math.ease" && field == "curve") {
        constexpr std::string_view kCurves[] = {"linear",  "sineIn",  "sineOut", "sineInOut",
                                                "easeIn",  "easeOut", "easeInOut"};
        const std::string curve = value.is_string() ? value.get<std::string>() : std::string();
        if (std::find(std::begin(kCurves), std::end(kCurves), std::string_view(curve)) == std::end(kCurves)) {
            return FamilyEdit{true, nodeText(context, "reason:easeCurve", "That curve does not exist")};
        }
        node.data["curve"] = curve;
        return FamilyEdit{true, {}};
    }
    return {};
}

bool mathPure(Build& b, const Graph& graph, const Node& node)
{
    const std::string& type = node.type;
    if (const CountedDef* countedBlock = countedOf(type)) {
        const int given = intData(node, "count", 2);
        const int count = given >= 2 && given <= 8 ? given : 2;
        std::string args;
        for (int index = 0; index < count; ++index) {
            if (!args.empty()) {
                args += ", ";
            }
            args += inExpr(b, graph, node, kInputIds[static_cast<std::size_t>(index)]);
        }
        put(b, "return { result: __bp.math." + std::string(countedBlock->fn) + "(" + args + ") };");
        return true;
    }
    if (type == "math.subtract") {
        put(b, "return { result: __bp.math.subtract(" + inExpr(b, graph, node, "a") + ", "
                + inExpr(b, graph, node, "b") + ") };");
        return true;
    }
    if (type == "math.divide") {
        const std::string left = inExpr(b, graph, node, "a");
        const std::string right = mathValueGiven(graph, node, "b") ? inExpr(b, graph, node, "b") : std::string("1");
        NumberKinds kinds;
        kinds.add(pinNumber(b.asset, graph, node, "a", b.context));
        kinds.add(pinNumber(b.asset, graph, node, "b", b.context));
        const std::string integers = kinds.type() == "int" ? "true" : "false";
        put(b, "return { result: __bp.math.divide(" + left + ", " + right + ", " + integers + ") };");
        return true;
    }
    const BlockDef* block = blockOf(type);
    if (block == nullptr) {
        return false;
    }
    std::string args;
    for (const PinDef& def : block->inputs) {
        if (!args.empty()) {
            args += ", ";
        }
        args += inExpr(b, graph, node, def.id);
    }
    if (type == "math.mapRange") {
        if (!args.empty()) {
            args += ", ";
        }
        args += boolData(node, "clamped", true) ? "true" : "false";
    }
    if (type == "math.wrap") {
        if (!args.empty()) {
            args += ", ";
        }
        args += blockKinds(b.asset, graph, node, b.context, *block).type() == "int" ? "true" : "false";
    }
    if (type == "math.ease") {
        if (!args.empty()) {
            args += ", ";
        }
        args += jsString(textData(node, "curve", "linear"));
    }
    put(b, "return { result: __bp.math." + std::string(block->fn) + "(" + args + ") };");
    return true;
}

void mathCheck(const Asset&, const Graph& graph, const Node& node, const Context& context,
               std::vector<Diagnostic>& out)
{
    if (countedOf(node.type) == nullptr || !node.data.is_object() || !node.data.contains("count")) {
        return;
    }
    const nlohmann::json& given = node.data.at("count");
    const int count = given.is_number() ? static_cast<int>(given.get<double>()) : 0;
    if (given.is_number() && count >= 2 && count <= 8) {
        return;
    }
    Diagnostic made;
    made.severity = Severity::Error;
    made.code = "bp.countRange";
    made.graph = graph.id;
    made.node = node.id;
    made.text =
        fillTemplate(nodeText(context, "diag:countRange", "The count must be from %1 to %2"), "2", "8");
    out.push_back(std::move(made));
}

bool mathHidesApi(std::string_view member)
{
    constexpr std::string_view kReplaced[] = {"math.clamp", "math.lerp",     "math.round", "math.floor", "math.ceil",
                                              "math.abs",   "math.min",      "math.max",   "math.randomInt"};
    return std::find(std::begin(kReplaced), std::end(kReplaced), member) != std::end(kReplaced);
}

}

const Family& mathFamily()
{
    static const Family family{
        .spec = mathSpec,
        .catalog = mathCatalog,
        .fields = mathFields,
        .edit = mathEdit,
        .pure = mathPure,
        .exec = nullptr,
        .hidesApi = mathHidesApi,
        .check = mathCheck,
    };
    return family;
}

}
