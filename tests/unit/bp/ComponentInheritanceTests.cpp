#include "Fixture.h"

#include <gs/bp/Compile.h>

#include <doctest/doctest.h>

#include <format>
#include <string>
#include <string_view>

namespace {

constexpr std::string_view kComponentFile = "component.gsbp";

std::string componentJson(std::string_view name, std::string_view base)
{
    return std::format(
        R"({{"format":"gamescrcpy.blueprint","version":1,"kind":"component",)"
        R"("component":{{"name":"{}","description":"","icon":"pin","category":"","base":"{}"}},)"
        R"("variables":[{{"id":"v1","name":"key","type":"key","default":"F","category":"","description":"",)"
        R"("keep":false,"editable":true,"public":false,"label":"Key"}}],)"
        R"("structs":[],"enums":[],"dispatchers":[],)"
        R"("graphs":[{{"id":"g1","kind":"event","name":"Key pressed","nodes":[)"
        R"({{"id":"n1","type":"event.control","x":40,"y":60,"data":{{"event":"onPress"}},"values":{{}},"comment":""}},)"
        R"({{"id":"n2","type":"call.api","x":320,"y":60,"data":{{"member":"ui.toast"}},)"
        R"("values":{{"message":"said"}},"comment":""}}],)"
        R"("wires":[{{"from":["n1","then"],"to":["n2","exec"]}}],"comments":[]}}]}})",
        name, base);
}

}

TEST_CASE("R10: a block that reads a property puts the value on its value pin")
{
    const gs::bp::Asset asset = bp_test::parse(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "control", "control": "holdF",
        "variables": [], "graphs": [{
            "id": "g1", "kind": "event", "name": "Key pressed", "nodes": [
                {"id": "n1", "type": "event.control", "data": {"control": "holdF", "event": "onPress"}},
                {"id": "n2", "type": "get.control", "data": {"control": "holdF", "member": "position"}},
                {"id": "n3", "type": "convert", "data": {"from": "point", "to": "text"}},
                {"id": "n4", "type": "call.api", "data": {"member": "ui.toast"}}],
            "wires": [{"from": ["n1", "then"], "to": ["n4", "exec"]},
                      {"from": ["n2", "value"], "to": ["n3", "value"]},
                      {"from": ["n3", "result"], "to": ["n4", "message"]}], "comments": []}]})");
    auto context = bp_test::context("controls/holdF.gsbp");
    const gs::bp::CompileResult result =
        gs::bp::compile(asset, *context, {.module = std::string("controls/holdF.gsbp")});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("return { \"value\": __v };") != std::string::npos);
    CHECK(result.javascript.find(")[\"value\"]") != std::string::npos);
}

TEST_CASE("R10: a component based on another component compiles to an import and extends it")
{
    const gs::bp::Asset asset = bp_test::parse(componentJson("Child", "component:mine/parent"));
    auto context = bp_test::context(std::string(kComponentFile));
    context->baseRef = "mine/parent";
    const gs::bp::CompileResult result = gs::bp::compile(asset, *context, {.module = std::string(kComponentFile)});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    const std::string& code = result.javascript;
    CHECK(code.find("import __bpBase from \"@component/mine/parent\";") != std::string::npos);
    CHECK(code.find("extends __bpBase") != std::string::npos);
    CHECK(code.find("super.setup();") != std::string::npos);
    CHECK(code.find("import __bpBase") < code.find("export default class"));
    CHECK(code.find("globalThis.Component") == std::string::npos);
}

TEST_CASE("R10: a component based on a built-in class still extends it directly")
{
    const gs::bp::Asset asset = bp_test::parse(componentJson("Child", "builtin:Hold"));
    auto context = bp_test::context(std::string(kComponentFile));
    context->baseShape = "Hold";
    const gs::bp::CompileResult result = gs::bp::compile(asset, *context, {.module = std::string(kComponentFile)});
    REQUIRE(result.ok);
    const std::string& code = result.javascript;
    CHECK(code.find("import __bpBase") == std::string::npos);
    CHECK(code.find("extends globalThis.Hold") != std::string::npos);
    CHECK(code.find("super.setup();") == std::string::npos);
}
