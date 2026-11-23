#include <gs/bp/Asset.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace {

std::string readData(std::string_view name)
{
    const std::filesystem::path path = std::filesystem::path(GS_BP_DATA_DIR) / name;
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

gs::bp::ReadResult read(std::string_view json)
{
    return gs::bp::readAsset(json);
}

}

TEST_CASE("R10: a blueprint with every member reads, writes and reads back to the same text")
{
    const std::string text = readData("full.gsbp");
    REQUIRE_FALSE(text.empty());
    const gs::bp::ReadResult first = read(text);
    REQUIRE(first.asset.has_value());
    CHECK(first.error.empty());
    const std::string written = gs::bp::writeAsset(*first.asset);
    const gs::bp::ReadResult second = read(written);
    REQUIRE(second.asset.has_value());
    CHECK(gs::bp::writeAsset(*second.asset) == written);
    CHECK(written.starts_with("{\n  \"format\": \"gamescrcpy.blueprint\",\n  \"version\": 1,\n  \"kind\": \"component\",\n"
                              "  \"component\": {"));
    CHECK(written.find("\"x\": 40,") != std::string::npos);
    CHECK(written.find("\"x\": 40.0") == std::string::npos);
    CHECK(written.find("\"unknownTop\"") != std::string::npos);
    CHECK(written.find("\"unknownTop\"") > written.find("\"graphs\""));
    CHECK(written.ends_with("}\n"));
}

TEST_CASE("R10: unknown members survive at every level")
{
    const gs::bp::ReadResult read1 = read(readData("full.gsbp"));
    REQUIRE(read1.asset.has_value());
    const gs::bp::Asset& asset = *read1.asset;
    CHECK(asset.extra.contains("unknownTop"));
    CHECK(asset.component.extra.contains("unknownComponent"));
    REQUIRE(asset.variables.size() == 1);
    CHECK(asset.variables.front().extra.contains("unknownVariable"));
    REQUIRE(asset.structs.size() == 1);
    CHECK(asset.structs.front().extra.contains("unknownStruct"));
    REQUIRE(asset.structs.front().fields.size() == 1);
    CHECK(asset.structs.front().fields.front().extra.contains("unknownField"));
    REQUIRE(asset.enums.size() == 1);
    CHECK(asset.enums.front().extra.contains("unknownEnum"));
    REQUIRE(asset.dispatchers.size() == 1);
    CHECK(asset.dispatchers.front().extra.contains("unknownDispatcher"));
    REQUIRE(asset.dispatchers.front().params.size() == 1);
    CHECK(asset.dispatchers.front().params.front().extra.contains("unknownParam"));
    REQUIRE(asset.graphs.size() == 4);
    CHECK(asset.graphs[0].extra.contains("unknownGraph"));
    CHECK(asset.graphs[0].nodes[0].extra.contains("unknownNode"));
    CHECK(asset.graphs[0].wires[0].extra.contains("unknownWire"));
    CHECK(asset.graphs[0].comments[0].extra.contains("unknownComment"));
}

TEST_CASE("R10: a control blueprint writes its control and other kinds do not")
{
    const gs::bp::ReadResult control = read(R"({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "control",
        "control": "fireMouseLeft",
        "graphs": []
    })");
    REQUIRE(control.asset.has_value());
    CHECK(control.asset->kind == gs::bp::AssetKind::Control);
    CHECK(control.asset->control == "fireMouseLeft");
    CHECK(gs::bp::writeAsset(*control.asset).find("\"control\": \"fireMouseLeft\",") != std::string::npos);
    const gs::bp::ReadResult profile = read(R"({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "profile",
        "graphs": []
    })");
    REQUIRE(profile.asset.has_value());
    CHECK(gs::bp::writeAsset(*profile.asset).find("\"control\"") == std::string::npos);
    CHECK(gs::bp::writeAsset(*profile.asset).find("\"component\"") == std::string::npos);
    const gs::bp::ReadResult made = read(gs::bp::writeAsset(*profile.asset));
    REQUIRE(made.asset.has_value());
    CHECK(made.asset->graphs.empty());
    CHECK(made.asset->variables.empty());
}

