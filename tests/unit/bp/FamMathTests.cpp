#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <set>
#include <utility>
#include <vector>

using namespace gs::bp;
using namespace bp_test;

namespace {

using Json = nlohmann::json;

nlohmann::json node(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                    nlohmann::json values = nlohmann::json::object())
{
    return {{"id", std::move(id)},   {"type", std::move(type)}, {"x", 0},   {"y", 0},
            {"data", std::move(data)}, {"values", std::move(values)}, {"comment", ""}};
}

nlohmann::json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json fileJson(nlohmann::json nodes, nlohmann::json wires)
{
    Json variables = Json::array();
    variables.push_back(Json{{"id", "v1"}, {"name", "Count"}, {"type", "int"}, {"default", 0}});
    variables.push_back(Json{{"id", "v2"}, {"name", "Ratio"}, {"type", "float"}, {"default", 0.5}});
    Json graph = {{"id", "g1"},       {"kind", "event"}, {"name", "Graph"}, {"nodes", std::move(nodes)},
                  {"wires", std::move(wires)}, {"comments", Json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", Json::array()},
            {"enums", Json::array()},
            {"dispatchers", Json::array()},
            {"graphs", Json::array({std::move(graph)})}};
}

KeyLabels& labelsWithTexts()
{
    static KeyLabels made = [] {
        KeyLabels labels;
        labels.texts["node:math.truncate"] = "Truncate";
        labels.texts["node:math.round"] = "Round";
        labels.texts["node:math.floor"] = "Floor";
        labels.texts["node:math.ceil"] = "Ceiling";
        labels.texts["node:math.clamp"] = "Clamp";
        labels.texts["node:math.lerp"] = "Lerp";
        labels.texts["node:math.mapRange"] = "Map Range";
        labels.texts["node:math.min"] = "Min";
        labels.texts["node:math.max"] = "Max";
        labels.texts["node:math.add"] = "Add";
        labels.texts["node:math.subtract"] = "Subtract";
        labels.texts["diag:countRange"] = "The count must be from %1 to %2";
        labels.texts["reason:count"] = "The count must be from %1 to %2";
        labels.texts["node:math.multiply"] = "Multiply";
        labels.texts["node:math.divide"] = "Divide";
        labels.texts["node:math.abs"] = "Absolute Value";
        labels.texts["node:math.power"] = "Power";
        labels.texts["node:math.sign"] = "Sign";
        labels.texts["node:math.sin"] = "Sin (Degrees)";
        labels.texts["node:math.randomInt"] = "Random Integer in Range";
        labels.texts["node:math.randomBool"] = "Random Boolean";
        labels.texts["pin:value"] = "Value";
        labels.texts["pin:result"] = "Result";
        labels.texts["pin:min"] = "Min";
        labels.texts["pin:max"] = "Max";
        labels.texts["pin:inMin"] = "In Min";
        labels.texts["pin:degrees"] = "Degrees";
        labels.texts["pin:a"] = "A";
        labels.texts["pin:c"] = "C";
        labels.texts["detail:clamped"] = "Clamped";
        labels.texts["param:count"] = "Count";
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

std::shared_ptr<Context> englishContext()
{
    static KeyLabels english = [] {
        KeyLabels made;
        made.missingIsEmpty = true;
        return made;
    }();
    std::shared_ptr<Context> made = bp_test::context();
    made->labels = &english;
    return made;
}

Asset assetOf(const nlohmann::json& file)
{
    return bp_test::parse(file.dump());
}

NodeSpec specOfNode(const std::string& type, nlohmann::json data = nlohmann::json::object())
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(node("n1", type, std::move(data)));
    const Asset asset = assetOf(fileJson(std::move(nodes), nlohmann::json::array()));
    const Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const Node* found = gs::bp::findNode(*graph, "n1");
    REQUIRE(found != nullptr);
    return gs::bp::specOf(asset, *graph, *found, *makeContext());
}

NodeSpec specInEnglish(const std::string& type)
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(node("n1", type));
    const Asset asset = assetOf(fileJson(std::move(nodes), nlohmann::json::array()));
    const Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const Node* found = gs::bp::findNode(*graph, "n1");
    REQUIRE(found != nullptr);
    return gs::bp::specOf(asset, *graph, *found, *englishContext());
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

const PinSpec* pinOf(const std::vector<PinSpec>& pins, std::string_view id)
{
    for (const PinSpec& pin : pins) {
        if (pin.id == id) {
            return &pin;
        }
    }
    return nullptr;
}

Blueprint blueprintOf(const Asset& asset)
{
    return Blueprint(std::make_shared<const Asset>(asset), makeContext());
}

gs::bp::CompileResult compileOf(const nlohmann::json& file)
{
    return gs::bp::compile(assetOf(file), *makeContext(),
                           gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
}

NodeSpec specIn(const Asset& asset, std::string_view nodeId)
{
    const Graph& graph = asset.graphs.front();
    const Node* found = findNode(graph, nodeId);
    if (found == nullptr) {
        return {};
    }
    return specOf(asset, graph, *found, *makeContext());
}

}

TEST_CASE("R10: every math block has the pins and the result type of the contract")
{
    struct Case {
        std::string_view type;
        std::string inputs;
        std::string result;
    };
    const std::vector<Case> cases{
        {"math.truncate", "value", "int"},        {"math.round", "value", "int"},
        {"math.floor", "value", "int"},           {"math.ceil", "value", "int"},
        {"math.clamp", "value,min,max", "any"},   {"math.lerp", "a,b,alpha", "float"},
        {"math.mapRange", "value,inMin,inMax,outMin,outMax", "float"},
        {"math.sign", "value", "any"},            {"math.abs", "value", "any"},
        {"math.power", "base,exponent", "float"}, {"math.sqrt", "value", "float"},
        {"math.sin", "degrees", "float"},         {"math.cos", "degrees", "float"},
        {"math.tan", "degrees", "float"},         {"math.asin", "value", "float"},
        {"math.acos", "value", "float"},          {"math.atan", "value", "float"},
        {"math.atan2", "y,x", "float"},           {"math.exp", "value", "float"},
        {"math.log", "value", "float"},           {"math.modulo", "a,b", "any"},
        {"math.subtract", "a,b", "any"},          {"math.divide", "a,b", "any"},
        {"math.intDivide", "a,b", "int"},         {"math.randomIntInRange", "min,max", "int"},
        {"math.randomFloatInRange", "min,max", "float"}, {"math.randomBool", "", "bool"},
    };
    for (const Case& item : cases) {
        CAPTURE(item.type);
        const NodeSpec spec = specOfNode(std::string(item.type));
        CHECK(spec.known);
        CHECK(spec.pure);
        CHECK(spec.tone == Tone::Pure);
        CHECK_FALSE(spec.latent);
        CHECK(joinIds(spec.inputs) == item.inputs);
        REQUIRE(spec.outputs.size() == 1);
        CHECK(spec.outputs[0].id == "result");
        CHECK(spec.outputs[0].type == item.result);
        for (const PinSpec& pin : spec.inputs) {
            CHECK_FALSE(pin.exec);
            CHECK(pin.optional);
        }
    }
}

TEST_CASE("R10: a placed math block asks for no value")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "math.mapRange"));
    nodes.push_back(node("n3", "math.min", Json{{"count", 3}}));
    nodes.push_back(node("n4", "math.clamp"));
    nodes.push_back(node("n5", "math.randomIntInRange"));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const std::vector<Diagnostic> list = validate(asset, *makeContext());
    for (const Diagnostic& diagnostic : list) {
        CHECK(diagnostic.code != "bp.requiredPin");
    }
    CHECK_FALSE(hasErrors(list));
}

