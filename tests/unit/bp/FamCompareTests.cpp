#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Json = nlohmann::ordered_json;

const char* kAsset = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [
    { "id": "v1", "name": "spot", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
    { "id": "v2", "name": "count", "type": "int", "default": 2 },
    { "id": "v3", "name": "caption", "type": "text", "default": "abc" },
    { "id": "v4", "name": "on", "type": "bool", "default": false },
    { "id": "v5", "name": "hero", "type": "enum:t2", "default": "fight" }
  ],
  "enums": [ { "id": "t2", "name": "Mode", "options": [ "idle", "fight", "run" ] } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Events",
      "nodes": [
        { "id": "n1", "type": "compare.equal", "x": 40, "y": 40,
          "data": { "ignoreCase": true }, "values": {}, "comment": "" },
        { "id": "n2", "type": "var.get", "x": 40, "y": 200, "data": { "variable": "v3" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "var.get", "x": 40, "y": 300, "data": { "variable": "v2" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "bool.and", "x": 400, "y": 40,
          "data": { "count": 3 }, "values": {}, "comment": "" },
        { "id": "n5", "type": "bool.not", "x": 400, "y": 220, "data": {}, "values": {}, "comment": "" },
        { "id": "n6", "type": "compare.select", "x": 400, "y": 320,
          "data": { "on": "enum:t2" }, "values": {}, "comment": "" },
        { "id": "n7", "type": "var.get", "x": 40, "y": 400, "data": { "variable": "v5" }, "values": {}, "comment": "" },
        { "id": "n8", "type": "compare.select", "x": 700, "y": 40,
          "data": { "on": "text", "cases": [ "easy", "hard" ] }, "values": {}, "comment": "" },
        { "id": "n9", "type": "compare.inRange", "x": 700, "y": 240,
          "data": { "includeMax": false }, "values": {}, "comment": "" },
        { "id": "n10", "type": "compare.less", "x": 700, "y": 400, "data": {}, "values": {}, "comment": "" },
        { "id": "n11", "type": "var.get", "x": 40, "y": 500, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n12", "type": "var.get", "x": 40, "y": 600, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n13", "type": "var.get", "x": 40, "y": 700, "data": { "variable": "v4" }, "values": {}, "comment": "" },
        { "id": "n14", "type": "compare.equal", "x": 700, "y": 520, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [
        { "from": [ "n2", "value" ], "to": [ "n1", "a" ] },
        { "from": [ "n13", "value" ], "to": [ "n4", "a" ] },
        { "from": [ "n4", "result" ], "to": [ "n5", "a" ] },
        { "from": [ "n13", "value" ], "to": [ "n4", "c" ] },
        { "from": [ "n7", "value" ], "to": [ "n6", "index" ] },
        { "from": [ "n9", "result" ], "to": [ "n4", "b" ] },
        { "from": [ "n11", "value" ], "to": [ "n10", "a" ] },
        { "from": [ "n12", "value" ], "to": [ "n10", "b" ] },
        { "from": [ "n8", "c0" ], "to": [ "n14", "a" ] }
      ],
      "comments": [] }
  ]
})json";

std::shared_ptr<gs::bp::Context> plainContext()
{
    std::shared_ptr<gs::bp::Context> made = bp_test::context();
    made->labels = nullptr;
    return made;
}

gs::bp::Asset assetOf()
{
    return bp_test::parse(kAsset);
}

gs::bp::NodeSpec specOfNode(const gs::bp::Context& context, std::string type, nlohmann::json data = nlohmann::json::object())
{
    gs::bp::Asset asset = assetOf();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node node;
    node.id = "n99";
    node.type = std::move(type);
    node.data = std::move(data);
    node.values = nlohmann::json::object();
    graph->nodes.push_back(std::move(node));
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

std::string joinIds(const std::vector<gs::bp::PinSpec>& pins)
{
    std::string text;
    for (const gs::bp::PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin.id;
    }
    return text;
}

const gs::bp::PinSpec* pinOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    for (const gs::bp::PinSpec& pin : pins) {
        if (pin.id == id) {
            return &pin;
        }
    }
    return nullptr;
}

std::string typeOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin == nullptr ? std::string("?") : pin->type;
}

std::string labelOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin == nullptr ? std::string("?") : pin->label;
}

