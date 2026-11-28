#include "Fixture.h"

#include <gs/bp/Folder.h>
#include <gs/bp/Starter.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::string profileJson()
{
    return R"({
  "format": "gamescrcpy.profile",
  "version": 3,
  "meta": { "name": "Test" },
  "controls": [
    { "id": "fire", "name": "开火", "type": "hold", "inputs": { "press": "KeyF" } },
    { "id": "move", "name": "移动", "type": "wasd",
      "inputs": { "up": "KeyW", "down": "KeyS", "left": "KeyA", "right": "KeyD" } },
    { "id": "jump", "name": "Jump", "type": "tap", "inputs": { "press": "Space" } }
  ]
})";
}

gs::input::Profile loadProfileOf(std::string_view text)
{
    const gs::input::LoadResult result = gs::input::loadProfile(text);
    REQUIRE(result.ok());
    return result.profile;
}

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}

TEST_CASE("R11: a key file is named after the keys and the component name")
{
    const gs::input::Profile profile = loadProfileOf(profileJson());
    CHECK(gs::bp::keyFileTitle(profile, "fire") == "F 开火");
    CHECK(gs::bp::keyFileStem(profile, "fire") == "F 开火");
    CHECK(gs::bp::keyFileTitle(profile, "move") == "WASD 移动");
    CHECK(gs::bp::keyFileTitle(profile, "jump") == "Space Jump");
    CHECK(gs::bp::keyFileTitle(profile, "gone") == "gone");
}

TEST_CASE("R11: a name a file cannot have is made safe, and a taken name gets a number")
{
    CHECK(gs::bp::fileNameFor("a/b", {}) == "a_b.gsbp");
    CHECK(gs::bp::fileNameFor("a:b*c", {}) == "a_b_c.gsbp");
    CHECK(gs::bp::fileNameFor("a.", {}) == "a.gsbp");
    CHECK(gs::bp::fileNameFor("a", {"a.gsbp"}) == "a 2.gsbp");
    CHECK(gs::bp::fileNameFor("a", {"a.gsbp", "a 2.gsbp"}) == "a 3.gsbp");
    CHECK(gs::bp::fileNameFor("", {}) == "Blueprint.gsbp");
    CHECK(gs::bp::fileNameFor("Fire", {"fire.gsbp"}) == "Fire 2.gsbp");
    CHECK(gs::bp::fileNameFor("con", {}) == "con_.gsbp");
    CHECK(gs::bp::fileNameFor("LPT1", {}) == "LPT1_.gsbp");
    CHECK(gs::bp::fileNameFor("console", {}) == "console.gsbp");
    const std::string longName = gs::bp::fileNameFor(std::string(100, 'a') + "开火开火开火开火开火开火开火开火", {});
    CHECK(longName.size() <= 120 + std::string_view(".gsbp").size());
    CHECK(longName.ends_with("火.gsbp"));
}

TEST_CASE("R11: each folder of a profile has its own role")
{
    using gs::bp::FileRole;
    CHECK(gs::bp::roleOfFile("全局/方案启动.gsbp") == FileRole::Start);
    CHECK(gs::bp::roleOfFile("全局/共享变量.gsbp") == FileRole::Variables);
    CHECK(gs::bp::roleOfFile("全局/别的.gsbp") == FileRole::Other);
    CHECK(gs::bp::roleOfFile("按键/F 开火.gsbp") == FileRole::Key);
    CHECK(gs::bp::roleOfFile("函数库/瞄准.gsbp") == FileRole::Library);
    CHECK(gs::bp::roleOfFile("interfaces/Damageable.gsbp") == FileRole::Interface);
    CHECK(gs::bp::roleOfFile("controls/fire.gsbp") == FileRole::Legacy);
    CHECK(gs::bp::roleOfFile("logic.gsbp") == FileRole::Legacy);
    CHECK(gs::bp::roleOfFile("library.gsbp") == FileRole::Library);
    CHECK(gs::bp::roleOfFile("task.gsbp") == FileRole::Other);
    CHECK(gs::bp::keyFolderOf(FileRole::Key) == "按键");
    CHECK(gs::bp::keyFolderOf(FileRole::Start) == "全局");
    CHECK(gs::bp::keyFolderOf(FileRole::Library) == "函数库");
}

TEST_CASE("R11: the folder lists the files it has, with the component each key file belongs to")
{
    bp_test::Scratch scratch;
    writeFile(scratch.path() / bp_test::utf8Path("全局/方案启动.gsbp"),
              R"({"format":"gamescrcpy.blueprint","version":2,"kind":"profile","scope":"global"})");
    writeFile(scratch.path() / bp_test::utf8Path("按键/F 开火.gsbp"),
              R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"fire"})");
    writeFile(scratch.path() / bp_test::utf8Path("按键/W 旧名字.gsbp"),
              R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"move"})");
    writeFile(scratch.path() / bp_test::utf8Path("函数库/瞄准.gsbp"),
              R"({"format":"gamescrcpy.blueprint","version":2,"kind":"library"})");
    writeFile(scratch.path() / "controls" / "jump.gsbp",
              R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"jump"})");
    const gs::input::Profile profile = loadProfileOf(profileJson());
    const gs::bp::FolderState state = gs::bp::readFolder(scratch.path(), &profile);
    CHECK(state.problem.empty());
    CHECK(state.legacy);
    REQUIRE(state.files.size() == 5);
    const auto find = [&state](std::string_view file) -> const gs::bp::FolderFile* {
        const auto found = std::find_if(state.files.begin(), state.files.end(),
                                        [file](const gs::bp::FolderFile& each) { return each.file == file; });
        return found == state.files.end() ? nullptr : &*found;
    };
    const gs::bp::FolderFile* start = find("全局/方案启动.gsbp");
    REQUIRE(start != nullptr);
    CHECK(start->role == gs::bp::FileRole::Start);
    CHECK(start->title == "方案启动");
    const gs::bp::FolderFile* fire = find("按键/F 开火.gsbp");
    REQUIRE(fire != nullptr);
    CHECK(fire->control == "fire");
    CHECK(fire->title == "F 开火");
    CHECK(fire->shape == "Hold");
    CHECK_FALSE(fire->nameOutdated);
    CHECK_FALSE(fire->missing);
    const gs::bp::FolderFile* moved = find("按键/W 旧名字.gsbp");
    REQUIRE(moved != nullptr);
    CHECK(moved->control == "move");
    CHECK(moved->nameOutdated);
    const gs::bp::FolderFile* library = find("函数库/瞄准.gsbp");
    REQUIRE(library != nullptr);
    CHECK(library->role == gs::bp::FileRole::Library);
    CHECK(library->title == "瞄准");
    const gs::bp::FolderFile* legacy = find("controls/jump.gsbp");
    REQUIRE(legacy != nullptr);
    CHECK(legacy->role == gs::bp::FileRole::Legacy);
}