TEST_CASE("R10: math block titles and pin labels come from the labels")
{
    const NodeSpec round = specOfNode("math.round");
    CHECK(round.title == "Round");
    const PinSpec* value = pinOf(round.inputs, "value");
    REQUIRE(value != nullptr);
    CHECK(value->label == "Value");
    CHECK(value->type == "float");
    REQUIRE(round.outputs.size() == 1);
    CHECK(round.outputs[0].label == "Result");

    const NodeSpec range = specOfNode("math.mapRange");
    CHECK(range.title == "Map Range");
    const PinSpec* inMin = pinOf(range.inputs, "inMin");
    REQUIRE(inMin != nullptr);
    CHECK(inMin->label == "In Min");

    const NodeSpec sine = specOfNode("math.sin");
    CHECK(sine.title == "Sin (Degrees)");
    const PinSpec* degrees = pinOf(sine.inputs, "degrees");
    REQUIRE(degrees != nullptr);
    CHECK(degrees->label == "Degrees");
    CHECK(degrees->type == "float");

    const NodeSpec smallest = specOfNode("math.min");
    CHECK(smallest.title == "Min");
    const PinSpec* first = pinOf(smallest.inputs, "a");
    REQUIRE(first != nullptr);
    CHECK(first->label == "A");

    const NodeSpec clamp = specOfNode("math.clamp");
    const PinSpec* clamped = pinOf(clamp.inputs, "value");
    REQUIRE(clamped != nullptr);
    CHECK(clamped->type == "any");
    CHECK(clamped->editor == "number");
    CHECK(clamped->group == "value");
    CHECK(clamped->optional);
    CHECK(clamped->defaultValue == 0);
}

