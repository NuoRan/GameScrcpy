#include <gs/bp/Blueprint.h>

#include "Fixture.h"

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace {

using Json = nlohmann::ordered_json;

const char* kAsset = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [
    { "id": "v1", "name": "aiming", "type": "bool", "default": false },
    { "id": "v2", "name": "score", "type": "int", "default": 3 },
    { "id": "v3", "name": "mode", "type": "enum:t2", "default": "fight" },
    { "id": "v5", "name": "spot", "type": "struct:t1",
      "default": { "where": { "x": 0.5, "y": 0.5 }, "title": "" } }
  ],
  "structs": [
    { "id": "t1", "name": "Target", "fields": [
      { "id": "p1", "name": "where", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
      { "id": "p2", "name": "title", "type": "text", "default": "" } ] }
  ],
  "enums": [ { "id": "t2", "name": "Mode", "options": [ "idle", "fight" ] } ],
  "dispatchers": [ { "id": "d1", "name": "changed", "params": [
    { "id": "p3", "name": "open", "type": "bool", "default": false } ], "public": true } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Events",
      "nodes": [
        { "id": "n1", "type": "event.control", "x": 40, "y": 60,
          "data": { "control": "holdF", "event": "onPress" }, "values": {}, "comment": "" },
        { "id": "n2", "type": "event.key", "x": 40, "y": 200,
          "data": { "key": "F", "trigger": "onTap" }, "values": {}, "comment": "key" },
        { "id": "n3", "type": "event.custom", "x": 40, "y": 320,
          "data": { "name": "fired", "params": [ { "id": "p21", "name": "amount", "type": "int", "default": 1 } ],
                    "public": false }, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.sequence", "x": 300, "y": 60, "data": { "count": 3 }, "values": {}, "comment": "" },
        { "id": "n5", "type": "flow.switch", "x": 560, "y": 60,
          "data": { "on": "int", "cases": [ 1, 2 ] }, "values": {}, "comment": "" },
        { "id": "n6", "type": "var.get", "x": 300, "y": 220, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n7", "type": "machine.state", "x": 40, "y": 460,
          "data": { "state": "s1", "start": true }, "values": {}, "comment": "" },
        { "id": "n8", "type": "math.expression", "x": 300, "y": 320,
          "data": { "expression": "a + b" }, "values": {}, "comment": "" },
        { "id": "n9", "type": "convert", "x": 300, "y": 420,
          "data": { "from": "int", "to": "float" }, "values": {}, "comment": "" },
        { "id": "n10", "type": "flow.multiGate", "x": 560, "y": 200,
          "data": { "count": 2, "random": false, "loop": false, "startIndex": 0 }, "values": {}, "comment": "" },
        { "id": "n11", "type": "flow.doOnce", "x": 560, "y": 320,
          "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n12", "type": "call.function", "x": 300, "y": 520,
          "data": { "function": "f1" }, "values": { "p4": 5 }, "comment": "" },
        { "id": "n13", "type": "enum.value", "x": 300, "y": 620,
          "data": { "enum": "t2", "option": "fight" }, "values": {}, "comment": "" },
        { "id": "n14", "type": "dispatcher.call", "x": 560, "y": 420,
          "data": { "dispatcher": "d1" }, "values": { "p3": true }, "comment": "" },
        { "id": "n15", "type": "call.event", "x": 560, "y": 520,
          "data": { "event": "n3" }, "values": { "p21": 2 }, "comment": "" },
        { "id": "n16", "type": "struct.make", "x": 560, "y": 620,
          "data": { "struct": "t1" }, "values": {}, "comment": "" },
        { "id": "n17", "type": "var.set", "x": 800, "y": 60,
          "data": { "variable": "v2" }, "values": {}, "comment": "" },
        { "id": "n18", "type": "flow.gate", "x": 800, "y": 200,
          "data": { "startClosed": true }, "values": {}, "comment": "" },
        { "id": "n19", "type": "flow.switch", "x": 1040, "y": 60,
          "data": { "on": "enum:t2" }, "values": {}, "comment": "" },
        { "id": "n25", "type": "flow.switch", "x": 1040, "y": 300,
          "data": { "on": "int", "cases": [ 5, 6, 7 ] }, "values": {}, "comment": "" }
      ],
      "wires": [
        { "from": [ "n1", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n4", "o0" ], "to": [ "n5", "exec" ] },
        { "from": [ "n4", "o1" ], "to": [ "n10", "exec" ] },
        { "from": [ "n4", "o2" ], "to": [ "n11", "exec" ] },
        { "from": [ "n5", "c0" ], "to": [ "n17", "exec" ] },
        { "from": [ "n5", "c1" ], "to": [ "n11", "exec" ] },
        { "from": [ "n6", "value" ], "to": [ "n12", "p4" ] },
        { "from": [ "n8", "result" ], "to": [ "n15", "p21" ] },
        { "from": [ "n9", "result" ], "to": [ "n16", "p2" ] },
        { "from": [ "n10", "o0" ], "to": [ "n18", "enter" ] },
        { "from": [ "n14", "then" ], "to": [ "n11", "exec" ] },
        { "from": [ "n19", "c0" ], "to": [ "n17", "exec" ] },
        { "from": [ "n19", "c1" ], "to": [ "n11", "exec" ] },
        { "from": [ "n25", "c0" ], "to": [ "n17", "exec" ] },
        { "from": [ "n25", "c1" ], "to": [ "n11", "exec" ] },
        { "from": [ "n25", "c2" ], "to": [ "n18", "enter" ] }
      ],
      "comments": [ { "id": "c1", "x": 20, "y": 20, "width": 600, "height": 260, "title": "Fire", "color": "blue" } ] },
    { "id": "f1", "kind": "function", "name": "Combo", "public": false, "pure": false, "category": "",
      "description": "",
      "inputs": [ { "id": "p4", "name": "times", "type": "int", "default": 3 } ],
      "outputs": [ { "id": "p5", "name": "done", "type": "bool", "default": false } ],
      "locals": [ { "id": "v4", "name": "played", "type": "int", "default": 0 } ],
      "nodes": [
        { "id": "n20", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n21", "type": "function.return", "x": 320, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n22", "type": "math.expression", "x": 160, "y": 60,
          "data": { "expression": "a + 1" }, "values": {}, "comment": "" }
      ],
      "wires": [
        { "from": [ "n20", "then" ], "to": [ "n21", "exec" ] },
        { "from": [ "n20", "p4" ], "to": [ "n22", "a" ] }
      ],
      "comments": [] },
    { "id": "m1", "kind": "machine", "name": "Idle", "owner": "n7",
      "nodes": [ { "id": "n23", "type": "machine.state", "x": 40, "y": 60,
                   "data": { "state": "s1", "start": true }, "values": {}, "comment": "" } ],
      "wires": [], "comments": [] },
    { "id": "s1", "kind": "state", "name": "Lobby", "machine": "m1",
      "nodes": [ { "id": "n24", "type": "state.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" } ],
      "wires": [], "comments": [] }
  ]
})json";

struct Fixture {
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    std::shared_ptr<const gs::bp::Asset> asset;
    std::unique_ptr<gs::bp::Blueprint> blueprint;

    explicit Fixture(std::string_view json = kAsset)
        : asset(std::make_shared<const gs::bp::Asset>(bp_test::parse(json))),
          blueprint(std::make_unique<gs::bp::Blueprint>(asset, context))
    {
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    void adopt(const gs::bp::Outcome& outcome)
    {
        REQUIRE(outcome.asset != nullptr);
        asset = outcome.asset;
        blueprint = std::make_unique<gs::bp::Blueprint>(asset, context);
    }
};

const Json* detailField(const Json& details, std::string_view name)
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

const gs::bp::Wire* wireFrom(const gs::bp::Graph& graph, std::string_view node, std::string_view pin)
{
    for (const gs::bp::Wire& wire : graph.wires) {
        if (wire.from.node == node && wire.from.pin == pin) {
            return &wire;
        }
    }
    return nullptr;
}

Json dataOf(const gs::bp::Asset& asset, std::string_view id)
{
    const gs::bp::Node* node = gs::bp::findNode(asset, id);
    return node != nullptr ? Json(node->data) : Json();
}

bool hasWire(const gs::bp::Graph& graph, std::string_view fromNode, std::string_view fromPin, std::string_view toNode,
             std::string_view toPin)
{
    for (const gs::bp::Wire& wire : graph.wires) {
        if (wire.from.node == fromNode && wire.from.pin == fromPin && wire.to.node == toNode
            && wire.to.pin == toPin) {
            return true;
        }
    }
    return false;
}

std::size_t countType(const gs::bp::Asset& asset, std::string_view type)
{
    std::size_t count = 0;
    for (const gs::bp::Graph& graph : asset.graphs) {
        for (const gs::bp::Node& node : graph.nodes) {
            if (node.type == type) {
                ++count;
            }
        }
    }
    return count;
}

}

TEST_CASE("R10: details of a key event show key, trigger and hold, with no repeat rule")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n2");
    REQUIRE(details.contains("groups"));
    const Json* key = detailField(details, "key");
    REQUIRE(key != nullptr);
    CHECK((*key)["kind"] == "key");
    CHECK((*key)["value"] == "F");
    const Json* trigger = detailField(details, "trigger");
    REQUIRE(trigger != nullptr);
    CHECK((*trigger)["choices"].size() == 6);
    CHECK((*trigger)["value"] == "onTap");
    CHECK(detailField(details, "holdMs") == nullptr);
    CHECK(detailField(details, "again") == nullptr);

    const gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n2", "trigger", "onLongPress");
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    const Json held = gs::bp::Blueprint(outcome.asset, fixture.context).details("g1", "n2");
    const Json* hold = detailField(held, "holdMs");
    REQUIRE(hold != nullptr);
    CHECK((*hold)["value"] == 500);
    CHECK((*hold)["kind"] == "duration");
    CHECK((*hold)["min"] == 100);
    CHECK((*hold)["max"] == 10000);
}

TEST_CASE("R10: key event edits change the key and the hold time")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n2", "key", "G");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n2")["key"] == "G");

    outcome = fixture.blueprint->editDetail("g1", "n2", "holdMs", 2500);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n2")["holdMs"] == 2500);

    outcome = fixture.blueprint->editDetail("g1", "n2", "holdMs", 999999);
    CHECK_FALSE(outcome.ok());
    CHECK(outcome.asset == nullptr);
    CHECK(outcome.reason.find("100") != std::string::npos);
    CHECK(outcome.reason.find("10000") != std::string::npos);
}

