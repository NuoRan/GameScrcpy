#include "Fixture.h"

#include <gs/bp/Folder.h>
#include <gs/bp/Migrate.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string oldProfileJson()
{
    return R"({
  "format": "gamescrcpy.profile",
  "version": 3,
  "meta": { "name": "Old" },
  "controls": [
    { "id": "fire", "name": "开火", "type": "hold", "inputs": { "press": "F" } },
    { "id": "jump", "name": "Jump", "type": "tap", "inputs": { "press": "Space" } },
    { "id": "idle", "name": "Idle", "type": "tap", "inputs": { "press": "I" } }
  ],
  "vars": [ { "id": "aiming", "name": "aiming", "initial": false } ]
})";
}

std::string oldLogicJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [
    { "id": "v1", "name": "count", "type": "int", "default": 0 },
    { "id": "v2", "name": "label", "type": "text", "default": "" }
  ],
  "graphs": [
    { "id": "g1", "kind": "event", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "var.set", "x": 300, "y": 60, "data": { "variable": "v1" },
          "values": { "value": 1 }, "comment": "" }
      ], "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ], "comments": [] },
    { "id": "pf", "kind": "event", "name": "页：F", "nodes": [
        { "id": "n3", "type": "event.control", "x": 40, "y": 60, "data": { "control": "fire", "event": "onPress" },
          "values": {}, "comment": "" },
        { "id": "n4", "type": "default.action", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] } ], "comments": [] },
    { "id": "ps", "kind": "event", "name": "页：Space", "nodes": [
        { "id": "n5", "type": "event.control", "x": 40, "y": 60, "data": { "control": "jump", "event": "onPress" },
          "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "reload", "public": true, "nodes": [
        { "id": "n6", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})";
}

}

TEST_CASE("R11: a profile with an old logic file is migrated once, into one file per component")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());

    const gs::bp::MigrationState before = gs::bp::migrationState(folder);
    CHECK(before.needed);
    CHECK_FALSE(before.done);

    const gs::bp::MigrationState after = gs::bp::migrateProfile(folder);
    INFO(after.problem);
    CHECK(after.problem.empty());
    CHECK(after.done);
    CHECK_FALSE(after.needed);
    CHECK_FALSE(after.backup.empty());
    CHECK_FALSE(std::filesystem::exists(folder / "logic.gsbp"));

    const std::filesystem::path backup = folder.parent_path() / after.backup;
    REQUIRE(std::filesystem::is_directory(backup));
    CHECK(readFile(backup / "logic.gsbp") == oldLogicJson());
    CHECK(readFile(backup / "profile.json") == oldProfileJson());

    const gs::bp::ReadResult start = gs::bp::readAsset(readFile(folder / "全局" / "方案启动.gsbp"));
    REQUIRE(start.asset.has_value());
    CHECK(start.asset->kind == gs::bp::AssetKind::Profile);
    CHECK(start.asset->scope == gs::bp::Scope::Global);
    REQUIRE(start.asset->graphs.size() == 1);
    const gs::bp::Graph& startPage = start.asset->graphs.front();
    REQUIRE(startPage.nodes.size() == 2);
    CHECK(startPage.nodes[0].type == "event.load");
    CHECK(startPage.nodes[1].type == "var.set");

    const gs::bp::ReadResult variables = gs::bp::readAsset(readFile(folder / "全局" / "共享变量.gsbp"));
    REQUIRE(variables.asset.has_value());
    CHECK(variables.asset->kind == gs::bp::AssetKind::Library);
    CHECK(variables.asset->scope == gs::bp::Scope::Global);
    REQUIRE(variables.asset->variables.size() == 2);
    CHECK(variables.asset->variables[0].name == "count");
    CHECK(variables.asset->variables[0].isPublic);

    const gs::bp::ReadResult fire = gs::bp::readAsset(readFile(folder / "按键" / "F 开火.gsbp"));
    REQUIRE(fire.asset.has_value());
    CHECK(fire.asset->kind == gs::bp::AssetKind::Control);
    CHECK(fire.asset->control == "fire");
    REQUIRE(fire.asset->graphs.size() == 1);
    REQUIRE(fire.asset->graphs.front().nodes.size() == 2);
    CHECK(fire.asset->graphs.front().nodes[0].type == "event.control");
    CHECK(fire.asset->graphs.front().nodes[1].type == "default.action");

    const gs::bp::ReadResult jump = gs::bp::readAsset(readFile(folder / "按键" / "Space Jump.gsbp"));
    REQUIRE(jump.asset.has_value());
    CHECK(jump.asset->control == "jump");
    REQUIRE(jump.asset->graphs.front().nodes.size() == 1);
    CHECK(jump.asset->graphs.front().nodes[0].type == "event.control");

    const gs::bp::ReadResult library = gs::bp::readAsset(readFile(folder / "函数库" / "reload.gsbp"));
    REQUIRE(library.asset.has_value());
    CHECK(library.asset->kind == gs::bp::AssetKind::Library);
    CHECK_FALSE(library.asset->graphs.empty());

    CHECK_FALSE(std::filesystem::exists(folder / "按键" / "I Idle.gsbp"));
}

TEST_CASE("R11: migrating an old profile can be undone from its backup")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    writeFile(folder / "controls" / "fire.gsbp",
              R"({"format":"gamescrcpy.blueprint","version":1,"kind":"control","control":"fire","graphs":[]})");
    const gs::bp::MigrationState migrated = gs::bp::migrateProfile(folder);
    INFO(migrated.problem);
    REQUIRE(migrated.problem.empty());
    REQUIRE(migrated.done);
    CHECK_FALSE(std::filesystem::exists(folder / "controls" / "fire.gsbp"));

    std::string problem;
    REQUIRE(gs::bp::restoreMigration(folder, problem));
    CHECK(problem.empty());
    CHECK_FALSE(std::filesystem::exists(folder / "全局"));
    CHECK_FALSE(std::filesystem::exists(folder / "按键"));
    CHECK_FALSE(std::filesystem::exists(folder / "函数库"));
    CHECK_FALSE(std::filesystem::exists(folder / "logic.migrated.json"));
    CHECK(readFile(folder / "logic.gsbp") == oldLogicJson());
    CHECK(readFile(folder / "controls" / "fire.gsbp").find("\"control\":\"fire\"") != std::string::npos);
}

TEST_CASE("R11: a second migration does nothing, and a broken old file is left where it is")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    REQUIRE(gs::bp::migrateProfile(folder).done);
    const gs::bp::MigrationState again = gs::bp::migrateProfile(folder);
    CHECK(again.done);
    CHECK_FALSE(again.needed);

    const std::filesystem::path broken = scratch.path() / "broken";
    writeFile(broken / "profile.json", oldProfileJson());
    writeFile(broken / "logic.gsbp", "{ not a blueprint");
    const gs::bp::MigrationState refused = gs::bp::migrateProfile(broken);
    CHECK_FALSE(refused.done);
    CHECK_FALSE(refused.problem.empty());
    CHECK(readFile(broken / "logic.gsbp") == "{ not a blueprint");
    CHECK_FALSE(std::filesystem::exists(broken / "全局"));

    const std::filesystem::path idle = scratch.path() / "fresh";
    writeFile(idle / "profile.json", oldProfileJson());
    const gs::bp::MigrationState nothing = gs::bp::migrationState(idle);
    CHECK_FALSE(nothing.needed);
    CHECK_FALSE(nothing.done);
}