TEST_CASE("R10: a rounding block feeds an int pin without a conversion")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "math.round"));
    nodes.push_back(node("n2", "flow.switch", Json{{"on", "int"}, {"cases", Json::array({1, 2})}}));
    nodes.push_back(node("n3", "math.intDivide"));
    nodes.push_back(node("n4", "math.randomIntInRange"));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const std::shared_ptr<Context> context = makeContext();
    const Graph& graph = asset.graphs.front();
    for (const std::string id : {"n1", "n3", "n4"}) {
        const Connection plain =
            checkConnection(asset, graph, *context, PinRef{id, "result"}, PinRef{"n2", "value"});
        CHECK(plain.join == Join::Plain);
        CHECK(plain.fromType == "int");
        CHECK(plain.toType == "int");
    }
}

TEST_CASE("R10: a numeric block follows the type that is wired")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "var.get", Json{{"variable", "v1"}}));
    nodes.push_back(node("n2", "math.clamp"));
    nodes.push_back(node("n3", "var.get", Json{{"variable", "v2"}}));
    nodes.push_back(node("n4", "math.clamp"));
    nodes.push_back(node("n5", "math.min", Json{{"count", 3}}));
    nodes.push_back(node("n6", "math.abs"));
    Json wires = Json::array();
    wires.push_back(wire("n1", "value", "n2", "value"));
    wires.push_back(wire("n3", "value", "n4", "value"));
    wires.push_back(wire("n1", "value", "n5", "a"));
    const Asset asset = assetOf(fileJson(std::move(nodes), std::move(wires)));
    const std::shared_ptr<Context> context = makeContext();
    const Graph& graph = asset.graphs.front();
    CHECK(resolvedType(asset, graph, *findNode(graph, "n2"), "result", *context) == "int");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n4"), "result", *context) == "float");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n5"), "result", *context) == "int");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n6"), "result", *context) == "any");
    const NodeSpec uncovered = specIn(asset, "n6");
    REQUIRE(uncovered.outputs.size() == 1);
    CHECK(uncovered.outputs[0].group == "value");
    const NodeSpec covered = specIn(asset, "n2");
    for (const PinSpec& pin : covered.inputs) {
        CHECK(pin.group == "value");
    }
}

TEST_CASE("R10: min and max take their input count from the details")
{
    CHECK(joinIds(specOfNode("math.min").inputs) == "a,b");
    CHECK(joinIds(specOfNode("math.min", Json{{"count", 4}}).inputs) == "a,b,c,d");
    const NodeSpec tooMany = specOfNode("math.max", Json{{"count", 99}});
    CHECK(joinIds(tooMany.inputs) == "a,b");
    CHECK(tooMany.problem.find("8") != std::string::npos);
    CHECK(joinIds(specOfNode("math.max", Json{{"count", 1}}).inputs) == "a,b");
    const NodeSpec spec = specOfNode("math.min", Json{{"count", 3}});
    REQUIRE(spec.inputs.size() == 3);
    CHECK(spec.inputs[2].id == "c");
    CHECK(spec.inputs[2].label == "C");
    CHECK(spec.inputs[2].type == "any");
    CHECK(spec.inputs[2].editor == "number");
    CHECK(spec.inputs[2].optional);
    CHECK(spec.inputs[2].defaultValue == 0);
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs[0].type == "any");
}

