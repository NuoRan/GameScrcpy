#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace gs::bp;
using namespace bp_test;

namespace {

using Json = nlohmann::json;

Json node(std::string id, std::string type, Json data = Json::object(), Json values = Json::object())
{
    return {{"id", std::move(id)},   {"type", std::move(type)}, {"x", 0},   {"y", 0},
            {"data", std::move(data)}, {"values", std::move(values)}, {"comment", ""}};
}

Json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

Json fileJson(Json nodes, Json wires)
{
    Json graph = {{"id", "g1"},         {"kind", "event"}, {"name", "Graph"}, {"nodes", std::move(nodes)},
                  {"wires", std::move(wires)}, {"comments", Json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", Json::array()},
            {"structs", Json::array()},
            {"enums", Json::array()},
            {"dispatchers", Json::array()},
            {"graphs", Json::array({std::move(graph)})}};
}

KeyLabels& labelsWithTexts()
{
    static KeyLabels made = [] {
        KeyLabels labels;
        labels.texts["node:timeMake"] = "Make Date Time";
        labels.texts["node:timeFormat"] = "Format Date Time";
        labels.texts["node:timeIsTimeOfDayBetween"] = "Is Time of Day Between";
        labels.texts["pin:year"] = "Year";
        labels.texts["pin:format"] = "Format";
        labels.texts["detail:timeUnit"] = "Unit";
        labels.texts["timeUnit:ms"] = "Milliseconds";
        labels.texts["timeUnit:min"] = "Minutes";
        labels.texts["timeUnit:d"] = "Days";
        labels.texts["group:time"] = "Date & Time";
        return labels;
    }();
    return made;
}

std::shared_ptr<Context> makeContext()
{
    std::shared_ptr<Context> made = bp_test::context();
    made->labels = &labelsWithTexts();
    return made;
}

Asset assetOf(const Json& file)
{
    return bp_test::parse(file.dump());
}

NodeSpec specOfNode(const std::string& type, Json data = Json::object(), std::shared_ptr<Context> context = {})
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", type, std::move(data)));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const Node* found = gs::bp::findNode(*graph, "n1");
    REQUIRE(found != nullptr);
    if (context) {
        return gs::bp::specOf(asset, *graph, *found, *context);
    }
    return gs::bp::specOf(asset, *graph, *found, *bp_test::context());
}

std::string joinIds(const std::vector<PinSpec>& pins)
{
    std::string text;
    for (const PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin.id;
    }
    return text;
}

std::string joinNames(const std::vector<std::string>& pins)
{
    std::string text;
    for (const std::string& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin;
    }
    return text;
}

const PinSpec* pinOf(const std::vector<PinSpec>& pins, std::string_view id)
{
    for (const PinSpec& pin : pins) {
        if (pin.id == id) {
            return &pin;
        }
    }
    return nullptr;
}

bool hasEntry(const std::vector<CatalogEntry>& entries, std::string_view id)
{
    for (const CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return true;
        }
    }
    return false;
}

