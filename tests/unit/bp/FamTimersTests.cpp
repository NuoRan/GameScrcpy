#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include "Fixture.h"

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

const char* kAsset = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [ { "id": "v1", "name": "gap", "type": "float", "default": 0.25 } ],
  "structs": [],
  "enums": [],
  "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Events",
      "nodes": [
        { "id": "n1", "type": "event.custom", "x": 40, "y": 60,
          "data": { "name": "tick", "params": [], "public": false }, "values": {}, "comment": "" },
        { "id": "n2", "type": "timer.set", "x": 300, "y": 60, "data": {},
          "values": { "time": 1 }, "comment": "" },
        { "id": "n3", "type": "timer.clear", "x": 560, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "timer.pause", "x": 560, "y": 200, "data": {}, "values": {}, "comment": "" },
        { "id": "n5", "type": "timer.unpause", "x": 560, "y": 340, "data": {}, "values": {}, "comment": "" },
        { "id": "n6", "type": "timer.isActive", "x": 300, "y": 200, "data": {}, "values": {}, "comment": "" },
        { "id": "n7", "type": "timer.isPaused", "x": 300, "y": 280, "data": {}, "values": {}, "comment": "" },
        { "id": "n8", "type": "timer.exists", "x": 300, "y": 360, "data": {}, "values": {}, "comment": "" },
        { "id": "n9", "type": "timer.remaining", "x": 300, "y": 440, "data": {}, "values": {}, "comment": "" },
        { "id": "n10", "type": "timer.elapsed", "x": 300, "y": 520, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [
        { "from": [ "n1", "delegate" ], "to": [ "n2", "event" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n2", "handle" ], "to": [ "n3", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n4", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n5", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n6", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n7", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n8", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n9", "handle" ] },
        { "from": [ "n2", "handle" ], "to": [ "n10", "handle" ] }
      ],
      "comments": [] }
  ]
})json";

const bp_test::KeyLabels& timerLabels()
{
    static const bp_test::KeyLabels made = [] {
        bp_test::KeyLabels labels;
        labels.texts["node:timerSet"] = "Set Timer by Event";
        labels.texts["node:timerRemaining"] = "Get Timer Remaining Time by Handle";
        labels.texts["node:timerElapsed"] = "Get Timer Elapsed Time by Handle";
        labels.texts["unit:s"] = "s";
        return labels;
    }();
    return made;
}

std::shared_ptr<gs::bp::Context> timerContext()
{
    std::shared_ptr<gs::bp::Context> made = bp_test::context();
    made->labels = &timerLabels();
    return made;
}


gs::bp::NodeSpec specFor(std::string_view type, nlohmann::json values = nlohmann::json::object())
{
    gs::bp::Asset asset = bp_test::parse(kAsset);
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node node;
    node.id = "nx";
    node.type = std::string(type);
    node.values = std::move(values);
    graph->nodes.push_back(std::move(node));
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), *timerContext());
}

std::string pinList(const std::vector<gs::bp::PinSpec>& pins)
{
    std::string text;
    for (const gs::bp::PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin.id + ":" + (pin.exec ? std::string("exec") : pin.type);
    }
    return text;
}

gs::bp::Asset assetOf(std::string_view json = kAsset)
{
    return bp_test::parse(json);
}

std::shared_ptr<const gs::bp::Asset> sharedAsset(std::string_view json = kAsset)
{
    return std::make_shared<const gs::bp::Asset>(bp_test::parse(json));
}

std::vector<gs::bp::CatalogEntry> catalogOf(std::string_view node = {}, std::string_view pin = {},
                                            std::string_view query = {})
{
    const gs::bp::Asset asset = assetOf();
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    return gs::bp::catalog(asset, *graph, *timerContext(), node, pin, query);
}

const gs::bp::CatalogEntry* entryOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == std::string(id)) {
            return &entry;
        }
    }
    return nullptr;
}

nlohmann::ordered_json fieldOf(const nlohmann::ordered_json& details, std::string_view name)
{
    for (const nlohmann::ordered_json& group : details["groups"]) {
        for (const nlohmann::ordered_json& item : group["fields"]) {
            if (item.value("name", std::string()) == std::string(name)) {
                return item;
            }
        }
    }
    return nlohmann::ordered_json();
}

bool hasCode(const std::vector<gs::bp::Diagnostic>& problems, std::string_view code)
{
    for (const gs::bp::Diagnostic& problem : problems) {
        if (problem.code == std::string(code)) {
            return true;
        }
    }
    return false;
}

}