std::string groupOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin == nullptr ? std::string("?") : pin->group;
}

bool optionalOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin != nullptr && pin->optional;
}

const Json* detailFieldOf(const Json& details, std::string_view name)
{
    if (!details.contains("groups")) {
        return nullptr;
    }
    for (const Json& group : details["groups"]) {
        if (!group.contains("fields")) {
            continue;
        }
        for (const Json& field : group["fields"]) {
            if (field.value("name", std::string()) == name) {
                return &field;
            }
        }
    }
    return nullptr;
}

bool hasWireFrom(const gs::bp::Graph& graph, std::string_view node, std::string_view pin, std::string_view toNode,
                 std::string_view toPin)
{
    return std::any_of(graph.wires.begin(), graph.wires.end(), [&](const gs::bp::Wire& wire) {
        return wire.from.node == node && wire.from.pin == pin && wire.to.node == toNode && wire.to.pin == toPin;
    });
}

bool hasWireInto(const gs::bp::Graph& graph, std::string_view node, std::string_view pin)
{
    return std::any_of(graph.wires.begin(), graph.wires.end(), [node, pin](const gs::bp::Wire& wire) {
        return wire.to.node == node && wire.to.pin == pin;
    });
}

struct Fixture {
    std::shared_ptr<const gs::bp::Context> context = plainContext();
    std::shared_ptr<const gs::bp::Asset> asset = std::make_shared<const gs::bp::Asset>(assetOf());
    std::unique_ptr<gs::bp::Blueprint> blueprint = std::make_unique<gs::bp::Blueprint>(asset, context);

    Fixture() = default;
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    void adopt(const gs::bp::Outcome& outcome)
    {
        REQUIRE(outcome.asset != nullptr);
        asset = outcome.asset;
        blueprint = std::make_unique<gs::bp::Blueprint>(asset, context);
    }
};

}

TEST_CASE("R10: a comparison takes two values of one wildcard group and gives a switch")
{
    const gs::bp::Context context = *plainContext();
    const gs::bp::NodeSpec spec = specOfNode(context, "compare.equal", {{"ignoreCase", true}});
    CHECK(spec.known);
    CHECK(spec.pure);
    CHECK(spec.title == "Equal");
    CHECK(joinIds(spec.inputs) == "a,b");
    CHECK(joinIds(spec.outputs) == "result");
    const gs::bp::PinSpec* one = pinOf(spec.inputs, "a");
    REQUIRE(one != nullptr);
    CHECK(one->type == "any");
    CHECK(one->group == "value");
    CHECK_FALSE(one->optional);
    const gs::bp::PinSpec* two = pinOf(spec.inputs, "b");
    REQUIRE(two != nullptr);
    CHECK(two->group == "value");
    const gs::bp::PinSpec* result = pinOf(spec.outputs, "result");
    REQUIRE(result != nullptr);
    CHECK(result->type == "bool");
    CHECK_FALSE(result->exec);

    CHECK(specOfNode(context, "compare.less").title == "Less Than");
    CHECK(specOfNode(context, "compare.greaterEqual").title == "Greater or Equal");
}

TEST_CASE("R10: nearly equal and in range take numbers")
{
    const gs::bp::Context context = *plainContext();
    const gs::bp::NodeSpec nearly = specOfNode(context, "compare.nearlyEqual");
    CHECK(joinIds(nearly.inputs) == "a,b,tolerance");
    CHECK(typeOf(nearly.inputs, "a") == "float");
    const gs::bp::PinSpec* tolerance = pinOf(nearly.inputs, "tolerance");
    REQUIRE(tolerance != nullptr);
    CHECK(tolerance->optional);
    CHECK(tolerance->defaultValue == 0.0001);
    CHECK(nearly.title == "Nearly Equal");

    const gs::bp::NodeSpec range = specOfNode(context, "compare.inRange");
    CHECK(joinIds(range.inputs) == "value,min,max");
    CHECK(typeOf(range.inputs, "min") == "float");
    CHECK(typeOf(range.inputs, "max") == "float");
    CHECK(range.title == "In Range");
}