TEST_CASE("R10: a key event can take its key from a key variable")
{
    const char* asset = R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "variables": [
        { "id": "v1", "name": "fireKey", "type": "key", "default": "F" },
        { "id": "v2", "name": "label", "type": "text", "default": "" }
      ],
      "graphs": [ { "id": "g1", "kind": "event", "name": "Events",
        "nodes": [ { "id": "n1", "type": "event.key", "x": 40, "y": 60,
                     "data": { "key": "F", "trigger": "onPress" }, "values": {}, "comment": "" } ],
        "wires": [], "comments": [] } ]
    })json";
    Fixture fixture(asset);
    const Json details = fixture.blueprint->details("g1", "n1");
    const Json* source = detailField(details, "keyVariable");
    REQUIRE(source != nullptr);
    CHECK((*source)["kind"] == "choice");
    CHECK((*source)["value"] == "");
    REQUIRE((*source)["choices"].size() == 2);
    CHECK((*source)["choices"][0]["value"] == "");
    CHECK((*source)["choices"][1]["value"] == "v1");
    CHECK((*source)["choices"][1]["text"] == "fireKey");

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n1", "keyVariable", "v1");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n1")["keyVariable"] == "v1");

    gs::bp::Outcome wrong = fixture.blueprint->editDetail("g1", "n1", "keyVariable", "v2");
    CHECK_FALSE(wrong.ok());

    outcome = fixture.blueprint->editDetail("g1", "n1", "keyVariable", "");
    REQUIRE(outcome.ok());
    CHECK_FALSE(dataOf(*outcome.asset, "n1").contains("keyVariable"));
}

TEST_CASE("R10: a control event can press as usual and run the logic after it")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n1");
    const Json* consume = detailField(details, "consume");
    REQUIRE(consume != nullptr);
    CHECK((*consume)["value"] == "logic");
    CHECK((*consume)["choices"].size() == 2);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n1", "consume", "both");
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    const gs::bp::Asset& pressed = *outcome.asset;
    CHECK(countType(pressed, "default.action") == 1);
    CHECK(pressed.graphs.front().wires.size() == 17);
    const gs::bp::Wire* into = wireFrom(pressed.graphs.front(), "n1", "then");
    REQUIRE(into != nullptr);
    const gs::bp::Node* action = gs::bp::findNode(pressed, into->to.node);
    REQUIRE(action != nullptr);
    CHECK(action->type == "default.action");
    CHECK(into->to.pin == "exec");
    const gs::bp::Wire* after = wireFrom(pressed.graphs.front(), action->id, "then");
    REQUIRE(after != nullptr);
    CHECK(after->to.node == "n4");
    CHECK(after->to.pin == "exec");

    const gs::bp::Blueprint again(outcome.asset, fixture.context);
    const Json shown = again.details("g1", "n1");
    const Json* current = detailField(shown, "consume");
    REQUIRE(current != nullptr);
    CHECK((*current)["value"] == "both");

    outcome = again.editDetail("g1", "n1", "consume", "logic");
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    CHECK(countType(*outcome.asset, "default.action") == 0);
    const gs::bp::Wire* joined = wireFrom(outcome.asset->graphs.front(), "n1", "then");
    REQUIRE(joined != nullptr);
    CHECK(joined->to.node == "n4");
}

Json valuesOf(const gs::bp::Asset& asset, std::string_view id)
{
    const gs::bp::Node* node = gs::bp::findNode(asset, id);
    return node != nullptr ? Json(node->values) : Json();
}

TEST_CASE("R10: an event block names its event in words and a keyless event says what a screen press means")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["Component.onEnabled"] = "On Enabled";
    labels.texts["detail:consume"] = "When the key is pressed";
    labels.texts["detail:consumeScreen"] = "Screen press";
    const char* asset = R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "component",
      "component": { "name": "View", "description": "", "icon": "pointer", "category": "", "base": "builtin:Component" },
      "graphs": [ { "id": "g1", "kind": "event", "name": "Events",
        "nodes": [ { "id": "n1", "type": "event.control", "x": 40, "y": 60,
                     "data": { "event": "onEnabled" }, "values": {}, "comment": "" } ],
        "wires": [], "comments": [] } ]
    })json";
    Fixture fixture(asset);
    fixture.context->labels = &labels;
    fixture.context->baseShape = "Component";

    const Json details = fixture.blueprint->details("g1", "n1");
    const Json* event = detailField(details, "event");
    REQUIRE(event != nullptr);
    CHECK((*event)["value"] == "onEnabled");
    bool named = false;
    for (const Json& choice : (*event)["choices"]) {
        if (choice["value"] == "onEnabled") {
            named = choice["text"] == "On Enabled";
        }
    }
    CHECK(named);

    const Json* consume = detailField(details, "consume");
    REQUIRE(consume != nullptr);
    CHECK((*consume)["label"] == "Screen press");

    Fixture keyed;
    keyed.context->labels = &labels;
    const Json pressed = keyed.blueprint->details("g1", "n1");
    const Json* actions = detailField(pressed, "consume");
    REQUIRE(actions != nullptr);
    CHECK((*actions)["label"] == "When the key is pressed");
}

TEST_CASE("R10: a custom event shows and changes its name, parameters and public flag")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n3");
    const Json* name = detailField(details, "name");
    REQUIRE(name != nullptr);
    CHECK((*name)["value"] == "fired");
    const Json* params = detailField(details, "params");
    REQUIRE(params != nullptr);
    CHECK((*params)["items"].size() == 1);
    const Json* isPublic = detailField(details, "public");
    REQUIRE(isPublic != nullptr);
    CHECK((*isPublic)["value"] == false);
    CHECK(detailField(details, "again") == nullptr);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n3", "public", true);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n3")["public"] == true);

    outcome = fixture.blueprint->editDetail("g1", "n3", "name", "shot");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n3")["name"] == "shot");

    nlohmann::json list = nlohmann::json::array();
    list.push_back(nlohmann::json{{"id", "p21"}, {"name", "amount"}, {"type", "int"}});
    list.push_back(nlohmann::json{{"name", "extra"}, {"type", "text"}});
    outcome = fixture.blueprint->editDetail("g1", "n3", "params", list);
    REQUIRE(outcome.ok());
    const Json stored = dataOf(*outcome.asset, "n3")["params"];
    REQUIRE(stored.size() == 2);
    CHECK(stored[0]["id"] == "p21");
    CHECK(stored[1]["id"] != "p21");
    CHECK(valuesOf(*outcome.asset, "n15").contains("p21"));

    outcome = fixture.blueprint->editDetail("g1", "n3", "params", nlohmann::json::array());
    REQUIRE(outcome.ok());
    CHECK(!valuesOf(*outcome.asset, "n15").contains("p21"));
}

TEST_CASE("R10: changing a function's inputs updates the entry and every call")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("f1", "", "inputs", nlohmann::json::array());
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    CHECK(!valuesOf(*outcome.asset, "n12").contains("p4"));
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->inputs.empty());
    CHECK(!hasWire(*function, "n20", "p4", "n22", "a"));
    CHECK(hasWire(*function, "n20", "then", "n21", "exec"));

    nlohmann::json inputs = nlohmann::json::array();
    inputs.push_back(nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "int"}});
    inputs.push_back(nlohmann::json{{"name", "extra"}, {"type", "text"}});
    outcome = fixture.blueprint->editDetail("f1", "", "inputs", inputs);
    REQUIRE(outcome.ok());
    function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->inputs.size() == 2);
    CHECK(function->inputs[0].id == "p4");
    CHECK(function->inputs[1].id != "p4");
    CHECK(hasWire(*function, "n20", "p4", "n22", "a"));

    nlohmann::json outputs = nlohmann::json::array();
    outputs.push_back(nlohmann::json{{"name", "ready"}, {"type", "bool"}});
    outcome = fixture.blueprint->editDetail("f1", "", "outputs", outputs);
    REQUIRE(outcome.ok());
    function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->outputs.size() == 1);
    CHECK(function->outputs[0].name == "ready");
    CHECK(function->outputs[0].id != "p5");
}

TEST_CASE("R10: a function's details show its signature and can change its name and flags")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("f1", "");
    const Json* name = detailField(details, "name");
    REQUIRE(name != nullptr);
    CHECK((*name)["value"] == "Combo");
    CHECK(detailField(details, "public") != nullptr);
    CHECK(detailField(details, "pure") != nullptr);
    CHECK(detailField(details, "category") != nullptr);
    CHECK(detailField(details, "description") != nullptr);
    const Json* inputs = detailField(details, "inputs");
    REQUIRE(inputs != nullptr);
    CHECK((*inputs)["items"].size() == 1);
    const Json* outputs = detailField(details, "outputs");
    REQUIRE(outputs != nullptr);
    CHECK((*outputs)["items"].size() == 1);
    const Json* locals = detailField(details, "locals");
    REQUIRE(locals != nullptr);
    CHECK((*locals)["items"].size() == 1);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("f1", "", "name", "Chain");
    REQUIRE(outcome.ok());
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->name == "Chain");

    outcome = fixture.blueprint->editDetail("f1", "", "public", true);
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->isPublic);

    outcome = fixture.blueprint->editDetail("f1", "", "pure", true);
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->pure);

    outcome = fixture.blueprint->editDetail("f1", "", "name", "Target");
    CHECK(!outcome.ok());
}

TEST_CASE("R10: sequence and multiGate changes drop the wires of pins that are gone")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n4");
    const Json* count = detailField(details, "count");
    REQUIRE(count != nullptr);
    CHECK((*count)["value"] == 3);
    CHECK((*count)["min"] == 2);
    CHECK((*count)["max"] == 16);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n4", "count", 2);
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    const gs::bp::Graph& graph = outcome.asset->graphs.front();
    CHECK(!hasWire(graph, "n4", "o2", "n11", "exec"));
    CHECK(hasWire(graph, "n4", "o1", "n10", "exec"));
    CHECK(dataOf(*outcome.asset, "n4")["count"] == 2);

    outcome = fixture.blueprint->editDetail("g1", "n4", "count", 5);
    REQUIRE(outcome.ok());
    CHECK(hasWire(outcome.asset->graphs.front(), "n4", "o1", "n10", "exec"));

    CHECK(!fixture.blueprint->editDetail("g1", "n4", "count", 1).ok());
    CHECK(!fixture.blueprint->editDetail("g1", "n4", "count", 17).ok());

    const Json gate = fixture.blueprint->details("g1", "n10");
    CHECK(detailField(gate, "random") != nullptr);
    CHECK(detailField(gate, "loop") != nullptr);
    CHECK(detailField(gate, "startIndex") != nullptr);

    outcome = fixture.blueprint->editDetail("g1", "n10", "random", true);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n10")["random"] == true);
    outcome = fixture.blueprint->editDetail("g1", "n10", "loop", true);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n10")["loop"] == true);
    outcome = fixture.blueprint->editDetail("g1", "n10", "startIndex", 99);
    CHECK_FALSE(outcome.ok());
    CHECK(outcome.asset == nullptr);
    CHECK(outcome.reason.find("15") != std::string::npos);
}

