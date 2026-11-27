#include "Fixture.h"

#include <gs/bp/Compile.h>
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

std::filesystem::path under(const std::filesystem::path& folder, std::string_view file)
{
    return folder / bp_test::utf8Path(file);
}

std::string oldProfileJson()
{
    return R"({
  "format": "gamescrcpy.profile",
  "version": 3,
  "meta": { "name": "Old" },
  "controls": [
    { "id": "fire", "name": "开火", "type": "hold", "inputs": { "press": "KeyF" } },
    { "id": "jump", "name": "Jump", "type": "tap", "inputs": { "press": "Space" } },
    { "id": "idle", "name": "Idle", "type": "tap", "inputs": { "press": "KeyI" } }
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
        { "id": "n4", "type": "default.action", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n7", "type": "var.set", "x": 560, "y": 60, "data": { "variable": "v1" },
          "values": { "value": 2 }, "comment": "" },
        { "id": "n8", "type": "call.function", "x": 820, "y": 60, "data": { "function": "f1" },
          "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] },
                    { "from": [ "n4", "then" ], "to": [ "n7", "exec" ] },
                    { "from": [ "n7", "then" ], "to": [ "n8", "exec" ] } ], "comments": [] },
    { "id": "ps", "kind": "event", "name": "页：Space", "nodes": [
        { "id": "n5", "type": "event.key", "x": 40, "y": 60, "data": { "key": "Space", "trigger": "onPress" },
          "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "reload", "nodes": [
        { "id": "n6", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})";
}

std::string logicWith(std::string_view graphs, std::string_view extra = {})
{
    return std::string(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile",)") + std::string(extra)
         + R"("graphs":[)" + std::string(graphs) + "]}";
}

std::vector<std::string> backupsBeside(const std::filesystem::path& folder)
{
    std::vector<std::string> found;
    for (const auto& entry : std::filesystem::directory_iterator(folder.parent_path())) {
        const std::u8string name = entry.path().filename().u8string();
        if (name.starts_with(u8".")) {
            found.emplace_back(name.begin(), name.end());
        }
    }
    return found;
}

void compiles(const std::filesystem::path& folder, const std::string& file)
{
    INFO(file);
    const gs::bp::ReadResult read = gs::bp::readAsset(readFile(under(folder, file)));
    REQUIRE(read.asset.has_value());
    const std::shared_ptr<gs::bp::Context> context = gs::bp::readContext(folder, file, bp_test::api(), nullptr);
    REQUIRE(context != nullptr);
    const gs::bp::CompileResult result = gs::bp::compile(*read.asset, *context, gs::bp::CompileOptions{.module = file});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    CHECK(result.ok);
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
    CHECK_FALSE(after.partial);
    REQUIRE(after.backup.starts_with("."));
    CHECK(backupsBeside(folder) == std::vector<std::string>{after.backup});
    CHECK_FALSE(std::filesystem::exists(folder / "logic.gsbp"));
    CHECK(after.removed == std::vector<std::string>{"logic.gsbp"});

    const std::filesystem::path backup = folder.parent_path() / after.backup;
    CHECK(readFile(backup / "logic.gsbp") == oldLogicJson());
    CHECK(readFile(backup / "profile.json") == oldProfileJson());

    const gs::bp::ReadResult start = gs::bp::readAsset(readFile(under(folder, "全局/方案启动.gsbp")));
    REQUIRE(start.asset.has_value());
    CHECK(start.asset->kind == gs::bp::AssetKind::Profile);
    CHECK(start.asset->scope == gs::bp::Scope::Global);
    REQUIRE(start.asset->variables.size() == 2);
    CHECK(start.asset->variables[0].name == "count");
    CHECK(start.asset->variables[0].isPublic);
    REQUIRE(start.asset->graphs.size() == 2);
    CHECK(start.asset->graphs[0].id == "g1");
    CHECK(start.asset->graphs[0].nodes[1].data["variable"] == "v1");
    CHECK(start.asset->graphs[1].id == "f1");
    CHECK(start.asset->graphs[1].isPublic);

    const gs::bp::ReadResult fire = gs::bp::readAsset(readFile(under(folder, "按键/F 开火.gsbp")));
    REQUIRE(fire.asset.has_value());
    CHECK(fire.asset->kind == gs::bp::AssetKind::Control);
    CHECK(fire.asset->control == "fire");
    CHECK(fire.asset->scope == gs::bp::Scope::Local);
    REQUIRE(fire.asset->graphs.size() == 1);
    const gs::bp::Graph& firePage = fire.asset->graphs.front();
    CHECK(firePage.name == "页：F");
    REQUIRE(firePage.nodes.size() == 4);
    CHECK(firePage.nodes[1].type == "default.action");
    CHECK_FALSE(firePage.nodes[2].data.contains("variable"));
    CHECK(firePage.nodes[2].data["blueprintVar"] == "全局/方案启动.gsbp|v1");
    CHECK(firePage.nodes[3].type == "call.blueprint");
    CHECK(firePage.nodes[3].data["file"] == "全局/方案启动.gsbp");
    CHECK(firePage.nodes[3].data["name"] == "reload");

    const gs::bp::ReadResult jump = gs::bp::readAsset(readFile(under(folder, "按键/Space Jump.gsbp")));
    REQUIRE(jump.asset.has_value());
    CHECK(jump.asset->control == "jump");
    REQUIRE(jump.asset->graphs.size() == 1);
    CHECK(jump.asset->graphs.front().nodes[0].type == "event.key");

    CHECK_FALSE(std::filesystem::exists(under(folder, "按键/I Idle.gsbp")));
    CHECK_FALSE(std::filesystem::exists(under(folder, "函数库")));
    CHECK(after.written.size() == 3);
    for (const std::string& file : after.written) {
        compiles(folder, file);
    }
}

TEST_CASE("R12: an old profile offers the migration before it runs, and the offer lists the files it would write")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());

    const gs::bp::MigrationOfferView offer = gs::bp::migrationPlan(folder);
    CHECK(offer.needed);
    CHECK(offer.problem.empty());
    CHECK(offer.removed == std::vector<std::string>{"logic.gsbp"});
    REQUIRE(offer.written.size() == 3);
    CHECK(std::ranges::find(offer.written, "全局/方案启动.gsbp") != offer.written.end());
    CHECK(std::ranges::find(offer.written, "按键/F 开火.gsbp") != offer.written.end());
    CHECK(std::ranges::find(offer.written, "按键/Space Jump.gsbp") != offer.written.end());
    CHECK(std::filesystem::exists(folder / "logic.gsbp"));
    CHECK_FALSE(std::filesystem::exists(under(folder, "全局/方案启动.gsbp")));

    const gs::bp::MigrationState after = gs::bp::migrateProfile(folder);
    INFO(after.problem);
    REQUIRE(after.done);
    CHECK(after.written == offer.written);
    CHECK_FALSE(gs::bp::migrationPlan(folder).needed);
    for (const std::string& file : offer.written) {
        CHECK(std::filesystem::exists(under(folder, file)));
    }

    bp_test::Scratch idle;
    const std::filesystem::path plain = idle.path() / "new";
    writeFile(plain / "profile.json", oldProfileJson());
    writeFile(under(plain, "全局/方案启动.gsbp"), R"({"format":"gamescrcpy.blueprint","version":2,"kind":"profile","scope":"global","graphs":[]})");
    const gs::bp::MigrationOfferView none = gs::bp::migrationPlan(plain);
    CHECK_FALSE(none.needed);
    CHECK(none.written.empty());
}