TEST_CASE("R10: the timer blocks have their pins")
{
    using gs::bp::NodeSpec;
    const NodeSpec set = specFor("timer.set");
    REQUIRE(set.known);
    CHECK(set.title == "Set Timer by Event");
    CHECK_FALSE(set.pure);
    CHECK_FALSE(set.latent);
    CHECK(pinList(set.inputs) == "exec:exec,event:object:Delegate,time:float,looping:bool,initialDelay:float");
    CHECK(pinList(set.outputs) == "then:exec,handle:object:Timer");
    const gs::bp::PinSpec* initial = gs::bp::inputPin(set, "initialDelay");
    REQUIRE(initial != nullptr);
    CHECK(initial->optional);
    const gs::bp::PinSpec* looping = gs::bp::inputPin(set, "looping");
    REQUIRE(looping != nullptr);
    CHECK(looping->optional);
    const gs::bp::PinSpec* event = gs::bp::inputPin(set, "event");
    REQUIRE(event != nullptr);
    CHECK_FALSE(event->optional);

    for (const std::string_view type : {"timer.clear", "timer.pause", "timer.unpause"}) {
        const NodeSpec spec = specFor(type);
        REQUIRE(spec.known);
        CHECK_FALSE(spec.pure);
        CHECK_FALSE(spec.latent);
        CHECK(pinList(spec.inputs) == "exec:exec,handle:object:Timer");
        CHECK(pinList(spec.outputs) == "then:exec");
    }

    for (const std::string_view type : {"timer.isActive", "timer.isPaused", "timer.exists"}) {
        const NodeSpec spec = specFor(type);
        REQUIRE(spec.known);
        CHECK(spec.pure);
        CHECK(pinList(spec.inputs) == "handle:object:Timer");
        CHECK(pinList(spec.outputs) == "result:bool");
    }
    const NodeSpec remaining = specFor("timer.remaining");
    CHECK(remaining.pure);
    CHECK(pinList(remaining.outputs) == "remaining:float");
    CHECK(remaining.title == "Get Timer Remaining Time by Handle");
    const NodeSpec elapsed = specFor("timer.elapsed");
    CHECK(elapsed.pure);
    CHECK(pinList(elapsed.outputs) == "elapsed:float");
    CHECK(elapsed.title == "Get Timer Elapsed Time by Handle");
}

TEST_CASE("R10: the timer blocks are in the picker under timers")
{
    const std::vector<gs::bp::CatalogEntry> entries = catalogOf({}, {}, "timer");
    for (const std::string_view id : {"timer.set", "timer.clear", "timer.pause", "timer.unpause", "timer.isActive",
                                      "timer.isPaused", "timer.exists", "timer.remaining", "timer.elapsed"}) {
        const gs::bp::CatalogEntry* entry = entryOf(entries, id);
        REQUIRE_MESSAGE(entry != nullptr, "missing " << id);
        CHECK(entry->group == "timers");
        CHECK(entry->node.type == std::string(id));
        CHECK(entry->tone == (id == "timer.set" || id == "timer.clear" || id == "timer.pause" || id == "timer.unpause"
                                  ? gs::bp::Tone::Wait
                                  : gs::bp::Tone::Pure));
    }
    const gs::bp::CatalogEntry* set = entryOf(entries, "timer.set");
    REQUIRE(set != nullptr);
    CHECK(set->title == "Set Timer by Event");
    CHECK(set->node.values["time"] == 1);

    const gs::bp::Asset asset = assetOf();
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    const std::optional<gs::bp::CatalogEntry> picked =
        gs::bp::catalogEntry(asset, *graph, *timerContext(), "timer.set");
    REQUIRE(picked.has_value());
    CHECK(picked->node.type == "timer.set");
}

TEST_CASE("R10: a delegate pin offers the timer and a handle pin offers the timer functions")
{
    const std::vector<gs::bp::CatalogEntry> fromDelegate = catalogOf("n1", "delegate", "timer");
    const gs::bp::CatalogEntry* set = entryOf(fromDelegate, "timer.set");
    REQUIRE(set != nullptr);
    CHECK(set->pin == "event");

    const std::vector<gs::bp::CatalogEntry> fromHandle = catalogOf("n2", "handle", "timer");
    for (const std::string_view id : {"timer.clear", "timer.pause", "timer.unpause", "timer.isActive", "timer.isPaused",
                                      "timer.exists", "timer.remaining", "timer.elapsed"}) {
        const gs::bp::CatalogEntry* entry = entryOf(fromHandle, id);
        REQUIRE_MESSAGE(entry != nullptr, "missing " << id);
        CHECK(entry->pin == "handle");
    }
}

