#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace gs::bp;

namespace {

Param param(std::string id, std::string name, std::string type)
{
    Param made;
    made.id = std::move(id);
    made.name = std::move(name);
    made.type = std::move(type);
    return made;
}

InterfaceFunction function(std::string name, std::vector<Param> inputs, std::vector<Param> outputs)
{
    InterfaceFunction made;
    made.name = std::move(name);
    made.inputs = std::move(inputs);
    made.outputs = std::move(outputs);
    return made;
}

InterfaceInfo damageable(std::vector<InterfaceFunction> functions)
{
    InterfaceInfo made;
    made.name = "Damageable";
    made.file = "interfaces/Damageable.gsbp";
    made.functions = std::move(functions);
    return made;
}

std::shared_ptr<Context> controlContext(std::vector<InterfaceInfo> interfaces)
{
    auto made = std::make_shared<Context>(*bp_test::context("controls/holdF.gsbp"));
    made->ownControl = "holdF";
    made->interfaces = std::move(interfaces);
    return made;
}

constexpr std::string_view kInterfaceFile = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "interface",
  "graphs": [
    { "id": "f1", "kind": "function", "name": "takeDamage", "category": "combat",
      "description": "Takes damage",
      "inputs": [ { "id": "p1", "name": "amount", "type": "float" } ],
      "outputs": [ { "id": "p2", "name": "left", "type": "float" } ],
      "nodes": [ { "id": "n1", "type": "function.entry", "x": 40, "y": 60 },
                 { "id": "n2", "type": "function.return", "x": 360, "y": 60 } ],
      "wires": [] }
  ]
})json";

constexpr std::string_view kControlFile = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "holdF",
  "implements": [ "Damageable" ],
  "graphs": [
    { "id": "f1", "kind": "function", "name": "takeDamage", "interface": "Damageable",
      "inputs": [ { "id": "p1", "name": "amount", "type": "float" } ],
      "outputs": [ { "id": "p2", "name": "left", "type": "float" } ],
      "nodes": [ { "id": "n1", "type": "function.entry", "x": 40, "y": 60 },
                 { "id": "n2", "type": "function.return", "x": 360, "y": 60 } ],
      "wires": [ { "from": [ "n1", "p1" ], "to": [ "n2", "p2" ] } ] }
  ]
})json";

}

TEST_CASE("R10: an interface file reads and writes back with its kind and its function")
{
    ReadResult read = readAsset(kInterfaceFile);
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->kind == AssetKind::Interface);
    CHECK(kindName(read.asset->kind) == "interface");
    REQUIRE(read.asset->graphs.size() == 1);
    CHECK(read.asset->graphs.front().kind == GraphKind::Function);
    CHECK(read.asset->graphs.front().name == "takeDamage");
    CHECK(read.asset->graphs.front().category == "combat");
    CHECK(read.asset->graphs.front().inputs.size() == 1);
    CHECK(read.asset->graphs.front().outputs.size() == 1);
    CHECK(read.asset->graphs.front().interfaceName.empty());
    const std::string written = writeAsset(*read.asset);
    CHECK(written.find("\"kind\": \"interface\"") != std::string::npos);
    ReadResult again = readAsset(written);
    REQUIRE(again.asset.has_value());
    CHECK(again.asset->kind == AssetKind::Interface);
    CHECK(writeAsset(*again.asset) == written);
}

TEST_CASE("R10: implements and the interface of a function graph survive a save")
{
    ReadResult read = readAsset(kControlFile);
    REQUIRE(read.asset.has_value());
    CHECK(read.asset->kind == AssetKind::Control);
    REQUIRE(read.asset->interfaces.size() == 1);
    CHECK(read.asset->interfaces.front() == "Damageable");
    REQUIRE(read.asset->graphs.size() == 1);
    CHECK(read.asset->graphs.front().interfaceName == "Damageable");
    const std::string written = writeAsset(*read.asset);
    CHECK(written.find("\"implements\": [\n    \"Damageable\"\n  ],") != std::string::npos);
    CHECK(written.find("\"interface\": \"Damageable\"") != std::string::npos);
    ReadResult again = readAsset(written);
    REQUIRE(again.asset.has_value());
    CHECK(again.asset->interfaces == read.asset->interfaces);
    CHECK(again.asset->graphs.front().interfaceName == "Damageable");
}