TEST_CASE("R10: gate and doOnce start closed")
{
    Fixture fixture;
    const Json gate = fixture.blueprint->details("g1", "n18");
    const Json* closed = detailField(gate, "startClosed");
    REQUIRE(closed != nullptr);
    CHECK((*closed)["kind"] == "toggle");
    CHECK((*closed)["value"] == true);
    const Json once = fixture.blueprint->details("g1", "n11");
    REQUIRE(detailField(once, "startClosed") != nullptr);
    CHECK((*detailField(once, "startClosed"))["value"] == false);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n18", "startClosed", false);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n18")["startClosed"] == false);
    outcome = fixture.blueprint->editDetail("g1", "n11", "startClosed", true);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n11")["startClosed"] == true);
}

TEST_CASE("R10: a switch shows and changes its value, its cases and the enum it switches on")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n5");
    const Json* on = detailField(details, "on");
    REQUIRE(on != nullptr);
    CHECK((*on)["value"] == "int");
    CHECK((*on)["choices"].size() == 3);
    const Json* cases = detailField(details, "cases");
    REQUIRE(cases != nullptr);
    CHECK((*cases)["kind"] == "text");
    CHECK((*cases)["value"] == "1, 2");

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n5", "cases", "2, 3");
    REQUIRE(outcome.ok());
    const gs::bp::Graph& moved = outcome.asset->graphs.front();
    CHECK(!hasWire(moved, "n5", "c0", "n17", "exec"));
    CHECK(hasWire(moved, "n5", "c0", "n11", "exec"));
    CHECK(!hasWire(moved, "n5", "c1", "n11", "exec"));

    outcome = fixture.blueprint->editDetail("g1", "n5", "cases", "3, 2");
    REQUIRE(outcome.ok());
    CHECK(hasWire(outcome.asset->graphs.front(), "n5", "c1", "n11", "exec"));

    outcome = fixture.blueprint->editDetail("g1", "n5", "cases", "3, 4, 5");
    REQUIRE(outcome.ok());
    const Json stored = dataOf(*outcome.asset, "n5")["cases"];
    REQUIRE(stored.size() == 3);
    CHECK(stored[2] == 5);

    CHECK(!fixture.blueprint->editDetail("g1", "n5", "cases", "1, 1").ok());
    CHECK(!fixture.blueprint->editDetail("g1", "n5", "cases", "one, two").ok());

    outcome = fixture.blueprint->editDetail("g1", "n5", "on", "text");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n5")["on"] == "text");
    CHECK(!hasWire(outcome.asset->graphs.front(), "n5", "c0", "n17", "exec"));

    outcome = fixture.blueprint->editDetail("g1", "n5", "on", "enum:t2");
    REQUIRE(outcome.ok());
    const Json shown = gs::bp::Blueprint(outcome.asset, fixture.context).details("g1", "n5");
    const Json* options = detailField(shown, "cases");
    REQUIRE(options != nullptr);
    CHECK((*options)["kind"] == "list");
    CHECK((*options)["items"].size() == 2);
    CHECK(!fixture.blueprint->editDetail("g1", "n5", "cases", "x").ok());
    CHECK(!fixture.blueprint->editDetail("g1", "n5", "on", "enum:t9").ok());
}

TEST_CASE("R10: switch case wires follow their values when a middle case goes or the cases are reordered")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n25", "cases", "5, 7");
    REQUIRE(outcome.ok());
    const gs::bp::Graph& graph = outcome.asset->graphs.front();
    CHECK(hasWire(graph, "n25", "c0", "n17", "exec"));
    CHECK(!hasWire(graph, "n25", "c1", "n11", "exec"));
    CHECK(hasWire(graph, "n25", "c1", "n18", "enter"));
    CHECK(!hasWire(graph, "n25", "c2", "n18", "enter"));

    outcome = fixture.blueprint->editDetail("g1", "n25", "cases", "7, 5");
    REQUIRE(outcome.ok());
    const gs::bp::Graph& reordered = outcome.asset->graphs.front();
    CHECK(hasWire(reordered, "n25", "c0", "n18", "enter"));
    CHECK(hasWire(reordered, "n25", "c1", "n17", "exec"));
    CHECK(!hasWire(reordered, "n25", "c2", "n18", "enter"));
}

TEST_CASE("R10: an expression and a variable reference are shown and changed")
{
    Fixture fixture;
    const Json expression = fixture.blueprint->details("g1", "n8");
    const Json* text = detailField(expression, "expression");
    REQUIRE(text != nullptr);
    CHECK((*text)["value"] == "a + b");
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n8", "expression", "sin(a) * 2");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n8")["expression"] == "sin(a) * 2");

    const Json variable = fixture.blueprint->details("g1", "n6");
    const Json* choice = detailField(variable, "variable");
    REQUIRE(choice != nullptr);
    CHECK((*choice)["value"] == "v1");
    CHECK((*choice)["choices"].size() >= 4);
    outcome = fixture.blueprint->editDetail("g1", "n6", "variable", "vars.inCar");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n6")["profileVar"] == "inCar");
    CHECK(!dataOf(*outcome.asset, "n6").contains("variable"));
    outcome = fixture.blueprint->editDetail("g1", "n6", "variable", "globals.saved");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n6")["globalVar"] == "saved");
    CHECK(!fixture.blueprint->editDetail("g1", "n6", "variable", "v99").ok());
}

TEST_CASE("R10: a state node shows and changes the state name and which state starts")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n7");
    const Json* name = detailField(details, "name");
    REQUIRE(name != nullptr);
    CHECK((*name)["value"] == "Lobby");
    const Json* start = detailField(details, "start");
    REQUIRE(start != nullptr);
    CHECK((*start)["value"] == true);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n7", "name", "Hall");
    REQUIRE(outcome.ok());
    const gs::bp::Graph* state = gs::bp::findGraph(*outcome.asset, "s1");
    REQUIRE(state != nullptr);
    CHECK(state->name == "Hall");

    outcome = fixture.blueprint->editDetail("g1", "n7", "start", false);
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n7")["start"] == false);

    const Json machine = fixture.blueprint->details("m1", "");
    const Json* machineName = detailField(machine, "name");
    REQUIRE(machineName != nullptr);
    CHECK((*machineName)["value"] == "Idle");
    outcome = fixture.blueprint->editDetail("m1", "", "name", "Walk");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "m1")->name == "Walk");
}

TEST_CASE("R10: a conversion shows its types and the target can be chosen")
{
    bp_test::KeyLabels labels;
    labels.texts["type:text"] = "Text";
    labels.texts["type:duration"] = "Duration";
    Fixture fixture;
    fixture.context->labels = &labels;
    const Json details = fixture.blueprint->details("g1", "n9");
    const Json* from = detailField(details, "from");
    REQUIRE(from != nullptr);
    CHECK((*from)["value"] == "int");
    CHECK((*from)["kind"] == "readonly");
    const Json* to = detailField(details, "to");
    REQUIRE(to != nullptr);
    CHECK((*to)["value"] == "float");
    CHECK((*to)["kind"] == "choice");
    REQUIRE((*to)["choices"].is_array());
    CHECK((*to)["choices"].size() == 3);
    CHECK((*to)["choices"][0]["value"] == "float");
    CHECK((*to)["choices"][1]["value"] == "text");
    CHECK((*to)["choices"][2]["value"] == "duration");
    CHECK((*to)["choices"][0]["text"] == "float");
    CHECK((*to)["choices"][1]["text"] == "Text");
    CHECK((*to)["choices"][2]["text"] == "Duration");
    CHECK(!fixture.blueprint->editDetail("g1", "n9", "from", "text").ok());

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n9", "to", "text");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n9")["to"] == "text");
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editDetail("g1", "n9", "to", "point");
    CHECK(!outcome.ok());
    CHECK(outcome.reason == "reason:badConvert");
    outcome = fixture.blueprint->editDetail("g1", "n9", "to", "int");
    CHECK(!outcome.ok());
    outcome = fixture.blueprint->editDetail("g1", "n9", "to", 3);
    CHECK(!outcome.ok());
}

TEST_CASE("R10: a conversion from any takes its source from the wire and can target an enum")
{
    const char* asset = R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "variables": [ { "id": "v1", "name": "typed", "type": "text", "default": "" } ],
      "structs": [],
      "enums": [ { "id": "t2", "name": "Mode", "options": [ "idle", "fight" ] } ],
      "dispatchers": [],
      "graphs": [ { "id": "g1", "kind": "event", "name": "Events", "nodes": [
          { "id": "n1", "type": "var.get", "x": 0, "y": 0, "data": { "variable": "v1" }, "values": {}, "comment": "" },
          { "id": "n2", "type": "convert", "x": 0, "y": 100, "data": { "from": "any", "to": "any" },
            "values": {}, "comment": "" },
          { "id": "n3", "type": "convert", "x": 0, "y": 200, "data": { "from": "any", "to": "any" },
            "values": {}, "comment": "" }
        ],
        "wires": [ { "from": [ "n1", "value" ], "to": [ "n2", "value" ] } ], "comments": [] } ]
    })json";
    Fixture fixture(asset);
    const Json details = fixture.blueprint->details("g1", "n2");
    const Json* from = detailField(details, "from");
    REQUIRE(from != nullptr);
    CHECK((*from)["value"] == "text");
    const Json* to = detailField(details, "to");
    REQUIRE(to != nullptr);
    CHECK((*to)["value"] == "any");
    CHECK((*to)["choices"].size() == 4);
    CHECK((*to)["choices"][0]["value"] == "int");
    CHECK((*to)["choices"][1]["value"] == "float");
    CHECK((*to)["choices"][2]["value"] == "enum:t2");
    CHECK((*to)["choices"][2]["text"] == "Mode");
    CHECK((*to)["choices"][3]["value"] == "any");

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n2", "to", "enum:t2");
    REQUIRE(outcome.ok());
    CHECK(dataOf(*outcome.asset, "n2")["from"] == "text");
    CHECK(dataOf(*outcome.asset, "n2")["to"] == "enum:t2");
    fixture.adopt(outcome);

    const Json unwired = fixture.blueprint->details("g1", "n3");
    const Json* unwiredTo = detailField(unwired, "to");
    REQUIRE(unwiredTo != nullptr);
    CHECK((*unwiredTo)["choices"].size() == 1);
    outcome = fixture.blueprint->editDetail("g1", "n3", "to", "int");
    CHECK(!outcome.ok());
    CHECK(outcome.reason == "reason:convertNeedsValue");
}

