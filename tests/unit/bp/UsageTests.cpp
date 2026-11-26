#include "Fixture.h"

#include <gs/bp/References.h>
#include <gs/bp/Usage.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace gs::bp;

namespace {

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << text;
}

std::string_view profileJson()
{
    return R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 40 },
        { "id": "n2", "type": "call.api", "x": 240, "y": 40, "data": { "member": "vision.find" },
          "values": { "image": "pickup" } }
    ], "wires": [] }
  ]
})json";
}

std::string_view controlJson()
{
    return R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "control",
  "control": "holdF",
  "graphs": [
    { "id": "g2", "kind": "event", "name": "", "nodes": [
        { "id": "n3", "type": "call.api", "x": 40, "y": 40, "data": { "member": "vision.find" },
          "values": { "image": "pickup" } },
        { "id": "n4", "type": "call.library", "x": 240, "y": 40,
          "data": { "file": "library.ts", "name": "aimAssist" } }
    ], "wires": [] }
  ]
})json";
}

}

TEST_CASE("R12: the usage index counts a code function in the blueprints that call it")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.library", "x": 40, "y": 40,
          "data": { "file": "library.ts", "name": "aimAssist" } }
    ], "wires": [] }
  ]
})json");
    writeFile(folder / "controls" / "fire.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "control",
  "control": "fire",
  "graphs": [
    { "id": "g2", "kind": "event", "name": "", "nodes": [
        { "id": "n2", "type": "call.library", "x": 40, "y": 40,
          "data": { "file": "library.ts", "name": "aimAssist" } }
    ], "wires": [] }
  ]
})json");
    writeFile(folder / "library.ts",
              "export function aimAssist(target: Point, strength: number) {}\n"
              "export function other() {}\n");

    UsageIndex index(bp_test::api(), &bp_test::labels());
    const UsageScan scan = index.scan(folder, {});
    REQUIRE(scan.opened);
    CHECK(scan.files == 3);

    const UsageAnswer answer = index.usesOf(codeUseKey("library.ts", "aimAssist"));
    CHECK(answer.files == 2);
    REQUIRE(answer.places.size() == 2);
    bool inLogic = false;
    bool inFire = false;
    for (const UsagePlace& place : answer.places) {
        if (place.file == "logic.gsbp") {
            inLogic = place.node == "n1" && place.page == "g1";
        } else if (place.file == "controls/fire.gsbp") {
            inFire = place.node == "n2" && place.page == "g2";
        }
    }
    CHECK(inLogic);
    CHECK(inFire);

    CHECK(index.usesOf(codeUseKey("library.ts", "other")).places.empty());

    const std::vector<CodeExport> exports = index.exportsOf("library.ts");
    REQUIRE(exports.size() == 2);
    CHECK(exports[0].name == "aimAssist");
    CHECK_FALSE(exports[0].dispatcher);
}

TEST_CASE("R12: the usage index counts a resource in the blocks that name it")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "res" / "resources.json", R"json({
  "format": "gamescrcpy.resources",
  "version": 1,
  "templates": [ { "name": "pickup", "file": "pickup.png" } ],
  "regions": [ { "name": "bag", "x": 0, "y": 0, "width": 1, "height": 1 } ]
})json");
    writeFile(folder / "logic.gsbp", profileJson());
    writeFile(folder / "controls" / "fire.gsbp", controlJson());

    UsageIndex index(bp_test::api(), &bp_test::labels());
    REQUIRE(index.scan(folder, {}).opened);
    CHECK(index.resources().has(kResourceTemplate, "pickup"));
    CHECK_FALSE(index.resources().has(kResourceRegion, "nope"));

    const UsageAnswer answer = index.usesOf(resourceUseKey(kResourceTemplate, "pickup"));
    CHECK(answer.files == 2);
    REQUIRE(answer.places.size() == 2);
    for (const UsagePlace& place : answer.places) {
        CHECK_FALSE(place.title.empty());
    }
    CHECK(answer.places[0].page != answer.places[1].page);
}

TEST_CASE("R12: the usage index counts a structure in variables, fields and pins of a file")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "variables": [ { "id": "v1", "name": "target", "type": "struct:t1" } ],
  "structs": [
    { "id": "t1", "name": "Target", "fields": [
        { "id": "p1", "name": "where", "type": "point" }
    ] }
  ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "struct.make", "x": 40, "y": 40, "data": { "struct": "t1" } }
    ], "wires": [] },
    { "id": "f1", "kind": "function", "name": "Aim", "public": true,
      "inputs": [ { "id": "p2", "name": "shape", "type": "struct:t1" } ],
      "nodes": [], "wires": [] }
  ]
})json");

    UsageIndex index(bp_test::api(), &bp_test::labels());
    REQUIRE(index.scan(folder, {}).opened);

    const UsageAnswer answer = index.usesOf(structUseKey("logic.gsbp", "t1"));
    CHECK(answer.files == 1);
    CHECK(answer.places.size() >= 3);
    bool variable = false;
    bool parameter = false;
    bool node = false;
    for (const UsagePlace& place : answer.places) {
        variable = variable || place.title == "target";
        parameter = parameter || place.title == "shape";
        node = node || place.node == "n1";
    }
    CHECK(variable);
    CHECK(parameter);
    CHECK(node);
    CHECK(index.usesOf(structUseKey("logic.gsbp", "t9")).places.empty());
}

