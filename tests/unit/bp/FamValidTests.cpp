#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

gs::bp::Asset baseAsset()
{
    return bp_test::parse(R"({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "profile",
        "variables": [
            { "id": "v1", "name": "spot", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
            { "id": "v2", "name": "backup", "type": "point", "default": { "x": 0.1, "y": 0.1 } },
            { "id": "v3", "name": "label", "type": "text", "default": "" },
            { "id": "v4", "name": "on", "type": "bool", "default": false }
        ],
        "structs": [],
        "enums": [],
        "dispatchers": [],
        "graphs": [
            { "id": "g1", "kind": "event", "name": "Run", "nodes": [], "wires": [], "comments": [] }
        ]
    })");
}

std::shared_ptr<gs::bp::Context> madeContext()
{
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    static const bp_test::KeyLabels labels = [] {
        bp_test::KeyLabels made;
        made.texts["node:isValid"] = "Is Valid";
        made.texts["node:validBranch"] = "Is Valid Branch";
        made.texts["node:validOr"] = "Value or Fallback";
        made.texts["pin:value"] = "Value";
        made.texts["pin:valid"] = "Valid";
        made.texts["pin:isValid"] = "Is Valid";
        made.texts["pin:isNotValid"] = "Is Not Valid";
        made.texts["pin:fallback"] = "Fallback";
        made.texts["pin:result"] = "Result";
        made.texts["group:flow"] = "Flow";
        return made;
    }();
    context->labels = &labels;
    return context;
}

gs::bp::Node madeNode(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                      nlohmann::json values = nlohmann::json::object())
{
    gs::bp::Node node;
    node.id = std::move(id);
    node.type = std::move(type);
    node.data = std::move(data);
    node.values = std::move(values);
    return node;
}

gs::bp::Wire madeWire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    gs::bp::Wire wire;
    wire.from = {.node = std::move(from), .pin = std::move(fromPin)};
    wire.to = {.node = std::move(to), .pin = std::move(toPin)};
    return wire;
}

gs::bp::NodeSpec specOfType(const gs::bp::Context& context, std::string_view type)
{
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    graph->nodes.push_back(madeNode("n1", std::string(type)));
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

const gs::bp::CatalogEntry* entryOf(const std::vector<gs::bp::CatalogEntry>& list, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : list) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

bool hasDiagnostic(const std::vector<gs::bp::Diagnostic>& list, std::string_view code)
{
    for (const gs::bp::Diagnostic& diagnostic : list) {
        if (diagnostic.code == code) {
            return true;
        }
    }
    return false;
}

void addProjectAndFind(gs::bp::Asset& asset)
{
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    graph->nodes.push_back(madeNode("n1", "event.load"));
    graph->nodes.push_back(madeNode("n2", "var.get", {{"variable", "v1"}}));
    graph->nodes.push_back(madeNode("n3", "var.get", {{"variable", "v2"}}));
    gs::bp::Node either = madeNode("n4", "valid.or");
    graph->nodes.push_back(std::move(either));
    graph->wires.push_back(madeWire("n2", "value", "n4", "value"));
    graph->wires.push_back(madeWire("n3", "value", "n4", "fallback"));
}

}