TEST_CASE("R10: a comment box shows and changes its title and colour")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "c1");
    const Json* title = detailField(details, "title");
    REQUIRE(title != nullptr);
    CHECK((*title)["value"] == "Fire");
    const Json* color = detailField(details, "color");
    REQUIRE(color != nullptr);
    CHECK((*color)["value"] == "blue");
    CHECK((*color)["choices"].size() == 6);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "c1", "title", "Shoot");
    REQUIRE(outcome.ok());
    CHECK(outcome.asset->graphs.front().comments.front().title == "Shoot");
    outcome = fixture.blueprint->editDetail("g1", "c1", "color", "red");
    REQUIRE(outcome.ok());
    CHECK(outcome.asset->graphs.front().comments.front().color == "red");
}

TEST_CASE("R10: a variable shows its type, default, scope and flags")
{
    Fixture fixture;
    const Json variable = fixture.blueprint->variable("g1", "v1");
    CHECK(variable["key"] == "v1");
    CHECK(variable["name"] == "aiming");
    CHECK(variable["type"] == "bool");
    CHECK(variable["kind"] == "bool");
    CHECK(variable["container"] == "");
    CHECK(variable["value"] == "false");
    CHECK(variable["default"] == false);
    CHECK(variable["keep"] == false);
    CHECK(variable["public"] == false);
    CHECK(variable["scope"] == "file");
    CHECK(variable["canBeEditable"] == false);

    const Json mode = fixture.blueprint->variable("g1", "v3");
    CHECK(mode["type"] == "enum:t2");
    CHECK(mode["kind"] == "enum:t2");
    CHECK(mode["default"] == "fight");
    CHECK(mode["value"] == "fight");

    const Json spot = fixture.blueprint->variable("g1", "v5");
    CHECK(spot["kind"] == "struct:t1");
    CHECK(spot["value"].is_string());

    const Json local = fixture.blueprint->variable("f1", "v4");
    CHECK(local["scope"] == "local");
    CHECK(local["local"] == true);

    CHECK(fixture.blueprint->variable("g1", "v99").empty());

    const Json fresh = fixture.blueprint->newVariable("f1");
    CHECK(fresh["key"] == "");
    CHECK(fresh["scope"] == "local");
    CHECK(fresh["kindEditable"] == true);
    CHECK(fixture.blueprint->newVariable("g1")["scope"] == "file");
}

TEST_CASE("R10: variables are created, changed and removed")
{
    bp_test::KeyLabels labels;
    labels.texts["reason:variableUsed"] = "%1 is still used in %2 places";
    Fixture fixture;
    fixture.context->labels = &labels;
    nlohmann::json spec = {{"name", "shots"}, {"type", "int"}, {"default", 7}, {"category", "Battle"},
                           {"keep", true}};
    gs::bp::Outcome outcome = fixture.blueprint->createVariable("g1", spec);
    REQUIRE(outcome.ok());
    const std::string id = outcome.key;
    CHECK(!id.empty());
    const gs::bp::Variable* made = gs::bp::findVariable(*outcome.asset, id);
    REQUIRE(made != nullptr);
    CHECK(made->name == "shots");
    CHECK(made->type == "int");
    CHECK(made->defaultValue == 7);
    CHECK(made->keep);
    CHECK(made->category == "Battle");

    fixture.adopt(outcome);
    CHECK(!fixture.blueprint->createVariable("g1", spec).ok());
    CHECK(!fixture.blueprint->createVariable("g1", {{"name", "1bad"}}).ok());

    outcome = fixture.blueprint->createVariable(
        "g1", {{"name", "queue"}, {"kind", "integer"}, {"container", "list"}, {"value", "[1, 2]"}});
    REQUIRE(outcome.ok());
    const gs::bp::Variable* queue = gs::bp::findVariable(*outcome.asset, outcome.key);
    REQUIRE(queue != nullptr);
    CHECK(queue->type == "list<int>");
    CHECK(queue->defaultValue.is_array());

    outcome = fixture.blueprint->createVariable("g1", {{"name", "note"}, {"type", "text"}, {"editable", true},
                                                       {"value", "hi"}});
    REQUIRE(outcome.ok());
    const gs::bp::Variable* note = gs::bp::findVariable(*outcome.asset, outcome.key);
    REQUIRE(note != nullptr);
    CHECK(note->defaultValue == "hi");
    CHECK(!note->editable);

    outcome = fixture.blueprint->createVariable("f1", {{"name", "step"}, {"type", "int"}});
    REQUIRE(outcome.ok());
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->locals.size() == 2);
    CHECK(gs::bp::findVariable(*outcome.asset, outcome.key) != nullptr);

    outcome = fixture.blueprint->saveVariable(
        "g1", "v1", {{"name", "sighting"}, {"type", "int"}, {"default", 2}, {"public", true}});
    REQUIRE(outcome.ok());
    const gs::bp::Variable* renamed = gs::bp::findVariable(*outcome.asset, "v1");
    REQUIRE(renamed != nullptr);
    CHECK(renamed->name == "sighting");
    CHECK(renamed->type == "int");
    CHECK(renamed->defaultValue == 2);
    CHECK(renamed->isPublic);

    const gs::bp::Outcome used = fixture.blueprint->deleteVariable("g1", "v1");
    CHECK(!used.ok());
    CHECK(used.reason.find("1") != std::string::npos);

    outcome = fixture.blueprint->deleteVariable("g1", id);
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findVariable(*outcome.asset, id) == nullptr);
    CHECK(!fixture.blueprint->deleteVariable("g1", "v99").ok());
}

TEST_CASE("R10: a variable made from the editor's spec keeps the type and value it was given")
{
    Fixture fixture;
    nlohmann::json spec = {{"key", ""},
                           {"name", "shots"},
                           {"kind", "int"},
                           {"type", "int"},
                           {"container", ""},
                           {"keyKind", "text"},
                           {"value", "3"},
                           {"category", ""},
                           {"description", ""},
                           {"keep", false},
                           {"editable", false},
                           {"constant", false},
                           {"scope", "file"}};
    gs::bp::Outcome outcome = fixture.blueprint->createVariable("g1", spec);
    REQUIRE(outcome.ok());
    const std::string id = outcome.key;
    const gs::bp::Variable* made = gs::bp::findVariable(*outcome.asset, id);
    REQUIRE(made != nullptr);
    CHECK(made->type == "int");
    CHECK(made->defaultValue == 3);
    CHECK(made->defaultValue.is_number_integer());

    fixture.adopt(outcome);
    const Json form = fixture.blueprint->variable("g1", id);
    CHECK(form["type"] == "int");
    CHECK(form["kind"] == "int");
    CHECK(form["value"] == "3");
    CHECK(form["container"] == "");

    Json changed = form;
    changed.erase("default");
    changed["kind"] = "bool";
    changed["type"] = "bool";
    changed["value"] = "true";
    outcome = fixture.blueprint->saveVariable("g1", id, changed);
    REQUIRE(outcome.ok());
    const gs::bp::Variable* edited = gs::bp::findVariable(*outcome.asset, id);
    REQUIRE(edited != nullptr);
    CHECK(edited->type == "bool");
    CHECK(edited->defaultValue == true);

    outcome = fixture.blueprint->createVariable("g1", {{"name", "blank"}, {"type", "int"}, {"value", ""}});
    REQUIRE(outcome.ok());
    const gs::bp::Variable* blank = gs::bp::findVariable(*outcome.asset, outcome.key);
    REQUIRE(blank != nullptr);
    CHECK(blank->type == "int");
    CHECK(blank->defaultValue == 0);

    outcome = fixture.blueprint->createVariable("g1", {{"name", "spots"}, {"kind", "point"}, {"container", "list"},
                                                       {"value", "[{ \"x\": 0.5, \"y\": 0.5 }]"}});
    REQUIRE(outcome.ok());
    const gs::bp::Variable* spots = gs::bp::findVariable(*outcome.asset, outcome.key);
    REQUIRE(spots != nullptr);
    CHECK(spots->type == "list<point>");
    CHECK(spots->defaultValue.is_array());
}

TEST_CASE("R10: a read-only blueprint refuses every member edit")
{
    Fixture fixture;
    auto context = bp_test::context();
    context->readOnly = true;
    const gs::bp::Blueprint locked(fixture.asset, context);
    CHECK(!locked.editDetail("g1", "n1", "note", "x").ok());
    CHECK(!locked.createVariable("g1", {{"name", "x"}}).ok());
    CHECK(!locked.saveVariable("g1", "v1", {{"name", "x"}}).ok());
    CHECK(!locked.deleteVariable("g1", "v1").ok());
    CHECK(!locked.addType("struct", "Gear").ok());
    CHECK(!locked.editType("Target", "name", "Gear").ok());
}