TEST_CASE("R10: the reader refuses what the format does not allow")
{
    CHECK_FALSE(read("not json").asset.has_value());
    CHECK_FALSE(read("[]").asset.has_value());
    CHECK_FALSE(read(R"({"format":"gamescrcpy.blueprint"})").asset.has_value());
    CHECK_FALSE(read(R"({"format":"other","version":1,"kind":"profile"})").asset.has_value());
    CHECK_FALSE(read(R"({"format":"gamescrcpy.blueprint","version":0,"kind":"profile"})").asset.has_value());
    CHECK_FALSE(read(R"({"format":"gamescrcpy.blueprint","version":1.5,"kind":"profile"})").asset.has_value());
    CHECK_FALSE(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"nonsense"})").asset.has_value());
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":2,"kind":"profile"})")
              .error.find("newer") != std::string::npos);
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
              {"id":"g1","kind":"nonsense"}]})").error.find("unknown kind") != std::string::npos);
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":3})")
              .error.find("list") != std::string::npos);
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":[
              {"id":"v1","name":"a","type":"bool","keep":"yes"}]})").error.find("true or false") != std::string::npos);
    const gs::bp::ReadResult duplicate = read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
        {"id":"g1","kind":"event","nodes":[{"id":"n1","type":"event.load"},{"id":"n1","type":"event.load"}]}]})");
    CHECK_FALSE(duplicate.asset.has_value());
    CHECK(duplicate.error == "duplicate id \"n1\"");
    const gs::bp::ReadResult sharedParam = read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
        {"id":"g1","kind":"function","inputs":[{"id":"p1","name":"a","type":"int"}],
         "outputs":[{"id":"p1","name":"b","type":"int"}]}]})");
    CHECK_FALSE(sharedParam.asset.has_value());
}

TEST_CASE("R10: a refused blueprint carries the code that says what is wrong")
{
    CHECK(read("not json").code == "blueprint.not-object");
    CHECK(read("[]").code == "blueprint.not-object");
    CHECK(read(R"({"format":"other","version":1,"kind":"profile"})").code == "blueprint.not-blueprint");
    CHECK(read(R"({"format":"gamescrcpy.blueprint"})").code == "blueprint.version-invalid");
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1.5,"kind":"profile"})").code ==
          "blueprint.version-invalid");
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":2,"kind":"profile"})").code ==
          "blueprint.version-newer");
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"nonsense"})").code ==
          "blueprint.kind-unknown");
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","variables":3})").code ==
          "blueprint.member");
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
              {"id":"g1","kind":"nonsense"}]})").code == "blueprint.invalid");
    CHECK(read(R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile"})").code.empty());
}

TEST_CASE("R10: a fresh id is one past the largest of its prefix")
{
    const gs::bp::ReadResult made = read(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
        "variables": [{"id": "v2", "name": "a", "type": "bool"}],
        "structs": [{"id": "t1", "name": "S", "fields": [{"id": "p4", "name": "f", "type": "int"}]}],
        "enums": [{"id": "t3", "name": "E", "options": ["a"]}],
        "dispatchers": [{"id": "d1", "name": "D", "params": [{"id": "p5", "name": "x", "type": "int"}]}],
        "graphs": [
            {"id": "g1", "kind": "event", "comments": [{"id": "c1"}],
             "nodes": [{"id": "n6", "type": "event.load"}]},
            {"id": "f1", "kind": "function", "locals": [{"id": "v5", "name": "l", "type": "int"}]},
            {"id": "m1", "kind": "machine"},
            {"id": "s2", "kind": "state"}
        ]
    })");
    REQUIRE(made.asset.has_value());
    CHECK(gs::bp::freshId(*made.asset, 'v') == "v6");
    CHECK(gs::bp::freshId(*made.asset, 'n') == "n7");
    CHECK(gs::bp::freshId(*made.asset, 'p') == "p6");
    CHECK(gs::bp::freshId(*made.asset, 't') == "t4");
    CHECK(gs::bp::freshId(*made.asset, 'd') == "d2");
    CHECK(gs::bp::freshId(*made.asset, 'c') == "c2");
    CHECK(gs::bp::freshId(*made.asset, 'g') == "g2");
    CHECK(gs::bp::freshId(*made.asset, 'f') == "f2");
    CHECK(gs::bp::freshId(*made.asset, 'm') == "m2");
    CHECK(gs::bp::freshId(*made.asset, 's') == "s3");
    CHECK(gs::bp::freshId(*made.asset, 'x') == "x1");
}