const CatalogEntry* entryOf(const std::vector<CatalogEntry>& entries, std::string_view id)
{
    for (const CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

Blueprint blueprintOf(const Asset& asset)
{
    return Blueprint(std::make_shared<const Asset>(asset), makeContext());
}

CompileResult compileOf(const Json& file)
{
    return gs::bp::compile(assetOf(file), *makeContext(),
                           gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
}

const nlohmann::ordered_json* findField(const nlohmann::ordered_json& details, std::string_view name)
{
    if (!details.contains("groups")) {
        return nullptr;
    }
    for (const nlohmann::ordered_json& group : details["groups"]) {
        for (const nlohmann::ordered_json& item : group["fields"]) {
            if (item.value("name", std::string()) == name) {
                return &item;
            }
        }
    }
    return nullptr;
}

}

TEST_CASE("R10: the date and time blocks have the pins of the contract")
{
    struct Case {
        std::string type;
        std::string title;
        std::vector<std::string> inputs;
        std::vector<std::string> outputs;
    };
    const std::vector<Case> cases{
        {"time.now", "node:timeNow", {}, {"time"}},
        {"time.make", "node:timeMake",
         {"year", "month", "day", "hour", "minute", "second", "millisecond"}, {"time"}},
        {"time.break", "node:timeBreak", {"time"},
         {"year", "month", "day", "hour", "minute", "second", "millisecond", "dayOfWeek", "dayOfYear"}},
        {"time.format", "node:timeFormat", {"time", "format"}, {"result"}},
        {"time.add", "node:timeAdd", {"time", "amount"}, {"time"}},
        {"time.between", "node:timeBetween", {"from", "to"}, {"result"}},
        {"time.startOfDay", "node:timeStartOfDay", {"time"}, {"time"}},
        {"time.todayAt", "node:timeTodayAt", {"hour", "minute"}, {"time"}},
        {"time.isTimeOfDayBetween", "node:timeIsTimeOfDayBetween", {"time", "from", "to"}, {"result"}},
    };
    for (const Case& one : cases) {
        const NodeSpec spec = specOfNode(one.type);
        INFO(one.type);
        CHECK(spec.known);
        CHECK(spec.pure);
        CHECK(spec.tone == Tone::Pure);
        CHECK_FALSE(spec.latent);
        CHECK_FALSE(spec.event);
        CHECK_FALSE(spec.icon.empty());
        CHECK(spec.title == one.title);
        CHECK(joinIds(spec.inputs) == joinNames(one.inputs));
        CHECK(joinIds(spec.outputs) == joinNames(one.outputs));
        for (const PinSpec& input : spec.inputs) {
            INFO(input.id);
            CHECK_FALSE(input.exec);
            CHECK(input.optional);
        }
    }
}

TEST_CASE("R10: date and time pins are milliseconds, whole numbers and text")
{
    const NodeSpec make = specOfNode("time.make");
    const PinSpec* year = pinOf(make.inputs, "year");
    REQUIRE(year != nullptr);
    CHECK(year->type == "int");
    CHECK(year->editor == "number");
    CHECK(year->defaultValue == 1970);
    const PinSpec* month = pinOf(make.inputs, "month");
    REQUIRE(month != nullptr);
    CHECK(month->type == "int");
    CHECK(month->defaultValue == 1);
    const PinSpec* hour = pinOf(make.inputs, "hour");
    REQUIRE(hour != nullptr);
    CHECK(hour->defaultValue == 0);
    REQUIRE(make.outputs.size() == 1);
    CHECK(make.outputs[0].type == "float");

    const NodeSpec broken = specOfNode("time.break");
    REQUIRE(broken.outputs.size() == 9);
    for (const PinSpec& pin : broken.outputs) {
        INFO(pin.id);
        CHECK(pin.type == "int");
    }
    CHECK(broken.outputs[7].id == "dayOfWeek");
    CHECK(broken.outputs[8].id == "dayOfYear");

    const NodeSpec format = specOfNode("time.format");
    const PinSpec* pattern = pinOf(format.inputs, "format");
    REQUIRE(pattern != nullptr);
    CHECK(pattern->type == "text");
    CHECK(pattern->defaultValue == "yyyy-MM-dd HH:mm:ss");
    REQUIRE(format.outputs.size() == 1);
    CHECK(format.outputs[0].type == "text");

    const NodeSpec add = specOfNode("time.add");
    CHECK(pinOf(add.inputs, "time")->type == "float");
    CHECK(pinOf(add.inputs, "amount")->type == "float");
    CHECK(add.outputs[0].type == "float");

    const NodeSpec between = specOfNode("time.between");
    CHECK(pinOf(between.inputs, "from")->type == "float");
    CHECK(pinOf(between.inputs, "to")->type == "float");
    CHECK(between.outputs[0].type == "float");

    const NodeSpec inside = specOfNode("time.isTimeOfDayBetween");
    CHECK(pinOf(inside.inputs, "time")->type == "float");
    CHECK(pinOf(inside.inputs, "from")->type == "text");
    CHECK(pinOf(inside.inputs, "to")->type == "text");
    CHECK(inside.outputs[0].type == "bool");

    const std::vector<std::pair<std::string, std::string>> timeInputs{
        {"time.break", "time"},   {"time.format", "time"}, {"time.add", "time"},
        {"time.between", "from"}, {"time.between", "to"},  {"time.startOfDay", "time"},
        {"time.isTimeOfDayBetween", "time"}};
    for (const std::pair<std::string, std::string>& one : timeInputs) {
        const std::string label = one.first + "." + one.second;
        INFO(label);
        const NodeSpec spec = specOfNode(one.first);
        const PinSpec* pin = pinOf(spec.inputs, one.second);
        REQUIRE(pin != nullptr);
        CHECK(pin->type == "float");
    }
    for (const std::string block : {"time.now", "time.make", "time.add", "time.startOfDay", "time.todayAt"}) {
        INFO(block);
        const NodeSpec spec = specOfNode(block);
        const PinSpec* pin = pinOf(spec.outputs, "time");
        REQUIRE(pin != nullptr);
        CHECK(pin->type == "float");
    }
}

TEST_CASE("R10: date and time titles and pin labels come from the labels")
{
    const std::shared_ptr<Context> context = makeContext();
    const NodeSpec make = specOfNode("time.make", Json::object(), context);
    CHECK(make.title == "Make Date Time");
    CHECK(pinOf(make.inputs, "year")->label == "Year");
    const NodeSpec format = specOfNode("time.format", Json::object(), context);
    CHECK(format.title == "Format Date Time");
    CHECK(pinOf(format.inputs, "format")->label == "Format");
    const NodeSpec inside = specOfNode("time.isTimeOfDayBetween", Json::object(), context);
    CHECK(inside.title == "Is Time of Day Between");
}

TEST_CASE("R10: a placed date block asks for no value")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "time.make"));
    nodes.push_back(node("n3", "time.break"));
    nodes.push_back(node("n4", "time.format"));
    nodes.push_back(node("n5", "time.add"));
    nodes.push_back(node("n6", "time.between"));
    nodes.push_back(node("n7", "time.startOfDay"));
    nodes.push_back(node("n8", "time.todayAt"));
    nodes.push_back(node("n9", "time.isTimeOfDayBetween"));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const std::vector<Diagnostic> list = validate(asset, *makeContext());
    for (const Diagnostic& diagnostic : list) {
        CHECK(diagnostic.code != "bp.requiredPin");
    }
    for (const Diagnostic& diagnostic : list) {
        INFO(diagnostic.code);
        CHECK(diagnostic.severity != Severity::Error);
    }
}

