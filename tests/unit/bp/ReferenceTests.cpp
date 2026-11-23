#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>
#include <gs/bp/References.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace gs::bp;

namespace {

std::string_view fixture()
{
    return R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [
    { "id": "v1", "name": "aiming", "type": "bool", "default": false },
    { "id": "v2", "name": "target", "type": "struct:t1", "default": {} },
    { "id": "v3", "name": "mode", "type": "enum:t2", "default": "wait" }
  ],
  "structs": [
    { "id": "t1", "name": "Target", "fields": [
        { "id": "p1", "name": "where", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
        { "id": "p2", "name": "mode", "type": "enum:t2" }
    ] }
  ],
  "enums": [ { "id": "t2", "name": "Mode", "options": [ "wait", "fight" ] } ],
  "dispatchers": [ { "id": "d1", "name": "changed", "params": [] } ],
  "graphs": [
    {
      "id": "g1",
      "kind": "event",
      "name": "",
      "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 40 },
        { "id": "n2", "type": "var.set", "x": 240, "y": 40, "data": { "variable": "v1" } },
        { "id": "n3", "type": "var.get", "x": 240, "y": 140, "data": { "variable": "v1" } },
        { "id": "n4", "type": "call.function", "x": 440, "y": 40, "data": { "function": "f1" } },
        { "id": "n5", "type": "call.event", "x": 440, "y": 140, "data": { "event": "n16" } },
        { "id": "n6", "type": "dispatcher.call", "x": 440, "y": 240, "data": { "dispatcher": "d1" } },
        { "id": "n7", "type": "dispatcher.bind", "x": 440, "y": 340, "data": { "dispatcher": "d1" } },
        { "id": "n8", "type": "struct.make", "x": 640, "y": 40, "data": { "struct": "t1" } },
        { "id": "n9", "type": "enum.value", "x": 640, "y": 140, "data": { "enum": "t2", "option": "wait" } },
        { "id": "n10", "type": "flow.switch", "x": 640, "y": 240, "data": { "on": "enum:t2", "cases": [] } },
        { "id": "n11", "type": "event.control", "x": 40, "y": 440, "data": { "control": "holdF", "event": "onPress" } },
        { "id": "n12", "type": "call.control", "x": 240, "y": 440,
          "data": { "control": "holdF", "member": "press" } },
        { "id": "n13", "type": "call.api", "x": 640, "y": 440, "data": { "member": "touch.tap" } },
        { "id": "n14", "type": "get.api", "x": 840, "y": 440, "data": { "member": "touch.tap" } },
        { "id": "n15", "type": "var.get", "x": 40, "y": 640, "data": { "profileVar": "vars.inCar" } },
        { "id": "n16", "type": "event.custom", "x": 40, "y": 540, "data": { "name": "ready", "params": [] } },
        { "id": "n17", "type": "struct.break", "x": 640, "y": 540, "data": { "struct": "t1" } },
        { "id": "n18", "type": "struct.setMembers", "x": 840, "y": 540, "data": { "struct": "t1" } }
      ],
      "wires": [
        { "from": [ "n16", "delegate" ], "to": [ "n7", "event" ] }
      ]
    },
    {
      "id": "f1",
      "kind": "function",
      "name": "Combo",
      "public": true,
      "inputs": [ { "id": "p9", "name": "mode", "type": "enum:t2" } ],
      "outputs": [],
      "locals": [ { "id": "v4", "name": "plan", "type": "struct:t1", "default": {} } ],
      "nodes": [
        { "id": "n20", "type": "function.entry", "x": 40, "y": 40 },
        { "id": "n21", "type": "var.get", "x": 240, "y": 40, "data": { "variable": "v4" } }
      ],
      "wires": []
    }
  ]
})json";
}

std::shared_ptr<Context> refsContext()
{
    return bp_test::context();
}

std::shared_ptr<const Asset> refsAsset()
{
    static const std::shared_ptr<const Asset> made = std::make_shared<const Asset>(bp_test::parse(fixture()));
    return made;
}

Blueprint document(const std::shared_ptr<const Asset>& asset, std::shared_ptr<Context> context)
{
    return Blueprint(asset, std::move(context));
}

