#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Json = nlohmann::ordered_json;

const char* kLibrary = R"ts(
/** The boss appears.
 * @category Combat
 */
export const bossFound = createDispatcher<[name: string, level: number]>();

export const ping = createDispatcher();

export function helper(): void {
    const inside = createDispatcher();
}
)ts";

const char* kAsset = R"json({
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
        { "id": "n1", "type": "event.codeDispatcher", "x": 40, "y": 60,
          "data": { "file": "library.ts", "name": "bossFound" }, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.delay", "x": 320, "y": 60, "data": {}, "values": { "duration": 10 },
          "comment": "" },
        { "id": "n6", "type": "event.load", "x": 40, "y": 260, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "call.codeDispatcher", "x": 320, "y": 260,
          "data": { "file": "library.ts", "name": "bossFound" },
          "values": { "name": "dragon", "level": 3 }, "comment": "" },
        { "id": "n4", "type": "bind.codeDispatcher", "x": 600, "y": 260,
          "data": { "file": "library.ts", "name": "bossFound" }, "values": {}, "comment": "" },
        { "id": "n5", "type": "unbind.codeDispatcher", "x": 880, "y": 260,
          "data": { "file": "library.ts", "name": "bossFound" }, "values": {}, "comment": "" },
        { "id": "n7", "type": "delegate.create", "x": 600, "y": 420, "data": { "target": "function:f1" },
          "values": {}, "comment": "" }
      ],
      "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n6", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n4", "then" ], "to": [ "n5", "exec" ] },
        { "from": [ "n7", "delegate" ], "to": [ "n4", "event" ] },
        { "from": [ "n7", "delegate" ], "to": [ "n5", "event" ] }
      ] },
    { "id": "f1", "kind": "function", "name": "say", "public": false,
      "inputs": [], "outputs": [], "locals": [],
      "nodes": [
        { "id": "e1", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "r1", "type": "function.return", "x": 320, "y": 60, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [ { "from": [ "e1", "then" ], "to": [ "r1", "exec" ] } ] }
  ]
})json";

const char* kBroken = R"json({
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
        { "id": "n1", "type": "event.codeDispatcher", "x": 40, "y": 60,
          "data": { "file": "library.ts", "name": "gone" }, "values": {}, "comment": "" },
        { "id": "n2", "type": "call.codeDispatcher", "x": 320, "y": 60,
          "data": { "file": "library.ts", "name": "" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "bind.codeDispatcher", "x": 600, "y": 60,
          "data": { "file": "library.ts", "name": "gone" }, "values": {}, "comment": "" }
      ],
      "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ] }
  ]
})json";

struct Fixture {
    bp_test::KeyLabels labels;
    std::shared_ptr<gs::bp::Context> context = std::make_shared<gs::bp::Context>(*bp_test::context());
    std::shared_ptr<const gs::bp::Asset> asset;
    std::unique_ptr<gs::bp::Blueprint> blueprint;

    Fixture()
        : Fixture(kAsset)
    {
    }

    explicit Fixture(std::string_view json)
        : asset(std::make_shared<const gs::bp::Asset>(bp_test::parse(json)))
    {
        labels.texts["node:codeDispatcherEvent"] = "On %1";
        labels.texts["node:codeDispatcherCall"] = "Call %1";
        labels.texts["node:codeDispatcherBind"] = "Bind Event to %1";
        labels.texts["node:codeDispatcherUnbind"] = "Unbind Event from %1";
        labels.texts["detail:codeDispatcher"] = "Event Dispatcher";
        labels.texts["detail:codeDispatcherNone"] = "None";
        labels.texts["diag:noCodeDispatcher"] = "Choose the event dispatcher";
        labels.texts["diag:missingDispatcher"] = "The event dispatcher “%1” does not exist";
        labels.texts["pin:event"] = "Event";
        labels.texts["badge:code"] = "Code";
        context->labels = &labels;
        for (gs::bp::External& external : gs::bp::codeLibraryFunctions(kLibrary)) {
            context->external.push_back(std::move(external));
        }
        for (gs::bp::External& external : gs::bp::codeDispatchers(kLibrary)) {
            context->external.push_back(std::move(external));
        }
        blueprint = std::make_unique<gs::bp::Blueprint>(asset, context);
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    [[nodiscard]] gs::bp::NodeSpec spec(std::string_view node) const
    {
        const gs::bp::Graph* graph = gs::bp::findGraph(*asset, "g1");
        REQUIRE(graph != nullptr);
        const gs::bp::Node* found = gs::bp::findNode(*graph, node);
        REQUIRE(found != nullptr);
        return gs::bp::specOf(*asset, *graph, *found, *context);
    }

    [[nodiscard]] Json data(std::string_view node) const
    {
        const gs::bp::Node* found = gs::bp::findNode(*asset, node);
        return found == nullptr ? Json() : Json(found->data);
    }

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

bool hasChoice(const Json& field, std::string_view value)
{
    for (const Json& choice : field["choices"]) {
        if (choice.value("value", std::string()) == value) {
            return true;
        }
    }
    return false;
}

bool hasEntry(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return true;
        }
    }
    return false;
}

