#include "Families.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kTimeType = "float";
constexpr std::string_view kTimeIcon = "history";
constexpr std::string_view kDefaultFormat = "yyyy-MM-dd HH:mm:ss";

struct Unit {
    std::string_view id;
    std::string_view labelKey;
    std::string_view english;
};

constexpr Unit kUnits[] = {
    {"ms", "timeUnit:ms", "Milliseconds"},
    {"s", "timeUnit:s", "Seconds"},
    {"min", "timeUnit:min", "Minutes"},
    {"h", "timeUnit:h", "Hours"},
    {"d", "timeUnit:d", "Days"},
};

bool knownUnit(std::string_view id)
{
    for (const Unit& unit : kUnits) {
        if (unit.id == id) {
            return true;
        }
    }
    return false;
}

std::string unitOf(const Node& node)
{
    const std::string stored = textData(node, "unit", "s");
    return knownUnit(stored) ? stored : std::string("s");
}

bool isUnitBlock(std::string_view type)
{
    return type == "time.add" || type == "time.between";
}

PinSpec pinOf(const Asset& asset, const Context& context, std::string id, std::string_view labelKey,
              std::string_view english, std::string_view type)
{
    return dataPinOf(std::move(id), nodeText(context, labelKey, english), std::string(type), true, asset, context);
}

PinSpec timeIn(const Asset& asset, const Context& context, std::string id, std::string_view english)
{
    return pinOf(asset, context, std::move(id), "pin:time", english, kTimeType);
}

PinSpec timeOut(const Asset& asset, const Context& context)
{
    return dataPinOf("time", nodeText(context, "pin:time", "Time"), std::string(kTimeType), false, asset, context);
}

PinSpec intIn(const Asset& asset, const Context& context, std::string id, std::string_view english, int fallback,
              double lowest, double highest)
{
    PinSpec pin = pinOf(asset, context, id, "pin:" + id, english, "int");
    pin.defaultValue = fallback;
    pin.min = lowest;
    pin.max = highest;
    return pin;
}

PinSpec intOut(const Asset& asset, const Context& context, std::string id, std::string_view english)
{
    const std::string key = "pin:" + id;
    return dataPinOf(std::move(id), nodeText(context, key, english), "int", false, asset, context);
}

PinSpec textOut(const Asset& asset, const Context& context)
{
    return dataPinOf("result", nodeText(context, "pin:result", "Result"), "text", false, asset, context);
}

PinSpec numberOut(const Asset& asset, const Context& context)
{
    return dataPinOf("result", nodeText(context, "pin:result", "Result"), std::string(kTimeType), false, asset,
                     context);
}

PinSpec boolOut(const Asset& asset, const Context& context)
{
    return dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset, context);
}

void pureNode(NodeSpec& spec, const Context& context, std::string_view key, std::string_view english)
{
    spec.tone = Tone::Pure;
    spec.pure = true;
    spec.icon = std::string(kTimeIcon);
    spec.title = nodeText(context, key, english);
}