TEST_CASE("R10: adding an interface creates a function graph per interface function and removing it takes them away")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")}),
                                                            function("isDead", {}, {param("p3", "dead", "bool")})})});
    Asset control = bp_test::parse(kControlFile);
    control.interfaces.clear();
    control.graphs.clear();
    Blueprint editor(std::make_shared<const Asset>(control), context);
    const Outcome added = editor.addInterface("Damageable");
    REQUIRE(added.ok());
    REQUIRE(added.asset != nullptr);
    CHECK(added.asset->interfaces.size() == 1);
    REQUIRE(added.asset->graphs.size() == 2);
    for (const Graph& graph : added.asset->graphs) {
        CHECK(graph.kind == GraphKind::Function);
        CHECK(graph.interfaceName == "Damageable");
        CHECK(graph.isPublic == false);
        CHECK(graph.pure == false);
        REQUIRE(graph.nodes.size() == 1);
        CHECK(graph.nodes.front().type == "function.entry");
    }
    const Graph& damage = added.asset->graphs.front();
    CHECK(damage.name == "takeDamage");
    REQUIRE(damage.inputs.size() == 1);
    CHECK(damage.inputs.front().name == "amount");
    CHECK(damage.inputs.front().id == "p1");
    REQUIRE(damage.outputs.size() == 1);
    CHECK(damage.outputs.front().id == "p2");
    CHECK(added.key == damage.id);
    CHECK(added.page == damage.id);

    Blueprint implementing(std::make_shared<const Asset>(*added.asset), context);
    CHECK_FALSE(implementing.addInterface("Damageable").ok());
    CHECK_FALSE(implementing.addInterface("Missing").ok());
    const Outcome removed = implementing.removeInterface("Damageable");
    REQUIRE(removed.ok());
    CHECK(removed.asset->interfaces.empty());
    CHECK(removed.asset->graphs.empty());
    Blueprint bare(std::make_shared<const Asset>(control), context);
    CHECK_FALSE(bare.removeInterface("Damageable").ok());
}

TEST_CASE("R10: only a control or component blueprint can implement an interface")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage", {}, {})})});
    Asset profile = bp_test::parse(R"json({ "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
                                             "graphs": [] })json");
    Blueprint editor(std::make_shared<const Asset>(profile), context);
    const Outcome refused = editor.addInterface("Damageable");
    CHECK_FALSE(refused.ok());
    CHECK_FALSE(refused.reason.empty());
}

TEST_CASE("R10: an implementing graph follows the interface signature and keeps the ids of the pins it already had")
{
    Asset control = bp_test::parse(kControlFile);
    const std::shared_ptr<Context> before = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")})})});
    Blueprint unchanged(std::make_shared<const Asset>(control), before);
    const Graph* kept = findGraph(unchanged.asset(), "f1");
    REQUIRE(kept != nullptr);
    CHECK(kept->inputs.front().id == "p1");
    CHECK(kept->outputs.front().id == "p2");
    CHECK(kept->interfaceName == "Damageable");

    const std::shared_ptr<Context> after = controlContext({damageable({function("takeDamage",
                                                                    {param("p1", "amount", "float"),
                                                                     param("p9", "bonus", "float")},
                                                                    {param("p2", "left", "float"),
                                                                     param("p8", "critical", "bool")})})});
    Blueprint healed(std::make_shared<const Asset>(control), after);
    const Graph* changed = findGraph(healed.asset(), "f1");
    REQUIRE(changed != nullptr);
    REQUIRE(changed->inputs.size() == 2);
    CHECK(changed->inputs[0].name == "amount");
    CHECK(changed->inputs[0].id == "p1");
    CHECK(changed->inputs[1].name == "bonus");
    CHECK(changed->inputs[1].id != "p9");
    REQUIRE(changed->outputs.size() == 2);
    CHECK(changed->outputs[0].id == "p2");
    CHECK(changed->outputs[1].name == "critical");
    CHECK(changed->outputs[1].id != "p8");
    CHECK(changed->interfaceName == "Damageable");
}