TEST_CASE("R10: add and multiply take their input count too and drop the wires of a smaller count")
{
    const NodeSpec add = specOfNode("math.add");
    CHECK(add.title == "Add");
    CHECK(joinIds(add.inputs) == "a,b");
    CHECK(joinIds(specOfNode("math.add", Json{{"count", 4}}).inputs) == "a,b,c,d");
    const NodeSpec manyMultipliers = specOfNode("math.multiply", Json{{"count", 99}});
    CHECK(joinIds(manyMultipliers.inputs) == "a,b");
    CHECK(manyMultipliers.problem.find("8") != std::string::npos);
    CHECK(joinIds(specOfNode("math.multiply", Json{{"count", 1}}).inputs) == "a,b");
    REQUIRE(add.outputs.size() == 1);
    CHECK(add.outputs[0].type == "any");
    for (const PinSpec& pin : add.inputs) {
        CHECK(pin.optional);
        CHECK(pin.defaultValue == 0);
        CHECK(pin.group == "value");
    }

    Json nodes = Json::array();
    nodes.push_back(node("n1", "math.add", Json{{"count", 4}}));
    nodes.push_back(node("n2", "var.get", Json{{"variable", "v1"}}));
    Json wires = Json::array();
    wires.push_back(wire("n2", "value", "n1", "d"));
    wires.push_back(wire("n2", "value", "n1", "b"));
    const Asset asset = assetOf(fileJson(std::move(nodes), std::move(wires)));
    const Blueprint blueprint = blueprintOf(asset);
    const Outcome shrunk = blueprint.editDetail("g1", "n1", "count", 2);
    REQUIRE_MESSAGE(shrunk.ok(), shrunk.reason);
    CHECK(shrunk.asset->graphs.front().nodes[0].data["count"] == 2);
    REQUIRE(shrunk.asset->graphs.front().wires.size() == 1);
    CHECK(shrunk.asset->graphs.front().wires.front().to.pin == "b");
    const Blueprint afterShrink = Blueprint(shrunk.asset, makeContext());
    const Outcome grown = afterShrink.editDetail("g1", "n1", "count", 3);
    REQUIRE_MESSAGE(grown.ok(), grown.reason);
    CHECK(joinIds(specIn(*grown.asset, "n1").inputs) == "a,b,c");
}

TEST_CASE("R10: add, subtract, multiply and divide follow the numbers that are wired")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "var.get", Json{{"variable", "v1"}}));
    nodes.push_back(node("n2", "var.get", Json{{"variable", "v2"}}));
    nodes.push_back(node("n3", "math.add"));
    nodes.push_back(node("n4", "math.subtract"));
    nodes.push_back(node("n5", "math.multiply"));
    nodes.push_back(node("n6", "math.divide"));
    nodes.push_back(node("n7", "math.add"));
    nodes.push_back(node("n8", "math.divide"));
    Json wires = Json::array();
    wires.push_back(wire("n1", "value", "n3", "a"));
    wires.push_back(wire("n1", "value", "n4", "a"));
    wires.push_back(wire("n1", "value", "n5", "a"));
    wires.push_back(wire("n1", "value", "n6", "a"));
    wires.push_back(wire("n1", "value", "n7", "a"));
    wires.push_back(wire("n2", "value", "n7", "b"));
    wires.push_back(wire("n1", "value", "n8", "a"));
    wires.push_back(wire("n2", "value", "n8", "b"));
    const Asset asset = assetOf(fileJson(std::move(nodes), std::move(wires)));
    const std::shared_ptr<Context> context = makeContext();
    const Graph& graph = asset.graphs.front();
    for (const char* id : {"n3", "n4", "n5", "n6"}) {
        CHECK(resolvedType(asset, graph, *findNode(graph, id), "result", *context) == "int");
    }
    CHECK(resolvedType(asset, graph, *findNode(graph, "n7"), "result", *context) == "float");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n8"), "result", *context) == "float");
    const NodeSpec mixed = specIn(asset, "n7");
    REQUIRE(mixed.outputs.size() == 1);
    CHECK(mixed.outputs[0].group.empty());

    const NodeSpec divide = specOfNode("math.divide");
    const PinSpec* divisor = pinOf(divide.inputs, "b");
    REQUIRE(divisor != nullptr);
    CHECK(divisor->optional);
    CHECK(divisor->type == "any");
    CHECK(divisor->defaultValue == 1);
    const PinSpec* dividend = pinOf(divide.inputs, "a");
    REQUIRE(dividend != nullptr);
    CHECK(dividend->defaultValue == 0);
}