TEST_CASE("R12: the usage index rebuilds only the files whose text changed")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "library.ts", "export function aimAssist() {}\n");
    writeFile(folder / "logic.gsbp", profileJson());
    writeFile(folder / "controls" / "fire.gsbp", controlJson());

    UsageIndex index(bp_test::api(), &bp_test::labels());
    const UsageScan first = index.scan(folder, {});
    REQUIRE(first.opened);
    CHECK(first.rebuilt == 3);

    const UsageScan second = index.scan(folder, {});
    CHECK(second.rebuilt == 0);
    CHECK(second.removed == 0);
    CHECK(index.usesOf(codeUseKey("library.ts", "aimAssist")).places.size() == 1);

    writeFile(folder / "controls" / "fire.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "control",
  "control": "fire",
  "graphs": [ { "id": "g2", "kind": "event", "name": "", "nodes": [], "wires": [] } ]
})json");
    const UsageScan third = index.scan(folder, {});
    CHECK(third.rebuilt == 1);
    CHECK(index.usesOf(codeUseKey("library.ts", "aimAssist")).places.empty());

    std::filesystem::remove(folder / "controls" / "fire.gsbp");
    const UsageScan fourth = index.scan(folder, {});
    CHECK(fourth.removed == 1);
}

TEST_CASE("R12: the usage index reads a blueprint that is open but not saved")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "library.ts", "export function aimAssist() {}\n");
    writeFile(folder / "logic.gsbp", profileJson());

    OpenTexts open;
    open.emplace("logic.gsbp", std::string(R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n9", "type": "call.library", "x": 40, "y": 40,
          "data": { "file": "library.ts", "name": "aimAssist" } }
    ], "wires": [] }
  ]
})json"));

    UsageIndex index(bp_test::api(), &bp_test::labels());
    REQUIRE(index.scan(folder, open).opened);
    const UsageAnswer answer = index.usesOf(codeUseKey("library.ts", "aimAssist"));
    REQUIRE(answer.places.size() == 1);
    CHECK(answer.places[0].node == "n9");
}

TEST_CASE("R12: one resource can be used by two blocks of the same page and each block is listed once")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "res" / "resources.json", R"json({
  "format": "gamescrcpy.resources",
  "version": 1,
  "regions": [ { "name": "bag", "x": 0, "y": 0, "width": 1, "height": 1 } ]
})json");
    writeFile(folder / "logic.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 40, "data": { "member": "vision.capture" },
          "values": { "region": "bag" } },
        { "id": "n2", "type": "call.api", "x": 240, "y": 40, "data": { "member": "vision.capture" },
          "values": { "region": "bag" } }
    ], "wires": [] }
  ]
})json");

    UsageIndex index(bp_test::api(), &bp_test::labels());
    REQUIRE(index.scan(folder, {}).opened);
    const UsageAnswer answer = index.usesOf(resourceUseKey(kResourceRegion, "bag"));
    CHECK(answer.files == 1);
    CHECK(answer.places.size() == 2);
}

TEST_CASE("R12: a code export list reads its names, and a resource name of another kind is not counted")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "res" / "resources.json", R"json({
  "format": "gamescrcpy.resources",
  "version": 1,
  "points": [ { "name": "door", "x": 0.5, "y": 0.5 } ]
})json");
    writeFile(folder / "logic.gsbp", profileJson());
    writeFile(folder / "controls" / "fire.gsbp", controlJson());

    UsageIndex index(bp_test::api(), &bp_test::labels());
    REQUIRE(index.scan(folder, {}).opened);
    CHECK(index.usesOf(resourceUseKey(kResourcePoint, "door")).places.empty());
    CHECK(index.usesOf(resourceUseKey(kResourceTemplate, "door")).places.empty());
}

TEST_CASE("R12: a component blueprint is listed under the component it derives from")
{
    const bp_test::Scratch temp;
    const std::filesystem::path& folder = temp.path();
    writeFile(folder / "components" / "hold.gsbp", R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "component",
  "component": { "name": "Hold toggle", "base": "component:mine/base" },
  "graphs": []
})json");

    UsageIndex index(bp_test::api(), &bp_test::labels());
    REQUIRE(index.scan(folder, {}).opened);
    const UsageAnswer answer = index.usesOf(componentUseKey("mine/base"));
    REQUIRE(answer.places.size() == 1);
    CHECK(answer.places[0].file == "components/hold.gsbp");
    CHECK(answer.places[0].title == "Hold toggle");
    CHECK(index.usesOf(componentUseKey("mine/other")).places.empty());
}

TEST_CASE("R12: code exports of a file leave out functions inside other functions")
{
    const std::vector<CodeExport> exports = codeExportsOf(R"ts(
export function outer() {
    function inner() {}
}
export async function later() {}
export const fired = createDispatcher<[number]>();
const hidden = () => {};
)ts");
    REQUIRE(exports.size() == 3);
    CHECK(exports[0].name == "outer");
    CHECK(exports[0].line == 2);
    CHECK_FALSE(exports[0].dispatcher);
    CHECK(exports[1].name == "later");
    CHECK(exports[2].name == "fired");
    CHECK(exports[2].dispatcher);
}