TEST_CASE("R10: boolean blocks grow from two to eight inputs")
{
    const gs::bp::Context context = *plainContext();
    const gs::bp::NodeSpec both = specOfNode(context, "bool.and", {{"count", 4}});
    CHECK(both.title == "AND");
    CHECK(joinIds(both.inputs) == "a,b,c,d");
    CHECK(labelOf(both.inputs, "c") == "C");
    CHECK(typeOf(both.inputs, "a") == "bool");
    CHECK(optionalOf(both.inputs, "a"));
    CHECK(joinIds(specOfNode(context, "bool.or", {{"count", 9}}).inputs) == "a,b,c,d,e,f,g,h");
    CHECK(joinIds(specOfNode(context, "bool.not").inputs) == "a");
    CHECK(joinIds(specOfNode(context, "bool.xor").inputs) == "a,b");
    CHECK(specOfNode(context, "bool.nor").title == "NOR");
}

TEST_CASE("R10: select takes its options from the enum, the count or the cases")
{
    const gs::bp::Context context = *plainContext();
    const gs::bp::NodeSpec mode = specOfNode(context, "compare.select", {{"on", "enum:t2"}});
    CHECK(mode.title == "Select Mode");
    CHECK(joinIds(mode.inputs) == "index,c0,c1,c2,default");
    CHECK(typeOf(mode.inputs, "index") == "enum:t2");
    CHECK(labelOf(mode.inputs, "c1") == "fight");
    CHECK(groupOf(mode.inputs, "c1") == "value");
    CHECK(optionalOf(mode.inputs, "default"));
    CHECK(typeOf(mode.outputs, "result") == "any");
    CHECK(groupOf(mode.outputs, "result") == "value");

    const gs::bp::NodeSpec number = specOfNode(context, "compare.select", {{"on", "int"}, {"count", 3}});
    CHECK(number.title == "Select Int");
    CHECK(joinIds(number.inputs) == "index,c0,c1,c2,default");
    CHECK(typeOf(number.inputs, "index") == "int");
    CHECK(labelOf(number.inputs, "c2") == "2");

    const gs::bp::NodeSpec text = specOfNode(context, "compare.select",
                                             {{"on", "text"}, {"cases", {"easy", "hard"}}});
    CHECK(text.title == "Select Text");
    CHECK(joinIds(text.inputs) == "index,c0,c1,default");
    CHECK(typeOf(text.inputs, "index") == "text");
    CHECK(labelOf(text.inputs, "c0") == "easy");

    const gs::bp::NodeSpec gone = specOfNode(context, "compare.select", {{"on", "enum:t9"}});
    CHECK(gone.known);
    CHECK_FALSE(gone.problem.empty());
}