TEST_CASE("R10: the picker offers the math blocks and hides the API entries they replace")
{
    const Asset asset = assetOf(fileJson(Json::array(), Json::array()));
    const std::shared_ptr<Context> context = makeContext();
    const std::vector<CatalogEntry> entries = catalog(asset, asset.graphs.front(), *context, "", "", "");
    std::set<std::string> ids;
    for (const CatalogEntry& entry : entries) {
        ids.insert(entry.id);
    }
    for (const char* id : {"math.add", "math.subtract", "math.multiply", "math.divide", "math.truncate",
                           "math.round", "math.floor", "math.ceil", "math.clamp", "math.lerp", "math.mapRange",
                           "math.sign", "math.abs", "math.min", "math.max", "math.power", "math.sqrt", "math.sin",
                           "math.cos", "math.tan", "math.asin", "math.acos", "math.atan", "math.atan2", "math.exp",
                           "math.log", "math.modulo", "math.intDivide", "math.randomIntInRange",
                           "math.randomFloatInRange", "math.randomBool"}) {
        CHECK_MESSAGE(ids.contains(id), id);
    }
    CHECK_FALSE(ids.contains("call.api:math.round"));
    CHECK_FALSE(ids.contains("call.api:math.clamp"));
    CHECK_FALSE(ids.contains("call.api:math.randomInt"));
    CHECK(ids.contains("call.api:math.random"));
    CHECK(ids.contains("call.api:math.angle"));
    const std::vector<CatalogEntry> plus = catalog(asset, asset.graphs.front(), *context, "", "", "+");
    bool foundAdd = false;
    for (const CatalogEntry& entry : plus) {
        foundAdd = foundAdd || entry.id == "math.add";
    }
    CHECK(foundAdd);
    const std::vector<CatalogEntry> chinese = catalog(asset, asset.graphs.front(), *context, "", "", "除");
    bool foundDivide = false;
    for (const CatalogEntry& entry : chinese) {
        foundDivide = foundDivide || entry.id == "math.divide";
    }
    CHECK(foundDivide);
    for (const CatalogEntry& entry : entries) {
        if (entry.id == "math.round") {
            CHECK(entry.group == "math");
            CHECK(entry.title == "Round");
            CHECK(entry.node.type == "math.round");
            CHECK_FALSE(entry.latent);
        }
        if (entry.id == "math.mapRange") {
            CHECK(entry.node.data["clamped"] == true);
        }
        if (entry.id == "math.min") {
            CHECK(entry.node.data["count"] == 2);
        }
    }
}

TEST_CASE("R10: map range shows its Clamped toggle and min shows its count")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "math.mapRange"));
    nodes.push_back(node("n2", "math.min", Json{{"count", 4}}));
    nodes.push_back(node("n3", "var.get", Json{{"variable", "v1"}}));
    Json wires = Json::array();
    wires.push_back(wire("n3", "value", "n2", "d"));
    const Asset asset = assetOf(fileJson(std::move(nodes), std::move(wires)));
    const Blueprint blueprint = blueprintOf(asset);
    const auto findField = [](const nlohmann::ordered_json& details,
                              std::string_view name) -> const nlohmann::ordered_json* {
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
    };
    const nlohmann::ordered_json range = blueprint.details("g1", "n1");
    const nlohmann::ordered_json* clamped = findField(range, "clamped");
    REQUIRE(clamped != nullptr);
    CHECK((*clamped)["kind"] == "toggle");
    CHECK((*clamped)["value"] == true);
    CHECK((*clamped)["label"] == "Clamped");
    const nlohmann::ordered_json* inMin = findField(range, "inMin");
    REQUIRE(inMin != nullptr);
    CHECK((*inMin)["kind"] == "number");
    CHECK((*inMin)["value"] == 0);
    CHECK((*inMin)["isDefault"] == true);

    const nlohmann::ordered_json smallest = blueprint.details("g1", "n2");
    const nlohmann::ordered_json* count = findField(smallest, "count");
    REQUIRE(count != nullptr);
    CHECK((*count)["kind"] == "number");
    CHECK((*count)["value"] == 4);

    const Outcome turned = blueprint.editDetail("g1", "n1", "clamped", false);
    REQUIRE_MESSAGE(turned.ok(), turned.reason);
    CHECK(turned.asset->graphs.front().nodes[0].data["clamped"] == false);
    const Blueprint afterClamp = Blueprint(turned.asset, makeContext());
    const Outcome shrunk = afterClamp.editDetail("g1", "n2", "count", 2);
    REQUIRE_MESSAGE(shrunk.ok(), shrunk.reason);
    CHECK(shrunk.asset->graphs.front().nodes[1].data["count"] == 2);
    CHECK(joinIds(specIn(*shrunk.asset, "n2").inputs) == "a,b");
    CHECK(shrunk.asset->graphs.front().wires.empty());
    const Blueprint afterShrink = Blueprint(shrunk.asset, makeContext());
    const Outcome grown = afterShrink.editDetail("g1", "n2", "count", 99);
    CHECK_FALSE(grown.ok());
    CHECK(grown.asset == nullptr);
    CHECK(grown.reason.find("8") != std::string::npos);
}