TEST_CASE("R10: a function the interface no longer has becomes an ordinary private function with a warning")
{
    Asset control = bp_test::parse(kControlFile);
    const std::shared_ptr<Context> context = controlContext({damageable({})});
    std::vector<Diagnostic> problems;
    const Asset healed = syncInterfaces(control, *context, &problems);
    REQUIRE(healed.graphs.size() == 1);
    CHECK(healed.graphs.front().interfaceName.empty());
    CHECK(healed.graphs.front().isPublic == false);
    REQUIRE(problems.size() == 1);
    CHECK(problems.front().severity == Severity::Warning);
    CHECK(problems.front().code == "bp.interfaceFunctionGone");

    Blueprint editor(std::make_shared<const Asset>(control), context);
    bool warned = false;
    for (const Diagnostic& item : editor.diagnostics()) {
        if (item.code == "bp.interfaceFunctionGone" && item.severity == Severity::Warning) {
            warned = true;
        }
    }
    CHECK(warned);
}

TEST_CASE("R10: a missing interface file is an error and leaves the implementation alone")
{
    Asset control = bp_test::parse(kControlFile);
    const std::shared_ptr<Context> context = controlContext({});
    const Asset healed = syncInterfaces(control, *context);
    REQUIRE(healed.graphs.size() == 1);
    CHECK(healed.graphs.front().interfaceName == "Damageable");
    const std::vector<Diagnostic> problems = validate(healed, *context);
    const bool missing = std::any_of(problems.begin(), problems.end(), [](const Diagnostic& item) {
        return item.code == "bp.missingInterface" && item.severity == Severity::Error;
    });
    CHECK(missing);
}

TEST_CASE("R10: an interface function may hold only an entry and a return")
{
    Asset file = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "interface",
      "graphs": [ { "id": "f1", "kind": "function", "name": "takeDamage",
        "nodes": [ { "id": "n1", "type": "function.entry" },
                   { "id": "n2", "type": "flow.delay" } ],
        "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ] } ]
    })json");
    const std::vector<Diagnostic> problems = validate(file, *bp_test::context());
    const bool found = std::any_of(problems.begin(), problems.end(), [](const Diagnostic& item) {
        return item.code == "bp.interfaceBody" && item.node == "n2" && item.severity == Severity::Error;
    });
    CHECK(found);
}

TEST_CASE("R10: the interface call and the implements check have the pins of the interface")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")})})});
    Asset profile = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event",
        "nodes": [ { "id": "n1", "type": "call.interface", "data": { "interface": "Damageable", "function": "takeDamage" } },
                   { "id": "n2", "type": "interface.implements", "data": { "interface": "Damageable" } } ],
        "wires": [] } ]
    })json");
    const Graph& canvas = profile.graphs.front();
    const NodeSpec call = specOf(profile, canvas, canvas.nodes[0], *context);
    CHECK(call.known);
    CHECK(call.latent);
    CHECK(call.pure == false);
    REQUIRE(call.inputs.size() == 3);
    CHECK(call.inputs[0].id == "exec");
    CHECK(call.inputs[1].id == "target");
    CHECK(call.inputs[1].type == "component");
    CHECK(call.inputs[2].id == "p1");
    REQUIRE(call.outputs.size() == 2);
    CHECK(call.outputs[0].id == "then");
    CHECK(call.outputs[1].id == "p2");
    CHECK(call.outputs[1].type == "float");
    CHECK(call.problem.empty());

    const NodeSpec check = specOf(profile, canvas, canvas.nodes[1], *context);
    CHECK(check.known);
    CHECK(check.pure);
    CHECK(check.latent == false);
    REQUIRE(check.inputs.size() == 1);
    CHECK(check.inputs.front().id == "target");
    REQUIRE(check.outputs.size() == 1);
    CHECK(check.outputs.front().id == "result");
    CHECK(check.outputs.front().type == "bool");
    CHECK(check.subtitle == "Damageable");
}