std::string valueOf(Build& b, const Graph& graph, const Node& node, std::string_view pin, std::string_view type,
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

bool timeSpec(const Asset& asset, const Graph&, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (type == "time.now") {
        pureNode(spec, context, "node:timeNow", "Now");
        spec.outputs.push_back(timeOut(asset, context));
        return true;
    }
    if (type == "time.make") {
        pureNode(spec, context, "node:timeMake", "Make Date Time");
        spec.inputs.push_back(intIn(asset, context, "year", "Year", 1970, 1, 9999));
        spec.inputs.push_back(intIn(asset, context, "month", "Month", 1, 1, 12));
        spec.inputs.push_back(intIn(asset, context, "day", "Day", 1, 1, 31));
        spec.inputs.push_back(intIn(asset, context, "hour", "Hour", 0, 0, 23));
        spec.inputs.push_back(intIn(asset, context, "minute", "Minute", 0, 0, 59));
        spec.inputs.push_back(intIn(asset, context, "second", "Second", 0, 0, 59));
        spec.inputs.push_back(intIn(asset, context, "millisecond", "Millisecond", 0, 0, 999));
        spec.outputs.push_back(timeOut(asset, context));
        return true;
    }
    if (type == "time.break") {
        pureNode(spec, context, "node:timeBreak", "Break Date Time");
        spec.inputs.push_back(timeIn(asset, context, "time", "Time"));
        spec.outputs.push_back(intOut(asset, context, "year", "Year"));
        spec.outputs.push_back(intOut(asset, context, "month", "Month"));
        spec.outputs.push_back(intOut(asset, context, "day", "Day"));
        spec.outputs.push_back(intOut(asset, context, "hour", "Hour"));
        spec.outputs.push_back(intOut(asset, context, "minute", "Minute"));
        spec.outputs.push_back(intOut(asset, context, "second", "Second"));
        spec.outputs.push_back(intOut(asset, context, "millisecond", "Millisecond"));
        spec.outputs.push_back(intOut(asset, context, "dayOfWeek", "Day of Week"));
        spec.outputs.push_back(intOut(asset, context, "dayOfYear", "Day of Year"));
        return true;
    }
    if (type == "time.format") {
        pureNode(spec, context, "node:timeFormat", "Format Date Time");
        spec.inputs.push_back(timeIn(asset, context, "time", "Time"));
        PinSpec pattern = pinOf(asset, context, "format", "pin:format", "Format", "text");
        pattern.defaultValue = std::string(kDefaultFormat);
        spec.inputs.push_back(std::move(pattern));
        spec.outputs.push_back(textOut(asset, context));
        return true;
    }
    if (type == "time.add") {
        pureNode(spec, context, "node:timeAdd", "Add Time");
        spec.inputs.push_back(timeIn(asset, context, "time", "Time"));
        spec.inputs.push_back(pinOf(asset, context, "amount", "pin:amount", "Amount", kTimeType));
        spec.outputs.push_back(timeOut(asset, context));
        return true;
    }
    if (type == "time.between") {
        pureNode(spec, context, "node:timeBetween", "Time Between");
        spec.inputs.push_back(pinOf(asset, context, "from", "pin:from", "From", kTimeType));
        spec.inputs.push_back(pinOf(asset, context, "to", "pin:to", "To", kTimeType));
        spec.outputs.push_back(numberOut(asset, context));
        return true;
    }
    if (type == "time.startOfDay") {
        pureNode(spec, context, "node:timeStartOfDay", "Start of Day");
        spec.inputs.push_back(timeIn(asset, context, "time", "Time"));
        spec.outputs.push_back(timeOut(asset, context));
        return true;
    }
    if (type == "time.todayAt") {
        pureNode(spec, context, "node:timeTodayAt", "Today At");
        spec.inputs.push_back(intIn(asset, context, "hour", "Hour", 0, 0, 23));
        spec.inputs.push_back(intIn(asset, context, "minute", "Minute", 0, 0, 59));
        spec.outputs.push_back(timeOut(asset, context));
        return true;
    }
    if (type == "time.isTimeOfDayBetween") {
        pureNode(spec, context, "node:timeIsTimeOfDayBetween", "Is Time of Day Between");
        spec.inputs.push_back(timeIn(asset, context, "time", "Time"));
        spec.inputs.push_back(pinOf(asset, context, "from", "pin:from", "From", "text"));
        spec.inputs.push_back(pinOf(asset, context, "to", "pin:to", "To", "text"));
        spec.outputs.push_back(boolOut(asset, context));
        return true;
    }
    return false;
}

void timeCatalog(const Asset&, const Graph&, const Context&, std::vector<FamilyEntry>& entries)
{
    const auto add = [&entries](const char* id, nlohmann::json data, const char* english, const char* keywords) {
        Node node;
        node.type = id;
        node.data = std::move(data);
        entries.push_back(FamilyEntry{.id = id, .group = "time", .node = std::move(node), .english = english,
                                      .keywords = keywords});
    };
    add("time.now", nlohmann::json::object(), "Now", "time now current clock wall today 现在 当前 时间");
    add("time.make", nlohmann::json::object(), "Make Date Time", "date time make build clock calendar 日期 时间");
    add("time.break", nlohmann::json::object(), "Break Date Time",
        "date time break split clock calendar parts 日期 时间");
    add("time.format", nlohmann::json::object(), "Format Date Time",
        "date time format text pattern clock string 格式化 日期 时间");
    add("time.add", nlohmann::json::object({{"unit", "s"}}), "Add Time",
        "date time add plus shift later 加法 日期 时间");
    add("time.between", nlohmann::json::object({{"unit", "s"}}), "Time Between",
        "date time between difference duration elapsed 间隔 时间");
    add("time.startOfDay", nlohmann::json::object(), "Start of Day",
        "date time day start midnight today 今天 零点 日期");
    add("time.todayAt", nlohmann::json::object(), "Today At", "date time today at clock 今天 时刻 日期");
    add("time.isTimeOfDayBetween", nlohmann::json::object(), "Is Time of Day Between",
        "date time between range day night check 时间段 判断");
}

void timeFields(const Asset&, const Graph&, const Node& node, const Context& context, nlohmann::ordered_json& fields,
                FamilyNames& named)
{
    if (!isUnitBlock(node.type)) {
        return;
    }
    named.insert("unit");
    nlohmann::ordered_json made =
        detailField("unit", nodeText(context, "detail:timeUnit", "Unit"), "choice", unitOf(node));
    for (const Unit& unit : kUnits) {
        made["choices"].push_back(detailChoice(std::string(unit.id), nodeText(context, unit.labelKey, unit.english)));
    }
    fields.push_back(std::move(made));
}

FamilyEdit timeEdit(Asset&, Graph&, Node& node, const std::string& field, const nlohmann::json& value, const Context&)
{
    if (!isUnitBlock(node.type) || field != "unit") {
        return {};
    }
    const std::string wanted = value.is_string() ? value.get<std::string>() : std::string();
    node.data["unit"] = knownUnit(wanted) ? wanted : std::string("s");
    return FamilyEdit{true, {}};
}

bool timePure(Build& b, const Graph& graph, const Node& node)
{
    const std::string& type = node.type;
    if (type == "time.now") {
        put(b, "return { time: __bp.time.now() };");
        return true;
    }
    if (type == "time.make") {
        put(b, "return { time: __bp.time.make(" + valueOf(b, graph, node, "year", "int", "1970") + ", "
                + valueOf(b, graph, node, "month", "int", "1") + ", "
                + valueOf(b, graph, node, "day", "int", "1") + ", "
                + valueOf(b, graph, node, "hour", "int", "0") + ", "
                + valueOf(b, graph, node, "minute", "int", "0") + ", "
                + valueOf(b, graph, node, "second", "int", "0") + ", "
                + valueOf(b, graph, node, "millisecond", "int", "0") + ") };");
        return true;
    }
    if (type == "time.break") {
        put(b, "const __t = __bp.time.of(" + inExpr(b, graph, node, "time") + ");");
        put(b, "return { year: __t.year, month: __t.month, day: __t.day, hour: __t.hour, minute: __t.minute, "
                "second: __t.second, millisecond: __t.millisecond, dayOfWeek: __t.dayOfWeek, "
                "dayOfYear: __t.dayOfYear };");
        return true;
    }
    if (type == "time.format") {
        put(b, "return { result: __bp.time.format(" + valueOf(b, graph, node, "time", std::string(kTimeType), "0")
                + ", " + valueOf(b, graph, node, "format", "text", jsString(kDefaultFormat)) + ") };");
        return true;
    }
    if (type == "time.add") {
        put(b, "return { time: __bp.time.add(" + valueOf(b, graph, node, "time", std::string(kTimeType), "0") + ", "
                + valueOf(b, graph, node, "amount", std::string(kTimeType), "0") + ", "
                + jsString(unitOf(node)) + ") };");
        return true;
    }
    if (type == "time.between") {
        put(b, "return { result: __bp.time.between(" + valueOf(b, graph, node, "from", std::string(kTimeType), "0")
                + ", " + valueOf(b, graph, node, "to", std::string(kTimeType), "0") + ", " + jsString(unitOf(node))
                + ") };");
        return true;
    }
    if (type == "time.startOfDay") {
        put(b, "return { time: __bp.time.startOfDay(" + valueOf(b, graph, node, "time", std::string(kTimeType), "0")
                + ") };");
        return true;
    }
    if (type == "time.todayAt") {
        put(b, "return { time: __bp.time.todayAt(" + valueOf(b, graph, node, "hour", "int", "0") + ", "
                + valueOf(b, graph, node, "minute", "int", "0") + ") };");
        return true;
    }
    if (type == "time.isTimeOfDayBetween") {
        put(b, "return { result: __bp.time.isTimeOfDayBetween("
                + valueOf(b, graph, node, "time", std::string(kTimeType), "0") + ", "
                + valueOf(b, graph, node, "from", "text", jsString("00:00")) + ", "
                + valueOf(b, graph, node, "to", "text", jsString("00:00")) + ") };");
        return true;
    }
    return false;
}

}

const Family& timeFamily()
{
    static const Family family{.spec = &timeSpec,
                               .catalog = &timeCatalog,
                               .fields = &timeFields,
                               .edit = &timeEdit,
                               .pure = &timePure};
    return family;
}

}