TEST_CASE("R11: undoing a migration puts back only what it moved, and keeps later keymap changes")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    const std::string ownFire =
        R"({"format":"gamescrcpy.blueprint","version":1,"kind":"control","control":"fire","graphs":[]})";
    writeFile(folder / "controls" / "fire.gsbp", ownFire);
    writeFile(folder / "controls" / "fire.ts", "export {};\n");
    const std::string earlier =
        R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"idle","graphs":[]})";
    writeFile(under(folder, "按键/Other.gsbp"), earlier);

    const gs::bp::MigrationState migrated = gs::bp::migrateProfile(folder);
    INFO(migrated.problem);
    REQUIRE(migrated.done);
    CHECK_FALSE(std::filesystem::exists(folder / "controls" / "fire.gsbp"));
    CHECK(readFile(folder / "controls" / "fire.ts") == "export {};\n");
    CHECK(readFile(under(folder, "按键/Other.gsbp")) == earlier);
    const gs::bp::ReadResult own = gs::bp::readAsset(readFile(under(folder, "按键/F 开火.gsbp")));
    REQUIRE(own.asset.has_value());
    CHECK(own.asset->control == "fire");
    CHECK(own.asset->graphs.empty());
    const gs::bp::ReadResult pages = gs::bp::readAsset(readFile(under(folder, "按键/F 开火 2.gsbp")));
    REQUIRE(pages.asset.has_value());
    CHECK(pages.asset->control == "fire");
    REQUIRE(pages.asset->graphs.size() == 1);
    CHECK(pages.asset->graphs.front().id == "pf");
    CHECK(migrated.skipped.size() == 1);

    const std::string changed = oldProfileJson() + "\n";
    writeFile(folder / "profile.json", changed);
    std::string problem;
    REQUIRE(gs::bp::restoreMigration(folder, problem));
    CHECK(problem.empty());
    CHECK(readFile(folder / "profile.json") == changed);
    CHECK(readFile(folder / "logic.gsbp") == oldLogicJson());
    CHECK(readFile(folder / "controls" / "fire.gsbp") == ownFire);
    CHECK(readFile(folder / "controls" / "fire.ts") == "export {};\n");
    CHECK_FALSE(std::filesystem::exists(under(folder, "按键/F 开火.gsbp")));
    CHECK_FALSE(std::filesystem::exists(under(folder, "按键/F 开火 2.gsbp")));
    CHECK_FALSE(std::filesystem::exists(under(folder, "按键/Space Jump.gsbp")));
    CHECK(readFile(under(folder, "按键/Other.gsbp")) == earlier);
    CHECK_FALSE(std::filesystem::exists(under(folder, "全局")));
    CHECK_FALSE(std::filesystem::exists(folder / "logic.migrated.json"));
    CHECK(gs::bp::migrationState(folder).needed);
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
    CHECK(backupsBeside(folder).size() == 1);

    const std::filesystem::path broken = scratch.path() / "broken";
    writeFile(broken / "profile.json", oldProfileJson());
    writeFile(broken / "logic.gsbp", "{ not a blueprint");
    const gs::bp::MigrationState refused = gs::bp::migrateProfile(broken);
    CHECK_FALSE(refused.done);
    CHECK_FALSE(refused.problem.empty());
    CHECK(readFile(broken / "logic.gsbp") == "{ not a blueprint");
    CHECK_FALSE(std::filesystem::exists(under(broken, "全局")));

    const std::filesystem::path idle = scratch.path() / "fresh";
    writeFile(idle / "profile.json", oldProfileJson());
    const gs::bp::MigrationState nothing = gs::bp::migrationState(idle);
    CHECK_FALSE(nothing.needed);
    CHECK_FALSE(nothing.done);
}