TEST_CASE("R10: the catalogue lists the interface call and the implements check, and an interface file only offers a return")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")})})});
    Asset profile = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event", "nodes": [], "wires": [] } ]
    })json");
    const std::vector<CatalogEntry> entries = catalog(profile, profile.graphs.front(), *context, "", "", "");
    const bool call = std::any_of(entries.begin(), entries.end(), [](const CatalogEntry& entry) {
        return entry.id == "call.interface:Damageable:takeDamage" && entry.node.type == "call.interface";
    });
    const bool check = std::any_of(entries.begin(), entries.end(), [](const CatalogEntry& entry) {
        return entry.id == "interface.implements:Damageable" && entry.node.type == "interface.implements";
    });
    CHECK(call);
    CHECK(check);

    Asset file = bp_test::parse(kInterfaceFile);
    Blueprint editor(std::make_shared<const Asset>(file), context);
    const nlohmann::ordered_json list = editor.catalog("f1", "", "", "");
    REQUIRE(list.size() == 1);
    CHECK(list.front().value("id", std::string()) == "function.return");
    CHECK_FALSE(editor.add("f1", "flow.delay", 200, 200, "", "").ok());
    CHECK(editor.add("f1", "function.return", 200, 200, "", "").ok());
}

TEST_CASE("R10: an implementing signature is edited in the interface file, not in the implementing graph")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")})})});
    Asset control = bp_test::parse(kControlFile);
    Blueprint implementing(std::make_shared<const Asset>(control), context);
    CHECK_FALSE(implementing.editDetail("f1", "", "name", std::string("renamed")).ok());
    CHECK_FALSE(implementing.editDetail("f1", "", "inputs", nlohmann::json::array()).ok());

    Asset file = bp_test::parse(kInterfaceFile);
    Blueprint editor(std::make_shared<const Asset>(file), context);
    const nlohmann::json inputs = nlohmann::json::array(
        {{{"id", "p1"}, {"name", "amount"}, {"type", "float"}},
         {{"id", "p4"}, {"name", "bonus"}, {"type", "float"}, {"default", 1.0}}});
    CHECK(editor.editDetail("f1", "f1", "inputs", inputs).ok());
    CHECK_FALSE(editor.editDetail("f1", "f1", "pure", true).ok());
    CHECK_FALSE(editor.editDetail("f1", "f1", "public", true).ok());
}

TEST_CASE("R10: the sidebar of a component lists the interfaces it implements")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")})})});
    Asset control = bp_test::parse(kControlFile);
    Blueprint implementing(std::make_shared<const Asset>(control), context);
    const nlohmann::ordered_json sections = implementing.sidebar("f1");
    const auto found = std::find_if(sections.begin(), sections.end(), [](const nlohmann::ordered_json& section) {
        return section.value("key", std::string()) == "interfaces";
    });
    REQUIRE(found != sections.end());
    CHECK(found->value("action", std::string()) == "addInterface");
    REQUIRE(found->at("items").size() == 1);
    CHECK(found->at("items").front().value("title", std::string()) == "Damageable");
    CHECK(found->at("items").front().at("members").size() == 1);
}

TEST_CASE("R10: an implementing control registers its interface functions under the interface names")
{
    const std::shared_ptr<Context> context = controlContext({damageable({function("takeDamage",
                                                                     {param("p1", "amount", "float")},
                                                                     {param("p2", "left", "float")})})});
    const Asset control = bp_test::parse(kControlFile);
    const CompileResult result =
        compile(control, *context, CompileOptions{.module = "controls/holdF.gsbp", .debug = false});
    REQUIRE(result.ok);
    const std::string registration = "__bp.registerInterface(globalThis.controls[\"holdF\"], \"Damageable\", {";
    CHECK(result.javascript.find(registration) != std::string::npos);
    CHECK(result.javascript.find("takeDamage: (...__a) => {") != std::string::npos);
    CHECK(result.javascript.find("const __f = __bp.frame(") != std::string::npos);
    CHECK(result.javascript.find(", __bpInst);") != std::string::npos);
}

TEST_CASE("R10 WF: an interface function with an output is a signature and has no problems")
{
    const std::vector<Diagnostic> problems = validate(bp_test::parse(kInterfaceFile), *bp_test::context());
    for (const Diagnostic& item : problems) {
        CAPTURE(item.code);
        CAPTURE(item.text);
        CHECK(item.severity != Severity::Error);
    }
}