TEST_CASE("R10: every kind of member can be added")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->addType("struct", "Gear");
    REQUIRE(outcome.ok());
    CHECK(outcome.key.starts_with("t"));
    const gs::bp::StructDef* def = gs::bp::findStruct(*outcome.asset, outcome.key);
    REQUIRE(def != nullptr);
    CHECK(def->name == "Gear");
    CHECK(def->fields.size() == 1);
    CHECK(def->fields[0].id.starts_with("p"));

    fixture.adopt(outcome);
    CHECK(!fixture.blueprint->addType("struct", "Gear").ok());
    CHECK(!fixture.blueprint->addType("enum", "Gear").ok());
    CHECK(!fixture.blueprint->addType("widget", "Gear").ok());
    CHECK(!fixture.blueprint->addType("struct", "not a name").ok());

    outcome = fixture.blueprint->addType("enum", "Stance");
    REQUIRE(outcome.ok());
    const gs::bp::EnumDef* stance = gs::bp::findEnum(*outcome.asset, outcome.key);
    REQUIRE(stance != nullptr);
    CHECK(stance->options.size() == 1);

    outcome = fixture.blueprint->addType("dispatcher", "Called");
    REQUIRE(outcome.ok());
    const gs::bp::Dispatcher* called = gs::bp::findDispatcher(*outcome.asset, outcome.key);
    REQUIRE(called != nullptr);
    CHECK(called->isPublic);

    outcome = fixture.blueprint->addType("function", "Chain");
    REQUIRE(outcome.ok());
    CHECK(outcome.page == outcome.key);
    const gs::bp::Graph* chain = gs::bp::findGraph(*outcome.asset, outcome.key);
    REQUIRE(chain != nullptr);
    CHECK(chain->kind == gs::bp::GraphKind::Function);
    CHECK(countType(*outcome.asset, "function.entry") == 2);
    CHECK(countType(*outcome.asset, "function.return") == 2);

    outcome = fixture.blueprint->addType("event", "Called");
    REQUIRE(outcome.ok());
    CHECK(outcome.page == "g1");
    const gs::bp::Node* custom = gs::bp::findNode(*outcome.asset, outcome.key);
    REQUIRE(custom != nullptr);
    CHECK(custom->type == "event.custom");
    CHECK(custom->data["name"] == "Called");

    outcome = fixture.blueprint->addType("graph", "Second");
    REQUIRE(outcome.ok());
    CHECK(outcome.page == outcome.key);
    REQUIRE(gs::bp::findGraph(*outcome.asset, outcome.key) != nullptr);
    CHECK(gs::bp::findGraph(*outcome.asset, outcome.key)->kind == gs::bp::GraphKind::Event);

    outcome = fixture.blueprint->addType("machine", "Routine");
    REQUIRE(outcome.ok());
    CHECK(outcome.page == outcome.key);
    const gs::bp::Graph* machine = gs::bp::findGraph(*outcome.asset, outcome.key);
    REQUIRE(machine != nullptr);
    CHECK(machine->kind == gs::bp::GraphKind::Machine);
    REQUIRE(!machine->nodes.empty());
    CHECK(machine->nodes.front().type == "machine.state");
    CHECK(machine->nodes.front().data["start"] == true);
    const std::string stateId = machine->nodes.front().data.value("state", std::string());
    const gs::bp::Graph* state = gs::bp::findGraph(*outcome.asset, stateId);
    REQUIRE(state != nullptr);
    CHECK(state->machine == outcome.key);
    REQUIRE(!state->nodes.empty());
    CHECK(state->nodes.front().type == "state.entry");
}

TEST_CASE("R10: an event graph is renamed and deleted but the last one stays")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("g1", "delete");
    CHECK(!outcome.ok());
    CHECK(outcome.reason == "reason:lastGraph");
    CHECK(gs::bp::findGraph(fixture.blueprint->asset(), "g1") != nullptr);

    outcome = fixture.blueprint->addType("graph", "Second");
    REQUIRE(outcome.ok());
    const std::string second = outcome.key;
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType(second, "name", "Battle");
    REQUIRE(outcome.ok());
    const gs::bp::Graph* renamed = gs::bp::findGraph(*outcome.asset, second);
    REQUIRE(renamed != nullptr);
    CHECK(renamed->name == "Battle");
    fixture.adopt(outcome);

    CHECK(!fixture.blueprint->editType(second, "name", "Events").ok());

    outcome = fixture.blueprint->editType(second, "delete");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, second) == nullptr);
    fixture.adopt(outcome);
    CHECK(!fixture.blueprint->editType("g1", "delete").ok());
}

TEST_CASE("R10: a blueprint with no event graph drops its other graphs")
{
    Fixture fixture(R"json({ "format": "gamescrcpy.blueprint", "version": 1, "kind": "library",
      "graphs": [
        { "id": "f1", "kind": "function", "name": "Chain", "public": true, "pure": false, "category": "",
          "description": "", "inputs": [], "outputs": [], "locals": [], "nodes": [], "wires": [], "comments": [] },
        { "id": "f2", "kind": "function", "name": "Second", "public": true, "pure": false, "category": "",
          "description": "", "inputs": [], "outputs": [], "locals": [], "nodes": [], "wires": [], "comments": [] }
      ] })json");
    gs::bp::Outcome outcome = fixture.blueprint->editType("f1", "delete");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1") == nullptr);
    CHECK(gs::bp::findGraph(*outcome.asset, "f2") != nullptr);
}

TEST_CASE("R10: a type's info shows its fields, options, parameters and signature")
{
    Fixture fixture;
    Json info = fixture.blueprint->typeInfo("Target");
    CHECK(info["kind"] == "struct");
    CHECK(info["id"] == "t1");
    CHECK(info["fields"].size() == 2);
    CHECK(info["fields"][0]["type"] == "point");

    info = fixture.blueprint->typeInfo("Mode");
    CHECK(info["kind"] == "enum");
    CHECK(info["options"].size() == 2);
    CHECK(info["options"][1] == "fight");

    info = fixture.blueprint->typeInfo("changed");
    CHECK(info["kind"] == "dispatcher");
    CHECK(info["params"].size() == 1);

    info = fixture.blueprint->typeInfo("Combo");
    CHECK(info["kind"] == "function");
    CHECK(info["inputs"].size() == 1);
    CHECK(info["outputs"].size() == 1);

    info = fixture.blueprint->typeInfo("Idle");
    CHECK(info["kind"] == "machine");

    info = fixture.blueprint->typeInfo("nothing");
    CHECK(info["kind"] == "");
}

TEST_CASE("R10: a structure's fields are added, renamed and removed")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("Target", "addField");
    REQUIRE(outcome.ok());
    const gs::bp::StructDef* def = gs::bp::findStruct(*outcome.asset, "t1");
    REQUIRE(def != nullptr);
    REQUIRE(def->fields.size() == 3);
    const std::string id = def->fields.back().id;
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Target", "field." + id + ".name", "weight");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->fields.back().name == "weight");
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Target", "field." + id + ".type", "float");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->fields.back().type == "float");
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Target", "removeField." + id);
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->fields.size() == 2);
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Target", "field.p1.name", "pos");
    REQUIRE(outcome.ok());
    const gs::bp::Variable* spot = gs::bp::findVariable(*outcome.asset, "v5");
    REQUIRE(spot != nullptr);
    CHECK(spot->defaultValue.contains("pos"));
    CHECK(!spot->defaultValue.contains("where"));
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Target", "removeField.p1");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->fields.size() == 1);
    fixture.adopt(outcome);
    CHECK(!fixture.blueprint->editType("Target", "removeField.p2").ok());

    CHECK(!fixture.blueprint->editType("Target", "name", "Mode").ok());
    outcome = fixture.blueprint->editType("Target", "name", "Spot");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->name == "Spot");
}

TEST_CASE("R10: a structure's field types take the names the type list offers and the info carries them")
{
    Fixture fixture;
    const Json info = fixture.blueprint->typeInfo("Target");
    REQUIRE(info["kind"] == "struct");
    REQUIRE(info["fields"].size() == 2);
    CHECK(info["fields"][0]["base"] == "point");
    CHECK(info["fields"][0]["container"] == "");
    CHECK(info["fields"][1]["base"] == "text");
    REQUIRE(info["types"].is_array());
    bool boolChoice = false;
    bool pointChoice = false;
    for (const Json& choice : info["types"]) {
        boolChoice = boolChoice || choice["value"] == "bool";
        pointChoice = pointChoice || choice["value"] == "point";
        CHECK_FALSE(choice["text"].get<std::string>().empty());
    }
    CHECK(boolChoice);
    CHECK(pointChoice);
    CHECK(info["containers"].size() == 4);

    gs::bp::Outcome outcome = fixture.blueprint->editType("Target", "field.p1.type", "bool");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->fields[0].type == "bool");
    fixture.adopt(outcome);
    CHECK(fixture.blueprint->typeInfo("Target")["fields"][0]["base"] == "bool");

    outcome = fixture.blueprint->editType("Target", "field.p1.type", "list<point>");
    REQUIRE(outcome.ok());
    const gs::bp::StructDef* def = gs::bp::findStruct(*outcome.asset, "t1");
    REQUIRE(def != nullptr);
    CHECK(def->fields[0].type == "list<point>");
    fixture.adopt(outcome);
    CHECK(fixture.blueprint->typeInfo("Target")["fields"][0]["base"] == "point");
    CHECK(fixture.blueprint->typeInfo("Target")["fields"][0]["container"] == "list");
    CHECK(!fixture.blueprint->editType("Target", "field.p1.type", "boolean").ok());
    CHECK(fixture.blueprint->typeInfo("Target")["fields"][0]["base"] == "point");
}

TEST_CASE("R10: a structure field type change resets the default and every value of that structure")
{
    Fixture fixture(R"json({
      "format": "gamescrcpy.blueprint",
      "version": 1,
      "kind": "profile",
      "variables": [
        { "id": "v1", "name": "stats", "type": "struct:t1", "default": { "hp": 1.5, "name": 7 } },
        { "id": "v2", "name": "many", "type": "list<struct:t1>",
          "default": [ { "hp": 2.0, "name": 8 } ] }
      ],
      "structs": [
        { "id": "t1", "name": "Stats", "fields": [
          { "id": "p1", "name": "hp", "type": "float", "default": 0.0 },
          { "id": "p2", "name": "name", "type": "int", "default": 0 } ] }
      ],
      "enums": [],
      "dispatchers": [ { "id": "d1", "name": "changed", "params": [
        { "id": "p3", "name": "next", "type": "struct:t1", "default": { "hp": 3.0, "name": 9 } } ],
        "public": false } ],
      "graphs": [
        { "id": "g1", "kind": "event", "name": "Events", "nodes": [
          { "id": "n1", "type": "struct.make", "data": { "struct": "t1" },
            "values": { "p1": 4.0, "p2": 5 } },
          { "id": "n2", "type": "struct.setMembers",
            "data": { "struct": "t1", "expose": [ "p1", "p2" ] },
            "values": { "p1": 6.0, "p2": 7 } },
          { "id": "n3", "type": "struct.break", "data": { "struct": "t1" }, "values": {} } ],
          "wires": [] },
        { "id": "f1", "kind": "function", "name": "Combo",
          "inputs": [ { "id": "p4", "name": "first", "type": "struct:t1",
                        "default": { "hp": 8.0, "name": 10 } } ],
          "outputs": [ { "id": "p5", "name": "last", "type": "struct:t1",
                         "default": { "hp": 9.0, "name": 11 } } ],
          "locals": [ { "id": "v4", "name": "held", "type": "struct:t1",
                        "default": { "hp": 10.0, "name": 12 } } ],
          "nodes": [], "wires": [] }
      ]
    })json");

    gs::bp::Outcome outcome = fixture.blueprint->editType("Stats", "field.p2.type", "text");
    REQUIRE(outcome.ok());
    const gs::bp::StructDef* def = gs::bp::findStruct(*outcome.asset, "t1");
    REQUIRE(def != nullptr);
    CHECK(def->fields[1].type == "text");
    CHECK(def->fields[1].defaultValue == "");

    const gs::bp::Variable* stats = gs::bp::findVariable(*outcome.asset, "v1");
    REQUIRE(stats != nullptr);
    CHECK(stats->defaultValue["name"] == "");
    CHECK(stats->defaultValue["hp"] == 1.5);
    const gs::bp::Variable* many = gs::bp::findVariable(*outcome.asset, "v2");
    REQUIRE(many != nullptr);
    CHECK(many->defaultValue == nlohmann::json::parse(R"([ { "hp": 2.0, "name": 8 } ])"));

    const gs::bp::Dispatcher* dispatcher = gs::bp::findDispatcher(*outcome.asset, "d1");
    REQUIRE(dispatcher != nullptr);
    CHECK(dispatcher->params[0].defaultValue["name"] == "");

    const gs::bp::Node* make = gs::bp::findNode(*outcome.asset, "n1");
    REQUIRE(make != nullptr);
    CHECK(make->values["p1"] == 4.0);
    CHECK(make->values["p2"] == "");
    const gs::bp::Node* members = gs::bp::findNode(*outcome.asset, "n2");
    REQUIRE(members != nullptr);
    CHECK(members->values["p1"] == 6.0);
    CHECK(members->values["p2"] == "");

    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->inputs[0].defaultValue["name"] == "");
    CHECK(function->outputs[0].defaultValue["name"] == "");
    CHECK(function->locals[0].defaultValue["name"] == "");

    fixture.adopt(outcome);
    outcome = fixture.blueprint->editType("Stats", "field.p2.default", "kept");
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    outcome = fixture.blueprint->editType("Stats", "field.p2.type", "text");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findStruct(*outcome.asset, "t1")->fields[1].defaultValue == "kept");
    CHECK(gs::bp::findVariable(*outcome.asset, "v1")->defaultValue["name"] == "");

    fixture.adopt(outcome);
    outcome = fixture.blueprint->editType("changed", "param.p3.type", "text");
    REQUIRE(outcome.ok());
    REQUIRE(gs::bp::findDispatcher(*outcome.asset, "d1") != nullptr);
    CHECK(gs::bp::findDispatcher(*outcome.asset, "d1")->params[0].type == "text");
    CHECK(gs::bp::findDispatcher(*outcome.asset, "d1")->params[0].defaultValue == "");
}