TEST_CASE("R11: a migration that would stop some logic from working moves nothing")
{
    bp_test::Scratch scratch;
    const auto untouched = [&scratch](std::string_view name, const std::string& logic,
                                      const std::filesystem::path& extra = {}, std::string_view extraText = {}) {
        const std::filesystem::path folder = scratch.path() / std::string(name);
        writeFile(folder / "profile.json", oldProfileJson());
        writeFile(folder / "logic.gsbp", logic);
        if (!extra.empty()) {
            writeFile(folder / extra, extraText);
        }
        const gs::bp::MigrationState state = gs::bp::migrateProfile(folder);
        CHECK_FALSE(state.done);
        CHECK(readFile(folder / "logic.gsbp") == logic);
        CHECK_FALSE(std::filesystem::exists(under(folder, "全局")));
        CHECK_FALSE(std::filesystem::exists(under(folder, "按键")));
        CHECK_FALSE(std::filesystem::exists(folder / "logic.migrated.json"));
        CHECK(backupsBeside(folder).empty());
        return state.problem;
    };

    const std::string rawKey = untouched("raw", logicWith(R"({"id":"pg","kind":"event","name":"页：G","nodes":[
        {"id":"n1","type":"event.key","x":40,"y":60,"data":{"key":"G","trigger":"onPress"},"values":{},"comment":""}],
        "wires":[],"comments":[]})"));
    CHECK(rawKey.find("页：G") != std::string::npos);

    const std::string dispatcher = untouched("dispatcher", logicWith(R"({"id":"pf","kind":"event","nodes":[
        {"id":"n1","type":"event.control","x":40,"y":60,"data":{"control":"fire","event":"onPress"},"values":{},
         "comment":""},
        {"id":"n2","type":"dispatcher.call","x":300,"y":60,"data":{"dispatcher":"d1"},"values":{},"comment":""}],
        "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]})",
                                                                      R"("dispatchers":[{"id":"d1","name":"Hit"}],)"));
    CHECK(dispatcher.find("dispatcher") != std::string::npos);

    const std::string used = untouched(
        "used", oldLogicJson(), "task.gsbp",
        R"({"format":"gamescrcpy.blueprint","version":1,"kind":"task","graphs":[{"id":"g1","kind":"event","nodes":[
        {"id":"n1","type":"call.blueprint","x":0,"y":0,"data":{"file":"logic.gsbp","name":"reload"},"values":{},
         "comment":""}],"wires":[],"comments":[]}]})");
    CHECK(used.find("task.gsbp") != std::string::npos);

    const std::filesystem::path taken = scratch.path() / "taken";
    writeFile(taken / "profile.json", oldProfileJson());
    writeFile(taken / "logic.gsbp", oldLogicJson());
    const std::string mine = R"({"format":"gamescrcpy.blueprint","version":2,"kind":"profile","scope":"global"})";
    writeFile(under(taken, "全局/方案启动.gsbp"), mine);
    const gs::bp::MigrationState clash = gs::bp::migrateProfile(taken);
    CHECK_FALSE(clash.done);
    CHECK(readFile(under(taken, "全局/方案启动.gsbp")) == mine);
    CHECK(readFile(taken / "logic.gsbp") == oldLogicJson());
}