const gs::bp::CatalogEntry* entryOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

std::string textsOf(const gs::bp::CompileResult& result)
{
    std::string text;
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + "/" + diagnostic.pin + ": "
              + diagnostic.text + "; ";
    }
    return text;
}

}

TEST_CASE("R10: library.ts code dispatchers are read with the names and types of their tuple")
{
    const std::vector<gs::bp::External> found = gs::bp::codeDispatchers(kLibrary);
    REQUIRE(found.size() == 2);
    CHECK(found[0].file == "library.ts");
    CHECK(found[0].kind == gs::bp::ExternalKind::Dispatcher);
    CHECK(found[0].name == "bossFound");
    CHECK(found[0].signature.description == "The boss appears");
    CHECK(found[0].signature.category == "Combat");
    REQUIRE(found[0].signature.inputs.size() == 2);
    CHECK(found[0].signature.inputs[0].id == "name");
    CHECK(found[0].signature.inputs[0].name == "name");
    CHECK(found[0].signature.inputs[0].type == "text");
    CHECK(found[0].signature.inputs[1].id == "level");
    CHECK(found[0].signature.inputs[1].type == "float");
    CHECK(found[1].name == "ping");
    CHECK(found[1].signature.inputs.empty());
}

TEST_CASE("R10: a code dispatcher's blocks carry its parameters and the dispatcher pins")
{
    const Fixture fixture;

    const gs::bp::NodeSpec event = fixture.spec("n1");
    CHECK(event.known);
    CHECK(event.event);
    CHECK(event.tone == gs::bp::Tone::Event);
    CHECK(event.title == "On bossFound");
    CHECK(event.subtitle == "library.ts");
    CHECK(event.badge == "Code");
    CHECK(event.problem.empty());
    CHECK(event.inputs.empty());
    REQUIRE(event.outputs.size() == 3);
    CHECK(event.outputs[0].id == "then");
    CHECK(event.outputs[0].exec);
    CHECK(event.outputs[1].id == "name");
    CHECK(event.outputs[1].label == "name");
    CHECK(event.outputs[1].type == "text");
    CHECK(event.outputs[2].id == "level");
    CHECK(event.outputs[2].type == "float");

    const gs::bp::NodeSpec call = fixture.spec("n3");
    CHECK(call.known);
    CHECK(call.title == "Call bossFound");
    REQUIRE(call.inputs.size() == 3);
    CHECK(call.inputs[0].id == "exec");
    CHECK(call.inputs[0].exec);
    CHECK(call.inputs[1].id == "name");
    CHECK(call.inputs[1].type == "text");
    CHECK(call.inputs[2].id == "level");
    CHECK(call.inputs[2].type == "float");
    REQUIRE(call.outputs.size() == 1);
    CHECK(call.outputs[0].id == "then");

    const gs::bp::NodeSpec bind = fixture.spec("n4");
    CHECK(bind.title == "Bind Event to bossFound");
    REQUIRE(bind.inputs.size() == 2);
    CHECK(bind.inputs[1].id == "event");
    CHECK(bind.inputs[1].type == "object:Delegate");

    const gs::bp::NodeSpec unbind = fixture.spec("n5");
    CHECK(unbind.title == "Unbind Event from bossFound");
    REQUIRE(unbind.inputs.size() == 2);
    CHECK(unbind.inputs[1].id == "event");
}