TEST_CASE("R10: two new structure fields get different names and no duplicate-name error")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("Target", "addField");
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    outcome = fixture.blueprint->editType("Target", "addField");
    REQUIRE(outcome.ok());
    const gs::bp::StructDef* def = gs::bp::findStruct(*outcome.asset, "t1");
    REQUIRE(def != nullptr);
    REQUIRE(def->fields.size() == 4);
    CHECK(def->fields[2].name != def->fields[0].name);
    CHECK(def->fields[2].name != def->fields[1].name);
    CHECK(def->fields[3].name == def->fields[2].name + "2");
    fixture.adopt(outcome);
    bool duplicate = false;
    for (const gs::bp::Diagnostic& diagnostic : fixture.blueprint->diagnostics()) {
        duplicate = duplicate || diagnostic.code == "bp.duplicateName";
    }
    CHECK_FALSE(duplicate);
}

TEST_CASE("R10: a misspelled type for a dispatcher parameter or a function pin is refused")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("changed", "param.p3.type", "intt");
    CHECK_FALSE(outcome.ok());
    CHECK(outcome.reason.find("intt") != std::string::npos);
    CHECK(outcome.reason.find("open") != std::string::npos);
    REQUIRE(gs::bp::findDispatcher(*fixture.asset, "d1") != nullptr);
    CHECK(gs::bp::findDispatcher(*fixture.asset, "d1")->params[0].type == "bool");

    outcome = fixture.blueprint->editType("f1", "input.p4.type", "intt");
    CHECK_FALSE(outcome.ok());
    CHECK(outcome.reason.find("intt") != std::string::npos);
    CHECK(outcome.reason.find("times") != std::string::npos);
    REQUIRE(gs::bp::findGraph(*fixture.asset, "f1") != nullptr);
    CHECK(gs::bp::findGraph(*fixture.asset, "f1")->inputs[0].type == "int");

    outcome = fixture.blueprint->editType("f1", "output.p5.type", "intt");
    CHECK_FALSE(outcome.ok());
    CHECK(outcome.reason.find("done") != std::string::npos);

    outcome = fixture.blueprint->editType("changed", "param.p3.type", "text");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findDispatcher(*outcome.asset, "d1")->params[0].type == "text");
}

TEST_CASE("R10: an enum option can be added, renamed and removed and the uses follow")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("Mode", "addOption");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findEnum(*outcome.asset, "t2")->options.size() == 3);
    fixture.adopt(outcome);

    CHECK(!fixture.blueprint->editType("Mode", "option.fight", "idle").ok());
    outcome = fixture.blueprint->editType("Mode", "option.fight", "act");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findEnum(*outcome.asset, "t2")->options[1] == "act");
    CHECK(dataOf(*outcome.asset, "n13")["option"] == "act");
    const gs::bp::Variable* mode = gs::bp::findVariable(*outcome.asset, "v3");
    REQUIRE(mode != nullptr);
    CHECK(mode->defaultValue == "act");

    const gs::bp::Graph* graph = gs::bp::findGraph(*outcome.asset, "g1");
    REQUIRE(graph != nullptr);
    CHECK(hasWire(*graph, "n19", "c1", "n11", "exec"));
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Mode", "options", nlohmann::json::array({"act", "idle", "Option"}));
    REQUIRE(outcome.ok());
    graph = gs::bp::findGraph(*outcome.asset, "g1");
    REQUIRE(graph != nullptr);
    CHECK(hasWire(*graph, "n19", "c0", "n11", "exec"));
    CHECK(hasWire(*graph, "n19", "c1", "n17", "exec"));
    fixture.adopt(outcome);
    CHECK(!fixture.blueprint->editType("Mode", "options", nlohmann::json::array({"act"})).ok());

    outcome = fixture.blueprint->editType("Mode", "removeOption.idle");
    REQUIRE(outcome.ok());
    graph = gs::bp::findGraph(*outcome.asset, "g1");
    REQUIRE(graph != nullptr);
    CHECK(!hasWire(*graph, "n19", "c1", "n17", "exec"));
    CHECK(hasWire(*graph, "n19", "c0", "n11", "exec"));
    CHECK(gs::bp::findEnum(*outcome.asset, "t2")->options.size() == 2);
    fixture.adopt(outcome);
    outcome = fixture.blueprint->editType("Mode", "removeOption.Option");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findEnum(*outcome.asset, "t2")->options.size() == 1);
    fixture.adopt(outcome);
    CHECK(!fixture.blueprint->editType("Mode", "removeOption.act").ok());
}

TEST_CASE("R10: dispatcher parameters follow the nodes that call it")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("changed", "addParam");
    REQUIRE(outcome.ok());
    const gs::bp::Dispatcher* def = gs::bp::findDispatcher(*outcome.asset, "d1");
    REQUIRE(def != nullptr);
    CHECK(def->params.size() == 2);
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("changed", "removeParam.p3");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findDispatcher(*outcome.asset, "d1")->params.size() == 1);
    CHECK(!valuesOf(*outcome.asset, "n14").contains("p3"));
}

TEST_CASE("R10: function inputs are added and removed through the type editor")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editType("Combo", "addInput");
    REQUIRE(outcome.ok());
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->inputs.size() == 2);
    const std::string id = function->inputs.back().id;
    CHECK(hasWire(*function, "n20", "p4", "n22", "a"));
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Combo", "removeInput.p4");
    REQUIRE(outcome.ok());
    function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(!hasWire(*function, "n20", "p4", "n22", "a"));
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Combo", "input." + id + ".name", "amount");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->inputs.back().name == "amount");
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editType("Combo", "name", "Chain");
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->name == "Chain");
}

TEST_CASE("R10: a function's signature is a params field with types, rows and defaults")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("f1", "");
    const Json* inputs = detailField(details, "inputs");
    REQUIRE(inputs != nullptr);
    CHECK((*inputs)["kind"] == "params");
    CHECK((*inputs)["defaults"] == true);
    CHECK((*inputs)["allowExec"] == false);
    CHECK((*inputs)["newName"] == "NewParam");
    REQUIRE((*inputs)["value"].size() == 1);
    CHECK((*inputs)["value"][0]["id"] == "p4");
    CHECK((*inputs)["value"][0]["name"] == "times");
    CHECK((*inputs)["value"][0]["type"] == "int");
    CHECK((*inputs)["value"][0]["base"] == "int");
    CHECK((*inputs)["value"][0]["container"] == "");
    CHECK((*inputs)["value"][0]["default"] == 3);
    CHECK((*inputs)["items"].size() == 1);

    bool structChoice = false;
    bool enumChoice = false;
    bool execChoice = false;
    for (const Json& choice : (*inputs)["types"]) {
        const std::string value = choice.value("value", std::string());
        structChoice = structChoice || value == "struct:t1";
        enumChoice = enumChoice || value == "enum:t2";
        execChoice = execChoice || value == "exec";
    }
    CHECK(structChoice);
    CHECK(enumChoice);
    CHECK(!execChoice);
    REQUIRE((*inputs)["containers"].size() == 4);
    CHECK((*inputs)["containers"][0]["value"] == "");
    CHECK((*inputs)["containers"][1]["value"] == "list");
    CHECK((*inputs)["containers"][2]["value"] == "set");
    CHECK((*inputs)["containers"][3]["value"] == "dict");

    const Json* outputs = detailField(details, "outputs");
    REQUIRE(outputs != nullptr);
    CHECK((*outputs)["kind"] == "params");
    CHECK((*outputs)["defaults"] == false);
    CHECK((*outputs)["value"][0]["id"] == "p5");
    CHECK(!(*outputs)["value"][0].contains("default"));

    const Json* locals = detailField(details, "locals");
    REQUIRE(locals != nullptr);
    CHECK((*locals)["kind"] == "params");
    CHECK((*locals)["defaults"] == true);
    CHECK((*locals)["value"][0]["id"] == "v4");
    CHECK((*locals)["value"][0]["name"] == "played");
    CHECK((*locals)["value"][0]["default"] == 0);

    const Json* name = detailField(details, "name");
    REQUIRE(name != nullptr);
    CHECK((*name)["value"] == "Combo");
}