TEST_CASE("R10: the picker offers the comparisons, the booleans and a select per enum")
{
    gs::bp::Asset asset = assetOf();
    const gs::bp::Graph* sheet = gs::bp::findGraph(asset, "g1");
    REQUIRE(sheet != nullptr);
    const std::vector<gs::bp::CatalogEntry> list = gs::bp::catalog(asset, *sheet, *plainContext(), "", "", "");
    const auto found = [&list](std::string_view id) -> const gs::bp::CatalogEntry* {
        for (const gs::bp::CatalogEntry& entry : list) {
            if (entry.id == id) {
                return &entry;
            }
        }
        return nullptr;
    };
    const gs::bp::CatalogEntry* equal = found("compare.equal");
    REQUIRE(equal != nullptr);
    CHECK(equal->group == "math");
    CHECK(equal->title == "Equal");
    CHECK(found("compare.lessEqual") != nullptr);
    CHECK(found("compare.nearlyEqual") != nullptr);
    CHECK(found("compare.inRange") != nullptr);
    CHECK(found("bool.xor") != nullptr);
    CHECK(found("bool.nor") != nullptr);
    const gs::bp::CatalogEntry* index = found("compare.select");
    REQUIRE(index != nullptr);
    CHECK(index->group == "math");
    CHECK(index->title == "Select Int");
    const gs::bp::CatalogEntry* text = found("compare.select:text");
    REQUIRE(text != nullptr);
    CHECK(text->title == "Select Text");
    const gs::bp::CatalogEntry* mode = found("compare.select:enum:t2");
    REQUIRE(mode != nullptr);
    CHECK(mode->group == "types");
    CHECK(mode->title == "Select Mode");

    const std::vector<gs::bp::CatalogEntry> fromSwitch =
        gs::bp::catalog(asset, *sheet, *plainContext(), "n4", "result", "");
    bool equalHere = false;
    bool andHere = false;
    bool delayHere = false;
    bool expressionHere = false;
    for (const gs::bp::CatalogEntry& entry : fromSwitch) {
        if (entry.id == "compare.equal") {
            equalHere = true;
            CHECK(entry.pin == "a");
        }
        if (entry.id == "bool.and") {
            andHere = true;
            CHECK(entry.pin == "a");
        }
        if (entry.id == "flow.delay") {
            delayHere = true;
        }
        if (entry.id == "math.expression") {
            expressionHere = true;
        }
    }
    CHECK(equalHere);
    CHECK(andHere);
    CHECK_FALSE(delayHere);
    CHECK_FALSE(expressionHere);
}

TEST_CASE("R10: a comparison shows ignore case and the edit reaches the block")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n1");
    const Json* ignore = detailFieldOf(details, "ignoreCase");
    REQUIRE(ignore != nullptr);
    CHECK((*ignore)["kind"] == "toggle");
    CHECK((*ignore)["value"] == true);
    const Json* one = detailFieldOf(details, "a");
    REQUIRE(one != nullptr);
    CHECK((*one)["kind"] == "readonly");

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n1", "ignoreCase", false);
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    const gs::bp::Node* node = gs::bp::findNode(fixture.blueprint->asset(), "n1");
    REQUIRE(node != nullptr);
    CHECK(node->data["ignoreCase"] == false);
    CHECK_FALSE(fixture.blueprint->editDetail("g1", "n1", "ignoreCase", "yes").ok());
}

TEST_CASE("R10: the count of an AND block drops the wires of the pins that are gone")
{
    Fixture fixture;
    const gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n4", "count", 2);
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    const gs::bp::Graph* sheet = gs::bp::findGraph(*outcome.asset, "g1");
    REQUIRE(sheet != nullptr);
    CHECK(hasWireInto(*sheet, "n4", "a"));
    CHECK(hasWireInto(*sheet, "n4", "b"));
    CHECK_FALSE(hasWireInto(*sheet, "n4", "c"));
    CHECK(gs::bp::findNode(*outcome.asset, "n13") != nullptr);
}

TEST_CASE("R10: changing the cases of a text select moves its wires with the texts")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n8", "cases", "hard, easy");
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    const gs::bp::Graph* sheet = gs::bp::findGraph(fixture.blueprint->asset(), "g1");
    REQUIRE(sheet != nullptr);
    CHECK(hasWireFrom(*sheet, "n8", "c1", "n14", "a"));
    CHECK_FALSE(hasWireFrom(*sheet, "n8", "c0", "n14", "a"));

    outcome = fixture.blueprint->editDetail("g1", "n8", "cases", "hard");
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    sheet = gs::bp::findGraph(fixture.blueprint->asset(), "g1");
    REQUIRE(sheet != nullptr);
    CHECK_FALSE(hasWireInto(*sheet, "n14", "a"));
    CHECK(!fixture.blueprint->editDetail("g1", "n8", "cases", "hard, hard").ok());
}