TEST_CASE("R10: the picker offers the date and time blocks in their own group")
{
    const Asset asset = assetOf(fileJson(Json::array(), Json::array()));
    const Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<CatalogEntry> whole = gs::bp::catalog(asset, *graph, *bp_test::context(), "", "", "");
    for (const std::string_view id : {"time.now", "time.make", "time.break", "time.format", "time.add",
                                      "time.between", "time.startOfDay", "time.todayAt",
                                      "time.isTimeOfDayBetween"}) {
        INFO(id);
        CHECK(hasEntry(whole, id));
        const CatalogEntry* entry = entryOf(whole, id);
        REQUIRE(entry != nullptr);
        CHECK(entry->group == "time");
        CHECK(entry->groupTitle == "group:time");
        CHECK_FALSE(entry->latent);
    }
    const CatalogEntry* add = entryOf(whole, "time.add");
    REQUIRE(add != nullptr);
    CHECK(add->node.data["unit"] == "s");
    CHECK(hasEntry(whole, "call.api:time.now"));

    const std::vector<CatalogEntry> search = gs::bp::catalog(asset, *graph, *bp_test::context(), "", "", "between");
    CHECK(hasEntry(search, "time.between"));
    CHECK_FALSE(hasEntry(search, "time.make"));

    const std::optional<CatalogEntry> entry = gs::bp::catalogEntry(asset, *graph, *bp_test::context(), "time.format");
    REQUIRE(entry.has_value());
    CHECK(entry->node.type == "time.format");
    CHECK(entry->node.id.empty());
    CHECK_FALSE(entry->latent);

    const std::optional<CatalogEntry> labelled =
        gs::bp::catalogEntry(asset, *graph, *makeContext(), "time.todayAt");
    REQUIRE(labelled.has_value());
    CHECK(labelled->groupTitle == "Date & Time");
}