TEST_CASE("R10: the valid blocks have the pins of the contract")
{
    const std::shared_ptr<gs::bp::Context> context = madeContext();
    const gs::bp::NodeSpec is = specOfType(*context, "valid.is");
    CHECK(is.known);
    CHECK(is.pure);
    CHECK_FALSE(is.latent);
    CHECK(is.problem.empty());
    CHECK(gs::bp::toneName(is.tone) == "pure");
    CHECK(is.icon == "circle-check");
    CHECK(is.title == "Is Valid");
    REQUIRE(is.inputs.size() == 1);
    CHECK(is.inputs[0].id == "value");
    CHECK(is.inputs[0].label == "Value");
    CHECK(is.inputs[0].type == "any");
    CHECK_FALSE(is.inputs[0].exec);
    REQUIRE(is.outputs.size() == 1);
    CHECK(is.outputs[0].id == "valid");
    CHECK(is.outputs[0].label == "Valid");
    CHECK(is.outputs[0].type == "bool");
    CHECK_FALSE(is.outputs[0].exec);

    const gs::bp::NodeSpec branch = specOfType(*context, "valid.branch");
    CHECK(branch.known);
    CHECK_FALSE(branch.pure);
    CHECK_FALSE(branch.latent);
    CHECK(gs::bp::toneName(branch.tone) == "flow");
    CHECK(branch.icon == "workflow");
    CHECK(branch.title == "Is Valid Branch");
    REQUIRE(branch.inputs.size() == 2);
    CHECK(branch.inputs[0].id == "exec");
    CHECK(branch.inputs[0].exec);
    CHECK(branch.inputs[0].label.empty());
    CHECK(branch.inputs[1].id == "value");
    CHECK(branch.inputs[1].type == "any");
    CHECK_FALSE(branch.inputs[1].optional);
    REQUIRE(branch.outputs.size() == 2);
    CHECK(branch.outputs[0].id == "isValid");
    CHECK(branch.outputs[0].exec);
    CHECK(branch.outputs[0].label == "Is Valid");
    CHECK(branch.outputs[1].id == "isNotValid");
    CHECK(branch.outputs[1].exec);
    CHECK(branch.outputs[1].label == "Is Not Valid");

    const gs::bp::NodeSpec either = specOfType(*context, "valid.or");
    CHECK(either.known);
    CHECK(either.pure);
    CHECK_FALSE(either.latent);
    CHECK(gs::bp::toneName(either.tone) == "pure");
    CHECK(either.title == "Value or Fallback");
    REQUIRE(either.inputs.size() == 2);
    CHECK(either.inputs[0].id == "value");
    CHECK(either.inputs[0].type == "any");
    CHECK_FALSE(either.inputs[0].optional);
    CHECK(either.inputs[1].id == "fallback");
    CHECK(either.inputs[1].label == "Fallback");
    CHECK(either.inputs[1].type == "any");
    CHECK_FALSE(either.inputs[1].group.empty());
    CHECK(either.inputs[1].group == either.inputs[0].group);
    REQUIRE(either.outputs.size() == 1);
    CHECK(either.outputs[0].id == "result");
    CHECK(either.outputs[0].type == "any");
    CHECK(either.outputs[0].group == either.inputs[0].group);
}

TEST_CASE("R10: the picker offers the valid blocks in the flow group")
{
    const std::shared_ptr<gs::bp::Context> context = madeContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    graph->nodes.push_back(madeNode("n1", "event.load"));
    graph->nodes.push_back(madeNode("n2", "var.get", {{"variable", "v4"}}));

    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, *context, "", "", "");
    const gs::bp::CatalogEntry* is = entryOf(all, "valid.is");
    REQUIRE(is != nullptr);
    CHECK(is->group == "flow");
    CHECK(is->groupTitle == "Flow");
    CHECK(is->title == "Is Valid");
    const gs::bp::CatalogEntry* branch = entryOf(all, "valid.branch");
    REQUIRE(branch != nullptr);
    CHECK(branch->group == "flow");
    CHECK(branch->title == "Is Valid Branch");
    const gs::bp::CatalogEntry* either = entryOf(all, "valid.or");
    REQUIRE(either != nullptr);
    CHECK(either->group == "flow");
    CHECK(either->title == "Value or Fallback");

    const std::vector<gs::bp::CatalogEntry> searched = gs::bp::catalog(asset, *graph, *context, "", "", "有没有");
    CHECK(entryOf(searched, "valid.is") != nullptr);

    const std::vector<gs::bp::CatalogEntry> fromExec = gs::bp::catalog(asset, *graph, *context, "n1", "then", "");
    const gs::bp::CatalogEntry* branchPin = entryOf(fromExec, "valid.branch");
    REQUIRE(branchPin != nullptr);
    CHECK(branchPin->pin == "exec");
    CHECK(entryOf(fromExec, "valid.is") == nullptr);

    const std::vector<gs::bp::CatalogEntry> fromBool = gs::bp::catalog(asset, *graph, *context, "n2", "value", "");
    const gs::bp::CatalogEntry* isPin = entryOf(fromBool, "valid.is");
    REQUIRE(isPin != nullptr);
    CHECK(isPin->pin == "value");
    const gs::bp::CatalogEntry* branchValue = entryOf(fromBool, "valid.branch");
    REQUIRE(branchValue != nullptr);
    CHECK(branchValue->pin == "value");
}