TEST_CASE("R10: a point can only be compared for equality")
{
    gs::bp::Asset asset = assetOf();
    const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, *plainContext());
    std::size_t found = 0;
    for (const gs::bp::Diagnostic& item : diagnostics) {
        if (item.code == "bp.compareOnlyEqual") {
            ++found;
            CHECK(item.node == "n10");
        }
    }
    CHECK(found == 1);
}

TEST_CASE("R10: a point and a number cannot be compared")
{
    Fixture fixture;
    const gs::bp::Outcome refused = fixture.blueprint->connect("n11", "value", "n1", "b");
    CHECK_FALSE(refused.ok());
    CHECK_FALSE(refused.reason.empty());
    const gs::bp::Outcome accepted = fixture.blueprint->connect("n2", "value", "n1", "b");
    CHECK(accepted.ok());
}

namespace {

nlohmann::json spotNode(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                        nlohmann::json values = nlohmann::json::object())
{
    return {{"id", std::move(id)},
            {"type", std::move(type)},
            {"x", 0},
            {"y", 0},
            {"data", std::move(data)},
            {"values", std::move(values)},
            {"comment", ""}};
}

nlohmann::json spotWire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json spotFile(nlohmann::json nodes, nlohmann::json wires, nlohmann::json variables)
{
    nlohmann::json graph = {{"id", "g1"},
                            {"kind", "event"},
                            {"name", "Events"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({std::move(graph)})}};
}

}

TEST_CASE("R10: the compiled blueprint calls the compare helpers")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "left"}, {"type", "text"}, {"default", "abc"}},
         {{"id", "v2"}, {"name", "right"}, {"type", "text"}, {"default", "abd"}},
         {{"id", "v3"}, {"name", "amount"}, {"type", "int"}, {"default", 3}}});
    nlohmann::json nodes = nlohmann::json::array(
        {spotNode("n1", "event.load"),
         spotNode("n2", "compare.equal", {{"ignoreCase", true}}),
         spotNode("n3", "var.get", {{"variable", "v1"}}),
         spotNode("n4", "var.get", {{"variable", "v2"}}),
         spotNode("n5", "bool.and", {{"count", 2}}),
         spotNode("n6", "compare.nearlyEqual"),
         spotNode("n7", "compare.inRange"),
         spotNode("n8", "compare.select", {{"on", "int"}, {"count", 2}}),
         spotNode("n9", "var.get", {{"variable", "v3"}}),
         spotNode("n10", "call.api", {{"member", "ui.toast"}}),
         spotNode("n11", "bool.not"),
         spotNode("n12", "compare.select", {{"on", "text"}, {"cases", {"easy", "hard"}}})});
    nlohmann::json wires = nlohmann::json::array(
        {spotWire("n1", "then", "n10", "exec"),
         spotWire("n3", "value", "n2", "a"),
         spotWire("n4", "value", "n2", "b"),
         spotWire("n2", "result", "n10", "message"),
         spotWire("n9", "value", "n6", "a"),
         spotWire("n9", "value", "n6", "b"),
         spotWire("n9", "value", "n7", "value"),
         spotWire("n9", "value", "n8", "index"),
         spotWire("n2", "result", "n5", "a"),
         spotWire("n5", "result", "n11", "a"),
         spotWire("n3", "value", "n12", "index")});
    const gs::bp::Asset asset = bp_test::parse(spotFile(std::move(nodes), std::move(wires),
                                                        std::move(variables)).dump());
    const gs::bp::Context context = *plainContext();
    const gs::bp::CompileResult result =
        gs::bp::compile(asset, context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    CHECK(result.ok);
    CHECK(result.javascript.find("__bp.compare.equal(") != std::string::npos);
    CHECK(result.javascript.find("__bp.compare.nearlyEqual(") != std::string::npos);
    CHECK(result.javascript.find("__bp.compare.inRange(") != std::string::npos);
    CHECK(result.javascript.find("__bp.compare.and(") != std::string::npos);
    CHECK(result.javascript.find("__bp.compare.not(") != std::string::npos);
    CHECK(result.javascript.find("__bp.compare.select(") != std::string::npos);
}