TEST_CASE("R10: the set timer shows its time, looping and initial delay")
{
    const gs::bp::Blueprint blueprint(sharedAsset(), timerContext());
    const nlohmann::ordered_json details = blueprint.details("g1", "n2");
    const nlohmann::ordered_json time = fieldOf(details, "time");
    REQUIRE(time.is_object());
    CHECK(time["kind"] == "number");
    CHECK(time["value"] == 1);
    CHECK(time["unit"] == "s");
    const nlohmann::ordered_json looping = fieldOf(details, "looping");
    REQUIRE(looping.is_object());
    CHECK(looping["kind"] == "toggle");
    const nlohmann::ordered_json initial = fieldOf(details, "initialDelay");
    REQUIRE(initial.is_object());
    CHECK(initial["kind"] == "number");
    CHECK(initial["isDefault"] == true);

    const gs::bp::Outcome edited = blueprint.editDetail("g1", "n2", "time", 0.5);
    REQUIRE(edited.ok());
    const gs::bp::Graph* graph = gs::bp::findGraph(*edited.asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* node = gs::bp::findNode(*graph, "n2");
    REQUIRE(node != nullptr);
    CHECK(node->values["time"] == 0.5);
    const gs::bp::Blueprint after(edited.asset, timerContext());
    CHECK(fieldOf(after.details("g1", "n2"), "time")["value"] == 0.5);
}

TEST_CASE("R10: a timer time of zero is a problem and a positive one is not")
{
    nlohmann::json file = nlohmann::json::parse(kAsset);
    file["graphs"][0]["nodes"][1]["values"]["time"] = 0;
    const gs::bp::Asset zero = bp_test::parse(file.dump());
    const std::vector<gs::bp::Diagnostic> problems = gs::bp::validate(zero, *timerContext());
    CHECK(hasCode(problems, "bp.badTimerTime"));
    for (const gs::bp::Diagnostic& problem : problems) {
        if (problem.code == "bp.badTimerTime") {
            CHECK(problem.node == "n2");
            CHECK(problem.pin == "time");
        }
    }

    file["graphs"][0]["nodes"][1]["values"]["time"] = 1;
    CHECK_FALSE(hasCode(gs::bp::validate(bp_test::parse(file.dump()), *timerContext()), "bp.badTimerTime"));

    file["graphs"][0]["nodes"][1]["values"]["time"] = 0;
    file["graphs"][0]["nodes"].push_back(
        {{"id", "n11"}, {"type", "var.get"}, {"x", 40}, {"y", 900}, {"data", {{"variable", "v1"}}},
         {"values", nlohmann::json::object()}, {"comment", ""}});
    file["graphs"][0]["wires"].push_back({{"from", {"n11", "value"}}, {"to", {"n2", "time"}}});
    CHECK_FALSE(hasCode(gs::bp::validate(bp_test::parse(file.dump()), *timerContext()), "bp.badTimerTime"));
}

TEST_CASE("R10: the timer blocks compile to the timer runtime calls")
{
    const gs::bp::CompileResult result = gs::bp::compile(assetOf(), *timerContext(),
                                                         gs::bp::CompileOptions{.module = "logic.gsbp"});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    const std::string& javascript = result.javascript;
    CHECK(javascript.find("__bp.timers.set(__f, __bpEn1, 1, false, null);") != std::string::npos);
    CHECK(javascript.find("__f.out[\"n2\"] = { handle: __tm };") != std::string::npos);
    CHECK(javascript.find("__bp.timers.clear(__f, __bp.out(__f, \"n2\", \"handle\", null));") != std::string::npos);
    CHECK(javascript.find("__bp.timers.pause(__f, __bp.out(__f, \"n2\", \"handle\", null));") != std::string::npos);
    CHECK(javascript.find("__bp.timers.unpause(__f, __bp.out(__f, \"n2\", \"handle\", null));") != std::string::npos);
    CHECK(javascript.find("return { result: __bp.timers.isActive(__f, __bp.out(__f, \"n2\", \"handle\", null)) };")
          != std::string::npos);
    CHECK(javascript.find("return { remaining: __bp.timers.remaining(__f, __bp.out(__f, \"n2\", \"handle\", null)) };")
          != std::string::npos);
    CHECK(javascript.find("return { elapsed: __bp.timers.elapsed(__f, __bp.out(__f, \"n2\", \"handle\", null)) };")
          != std::string::npos);
}

TEST_CASE("R10: a typed initial delay is compiled and an unset one passes null")
{
    nlohmann::json file = nlohmann::json::parse(kAsset);
    file["graphs"][0]["nodes"][1]["values"]["initialDelay"] = 0.25;
    file["graphs"][0]["nodes"][1]["values"]["looping"] = true;
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *timerContext(),
                                                         gs::bp::CompileOptions{.module = "logic.gsbp"});
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.timers.set(__f, __bpEn1, 1, true, 0.25);") != std::string::npos);
}