const nlohmann::ordered_json* rowOf(const nlohmann::ordered_json& list, std::string_view node,
                                    std::string_view detail)
{
    for (const nlohmann::ordered_json& row : list) {
        if (row["node"].get<std::string>() == node && row["detail"].get<std::string>() == detail) {
            return &row;
        }
    }
    return nullptr;
}

bool only(const std::vector<std::string>& values, std::string_view expected)
{
    return values.size() == 1 && values.front() == expected;
}

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::ofstream out(path, std::ios::binary);
    out << text;
}

}

TEST_CASE("R10: references find a variable by get and by set")
{
    const Blueprint bp = document(refsAsset(), refsContext());
    const nlohmann::ordered_json list = bp.references("var:v1");
    REQUIRE(list.size() == 2);
    CHECK(list[0]["page"] == "g1");
    CHECK(list[0]["pageTitle"] == "events");
    CHECK(list[0]["node"] == "n2");
    CHECK(list[0]["detail"] == "set");
    CHECK(list[1]["node"] == "n3");
    CHECK(list[1]["detail"] == "get");
    CHECK_FALSE(list[0]["title"].get<std::string>().empty());
    CHECK(bp.references("var:v4").size() == 1);
    CHECK(bp.references("var:v4")[0]["page"] == "f1");
    CHECK(bp.references("var:nope").empty());
    CHECK(bp.references("").empty());
    CHECK(bp.references("nonsense").empty());
    CHECK(bp.references("nothing:v1").empty());
}

TEST_CASE("R10: references find profile variables")
{
    const Blueprint bp = document(refsAsset(), refsContext());
    const nlohmann::ordered_json list = bp.references("var:inCar");
    REQUIRE(list.size() == 1);
    CHECK(list[0]["node"] == "n15");
    CHECK(list[0]["detail"] == "get");
    CHECK(bp.references("var:vars.inCar").size() == 1);
}

TEST_CASE("R10: references find functions, custom events and dispatchers")
{
    const Blueprint bp = document(refsAsset(), refsContext());
    const nlohmann::ordered_json calls = bp.references("function:f1");
    REQUIRE(calls.size() == 1);
    CHECK(calls[0]["node"] == "n4");
    CHECK(calls[0]["detail"] == "call");
    CHECK(bp.references("function:f2").empty());

    const nlohmann::ordered_json events = bp.references("event:ready");
    bool called = false;
    bool bound = false;
    for (const nlohmann::ordered_json& row : events) {
        called = called || (row["node"] == "n5" && row["detail"] == "call");
        bound = bound || (row["node"] == "n7" && row["detail"] == "bind");
    }
    CHECK(called);
    CHECK(bound);
    CHECK(bp.references("event:n16").size() == events.size());
    CHECK(bp.references("event:missing").empty());

    const nlohmann::ordered_json dispatchers = bp.references("dispatcher:d1");
    REQUIRE(dispatchers.size() == 2);
    CHECK(dispatchers[0]["node"] == "n6");
    CHECK(dispatchers[0]["detail"] == "call");
    CHECK(dispatchers[1]["node"] == "n7");
    CHECK(dispatchers[1]["detail"] == "bind");
}

TEST_CASE("R10: references find structures and enums in nodes and in types")
{
    const Blueprint bp = document(refsAsset(), refsContext());
    const nlohmann::ordered_json structs = bp.references("struct:t1");
    CHECK(rowOf(structs, "n8", "structMake") != nullptr);
    CHECK(rowOf(structs, "n17", "structBreak") != nullptr);
    CHECK(rowOf(structs, "n18", "structSet") != nullptr);
    CHECK(rowOf(structs, "n8", "make") == nullptr);
    CHECK(rowOf(structs, "n17", "break") == nullptr);
    CHECK(rowOf(structs, "", "variable") != nullptr);
    for (const nlohmann::ordered_json& row : structs) {
        if (row["node"].get<std::string>().empty() && row["title"] == "target") {
            CHECK(row["detail"] == "variable");
        }
        if (row["node"].get<std::string>().empty() && row["title"] == "plan") {
            CHECK(row["page"] == "f1");
        }
    }
    CHECK(bp.references("struct:Target").size() == structs.size());
    CHECK(bp.references("struct:t9").empty());

    const nlohmann::ordered_json enums = bp.references("enum:t2");
    CHECK(rowOf(enums, "n9", "value") != nullptr);
    CHECK(rowOf(enums, "n10", "switch") != nullptr);
    bool field = false;
    bool input = false;
    bool variable = false;
    for (const nlohmann::ordered_json& row : enums) {
        if (row["node"].get<std::string>().empty() && row["title"] == "Target.mode") {
            field = row["detail"] == "field";
        }
        if (row["node"].get<std::string>().empty() && row["title"] == "mode" && row["page"] == "f1") {
            input = row["detail"] == "parameter";
        }
        if (row["node"].get<std::string>().empty() && row["title"] == "mode" && row["page"] == "g1") {
            variable = row["detail"] == "variable";
        }
    }
    CHECK(field);
    CHECK(input);
    CHECK(variable);
    CHECK(bp.references("enum:Mode").size() == enums.size());
}