TEST_CASE("R11: a new key file follows its component and never writes over another")
{
    bp_test::Scratch scratch;
    const gs::input::Profile profile = loadProfileOf(profileJson());
    std::shared_ptr<gs::bp::Context> context = bp_test::context("按键/F 开火.gsbp");
    context->controls = {
        {.id = "fire", .name = "开火", .type = "Hold", .key = "F"},
        {.id = "move", .name = "移动", .type = "Wasd", .key = "W"},
        {.id = "jump", .name = "Jump", .type = "Tap", .key = "Space"},
    };
    const gs::bp::FolderPlan first = gs::bp::planKeyFile(scratch.path(), profile, *context, "fire");
    CHECK(first.problem.empty());
    CHECK(first.write);
    CHECK(first.file == "按键/F 开火.gsbp");
    const gs::bp::ReadResult read = gs::bp::readAsset(first.contents);
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->kind == gs::bp::AssetKind::Control);
    CHECK(read.asset->control == "fire");
    CHECK_FALSE(read.asset->graphs.empty());

    writeFile(scratch.path() / bp_test::utf8Path("按键/F 开火.gsbp"), first.contents);
    const gs::bp::FolderPlan second = gs::bp::planKeyFile(scratch.path(), profile, *context, "jump");
    CHECK(second.file == "按键/Space Jump.gsbp");
}

TEST_CASE("R11: renaming a component or its keys renames its file, keeping the text")
{
    bp_test::Scratch scratch;
    gs::input::Profile profile = loadProfileOf(profileJson());
    writeFile(scratch.path() / bp_test::utf8Path("按键/F 开火.gsbp"),
              R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control","control":"fire"})");
    gs::bp::FolderPlan same = gs::bp::planKeyRename(scratch.path(), profile, "按键/F 开火.gsbp", "fire");
    CHECK(same.problem.empty());
    CHECK_FALSE(same.write);
    CHECK(same.remove.empty());

    profile.controls[0].name = "射击";
    const gs::bp::FolderPlan renamed = gs::bp::planKeyRename(scratch.path(), profile, "按键/F 开火.gsbp", "fire");
    CHECK(renamed.problem.empty());
    CHECK(renamed.write);
    CHECK(renamed.file == "按键/F 射击.gsbp");
    CHECK(renamed.remove == "按键/F 开火.gsbp");

    profile.controls[0].kind = gs::input::HoldControl{
        .press = gs::input::Binding{.input = gs::input::parseChord("KeyG"), .claim = gs::input::Claim::Lock}};
    const gs::bp::FolderPlan rebound =
        gs::bp::planKeyRename(scratch.path(), profile, "按键/F 射击.gsbp", "fire");
    CHECK(rebound.file == "按键/G 射击.gsbp");

    const gs::bp::FolderPlan wrong = gs::bp::planKeyRename(scratch.path(), profile, "controls/fire.gsbp", "fire");
    CHECK_FALSE(wrong.problem.empty());
    CHECK_FALSE(wrong.write);
}

TEST_CASE("R12: a key file on disk says whether it is still its default logic")
{
    bp_test::Scratch scratch;
    std::shared_ptr<gs::bp::Context> context = bp_test::context("按键/F 开火.gsbp");
    context->controls = {{.id = "fire", .name = "开火", .type = "Hold", .key = "F"}};
    context->ownControl = "fire";
    const gs::bp::Asset fresh = gs::bp::controlStarter(*context, "fire");
    writeFile(scratch.path() / bp_test::utf8Path("按键/F 开火.gsbp"), gs::bp::writeAsset(fresh));
    CHECK(gs::bp::keyFileIsDefault(scratch.path(), "按键/F 开火.gsbp", *context));

    gs::bp::Asset edited = fresh;
    edited.graphs.front().comments.front().title = "Mine";
    writeFile(scratch.path() / bp_test::utf8Path("按键/F 开火.gsbp"), gs::bp::writeAsset(edited));
    CHECK_FALSE(gs::bp::keyFileIsDefault(scratch.path(), "按键/F 开火.gsbp", *context));

    CHECK_FALSE(gs::bp::keyFileIsDefault(scratch.path(), "全局/方案启动.gsbp", *context));
    CHECK_FALSE(gs::bp::keyFileIsDefault(scratch.path(), "按键/不在这里.gsbp", *context));
}