TEST_CASE("R10: add and between take their unit from the details")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "time.add"));
    nodes.push_back(node("n2", "time.between", Json{{"unit", "ms"}}));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const Blueprint blueprint = blueprintOf(asset);

    const nlohmann::ordered_json add = blueprint.details("g1", "n1");
    const nlohmann::ordered_json* unit = findField(add, "unit");
    REQUIRE(unit != nullptr);
    CHECK((*unit)["kind"] == "choice");
    CHECK((*unit)["value"] == "s");
    CHECK((*unit)["label"] == "Unit");
    REQUIRE((*unit)["choices"].size() == 5);
    CHECK((*unit)["choices"][0]["value"] == "ms");
    CHECK((*unit)["choices"][0]["text"] == "Milliseconds");
    CHECK((*unit)["choices"][4]["value"] == "d");
    CHECK((*unit)["choices"][4]["text"] == "Days");

    const nlohmann::ordered_json between = blueprint.details("g1", "n2");
    const nlohmann::ordered_json* stored = findField(between, "unit");
    REQUIRE(stored != nullptr);
    CHECK((*stored)["value"] == "ms");

    const Outcome minutes = blueprint.editDetail("g1", "n1", "unit", "min");
    REQUIRE_MESSAGE(minutes.ok(), minutes.reason);
    CHECK(minutes.asset->graphs.front().nodes[0].data["unit"] == "min");

    const Blueprint afterEdit = Blueprint(minutes.asset, makeContext());
    const Outcome refused = afterEdit.editDetail("g1", "n1", "unit", "weeks");
    REQUIRE_MESSAGE(refused.ok(), refused.reason);
    CHECK(refused.asset->graphs.front().nodes[0].data["unit"] == "s");
}

TEST_CASE("R10: the format block falls back to its default pattern")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "time.format"));
    nodes.push_back(node("n2", "time.format", Json::object(), Json{{"format", "HH:mm"}}));
    const CompileResult result = compileOf(fileJson(std::move(nodes), Json::array()));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.time.format(0, \"yyyy-MM-dd HH:mm:ss\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.format(0, \"HH:mm\")") != std::string::npos);
}