TEST_CASE("R10: a default value follows the type table")
{
    const gs::bp::ReadResult made = read(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
        "structs": [{"id": "t1", "name": "目标", "fields": [
            {"id": "p1", "name": "位置", "type": "point"},
            {"id": "p2", "name": "速度", "type": "float", "default": 1.5}]}],
        "enums": [{"id": "t2", "name": "模式", "options": ["待机", "战斗"]}]
    })");
    REQUIRE(made.asset.has_value());
    const gs::bp::Asset& asset = *made.asset;
    CHECK(gs::bp::defaultValue(asset, "bool") == false);
    CHECK(gs::bp::defaultValue(asset, "int") == 0);
    CHECK(gs::bp::defaultValue(asset, "float") == 0.0);
    CHECK(gs::bp::defaultValue(asset, "text") == "");
    CHECK(gs::bp::defaultValue(asset, "point") == nlohmann::json{{"x", 0.5}, {"y", 0.5}});
    CHECK(gs::bp::defaultValue(asset, "region")
          == nlohmann::json{{"x", 0}, {"y", 0}, {"width", 1}, {"height", 1}});
    CHECK(gs::bp::defaultValue(asset, "image") == "");
    CHECK(gs::bp::defaultValue(asset, "color") == "#000000");
    CHECK(gs::bp::defaultValue(asset, "key") == "");
    CHECK(gs::bp::defaultValue(asset, "duration") == 0);
    CHECK(gs::bp::defaultValue(asset, "component").is_null());
    CHECK(gs::bp::defaultValue(asset, "any").is_null());
    CHECK(gs::bp::defaultValue(asset, "object:Finger").is_null());
    CHECK(gs::bp::defaultValue(asset, "list<int>") == nlohmann::json::array());
    CHECK(gs::bp::defaultValue(asset, "set<text>") == nlohmann::json::array());
    CHECK(gs::bp::defaultValue(asset, "dict<text,int>") == nlohmann::json::object());
    CHECK(gs::bp::defaultValue(asset, "enum:t2") == "待机");
    CHECK(gs::bp::defaultValue(asset, "enum:missing").is_null());
    CHECK(gs::bp::defaultValue(asset, "struct:t1")
          == nlohmann::json{{"位置", {{"x", 0.5}, {"y", 0.5}}}, {"速度", 1.5}});
    CHECK(gs::bp::defaultValue(asset, "struct:missing").is_null());
    CHECK(gs::bp::defaultValue(asset, "nonsense").is_null());
}

TEST_CASE("R10: kind names and lookups find what is in the file")
{
    CHECK(gs::bp::kindName(gs::bp::AssetKind::Profile) == "profile");
    CHECK(gs::bp::kindName(gs::bp::AssetKind::Control) == "control");
    CHECK(gs::bp::kindName(gs::bp::AssetKind::Library) == "library");
    CHECK(gs::bp::kindName(gs::bp::AssetKind::Task) == "task");
    CHECK(gs::bp::kindName(gs::bp::AssetKind::Component) == "component");
    CHECK(gs::bp::kindNamed("task") == gs::bp::AssetKind::Task);
    CHECK_FALSE(gs::bp::kindNamed("nope").has_value());
    CHECK(gs::bp::graphKindName(gs::bp::GraphKind::Event) == "event");
    CHECK(gs::bp::graphKindName(gs::bp::GraphKind::Function) == "function");
    CHECK(gs::bp::graphKindName(gs::bp::GraphKind::Machine) == "machine");
    CHECK(gs::bp::graphKindName(gs::bp::GraphKind::State) == "state");
    CHECK(gs::bp::graphKindNamed("state") == gs::bp::GraphKind::State);
    CHECK_FALSE(gs::bp::graphKindNamed("nope").has_value());

    const gs::bp::ReadResult made = read(readData("full.gsbp"));
    REQUIRE(made.asset.has_value());
    gs::bp::Asset asset = *made.asset;
    REQUIRE(gs::bp::findGraph(asset, "f1") != nullptr);
    CHECK(gs::bp::findGraph(asset, "f1")->kind == gs::bp::GraphKind::Function);
    CHECK(gs::bp::findGraph(asset, "nope") == nullptr);
    const gs::bp::Graph* owner = nullptr;
    REQUIRE(gs::bp::findNode(asset, "n2", &owner) != nullptr);
    CHECK(owner != nullptr);
    CHECK(owner->id == "g1");
    CHECK(gs::bp::findNode(asset, "nope") == nullptr);
    REQUIRE(gs::bp::findNode(asset, "n2") != nullptr);
    CHECK(gs::bp::findNode(asset, "n2")->type == "call.api");
    const gs::bp::Graph* function = &asset.graphs[0];
    REQUIRE(gs::bp::findVariable(asset, "v2", &function) != nullptr);
    REQUIRE(function != nullptr);
    CHECK(function->id == "f1");
    CHECK(gs::bp::findVariable(asset, "v1", &function) != nullptr);
    CHECK(function == nullptr);
    CHECK(gs::bp::findVariable(asset, "nope") == nullptr);
    CHECK(gs::bp::findStruct(asset, "t1") != nullptr);
    CHECK(gs::bp::findEnum(asset, "t2") != nullptr);
    CHECK(gs::bp::findDispatcher(asset, "d1") != nullptr);
    CHECK(gs::bp::findDispatcher(asset, "nope") == nullptr);
}