TEST_CASE("R10: renaming, reordering and dropping parameter rows keeps or prunes their wires")
{
    Fixture fixture;
    nlohmann::json rows = nlohmann::json::array();
    rows.push_back(nlohmann::json{{"id", "p4"}, {"name", "count"}, {"type", "int"}, {"defaultText", "3"}});
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("f1", "", "inputs", rows);
    REQUIRE(outcome.ok());
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->inputs.size() == 1);
    CHECK(function->inputs[0].id == "p4");
    CHECK(function->inputs[0].name == "count");
    CHECK(function->inputs[0].defaultValue == 3);
    CHECK(hasWire(*function, "n20", "p4", "n22", "a"));
    CHECK(valuesOf(*outcome.asset, "n12").contains("p4"));
    fixture.adopt(outcome);

    rows.push_back(nlohmann::json{{"name", "extra"}, {"type", "text"}});
    outcome = fixture.blueprint->editDetail("f1", "", "inputs", rows);
    REQUIRE(outcome.ok());
    function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->inputs.size() == 2);
    CHECK(function->inputs[0].id == "p4");
    CHECK(function->inputs[1].id != "p4");
    CHECK(hasWire(*function, "n20", "p4", "n22", "a"));

    nlohmann::json reordered = nlohmann::json::array();
    reordered.push_back(rows[1]);
    reordered.push_back(rows[0]);
    const gs::bp::Outcome moved = fixture.blueprint->editDetail("f1", "", "inputs", reordered);
    REQUIRE(moved.ok());
    function = gs::bp::findGraph(*moved.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->inputs.size() == 2);
    CHECK(function->inputs[0].name == "extra");
    CHECK(function->inputs[1].id == "p4");
    CHECK(hasWire(*function, "n20", "p4", "n22", "a"));

    const gs::bp::Outcome dropped = fixture.blueprint->editDetail("f1", "", "inputs", nlohmann::json::array());
    REQUIRE(dropped.ok());
    function = gs::bp::findGraph(*dropped.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->inputs.empty());
    CHECK(!hasWire(*function, "n20", "p4", "n22", "a"));
    CHECK(!valuesOf(*dropped.asset, "n12").contains("p4"));
}

TEST_CASE("R10: a whole-number parameter default is written as a whole number")
{
    Fixture fixture;
    nlohmann::json rows = nlohmann::json::array();
    rows.push_back(nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "int"}, {"default", 2.0}});
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("f1", "", "inputs", rows);
    REQUIRE(outcome.ok());
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->inputs.size() == 1);
    CHECK(function->inputs[0].defaultValue.is_number_integer());
    CHECK(function->inputs[0].defaultValue == 2);
    fixture.adopt(outcome);

    nlohmann::json locals = nlohmann::json::array();
    locals.push_back(nlohmann::json{{"id", "v4"}, {"name", "played"}, {"type", "int"}, {"default", 5.0}});
    outcome = fixture.blueprint->editDetail("f1", "", "locals", locals);
    REQUIRE(outcome.ok());
    function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->locals.size() == 1);
    CHECK(function->locals[0].defaultValue.is_number_integer());
    CHECK(function->locals[0].defaultValue == 5);

    nlohmann::json floats = nlohmann::json::array();
    floats.push_back(nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "float"}, {"default", 2.5}});
    outcome = fixture.blueprint->editDetail("f1", "", "inputs", floats);
    REQUIRE(outcome.ok());
    function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->inputs[0].defaultValue.is_number_float());
    CHECK(function->inputs[0].defaultValue == 2.5);
}

TEST_CASE("R10: a parameter row takes a typed default from its text and refuses what does not fit")
{
    Fixture fixture;
    nlohmann::json rows = nlohmann::json::array();
    rows.push_back(nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "int"}, {"defaultText", "7"}});
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("f1", "", "inputs", rows);
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->inputs[0].defaultValue == 7);
    fixture.adopt(outcome);

    rows[0]["defaultText"] = "";
    outcome = fixture.blueprint->editDetail("f1", "", "inputs", rows);
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->inputs[0].defaultValue == 0);
    fixture.adopt(outcome);

    CHECK(!fixture.blueprint->editDetail("f1", "", "inputs",
                                         nlohmann::json::array({nlohmann::json{{"id", "p4"},
                                                                               {"name", "times"},
                                                                               {"type", "int"},
                                                                               {"defaultText", "many"}}}))
               .ok());

    const gs::bp::Outcome flag = [&fixture]() {
        nlohmann::json list = nlohmann::json::array();
        list.push_back(nlohmann::json{{"id", "p9"}, {"name", "open"}, {"type", "bool"}, {"defaultText", "true"}});
        return fixture.blueprint->editDetail("f1", "", "inputs", list);
    }();
    REQUIRE(flag.ok());
    CHECK(gs::bp::findGraph(*flag.asset, "f1")->inputs[0].defaultValue == true);
    fixture.adopt(flag);

    const gs::bp::Outcome placed = [&fixture]() {
        nlohmann::json list = nlohmann::json::array();
        list.push_back(nlohmann::json{{"id", "p10"}, {"name", "spot"}, {"type", "point"},
                                      {"defaultText", "0.25, 0.75"}});
        return fixture.blueprint->editDetail("f1", "", "inputs", list);
    }();
    REQUIRE(placed.ok());
    const nlohmann::json spot = gs::bp::findGraph(*placed.asset, "f1")->inputs[0].defaultValue;
    CHECK(spot["x"] == 0.25);
    CHECK(spot["y"] == 0.75);
    fixture.adopt(placed);

    const gs::bp::Outcome mode = [&fixture]() {
        nlohmann::json list = nlohmann::json::array();
        list.push_back(nlohmann::json{{"id", "p11"}, {"name", "mode"}, {"type", "enum:t2"},
                                      {"defaultText", "fight"}});
        return fixture.blueprint->editDetail("f1", "", "inputs", list);
    }();
    REQUIRE(mode.ok());
    CHECK(gs::bp::findGraph(*mode.asset, "f1")->inputs[0].defaultValue == "fight");
    fixture.adopt(mode);

    CHECK(!fixture.blueprint->editDetail("f1", "", "inputs",
                                         nlohmann::json::array({nlohmann::json{{"id", "p11"},
                                                                               {"name", "mode"},
                                                                               {"type", "enum:t2"},
                                                                               {"defaultText", "walk"}}}))
               .ok());
    const gs::bp::Outcome blank = fixture.blueprint->editDetail(
        "f1", "", "inputs",
        nlohmann::json::array({nlohmann::json{{"id", "p11"}, {"name", "mode"}, {"type", "enum:t2"},
                                              {"defaultText", " "}}}));
    REQUIRE(blank.ok());
    CHECK(gs::bp::findGraph(*blank.asset, "f1")->inputs[0].defaultValue == "idle");
}

TEST_CASE("R10: a parameter row with no default of its own keeps the one it had")
{
    Fixture fixture;
    gs::bp::Outcome outcome = fixture.blueprint->editDetail(
        "f1", "", "inputs",
        nlohmann::json::array({nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "int"}}}));
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->inputs[0].defaultValue == 3);
    fixture.adopt(outcome);

    outcome = fixture.blueprint->editDetail(
        "f1", "", "inputs",
        nlohmann::json::array({nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "text"}}}));
    REQUIRE(outcome.ok());
    const gs::bp::Graph* function = gs::bp::findGraph(*outcome.asset, "f1");
    REQUIRE(function != nullptr);
    CHECK(function->inputs[0].defaultValue == "");
    CHECK(hasWire(*function, "n20", "p4", "n22", "a"));
}

TEST_CASE("R10: a local variable still read or written cannot be dropped from the rows")
{
    Fixture fixture;
    gs::bp::Outcome added = fixture.blueprint->add("f1", "var.get:v4", 400, 200, "", "");
    REQUIRE(added.ok());
    fixture.adopt(added);
    const gs::bp::Outcome refused = fixture.blueprint->editDetail("f1", "", "locals", nlohmann::json::array());
    CHECK(!refused.ok());
    CHECK(!refused.reason.empty());
    const gs::bp::Graph* function = gs::bp::findGraph(fixture.blueprint->asset(), "f1");
    REQUIRE(function != nullptr);
    CHECK(function->locals.size() == 1);

    const gs::bp::Outcome renamed = fixture.blueprint->editDetail(
        "f1", "", "locals",
        nlohmann::json::array({nlohmann::json{{"id", "v4"}, {"name", "turns"}, {"type", "int"},
                                              {"defaultText", "2"}}}));
    REQUIRE(renamed.ok());
    function = gs::bp::findGraph(*renamed.asset, "f1");
    REQUIRE(function != nullptr);
    REQUIRE(function->locals.size() == 1);
    CHECK(function->locals[0].id == "v4");
    CHECK(function->locals[0].name == "turns");
    CHECK(function->locals[0].defaultValue == 2);
}

TEST_CASE("R10: a custom event shows its parameters as rows and keeps their wires")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n3");
    const Json* params = detailField(details, "params");
    REQUIRE(params != nullptr);
    CHECK((*params)["kind"] == "params");
    CHECK((*params)["defaults"] == true);
    REQUIRE((*params)["value"].size() == 1);
    CHECK((*params)["value"][0]["id"] == "p21");
    CHECK((*params)["value"][0]["base"] == "int");
    CHECK((*params)["value"][0]["default"] == 1);

    nlohmann::json rows = nlohmann::json::array();
    rows.push_back(nlohmann::json{{"id", "p21"}, {"name", "amount"}, {"type", "int"}, {"defaultText", "9"}});
    rows.push_back(nlohmann::json{{"name", "label"}, {"type", "text"}});
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n3", "params", rows);
    REQUIRE(outcome.ok());
    const Json stored = dataOf(*outcome.asset, "n3")["params"];
    REQUIRE(stored.size() == 2);
    CHECK(stored[0]["id"] == "p21");
    CHECK(stored[0]["default"] == 9);
    CHECK(valuesOf(*outcome.asset, "n15").contains("p21"));
    fixture.adopt(outcome);

    const gs::bp::Outcome dropped =
        fixture.blueprint->editDetail("g1", "n3", "params", nlohmann::json::array());
    REQUIRE(dropped.ok());
    CHECK(dataOf(*dropped.asset, "n3")["params"].empty());
    CHECK(!valuesOf(*dropped.asset, "n15").contains("p21"));
}