TEST_CASE("R10: references find components and script API members")
{
    const Blueprint bp = document(refsAsset(), refsContext());
    const nlohmann::ordered_json controls = bp.references("control:holdF");
    REQUIRE(controls.size() == 2);
    CHECK(controls[0]["node"] == "n11");
    CHECK(controls[0]["detail"] == "event");
    CHECK(controls[1]["node"] == "n12");
    CHECK(controls[1]["detail"] == "call");
    CHECK(bp.references("control:tapG").empty());

    const nlohmann::ordered_json api = bp.references("api:touch.tap");
    REQUIRE(api.size() == 2);
    CHECK(api[0]["node"] == "n13");
    CHECK(api[0]["detail"] == "call");
    CHECK(api[1]["node"] == "n14");
    CHECK(api[1]["detail"] == "get");
    CHECK(bp.references("api:vision.find").empty());
}

TEST_CASE("R10: references of a control blueprint count its own control")
{
    std::shared_ptr<Context> context = refsContext();
    context->fileName = "controls/holdF.gsbp";
    context->ownControl = "holdF";
    const std::string_view own = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "holdF",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.control", "x": 40, "y": 40, "data": { "event": "onPress" } },
        { "id": "n2", "type": "call.control", "x": 240, "y": 40, "data": { "member": "press" } }
    ], "wires": [] }
  ]
})json";
    const Blueprint bp(std::make_shared<const Asset>(bp_test::parse(own)), context);
    const nlohmann::ordered_json list = bp.references("control:holdF");
    REQUIRE(list.size() == 2);
    CHECK(list[0]["node"] == "n1");
    CHECK(list[1]["node"] == "n2");
}

TEST_CASE("R10: references skip a ghost event")
{
    std::shared_ptr<Context> context = refsContext();
    context->fileName = "controls/camera.gsbp";
    context->ownControl = "camera";
    const std::string_view own = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "camera",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.control", "x": 40, "y": 40,
          "data": { "event": "onEnabled", "ghost": true } },
        { "id": "n2", "type": "event.control", "x": 40, "y": 220, "data": { "event": "onDisabled" } }
    ], "wires": [] }
  ]
})json";
    const Blueprint bp(std::make_shared<const Asset>(bp_test::parse(own)), context);
    const nlohmann::ordered_json list = bp.references("control:camera");
    REQUIRE(list.size() == 1);
    CHECK(list[0]["node"] == "n2");
}