TEST_CASE("R10: the compiled date and time blocks call the runtime helpers")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "time.make", Json::object(),
                         Json{{"year", 2025}, {"month", 3}, {"day", 5}, {"hour", 14}, {"minute", 30},
                              {"second", 15}, {"millisecond", 250}}));
    nodes.push_back(node("n3", "time.break"));
    nodes.push_back(node("n4", "time.format"));
    nodes.push_back(node("n5", "time.add", Json{{"unit", "min"}}, Json{{"time", 1735689600000.0}, {"amount", 90}}));
    nodes.push_back(node("n6", "time.between", Json{{"unit", "h"}}, Json{{"from", 0}, {"to", 7200000}}));
    nodes.push_back(node("n7", "time.startOfDay"));
    nodes.push_back(node("n8", "time.todayAt", Json::object(), Json{{"hour", 9}, {"minute", 30}}));
    nodes.push_back(node("n9", "time.isTimeOfDayBetween", Json::object(),
                         Json{{"from", "22:00"}, {"to", "06:00"}}));
    nodes.push_back(node("n10", "time.now"));
    const CompileResult result = compileOf(fileJson(std::move(nodes), Json::array()));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.time.now()") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.make(2025, 3, 5, 14, 30, 15, 250)") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.of(") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.format(") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.add(1735689600000, 90, \"min\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.between(0, 7200000, \"h\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.startOfDay(") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.todayAt(9, 30)") != std::string::npos);
    CHECK(result.javascript.find("__bp.time.isTimeOfDayBetween(0, \"22:00\", \"06:00\")") != std::string::npos);
    CHECK(result.javascript.find("year: __t.year") != std::string::npos);
    CHECK(result.javascript.find("dayOfWeek: __t.dayOfWeek") != std::string::npos);
    CHECK(result.javascript.find("dayOfYear: __t.dayOfYear") != std::string::npos);
}

TEST_CASE("R10: every date and time pin is a float like the result of time.now and joins without a conversion")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "time.make", Json::object(), Json{{"year", 2025}, {"month", 6}, {"day", 10}}));
    nodes.push_back(node("n2", "time.break"));
    nodes.push_back(node("n3", "time.format"));
    nodes.push_back(node("n4", "time.add"));
    nodes.push_back(node("n5", "time.between"));
    nodes.push_back(node("n6", "time.startOfDay"));
    nodes.push_back(node("n7", "time.todayAt"));
    nodes.push_back(node("n8", "time.isTimeOfDayBetween"));
    nodes.push_back(node("n9", "time.now"));
    nodes.push_back(node("n10", "call.api", Json{{"member", "time.now"}}));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const std::shared_ptr<Context> context = makeContext();
    const Graph& graph = asset.graphs.front();
    const Node* stopwatchNode = findNode(graph, "n10");
    REQUIRE(stopwatchNode != nullptr);
    const NodeSpec stopwatch = specOf(asset, graph, *stopwatchNode, *context);
    const PinSpec* stopwatchResult = pinOf(stopwatch.outputs, "result");
    REQUIRE(stopwatchResult != nullptr);
    CHECK(stopwatchResult->type == "float");

    const std::vector<PinRef> sources{PinRef{"n1", "time"}, PinRef{"n4", "time"}, PinRef{"n6", "time"},
                                      PinRef{"n7", "time"}, PinRef{"n9", "time"}, PinRef{"n10", "result"}};
    const std::vector<PinRef> targets{PinRef{"n2", "time"}, PinRef{"n3", "time"}, PinRef{"n4", "time"},
                                      PinRef{"n5", "from"}, PinRef{"n5", "to"},   PinRef{"n6", "time"},
                                      PinRef{"n8", "time"}};
    for (const PinRef& from : sources) {
        for (const PinRef& to : targets) {
            if (from.node == to.node) {
                continue;
            }
            const std::string route = from.node + "." + from.pin + " -> " + to.node + "." + to.pin;
            INFO(route);
            const Connection joined = checkConnection(asset, graph, *context, from, to);
            CHECK(joined.join == Join::Plain);
            CHECK(joined.fromType == "float");
            CHECK(joined.toType == "float");
        }
    }

    Json wired = Json::array();
    wired.push_back(node("n1", "time.make", Json::object(), Json{{"year", 2025}, {"month", 6}, {"day", 10}}));
    wired.push_back(node("n2", "time.break"));
    Json wires = Json::array();
    wires.push_back(wire("n1", "time", "n2", "time"));
    const CompileResult result = compileOf(fileJson(std::move(wired), std::move(wires)));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.time.of(__bp.pure(__f, __e, \"n1\", ") != std::string::npos);
    CHECK(result.javascript.find("__bp.convert(") == std::string::npos);
}