TEST_CASE("R10: the compiled math blocks call the runtime helpers")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "math.round", Json::object(), Json{{"value", 1.6}}));
    nodes.push_back(node("n3", "math.mapRange", Json{{"clamped", true}}, Json{{"value", 0.5}}));
    nodes.push_back(node("n4", "math.min", Json{{"count", 3}}));
    nodes.push_back(node("n5", "math.randomBool"));
    nodes.push_back(node("n6", "math.atan2"));
    nodes.push_back(node("n7", "math.modulo"));
    nodes.push_back(node("n8", "math.truncate", Json::object(), Json{{"value", -2.7}}));
    nodes.push_back(node("n9", "math.add", Json{{"count", 2}}, Json{{"a", 1}, {"b", 2}}));
    nodes.push_back(node("n10", "math.subtract", Json::object(), Json{{"a", 5}, {"b", 2}}));
    nodes.push_back(node("n11", "math.multiply", Json{{"count", 2}}, Json{{"a", 3}, {"b", 4}}));
    nodes.push_back(node("n12", "math.divide", Json::object(), Json{{"a", 7}, {"b", 2}}));
    nodes.push_back(node("n13", "math.divide", Json::object(), Json{{"a", 7}, {"b", 2.5}}));
    nodes.push_back(node("n14", "math.divide", Json::object(), Json{{"a", 9}}));
    const CompileResult result = compileOf(fileJson(std::move(nodes), Json::array()));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.math.round(1.6)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.truncate") == std::string::npos);
    CHECK(result.javascript.find("__bp.math.trunc(-2.7)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.mapRange(0.5, 0, 0, 0, 0, true)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.min(0, 0, 0)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.randomBool()") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.atan2(0, 0)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.modulo(0, 0)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.add(1, 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.subtract(5, 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.multiply(3, 4)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.divide(7, 2, true)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.divide(7, 2.5, false)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.divide(9, 1, true)") != std::string::npos);
}

TEST_CASE("R10: an expression with a comparison inside brackets gives a bool")
{
    const NodeSpec plain = specOfNode("math.expression", Json{{"expression", "a > b"}});
    REQUIRE(plain.outputs.size() == 1);
    CHECK(plain.outputs[0].type == "bool");
    const NodeSpec bracketed = specOfNode("math.expression", Json{{"expression", "(a > b)"}});
    CHECK(bracketed.outputs[0].type == "bool");
    const NodeSpec nested = specOfNode("math.expression", Json{{"expression", "(max(a, b) >= 0.5)"}});
    CHECK(nested.outputs[0].type == "bool");
    const NodeSpec equality = specOfNode("math.expression", Json{{"expression", "(a + 1) == b"}});
    CHECK(equality.outputs[0].type == "bool");
    const NodeSpec arithmetic = specOfNode("math.expression", Json{{"expression", "(a + b) * 2"}});
    CHECK(arithmetic.outputs[0].type == "float");
}

TEST_CASE("R10: the expression understands exp, log, sign, trunc, asin, acos and atan")
{
    for (const std::string& expression : {"exp(a)", "log(a)", "sign(a)", "trunc(a)", "asin(a)", "acos(a)", "atan(a)"}) {
        CAPTURE(expression);
        const NodeSpec spec = specOfNode("math.expression", Json{{"expression", expression}});
        CHECK(spec.known);
        REQUIRE(spec.inputs.size() == 1);
        CHECK(spec.inputs[0].id == "a");
        const CompileResult result = compileOf(
            fileJson(Json::array({node("n1", "math.expression", Json{{"expression", expression}})}), Json::array()));
        INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
        REQUIRE(result.ok);
        const std::string name = expression.substr(0, expression.size() - 3);
        CHECK(result.javascript.find("Math." + name + "(") != std::string::npos);
    }
}

TEST_CASE("R10: the added math blocks have the pins of the contract")
{
    struct Case {
        std::string_view type;
        std::string inputs;
        std::string outputs;
    };
    const std::vector<Case> cases{
        {"math.wrap", "value,min,max", "result"},
        {"math.fraction", "value", "result"},
        {"math.snap", "value,grid", "result"},
        {"math.interpTo", "current,target,deltaTime,speed", "result"},
        {"math.ease", "a,b,alpha", "result"},
        {"math.logBase", "value,base", "result"},
        {"math.square", "value", "result"},
        {"math.degToRad", "degrees", "result"},
        {"math.radToDeg", "radians", "result"},
        {"math.bitAnd", "a,b", "result"},
        {"math.bitOr", "a,b", "result"},
        {"math.bitXor", "a,b", "result"},
        {"math.bitNot", "value", "result"},
        {"math.shiftLeft", "value,shift", "result"},
        {"math.shiftRight", "value,shift", "result"},
    };
    for (const Case& item : cases) {
        CAPTURE(item.type);
        const NodeSpec spec = specOfNode(std::string(item.type));
        CHECK(spec.known);
        CHECK(spec.pure);
        CHECK(spec.tone == Tone::Pure);
        CHECK_FALSE(spec.latent);
        CHECK(joinIds(spec.inputs) == item.inputs);
        CHECK(joinIds(spec.outputs) == item.outputs);
        REQUIRE(spec.outputs.size() == 1);
        CHECK(spec.outputs[0].id == "result");
        CHECK_FALSE(spec.title.empty());
    }
    CHECK(specOfNode("math.wrap").outputs[0].type == "any");
    CHECK(specOfNode("math.square").outputs[0].type == "any");
    CHECK(specOfNode("math.bitAnd").outputs[0].type == "int");
    CHECK(specOfNode("math.bitAnd").inputs[0].type == "int");
    const NodeSpec snap = specInEnglish("math.snap");
    const PinSpec* grid = pinOf(snap.inputs, "grid");
    REQUIRE(grid != nullptr);
    CHECK(grid->type == "float");
    CHECK(grid->label == "Grid");
    const NodeSpec conversion = specInEnglish("math.radToDeg");
    const PinSpec* radians = pinOf(conversion.inputs, "radians");
    REQUIRE(radians != nullptr);
    CHECK(radians->label == "Radians");
    const NodeSpec wrap = specOfNode("math.wrap");
    for (const PinSpec& pin : wrap.inputs) {
        CHECK(pin.group == "value");
        CHECK(pin.editor == "number");
        CHECK(pin.optional);
    }
    CHECK(wrap.outputs[0].group == "value");
}

TEST_CASE("R10: wrap and square follow the number that is wired")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "var.get", Json{{"variable", "v1"}}));
    nodes.push_back(node("n2", "var.get", Json{{"variable", "v2"}}));
    nodes.push_back(node("n3", "math.wrap"));
    nodes.push_back(node("n4", "math.wrap"));
    nodes.push_back(node("n5", "math.square"));
    nodes.push_back(node("n6", "math.square"));
    Json wires = Json::array();
    wires.push_back(wire("n1", "value", "n3", "value"));
    wires.push_back(wire("n2", "value", "n4", "value"));
    wires.push_back(wire("n1", "value", "n5", "value"));
    wires.push_back(wire("n2", "value", "n6", "value"));
    const Asset asset = assetOf(fileJson(std::move(nodes), std::move(wires)));
    const std::shared_ptr<Context> context = makeContext();
    const Graph& graph = asset.graphs.front();
    CHECK(resolvedType(asset, graph, *findNode(graph, "n3"), "result", *context) == "int");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n4"), "result", *context) == "float");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n5"), "result", *context) == "int");
    CHECK(resolvedType(asset, graph, *findNode(graph, "n6"), "result", *context) == "float");
}