TEST_CASE("R10 WF: an interface call's target lists the controls that implement the interface")
{
    InterfaceFunction take = function("takeDamage", {param("p1", "amount", "float")}, {});
    take.inputs.front().defaultValue = 0.0;
    InterfaceInfo info = damageable({take});
    info.implementers = {"tapG"};
    const std::shared_ptr<Context> context = std::make_shared<Context>(*bp_test::context("logic.gsbp"));
    context->interfaces = {info};
    Asset profile = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event",
        "nodes": [ { "id": "n1", "type": "call.interface", "data": { "interface": "Damageable", "function": "takeDamage" } } ],
        "wires": [] } ]
    })json");
    const Graph& canvas = profile.graphs.front();
    const NodeSpec call = specOf(profile, canvas, canvas.nodes[0], *context);
    REQUIRE(call.inputs.size() == 3);
    CHECK(call.inputs[1].id == "target");
    CHECK_FALSE(call.inputs[1].optional);
    CHECK(call.inputs[1].defaultValue.is_null());
    REQUIRE(call.inputs[1].choices.size() == 1);
    CHECK(call.inputs[1].choices.front().value == "tapG");
}

TEST_CASE("R10 WF: a new interface call names a control that implements the interface")
{
    InterfaceInfo info = damageable({function("takeDamage", {}, {})});
    info.implementers = {"tapG"};
    const std::shared_ptr<Context> context = std::make_shared<Context>(*bp_test::context("logic.gsbp"));
    context->interfaces = {info};
    Asset profile = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event", "nodes": [], "wires": [] } ]
    })json");
    Blueprint editor(std::make_shared<const Asset>(profile), context);
    const Outcome added = editor.add("g1", "call.interface:Damageable:takeDamage", 200, 200, "", "");
    REQUIRE(added.ok());
    REQUIRE(added.asset != nullptr);
    const Graph* canvas = findGraph(*added.asset, "g1");
    REQUIRE(canvas != nullptr);
    REQUIRE(canvas->nodes.size() == 1);
    const Node& node = canvas->nodes.front();
    REQUIRE(node.values.contains("target"));
    CHECK(node.values["target"].get<std::string>() == "tapG");
    const std::vector<Diagnostic> problems = validate(*added.asset, *context);
    CHECK(std::none_of(problems.begin(), problems.end(), [](const Diagnostic& item) {
        return item.code == "bp.requiredPin" && item.pin == "target";
    }));
}

TEST_CASE("R10 WF: an interface call without an implementing control keeps the target required")
{
    const std::shared_ptr<Context> context = std::make_shared<Context>(*bp_test::context("logic.gsbp"));
    context->interfaces = {damageable({function("takeDamage", {}, {})})};
    Asset profile = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event",
        "nodes": [ { "id": "n1", "type": "call.interface", "data": { "interface": "Damageable", "function": "takeDamage" } } ],
        "wires": [] } ]
    })json");
    const NodeSpec call = specOf(profile, profile.graphs.front(), profile.graphs.front().nodes.front(), *context);
    REQUIRE(call.inputs.size() == 2);
    CHECK_FALSE(call.inputs[1].optional);
    CHECK(call.inputs[1].defaultValue.is_null());
    CHECK(call.inputs[1].choices.size() == context->controls.size());
    const std::vector<Diagnostic> problems = validate(profile, *context);
    CHECK(std::any_of(problems.begin(), problems.end(), [](const Diagnostic& item) {
        return item.code == "bp.requiredPin" && item.pin == "target";
    }));
}

TEST_CASE("R10 WF: an interface input with a default is not required at the call")
{
    const std::shared_ptr<Context> context = std::make_shared<Context>(*bp_test::context("logic.gsbp"));
    context->interfaces = {damageable({function("takeDamage", {param("p1", "amount", "float"),
                                                               param("p2", "bonus", "float")},
                                                              {})})};
    context->interfaces.front().functions.front().inputs[0].defaultValue = 0.0;
    Asset profile = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event",
        "nodes": [ { "id": "n1", "type": "call.interface", "data": { "interface": "Damageable", "function": "takeDamage" } } ],
        "wires": [] } ]
    })json");
    const NodeSpec call = specOf(profile, profile.graphs.front(), profile.graphs.front().nodes.front(), *context);
    REQUIRE(call.inputs.size() == 4);
    CHECK(call.inputs[2].id == "p1");
    CHECK(call.inputs[2].optional);
    CHECK_FALSE(call.inputs[3].optional);
}