TEST_CASE("R11: a migration that stopped half way says so and can still be undone")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    REQUIRE(gs::bp::migrateProfile(folder).done);

    std::string record = readFile(folder / "logic.migrated.json");
    const std::size_t at = record.find("\"done\"");
    REQUIRE(at != std::string::npos);
    record.replace(at, 6, "\"partial\"");
    writeFile(folder / "logic.migrated.json", record);

    const gs::bp::MigrationState state = gs::bp::migrationState(folder);
    CHECK(state.partial);
    CHECK_FALSE(state.done);
    CHECK_FALSE(state.needed);
    CHECK_FALSE(state.problem.empty());
    CHECK_FALSE(gs::bp::migrateProfile(folder).done);

    std::string problem;
    REQUIRE(gs::bp::restoreMigration(folder, problem));
    CHECK(readFile(folder / "logic.gsbp") == oldLogicJson());
    CHECK_FALSE(std::filesystem::exists(under(folder, "全局")));
}

TEST_CASE("R11: undo refuses a migration record that names files outside its own folders")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    REQUIRE(gs::bp::migrateProfile(folder).done);
    writeFile(scratch.path() / "outside.gsbp", "keep");

    std::string record = readFile(folder / "logic.migrated.json");
    const std::string named = "\"全局/方案启动.gsbp\"";
    const std::size_t at = record.find(named);
    REQUIRE(at != std::string::npos);
    record.replace(at, named.size(), "\"../outside.gsbp\"");
    writeFile(folder / "logic.migrated.json", record);

    const gs::bp::MigrationState state = gs::bp::migrationState(folder);
    CHECK_FALSE(state.done);
    CHECK_FALSE(state.problem.empty());
    std::string problem;
    CHECK_FALSE(gs::bp::restoreMigration(folder, problem));
    CHECK(readFile(scratch.path() / "outside.gsbp") == "keep");
}

TEST_CASE("R12: renaming a file a migration wrote moves it in the record, so undo still removes it")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    REQUIRE(gs::bp::migrateProfile(folder).done);
    const gs::bp::MigrationState before = gs::bp::migrationState(folder);
    REQUIRE(std::ranges::find(before.written, "按键/F 开火.gsbp") != before.written.end());

    REQUIRE(std::filesystem::exists(under(folder, "按键/F 开火.gsbp")));
    std::filesystem::rename(under(folder, "按键/F 开火.gsbp"), under(folder, "按键/G 开火.gsbp"));
    CHECK_FALSE(gs::bp::renameMigratedFile(folder, "按键/F 开火.gsbp", "按键/F 开火.gsbp"));
    CHECK_FALSE(gs::bp::renameMigratedFile(folder, "按键/F 开火.gsbp", "controls/G.gsbp"));
    REQUIRE(gs::bp::renameMigratedFile(folder, "按键/F 开火.gsbp", "按键/G 开火.gsbp"));
    const gs::bp::MigrationState after = gs::bp::migrationState(folder);
    CHECK(std::ranges::find(after.written, "按键/F 开火.gsbp") == after.written.end());
    CHECK(std::ranges::find(after.written, "按键/G 开火.gsbp") != after.written.end());

    std::string problem;
    REQUIRE(gs::bp::restoreMigration(folder, problem));
    CHECK_FALSE(std::filesystem::exists(under(folder, "按键/G 开火.gsbp")));
    CHECK_FALSE(std::filesystem::exists(under(folder, "按键")));
    CHECK(readFile(folder / "logic.gsbp") == oldLogicJson());
}

TEST_CASE("R12: the migration notice is said once and remembered across a reopen")
{
    bp_test::Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "old";
    writeFile(folder / "profile.json", oldProfileJson());
    writeFile(folder / "logic.gsbp", oldLogicJson());
    REQUIRE_FALSE(gs::bp::migrationState(folder).noticeSeen);
    REQUIRE(gs::bp::migrateProfile(folder).done);
    CHECK_FALSE(gs::bp::migrationState(folder).noticeSeen);
    REQUIRE(gs::bp::markMigrationNoticeSeen(folder));
    CHECK(gs::bp::migrationState(folder).noticeSeen);
    REQUIRE(gs::bp::markMigrationNoticeSeen(folder));
    CHECK(gs::bp::migrationState(folder).noticeSeen);
    CHECK(gs::bp::migrationState(folder).done);

    std::string problem;
    REQUIRE(gs::bp::restoreMigration(folder, problem));
    CHECK(gs::bp::migrationState(folder).needed);
    CHECK_FALSE(gs::bp::markMigrationNoticeSeen(folder));
}