TEST_CASE("R10: value or fallback types its whole group from one wire")
{
    const std::shared_ptr<gs::bp::Context> context = madeContext();
    gs::bp::Asset asset = baseAsset();
    addProjectAndFind(asset);
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* either = gs::bp::findNode(*graph, "n4");
    REQUIRE(either != nullptr);
    CHECK(gs::bp::resolvedType(asset, *graph, *either, "value", *context) == "point");
    CHECK(gs::bp::resolvedType(asset, *graph, *either, "fallback", *context) == "point");
    CHECK(gs::bp::resolvedType(asset, *graph, *either, "result", *context) == "point");
}

TEST_CASE("R10: value or fallback warns when the two values are of different types")
{
    const std::shared_ptr<gs::bp::Context> context = madeContext();
    gs::bp::Asset mixed = baseAsset();
    addProjectAndFind(mixed);
    gs::bp::Graph* mixedGraph = gs::bp::findGraph(mixed, "g1");
    REQUIRE(mixedGraph != nullptr);
    mixedGraph->nodes.push_back(madeNode("n5", "var.get", {{"variable", "v4"}}));
    for (gs::bp::Wire& wire : mixedGraph->wires) {
        if (wire.to.node == "n4" && wire.to.pin == "fallback") {
            wire.from = {.node = "n5", .pin = "value"};
        }
    }
    const std::vector<gs::bp::Diagnostic> problems = gs::bp::validate(mixed, *context);
    CHECK_FALSE(gs::bp::hasErrors(problems));
    CHECK(hasDiagnostic(problems, "bp.validMismatch"));
    bool warned = false;
    for (const gs::bp::Diagnostic& diagnostic : problems) {
        if (diagnostic.code == "bp.validMismatch") {
            warned = diagnostic.severity == gs::bp::Severity::Warning && diagnostic.node == "n4";
        }
    }
    CHECK(warned);

    gs::bp::Asset fine = baseAsset();
    addProjectAndFind(fine);
    const std::vector<gs::bp::Diagnostic> quiet = gs::bp::validate(fine, *context);
    CHECK_FALSE(hasDiagnostic(quiet, "bp.validMismatch"));
    CHECK_FALSE(gs::bp::hasErrors(quiet));
}

TEST_CASE("R10: the valid blocks compile to the runtime helpers")
{
    const std::shared_ptr<gs::bp::Context> context = madeContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    graph->nodes.push_back(madeNode("n1", "event.load"));
    graph->nodes.push_back(madeNode("n2", "var.get", {{"variable", "v1"}}));
    graph->nodes.push_back(madeNode("n3", "var.get", {{"variable", "v2"}}));
    graph->nodes.push_back(madeNode("n4", "valid.or"));
    graph->nodes.push_back(madeNode("n5", "valid.is"));
    graph->nodes.push_back(madeNode("n6", "valid.branch"));
    graph->nodes.push_back(madeNode("n7", "call.api", {{"member", "ui.toast"}}, {{"message", "found"}}));
    graph->nodes.push_back(madeNode("n8", "call.api", {{"member", "ui.toast"}}, {{"message", "missing"}}));
    graph->wires.push_back(madeWire("n2", "value", "n4", "value"));
    graph->wires.push_back(madeWire("n3", "value", "n4", "fallback"));
    graph->wires.push_back(madeWire("n4", "result", "n5", "value"));
    graph->wires.push_back(madeWire("n5", "valid", "n6", "value"));
    graph->wires.push_back(madeWire("n1", "then", "n6", "exec"));
    graph->wires.push_back(madeWire("n6", "isValid", "n7", "exec"));
    graph->wires.push_back(madeWire("n6", "isNotValid", "n8", "exec"));

    const gs::bp::CompileResult result =
        gs::bp::compile(asset, *context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    if (!result.ok) {
        std::string text;
        for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
            text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + ": " + diagnostic.text
                  + "; ";
        }
        FAIL("the blueprint does not compile: " << text);
    }
    CHECK(result.javascript.find("return { valid: __bp.valid.is(") != std::string::npos);
    CHECK(result.javascript.find("return { result: __bp.valid.or(") != std::string::npos);
    CHECK(result.javascript.find("if (__bp.valid.is(") != std::string::npos);
    CHECK(result.javascript.find("\"missing\")") != std::string::npos);
}