TEST_CASE("R10: reference targets and names for the node menu")
{
    const Asset& asset = *refsAsset();
    const std::shared_ptr<Context> context = refsContext();
    const auto targets = [&asset, &context](std::string_view node) {
        const Node* found = findNode(asset, node);
        REQUIRE(found != nullptr);
        return referenceTargets(asset, *found, *context);
    };
    CHECK(only(targets("n2"), "var:v1"));
    CHECK(only(targets("n15"), "var:inCar"));
    CHECK(only(targets("n4"), "function:f1"));
    CHECK(only(targets("n5"), "event:n16"));
    CHECK(only(targets("n16"), "event:ready"));
    CHECK(only(targets("n6"), "dispatcher:d1"));
    CHECK(only(targets("n8"), "struct:t1"));
    CHECK(only(targets("n9"), "enum:t2"));
    CHECK(only(targets("n10"), "enum:t2"));
    CHECK(only(targets("n11"), "control:holdF"));
    CHECK(only(targets("n13"), "api:touch.tap"));
    CHECK(targets("n1").empty());
    CHECK(targets("n20").empty());

    CHECK(referenceName(asset, *context, "var:v1") == "aiming");
    CHECK(referenceName(asset, *context, "function:f1") == "Combo");
    CHECK(referenceName(asset, *context, "event:ready") == "ready");
    CHECK(referenceName(asset, *context, "struct:t1") == "Target");
    CHECK(referenceName(asset, *context, "enum:Mode") == "Mode");
    CHECK(referenceName(asset, *context, "control:holdF") == "Fire");
    CHECK(referenceName(asset, *context, "api:touch.tap") == "touch.tap");
    CHECK(referenceName(asset, *context, "var:inCar") == "In car");
    CHECK(referenceName(asset, *context, "var:gone") == "var:gone");
}

TEST_CASE("R10: references find the object blocks that use an API member")
{
    const std::shared_ptr<const Asset> asset = std::make_shared<const Asset>(bp_test::parse(R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [],
  "structs": [],
  "enums": [],
  "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "o1", "type": "object.call", "x": 40, "y": 40,
          "data": { "owner": "Finger", "member": "move" } },
        { "id": "o2", "type": "object.get", "x": 240, "y": 40,
          "data": { "owner": "Finger", "member": "down" } },
        { "id": "o3", "type": "object.set", "x": 440, "y": 40,
          "data": { "owner": "Component", "member": "enabled" } },
        { "id": "o4", "type": "object.bind", "x": 640, "y": 40,
          "data": { "owner": "Component", "event": "onPress" } }
    ], "wires": [] }
  ]
})json"));
    const Blueprint bp(asset, refsContext());
    const nlohmann::ordered_json call = bp.references("api:Finger.move");
    REQUIRE(call.size() == 1);
    CHECK(call[0]["node"] == "o1");
    CHECK(call[0]["detail"] == "call");
    CHECK_FALSE(call[0]["title"].get<std::string>().empty());

    const nlohmann::ordered_json read = bp.references("api:Finger.down");
    REQUIRE(read.size() == 1);
    CHECK(read[0]["node"] == "o2");
    CHECK(read[0]["detail"] == "get");

    const nlohmann::ordered_json write = bp.references("api:Component.enabled");
    REQUIRE(write.size() == 1);
    CHECK(write[0]["node"] == "o3");
    CHECK(write[0]["detail"] == "set");

    const nlohmann::ordered_json bound = bp.references("api:Component.onPress");
    REQUIRE(bound.size() == 1);
    CHECK(bound[0]["node"] == "o4");
    CHECK(bound[0]["detail"] == "bind");

    CHECK(bp.references("api:Finger.up").empty());
    CHECK(bp.references("api:Finger.move").size() == 1);

    const std::shared_ptr<Context> context = refsContext();
    const Node* move = findNode(*asset, "o1");
    REQUIRE(move != nullptr);
    CHECK(only(referenceTargets(*asset, *move, *context), "api:Finger.move"));
    const Node* press = findNode(*asset, "o4");
    REQUIRE(press != nullptr);
    CHECK(only(referenceTargets(*asset, *press, *context), "api:Component.onPress"));
}