TEST_CASE("R10: the picker offers On, Call, Bind and Unbind for every code dispatcher")
{
    const Fixture fixture;
    const gs::bp::Graph* graph = gs::bp::findGraph(*fixture.asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> entries =
        gs::bp::catalog(*fixture.asset, *graph, *fixture.context, "", "", "");
    CHECK(hasEntry(entries, "event.codeDispatcher:library.ts:bossFound"));
    CHECK(hasEntry(entries, "call.codeDispatcher:library.ts:bossFound"));
    CHECK(hasEntry(entries, "bind.codeDispatcher:library.ts:bossFound"));
    CHECK(hasEntry(entries, "unbind.codeDispatcher:library.ts:bossFound"));
    CHECK(hasEntry(entries, "event.codeDispatcher:library.ts:ping"));

    const gs::bp::CatalogEntry* on = entryOf(entries, "event.codeDispatcher:library.ts:bossFound");
    REQUIRE(on != nullptr);
    CHECK(on->title == "On bossFound");
    CHECK(on->group == "category:Combat");
    CHECK(on->groupTitle == "Combat");
    CHECK(on->node.type == "event.codeDispatcher");
    CHECK(on->node.data["file"] == "library.ts");
    CHECK(on->node.data["name"] == "bossFound");

    const gs::bp::CatalogEntry* ping = entryOf(entries, "event.codeDispatcher:library.ts:ping");
    REQUIRE(ping != nullptr);
    CHECK(ping->group == "functions");
    CHECK(ping->title == "On ping");

    const std::vector<gs::bp::CatalogEntry> search =
        gs::bp::catalog(*fixture.asset, *graph, *fixture.context, "", "", "bossfound");
    CHECK(hasEntry(search, "event.codeDispatcher:library.ts:bossFound"));
    CHECK_FALSE(hasEntry(search, "event.codeDispatcher:library.ts:ping"));
    CHECK_FALSE(hasEntry(search, "call.library:library.ts:helper"));
}

TEST_CASE("R10: the details panel chooses the code dispatcher and refuses one that does not exist")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n1");
    const Json* field = detailField(details, "dispatcher");
    REQUIRE(field != nullptr);
    CHECK((*field)["kind"] == "choice");
    CHECK((*field)["value"] == "bossFound");
    CHECK(hasChoice(*field, ""));
    CHECK(hasChoice(*field, "bossFound"));
    CHECK(hasChoice(*field, "ping"));
    CHECK((*field)["choices"].size() == 3);

    const gs::bp::Outcome changed = fixture.blueprint->editDetail("g1", "n1", "dispatcher", "ping");
    REQUIRE(changed.ok());
    fixture.adopt(changed);
    CHECK(fixture.data("n1")["name"] == "ping");
    CHECK(fixture.spec("n1").title == "On ping");
    CHECK(fixture.spec("n1").outputs.size() == 1);

    const gs::bp::Outcome refused = fixture.blueprint->editDetail("g1", "n1", "dispatcher", "gone");
    CHECK_FALSE(refused.ok());
    CHECK(refused.reason.find("does not exist") != std::string::npos);
}

TEST_CASE("R10: the call block of a code dispatcher has a field for its text parameter")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n3");
    const Json* which = detailField(details, "dispatcher");
    REQUIRE(which != nullptr);
    CHECK((*which)["kind"] == "choice");
    CHECK((*which)["value"] == "bossFound");
    const Json* name = detailField(details, "name");
    REQUIRE(name != nullptr);
    CHECK((*name)["kind"] == "text");
    CHECK((*name)["value"] == "dragon");
    const Json* level = detailField(details, "level");
    REQUIRE(level != nullptr);
    CHECK((*level)["kind"] == "number");
    CHECK((*level)["value"] == 3);

    const gs::bp::Outcome changed = fixture.blueprint->editDetail("g1", "n3", "name", "knight");
    REQUIRE(changed.ok());
    fixture.adopt(changed);
    const gs::bp::Node* node = gs::bp::findNode(*fixture.asset, "n3");
    REQUIRE(node != nullptr);
    CHECK(node->values["name"] == "knight");
}

TEST_CASE("R10: a code dispatcher that library.ts no longer declares is an error")
{
    const Fixture fixture(kBroken);
    CHECK(fixture.spec("n1").problem.find("does not exist") != std::string::npos);
    CHECK(fixture.spec("n2").problem.find("Choose the event dispatcher") != std::string::npos);
    CHECK(fixture.spec("n3").problem.find("does not exist") != std::string::npos);

    const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(*fixture.asset, *fixture.context);
    bool missing = false;
    bool empty = false;
    for (const gs::bp::Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.code == "bp.missingDispatcher" && diagnostic.node == "n1") {
            missing = true;
        }
        if (diagnostic.code == "bp.noCodeDispatcher" && diagnostic.node == "n2") {
            empty = true;
        }
    }
    CHECK(missing);
    CHECK(empty);

    const gs::bp::CompileResult result = gs::bp::compile(
        *fixture.asset, *fixture.context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    CHECK_FALSE(result.ok);
    CHECK(textsOf(result).find("does not exist") != std::string::npos);
}

TEST_CASE("R10: the code dispatcher blocks compile to on, emit and off on the imported dispatcher")
{
    const Fixture fixture;
    const gs::bp::CompileResult result = gs::bp::compile(
        *fixture.asset, *fixture.context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    INFO(textsOf(result));
    REQUIRE(result.ok);
    const std::string& javascript = result.javascript;
    CHECK(javascript.find("import * as __bpM0 from \"./library.ts\";") != std::string::npos);
    CHECK(javascript.find("__bp.subscribe(__bpInst, \"n1\", () => __bpM0[\"bossFound\"].on(__bp.eventArgs(["
                          "\"name\", \"level\"],")
          != std::string::npos);
    CHECK(javascript.find("await __bpM0[\"bossFound\"].emit(\"dragon\", 3);") != std::string::npos);
    CHECK(javascript.find(".emit([") == std::string::npos);
    CHECK(javascript.find("const __bpe = __bp.pure(") != std::string::npos);
    CHECK(javascript.find("__bpM0[\"bossFound\"].on(__bpe);") != std::string::npos);
    CHECK(javascript.find("__bpM0[\"bossFound\"].off(__bp.pure(") != std::string::npos);
}