TEST_CASE("R10: Ease shows its curve and remembers the one that is picked")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "math.ease", Json{{"curve", "sineIn"}}));
    nodes.push_back(node("n2", "math.ease"));
    const Asset asset = assetOf(fileJson(std::move(nodes), Json::array()));
    const Blueprint blueprint = blueprintOf(asset);
    const auto findField = [](const nlohmann::ordered_json& details,
                              std::string_view name) -> const nlohmann::ordered_json* {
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
    };
    const nlohmann::ordered_json details = blueprint.details("g1", "n1");
    const nlohmann::ordered_json* curve = findField(details, "curve");
    REQUIRE(curve != nullptr);
    CHECK((*curve)["kind"] == "choice");
    CHECK((*curve)["value"] == "sineIn");
    REQUIRE((*curve)["choices"].size() == 7);
    CHECK((*curve)["choices"][0]["value"] == "linear");
    CHECK((*curve)["choices"][6]["value"] == "easeInOut");
    const nlohmann::ordered_json plain = blueprint.details("g1", "n2");
    const nlohmann::ordered_json* standard = findField(plain, "curve");
    REQUIRE(standard != nullptr);
    CHECK((*standard)["value"] == "linear");

    const Outcome chosen = blueprint.editDetail("g1", "n2", "curve", "easeOut");
    REQUIRE_MESSAGE(chosen.ok(), chosen.reason);
    CHECK(chosen.asset->graphs.front().nodes[1].data["curve"] == "easeOut");
    const Outcome refused = blueprint.editDetail("g1", "n2", "curve", "bounce");
    CHECK_FALSE(refused.ok());
    CHECK_FALSE(refused.reason.empty());
}