TEST_CASE("R10: a name is a JavaScript identifier that is not reserved")
{
    CHECK(gs::bp::validName("abc"));
    CHECK(gs::bp::validName("开镜中"));
    CHECK(gs::bp::validName("_x"));
    CHECK(gs::bp::validName("$x"));
    CHECK(gs::bp::validName("a1"));
    CHECK(gs::bp::validName("位置2"));
    CHECK_FALSE(gs::bp::validName(""));
    CHECK_FALSE(gs::bp::validName("1a"));
    CHECK_FALSE(gs::bp::validName("a b"));
    CHECK_FALSE(gs::bp::validName("a-b"));
    CHECK_FALSE(gs::bp::validName("class"));
    CHECK_FALSE(gs::bp::validName("await"));
    CHECK_FALSE(gs::bp::validName("arguments"));
    CHECK_FALSE(gs::bp::validName("a.b"));
}

TEST_CASE("R10: the macro and collapsed graph kinds round trip with their pins and owner")
{
    CHECK(gs::bp::graphKindName(gs::bp::GraphKind::Macro) == "macro");
    CHECK(gs::bp::graphKindName(gs::bp::GraphKind::Collapsed) == "collapsed");
    CHECK(gs::bp::graphKindNamed("macro") == gs::bp::GraphKind::Macro);
    CHECK(gs::bp::graphKindNamed("collapsed") == gs::bp::GraphKind::Collapsed);

    const gs::bp::ReadResult made = read(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
        "graphs": [
            { "id": "g1", "kind": "event", "nodes": [
                { "id": "n1", "type": "graph.collapsed", "data": { "graph": "y1" } } ] },
            { "id": "x1", "kind": "macro", "name": "Shoot",
              "inputs": [ { "id": "p1", "name": "Exec", "type": "exec" },
                          { "id": "p2", "name": "times", "type": "int", "default": 2 } ],
              "outputs": [ { "id": "p3", "name": "Completed", "type": "exec" } ],
              "nodes": [ { "id": "n2", "type": "macro.entry" }, { "id": "n3", "type": "macro.exit" } ] },
            { "id": "y1", "kind": "collapsed", "name": "Steps", "owner": "n1",
              "outputs": [ { "id": "p4", "name": "done", "type": "bool" } ],
              "nodes": [ { "id": "n4", "type": "tunnel.entry" }, { "id": "n5", "type": "tunnel.exit" } ] }
        ]
    })");
    REQUIRE(made.asset.has_value());
    const gs::bp::Graph* macro = gs::bp::findGraph(*made.asset, "x1");
    REQUIRE(macro != nullptr);
    CHECK(macro->kind == gs::bp::GraphKind::Macro);
    REQUIRE(macro->inputs.size() == 2);
    CHECK(macro->inputs.front().type == "exec");
    const gs::bp::Graph* nested = gs::bp::findGraph(*made.asset, "y1");
    REQUIRE(nested != nullptr);
    CHECK(nested->kind == gs::bp::GraphKind::Collapsed);
    CHECK(nested->owner == "n1");
    REQUIRE(nested->outputs.size() == 1);

    const std::string text = gs::bp::writeAsset(*made.asset);
    CHECK(text.find("\"kind\": \"macro\"") != std::string::npos);
    CHECK(text.find("\"kind\": \"collapsed\"") != std::string::npos);
    CHECK(text.find("\"owner\": \"n1\"") != std::string::npos);
    const gs::bp::ReadResult again = read(text);
    REQUIRE(again.asset.has_value());
    CHECK(gs::bp::writeAsset(*again.asset) == text);
    CHECK(gs::bp::findGraph(*again.asset, "x1")->inputs.front().type == "exec");
}