TEST_CASE("R10: a dispatcher's parameters are one params field in its type info")
{
    Fixture fixture;
    const Json info = fixture.blueprint->typeInfo("changed");
    CHECK(info["kind"] == "dispatcher");
    const Json& field = info["paramField"];
    CHECK(field["kind"] == "params");
    CHECK(field["defaults"] == false);
    REQUIRE(field["value"].size() == 1);
    CHECK(field["value"][0]["id"] == "p3");
    CHECK(field["value"][0]["base"] == "bool");
    CHECK(fixture.blueprint->typeInfo("d1")["name"] == "changed");

    nlohmann::json rows = nlohmann::json::array();
    rows.push_back(nlohmann::json{{"id", "p3"}, {"name", "on"}, {"type", "bool"}});
    rows.push_back(nlohmann::json{{"name", "why"}, {"type", "text"}});
    gs::bp::Outcome outcome = fixture.blueprint->editType("changed", "params", rows);
    REQUIRE(outcome.ok());
    const gs::bp::Dispatcher* def = gs::bp::findDispatcher(*outcome.asset, "d1");
    REQUIRE(def != nullptr);
    REQUIRE(def->params.size() == 2);
    CHECK(def->params[0].id == "p3");
    CHECK(def->params[0].name == "on");
    CHECK(def->params[1].type == "text");
    CHECK(valuesOf(*outcome.asset, "n14").contains("p3"));
    fixture.adopt(outcome);

    rows.erase(rows.size() - 1);
    outcome = fixture.blueprint->editType("changed", "params", rows);
    REQUIRE(outcome.ok());
    REQUIRE(gs::bp::findDispatcher(*outcome.asset, "d1")->params.size() == 1);
    CHECK(valuesOf(*outcome.asset, "n14").contains("p3"));
    fixture.adopt(outcome);

    CHECK(!fixture.blueprint->editType("changed", "params",
                                       nlohmann::json::array({nlohmann::json{{"name", "1bad"}, {"type", "bool"}}}))
               .ok());
}

TEST_CASE("R10: parameter rows refuse names that cannot be written")
{
    Fixture fixture;
    CHECK(!fixture.blueprint->editDetail("f1", "", "inputs",
                                         nlohmann::json::array({nlohmann::json{{"name", "1bad"},
                                                                               {"type", "int"}}}))
               .ok());
    CHECK(!fixture.blueprint->editDetail("f1", "", "inputs",
                                         nlohmann::json::array({nlohmann::json{{"name", "same"}, {"type", "int"}},
                                                                nlohmann::json{{"name", "same"}, {"type", "int"}}}))
               .ok());
    const gs::bp::Outcome outcome = fixture.blueprint->editDetail(
        "f1", "", "inputs",
        nlohmann::json::array({nlohmann::json{{"id", "p4"}, {"name", "times"}, {"type", "nonsense"}}}));
    REQUIRE(outcome.ok());
    CHECK(gs::bp::findGraph(*outcome.asset, "f1")->inputs[0].type == "any");
}

TEST_CASE("R10: a placed component's setting is a choice in the details and can be changed")
{
    const char* kPropAsset = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [],
  "structs": [],
  "enums": [],
  "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Events",
      "nodes": [
        { "id": "n1", "type": "get.control", "x": 40, "y": 60,
          "data": { "control": "part", "prop": "speed" }, "values": {}, "comment": "" }
      ],
      "wires": [], "comments": [] }
  ]
})json";
    const std::shared_ptr<gs::bp::Context> context = bp_test::context();
    context->controls.push_back({.id = "part",
                                 .name = "Part",
                                 .type = "Component",
                                 .key = {},
                                 .component = "mine/part",
                                 .settings = {{.name = "speed", .kind = "number", .label = "Speed"},
                                              {.name = "loud", .kind = "toggle", .label = "Loud"},
                                              {.name = "fire", .kind = "key", .label = "Fire"}}});
    const auto asset = std::make_shared<const gs::bp::Asset>(bp_test::parse(kPropAsset));
    const gs::bp::Blueprint blueprint(asset, context);
    const Json details = blueprint.details("g1", "n1");
    const Json* prop = detailField(details, "prop");
    REQUIRE(prop != nullptr);
    CHECK((*prop)["kind"] == "choice");
    CHECK((*prop)["value"] == "speed");
    REQUIRE((*prop)["choices"].size() == 2);
    CHECK((*prop)["choices"][0]["value"] == "speed");
    CHECK((*prop)["choices"][1]["value"] == "loud");
    const gs::bp::Outcome outcome = blueprint.editDetail("g1", "n1", "prop", "loud");
    REQUIRE(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    CHECK(dataOf(*outcome.asset, "n1").value("prop", std::string()) == "loud");
    const gs::bp::Outcome cleared = gs::bp::Blueprint(outcome.asset, context).editDetail("g1", "n1", "prop", "");
    REQUIRE(cleared.ok());
    CHECK_FALSE(dataOf(*cleared.asset, "n1").contains("prop"));
}

TEST_CASE("R10: an object pin is a json field that the model checks against the API")
{
    Fixture fixture(R"json({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "structs": [ { "id": "t1", "name": "Target", "fields": [
      { "id": "p1", "name": "where", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
      { "id": "p2", "name": "title", "type": "text", "default": "" } ] } ],
  "enums": [], "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 60,
          "data": { "member": "vision.find" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "struct.break", "x": 40, "y": 200,
          "data": { "struct": "t1" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})json");
    const Json details = fixture.blueprint->details("g1", "n1");
    const Json* options = detailField(details, "options");
    REQUIRE(options != nullptr);
    CHECK(options->value("kind", std::string()) == "json");
    CHECK(options->value("type", std::string()) == "object:FindOptions");

    const gs::bp::Outcome set = fixture.blueprint->editDetail("g1", "n1", "options",
                                                              nlohmann::json{{"threshold", 0.8}});
    REQUIRE_MESSAGE(set.ok(), set.reason);
    CHECK(valuesOf(*set.asset, "n1")["options"]["threshold"] == 0.8);
    fixture.adopt(set);

    const Json shown = fixture.blueprint->details("g1", "n1");
    const Json* kept = detailField(shown, "options");
    REQUIRE(kept != nullptr);
    const auto keptValue = kept->find("value");
    REQUIRE(keptValue != kept->end());
    CHECK(keptValue->value("threshold", 0.0) == 0.8);
    CHECK_FALSE(kept->contains("isDefault"));

    const gs::bp::Outcome wrongNumber = fixture.blueprint->editDetail("g1", "n1", "options",
                                                                      nlohmann::json{{"threshold", "high"}});
    CHECK_FALSE(wrongNumber.ok());
    CHECK(wrongNumber.reason.find("threshold") != std::string::npos);

    const gs::bp::Outcome unknownKey = fixture.blueprint->editDetail("g1", "n1", "options",
                                                                     nlohmann::json{{"nonsense", 1}});
    CHECK_FALSE(unknownKey.ok());
    CHECK(unknownKey.reason.find("nonsense") != std::string::npos);

    const gs::bp::Outcome notAnObject = fixture.blueprint->editDetail("g1", "n1", "options",
                                                                      nlohmann::json::array({1, 2}));
    CHECK_FALSE(notAnObject.ok());

    const gs::bp::Outcome cleared = fixture.blueprint->editDetail("g1", "n1", "options", nullptr);
    REQUIRE(cleared.ok());
    CHECK(!valuesOf(*cleared.asset, "n1").contains("options"));
}

TEST_CASE("R10: a struct pin is a json field that keeps the fields of the struct")
{
    Fixture fixture(R"json({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "structs": [ { "id": "t1", "name": "Target", "fields": [
      { "id": "p1", "name": "where", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
      { "id": "p2", "name": "title", "type": "text", "default": "" } ] } ],
  "enums": [], "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n4", "type": "struct.break", "x": 40, "y": 60,
          "data": { "struct": "t1" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})json");
    const Json details = fixture.blueprint->details("g1", "n4");
    const Json* value = detailField(details, "value");
    REQUIRE(value != nullptr);
    CHECK(value->value("kind", std::string()) == "json");
    CHECK(value->value("type", std::string()) == "struct:t1");
    const auto defaultValueField = value->find("value");
    REQUIRE(defaultValueField != value->end());
    const auto defaultWhere = defaultValueField->find("where");
    REQUIRE(defaultWhere != defaultValueField->end());
    CHECK(defaultWhere->value("x", 0.0) == 0.5);

    const gs::bp::Outcome set = fixture.blueprint->editDetail(
        "g1", "n4", "value",
        nlohmann::json{{"where", nlohmann::json{{"x", 0.1}, {"y", 0.2}}}, {"title", "door"}});
    REQUIRE_MESSAGE(set.ok(), set.reason);
    CHECK(valuesOf(*set.asset, "n4")["value"]["title"] == "door");
    fixture.adopt(set);

    const gs::bp::Outcome unknown = fixture.blueprint->editDetail("g1", "n4", "value", nlohmann::json{{"nope", 1}});
    CHECK_FALSE(unknown.ok());
    CHECK(unknown.reason.find("nope") != std::string::npos);

    const gs::bp::Outcome badPoint = fixture.blueprint->editDetail(
        "g1", "n4", "value",
        nlohmann::json{{"where", nlohmann::json{{"x", "left"}, {"y", 0.2}}}, {"title", "door"}});
    CHECK_FALSE(badPoint.ok());
    CHECK(badPoint.reason.find("where.x") != std::string::npos);
}

TEST_CASE("R10: a list of points is a json field checked element by element")
{
    Fixture fixture(R"json({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [], "structs": [], "enums": [], "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n2", "type": "call.function", "x": 40, "y": 60,
          "data": { "function": "f1" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "Combo", "public": false, "pure": false, "category": "",
      "description": "",
      "inputs": [ { "id": "p1", "name": "spots", "type": "list<point>", "default": [] } ],
      "outputs": [], "locals": [],
      "nodes": [ { "id": "n3", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {},
                   "comment": "" } ],
      "wires": [], "comments": [] }
  ]
})json");
    const Json details = fixture.blueprint->details("g1", "n2");
    const Json* spots = detailField(details, "p1");
    REQUIRE(spots != nullptr);
    CHECK(spots->value("kind", std::string()) == "json");
    CHECK(spots->value("type", std::string()) == "list<point>");

    const gs::bp::Outcome set = fixture.blueprint->editDetail(
        "g1", "n2", "p1",
        nlohmann::json::array({nlohmann::json{{"x", 0.1}, {"y", 0.2}}, nlohmann::json{{"x", 0.3}, {"y", 0.4}}}));
    REQUIRE_MESSAGE(set.ok(), set.reason);
    CHECK(valuesOf(*set.asset, "n2")["p1"].size() == 2);
    fixture.adopt(set);

    const gs::bp::Outcome bad = fixture.blueprint->editDetail(
        "g1", "n2", "p1",
        nlohmann::json::array({nlohmann::json{{"x", 0.1}, {"y", 0.2}}, nlohmann::json{{"x", "left"}, {"y", 0.4}}}));
    CHECK_FALSE(bad.ok());
    CHECK(bad.reason.find("[1].x") != std::string::npos);

    const gs::bp::Outcome notAList = fixture.blueprint->editDetail("g1", "n2", "p1", nlohmann::json{{"x", 0.1}});
    CHECK_FALSE(notAList.ok());
}