TEST_CASE("R10: the added math blocks compile to their runtime calls")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "math.wrap", Json::object(), Json{{"value", -1}, {"min", 0}, {"max", 3}}));
    nodes.push_back(node("n3", "math.wrap", Json::object(), Json{{"value", 3.5}, {"min", 0}, {"max", 3}}));
    nodes.push_back(node("n4", "math.fraction", Json::object(), Json{{"value", -1.25}}));
    nodes.push_back(node("n5", "math.snap", Json::object(), Json{{"value", 4.6}, {"grid", 2}}));
    nodes.push_back(node("n6", "math.interpTo", Json::object(),
                         Json{{"current", 0}, {"target", 10}, {"deltaTime", 0.25}, {"speed", 2}}));
    nodes.push_back(node("n7", "math.ease", Json{{"curve", "sineOut"}},
                         Json{{"a", 0}, {"b", 1}, {"alpha", 0.5}}));
    nodes.push_back(node("n8", "math.logBase", Json::object(), Json{{"value", 8}, {"base", 2}}));
    nodes.push_back(node("n9", "math.square", Json::object(), Json{{"value", 3}}));
    nodes.push_back(node("n10", "math.degToRad", Json::object(), Json{{"degrees", 180}}));
    nodes.push_back(node("n11", "math.radToDeg", Json::object(), Json{{"radians", 1}}));
    nodes.push_back(node("n12", "math.bitAnd", Json::object(), Json{{"a", 6}, {"b", 3}}));
    nodes.push_back(node("n13", "math.bitOr", Json::object(), Json{{"a", 6}, {"b", 3}}));
    nodes.push_back(node("n14", "math.bitXor", Json::object(), Json{{"a", 6}, {"b", 3}}));
    nodes.push_back(node("n15", "math.bitNot", Json::object(), Json{{"value", 0}}));
    nodes.push_back(node("n16", "math.shiftLeft", Json::object(), Json{{"value", 1}, {"shift", 4}}));
    nodes.push_back(node("n17", "math.shiftRight", Json::object(), Json{{"value", -8}, {"shift", 1}}));
    const CompileResult result = compileOf(fileJson(std::move(nodes), Json::array()));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.math.wrap(-1, 0, 3, true)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.wrap(3.5, 0, 3, false)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.fraction(-1.25)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.snap(4.6, 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.interpTo(0, 10, 0.25, 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.ease(0, 1, 0.5, \"sineOut\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.logBase(8, 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.square(3)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.degToRad(180)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.radToDeg(1)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.bitAnd(6, 3)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.bitOr(6, 3)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.bitXor(6, 3)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.bitNot(0)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.shiftLeft(1, 4)") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.shiftRight(-8, 1)") != std::string::npos);
}

TEST_CASE("R10: the picker offers the added math blocks")
{
    const Asset asset = assetOf(fileJson(Json::array(), Json::array()));
    const std::shared_ptr<Context> context = englishContext();
    const std::vector<CatalogEntry> entries = catalog(asset, asset.graphs.front(), *context, "", "", "");
    std::set<std::string> ids;
    for (const CatalogEntry& entry : entries) {
        ids.insert(entry.id);
    }
    for (const char* id : {"math.wrap", "math.fraction", "math.snap", "math.interpTo", "math.ease", "math.logBase",
                           "math.square", "math.degToRad", "math.radToDeg", "math.bitAnd", "math.bitOr",
                           "math.bitXor", "math.bitNot", "math.shiftLeft", "math.shiftRight"}) {
        CHECK_MESSAGE(ids.contains(id), id);
    }
    for (const CatalogEntry& entry : entries) {
        if (entry.id == "math.wrap") {
            CHECK(entry.group == "math");
            CHECK(entry.title == "Wrap");
            CHECK(entry.node.type == "math.wrap");
            CHECK_FALSE(entry.latent);
        }
        if (entry.id == "math.ease") {
            CHECK(entry.group == "math");
            CHECK(entry.node.data["curve"] == "linear");
        }
    }
}