TEST_CASE("R10: references in a folder search every blueprint of a profile")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "gs_bp_reference_tests";
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder / "controls");
    writeFile(folder / "logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 40, "data": { "member": "touch.tap" } }
    ], "wires": [] }
  ]
})json");
    writeFile(folder / "controls" / "fire.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "fire",
  "graphs": [
    { "id": "g2", "kind": "event", "name": "", "nodes": [
        { "id": "n2", "type": "call.api", "x": 40, "y": 40, "data": { "member": "touch.tap" } },
        { "id": "n3", "type": "call.api", "x": 240, "y": 40, "data": { "member": "vision.find" } }
    ], "wires": [] }
  ]
})json");
    writeFile(folder / "library.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "library",
  "graphs": [
    { "id": "g3", "kind": "function", "name": "Tap", "public": true,
      "nodes": [
          { "id": "n4", "type": "function.entry", "x": 40, "y": 40 },
          { "id": "n5", "type": "call.api", "x": 240, "y": 40, "data": { "member": "touch.tap" } }
      ], "wires": [] }
  ]
})json");
    writeFile(folder / "library.ts", "export function noop() {}\n");
    writeFile(folder / "task.gsbp", "{");

    const nlohmann::ordered_json list =
        referencesInFolder(folder, "logic.gsbp", "api:touch.tap", bp_test::api(), &bp_test::labels());
    REQUIRE(list.size() == 3);
    CHECK(list[0]["file"] == "controls/fire.gsbp");
    CHECK(list[0]["node"] == "n2");
    CHECK(list[0]["page"] == "g2");
    CHECK(list[1]["file"] == "library.gsbp");
    CHECK(list[1]["node"] == "n5");
    CHECK(list[2]["file"] == "logic.gsbp");
    CHECK(list[2]["node"] == "n1");

    CHECK(referencesInFolder(folder, "", "api:vision.find", bp_test::api(), &bp_test::labels()).size() == 1);
    CHECK(referencesInFolder(folder, "", "api:touch.tap", bp_test::api(), nullptr).size() == 3);
    CHECK(referencesInFolder(folder, "", "api:nope", bp_test::api(), &bp_test::labels()).empty());
    CHECK(referencesInFolder(folder, "", "", bp_test::api(), &bp_test::labels()).empty());
    CHECK(referencesInFolder(folder / "missing", "", "api:touch.tap", bp_test::api(), &bp_test::labels()).empty());
    std::filesystem::remove_all(folder, ignored);
}

TEST_CASE("R10: references in a folder keep file-local kinds in their own file")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "gs_bp_reference_local_tests";
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder / "controls");
    writeFile(folder / "library.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "library",
  "graphs": [
    { "id": "f1", "kind": "function", "name": "Tap", "public": true,
      "nodes": [ { "id": "n1", "type": "function.entry", "x": 40, "y": 40 } ], "wires": [] }
  ]
})json");
    writeFile(folder / "logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n3", "type": "call.library", "x": 240, "y": 40,
          "data": { "file": "library.gsbp", "name": "Tap" } }
    ], "wires": [] },
    { "id": "f1", "kind": "function", "name": "Other", "nodes": [
        { "id": "n7", "type": "function.entry", "x": 40, "y": 40 },
        { "id": "n6", "type": "call.function", "x": 240, "y": 40, "data": { "function": "f1" } }
    ], "wires": [] }
  ]
})json");
    writeFile(folder / "controls" / "fire.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "fire",
  "graphs": [
    { "id": "g2", "kind": "event", "name": "", "nodes": [
        { "id": "n4", "type": "call.blueprint", "x": 40, "y": 40,
          "data": { "file": "library.gsbp", "name": "Tap" } },
        { "id": "n5", "type": "call.function", "x": 240, "y": 40, "data": { "function": "f1" } }
    ], "wires": [] }
  ]
})json");

    const nlohmann::ordered_json local =
        referencesInFolder(folder, "logic.gsbp", "function:f1", bp_test::api(), &bp_test::labels());
    REQUIRE(local.size() == 1);
    CHECK(local[0]["file"] == "logic.gsbp");
    CHECK(local[0]["node"] == "n6");

    const nlohmann::ordered_json library =
        referencesInFolder(folder, "library.gsbp", "function:f1", bp_test::api(), &bp_test::labels());
    REQUIRE(library.size() == 2);
    CHECK(library[0]["file"] == "controls/fire.gsbp");
    CHECK(library[0]["node"] == "n4");
    CHECK(library[0]["detail"] == "call");
    CHECK(library[1]["file"] == "logic.gsbp");
    CHECK(library[1]["node"] == "n3");
    for (const nlohmann::ordered_json& row : library) {
        CHECK(row["node"] != "n5");
        CHECK(row["node"] != "n6");
    }

    std::filesystem::remove_all(folder, ignored);
}

TEST_CASE("R10: references in a folder read the open text of a blueprint that is not saved")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "gs_bp_reference_open_tests";
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder);
    writeFile(folder / "logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [], "wires": [] } ]
})json");

    CHECK(referencesInFolder(folder, "logic.gsbp", "api:touch.tap", bp_test::api(), &bp_test::labels()).empty());

    OpenTexts open;
    open.emplace("logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 40, "data": { "member": "touch.tap" } }
    ], "wires": [] }
  ]
})json");
    const nlohmann::ordered_json edited =
        referencesInFolder(folder, "logic.gsbp", "api:touch.tap", bp_test::api(), &bp_test::labels(), open);
    REQUIRE(edited.size() == 1);
    CHECK(edited[0]["file"] == "logic.gsbp");
    CHECK(edited[0]["node"] == "n1");

    open.emplace("controls/fresh.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "fresh",
  "graphs": [
    { "id": "g2", "kind": "event", "name": "", "nodes": [
        { "id": "n2", "type": "call.api", "x": 40, "y": 40, "data": { "member": "touch.tap" } }
    ], "wires": [] }
  ]
})json");
    const nlohmann::ordered_json both =
        referencesInFolder(folder, "", "api:touch.tap", bp_test::api(), &bp_test::labels(), open);
    REQUIRE(both.size() == 2);
    CHECK(both[0]["file"] == "logic.gsbp");
    CHECK(both[1]["file"] == "controls/fresh.gsbp");
    CHECK(both[1]["node"] == "n2");

    std::filesystem::remove_all(folder, ignored);
}

TEST_CASE("R10: references find a create event block by the function or custom event it makes callable")
{
    const std::shared_ptr<const Asset> asset = std::make_shared<const Asset>(bp_test::parse(R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [],
  "structs": [],
  "enums": [],
  "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "",
      "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 40 },
        { "id": "n2", "type": "event.custom", "x": 40, "y": 140, "data": { "name": "ready", "params": [] } },
        { "id": "n3", "type": "delegate.create", "x": 240, "y": 40, "data": { "target": "function:f1" } },
        { "id": "n4", "type": "delegate.create", "x": 240, "y": 140, "data": { "target": "event:n2" } },
        { "id": "n5", "type": "delegate.create", "x": 240, "y": 240, "data": { "target": "event:ready" } },
        { "id": "n6", "type": "delegate.create", "x": 240, "y": 340,
          "data": { "target": "library:library.ts:burst" } },
        { "id": "n7", "type": "call.function", "x": 440, "y": 40, "data": { "function": "f1" } }
      ],
      "wires": [] },
    { "id": "f1", "kind": "function", "name": "Combo", "public": true,
      "inputs": [], "outputs": [], "locals": [],
      "nodes": [ { "id": "n20", "type": "function.entry", "x": 40, "y": 40 } ],
      "wires": [] }
  ]
})json"));
    const Blueprint bp = document(asset, refsContext());

    const nlohmann::ordered_json functions = bp.references("function:f1");
    REQUIRE(functions.size() == 2);
    CHECK(rowOf(functions, "n7", "call") != nullptr);
    CHECK(rowOf(functions, "n3", "create") != nullptr);

    const nlohmann::ordered_json events = bp.references("event:ready");
    REQUIRE(events.size() == 2);
    CHECK(rowOf(events, "n4", "create") != nullptr);
    CHECK(rowOf(events, "n5", "create") != nullptr);
    CHECK(bp.references("event:n2").size() == events.size());
    CHECK(bp.references("library:library.ts:burst").empty());

    const Node* byFunction = findNode(*asset, "n3");
    REQUIRE(byFunction != nullptr);
    const std::vector<std::string> functionTargets = referenceTargets(*asset, *byFunction, *refsContext());
    REQUIRE(functionTargets.size() == 1);
    CHECK(functionTargets.front() == "function:f1");

    const Node* byEvent = findNode(*asset, "n5");
    REQUIRE(byEvent != nullptr);
    const std::vector<std::string> eventTargets = referenceTargets(*asset, *byEvent, *refsContext());
    REQUIRE(eventTargets.size() == 1);
    CHECK(eventTargets.front() == "event:ready");

    const Node* byLibrary = findNode(*asset, "n6");
    REQUIRE(byLibrary != nullptr);
    CHECK(referenceTargets(*asset, *byLibrary, *refsContext()).empty());
}
