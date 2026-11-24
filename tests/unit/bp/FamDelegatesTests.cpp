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
        { "id": "n2", "type": "event.custom", "x": 40, "y": 60,
          "data": { "name": "fired", "params": [], "public": false }, "values": {}, "comment": "" },
        { "id": "n9", "type": "delegate.create", "x": 320, "y": 60,
          "data": { "target": "function:f1" }, "values": {}, "comment": "" },
        { "id": "n10", "type": "delegate.create", "x": 560, "y": 60,
          "data": { "target": "event:n2" }, "values": {}, "comment": "" },
        { "id": "n11", "type": "delegate.create", "x": 800, "y": 60,
          "data": { "target": "library:library.gsbp:reload" }, "values": {}, "comment": "" },
        { "id": "n12", "type": "delegate.create", "x": 1040, "y": 60,
          "data": { "target": "library:library.ts:burst" }, "values": {}, "comment": "" },
        { "id": "n13", "type": "delegate.create", "x": 1280, "y": 60,
          "data": { "target": "function:f2" }, "values": {}, "comment": "" }
      ],
      "wires": [] },
    { "id": "f1", "kind": "function", "name": "combo", "public": true,
      "inputs": [ { "id": "p4", "name": "times", "type": "int" } ],
      "outputs": [ { "id": "p5", "name": "done", "type": "bool" } ],
      "locals": [],
      "nodes": [
        { "id": "e1", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "r1", "type": "function.return", "x": 320, "y": 60, "data": {}, "values": { "p5": false },
          "comment": "" }
      ],
      "wires": [ { "from": [ "e1", "then" ], "to": [ "r1", "exec" ] } ] },
    { "id": "f2", "kind": "function", "name": "tick", "pure": true,
      "inputs": [], "outputs": [], "locals": [],
      "nodes": [
        { "id": "e2", "type": "function.entry", "x": 40, "y": 200, "data": {}, "values": {}, "comment": "" },
        { "id": "r2", "type": "function.return", "x": 320, "y": 200, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [] }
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
        { "id": "n2", "type": "event.custom", "x": 40, "y": 60,
          "data": { "name": "fired", "params": [], "public": false }, "values": {}, "comment": "" },
        { "id": "n9", "type": "delegate.create", "x": 320, "y": 60,
          "data": { "target": "function:nope" }, "values": {}, "comment": "" },
        { "id": "n10", "type": "delegate.create", "x": 560, "y": 60,
          "data": { "target": "" }, "values": {}, "comment": "" }
      ],
      "wires": [] }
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
        labels.texts["node:createEvent"] = "Create Event %1";
        labels.texts["node:customEvent"] = "On Custom Event";
        labels.texts["pin:delegate"] = "Delegate";
        labels.texts["detail:delegateTarget"] = "Function or Event";
        labels.texts["detail:delegateNone"] = "None";
        labels.texts["diag:delegateTarget"] = "Choose the function or custom event the delegate calls";
        labels.texts["diag:delegateMissing"] = "“%1” does not exist any more";
        context->labels = &labels;
        addExternal("library.ts", "burst", false, {{"result", "any"}});
        addExternal("library.gsbp", "reload", true, {});
        blueprint = std::make_unique<gs::bp::Blueprint>(asset, context);
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    void addExternal(std::string file, std::string name, bool latent, std::vector<std::pair<std::string, std::string>> outputs)
    {
        gs::bp::External external;
        external.file = std::move(file);
        external.name = std::move(name);
        external.kind = gs::bp::ExternalKind::Function;
        external.signature.latent = latent;
        for (const auto& [id, type] : outputs) {
            external.signature.outputs.push_back(gs::bp::Param{.id = id, .name = id, .type = type});
        }
        context->external.push_back(std::move(external));
    }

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

gs::bp::CompileResult compileOf(const gs::bp::Asset& asset, const gs::bp::Context& context,
                                std::string module = "logic.gsbp")
{
    return gs::bp::compile(asset, context, gs::bp::CompileOptions{.module = std::move(module), .debug = false});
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

TEST_CASE("R10: a create event block names the function, the custom event or the library function it makes callable")
{
    Fixture fixture;
    REQUIRE(fixture.asset->graphs.size() == 3);

    const gs::bp::NodeSpec function = fixture.spec("n9");
    CHECK(function.known);
    CHECK(function.pure);
    CHECK(function.tone == gs::bp::Tone::Pure);
    CHECK(function.title == "Create Event combo");
    CHECK(function.subtitle.empty());
    CHECK(function.problem.empty());
    CHECK(function.inputs.empty());
    REQUIRE(function.outputs.size() == 1);
    CHECK(function.outputs[0].id == "delegate");
    CHECK(function.outputs[0].type == "object:Delegate");
    CHECK(function.outputs[0].label == "Delegate");
    CHECK_FALSE(function.outputs[0].optional);

    const gs::bp::NodeSpec event = fixture.spec("n10");
    CHECK(event.title == "Create Event fired");
    CHECK(event.subtitle == "On Custom Event");
    CHECK(event.outputs.size() == 1);

    const gs::bp::NodeSpec blueprintLibrary = fixture.spec("n11");
    CHECK(blueprintLibrary.title == "Create Event reload");
    CHECK(blueprintLibrary.subtitle == "library.gsbp");

    const gs::bp::NodeSpec codeLibrary = fixture.spec("n12");
    CHECK(codeLibrary.title == "Create Event burst");
    CHECK(codeLibrary.subtitle == "library.ts");
}

TEST_CASE("R10: a create event block whose target is gone says so in the node and in validation")
{
    Fixture fixture(kBroken);
    const gs::bp::NodeSpec missing = fixture.spec("n9");
    CHECK(missing.title == "Create Event function:nope");
    CHECK(missing.problem.find("does not exist") != std::string::npos);
    CHECK(missing.outputs.size() == 1);

    const gs::bp::NodeSpec empty = fixture.spec("n10");
    CHECK(empty.title == "Create Event None");
    CHECK(empty.problem.find("Choose the function") != std::string::npos);

    const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(*fixture.asset, *fixture.context);
    bool missingReported = false;
    bool emptyReported = false;
    for (const gs::bp::Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.code == "bp.delegateMissing") {
            missingReported = diagnostic.node == "n9" && diagnostic.severity == gs::bp::Severity::Error;
        }
        if (diagnostic.code == "bp.delegateTarget") {
            emptyReported = diagnostic.node == "n10" && diagnostic.severity == gs::bp::Severity::Error;
        }
    }
    CHECK(missingReported);
    CHECK(emptyReported);

    const gs::bp::CompileResult result = compileOf(*fixture.asset, *fixture.context);
    CHECK_FALSE(result.ok);
    CHECK(result.javascript.empty());
    CHECK(result.diagnostics.size() >= 2);
}

TEST_CASE("R10: the picker lists one create event entry for every function, custom event and library function")
{
    Fixture fixture;
    const gs::bp::Graph* graph = gs::bp::findGraph(*fixture.asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> entries =
        gs::bp::catalog(*fixture.asset, *graph, *fixture.context, "", "", "");
    CHECK(hasEntry(entries, "delegate.create:function:f1"));
    CHECK(hasEntry(entries, "delegate.create:function:f2"));
    CHECK(hasEntry(entries, "delegate.create:event:n2"));
    CHECK(hasEntry(entries, "delegate.create:library:library.gsbp:reload"));
    CHECK(hasEntry(entries, "delegate.create:library:library.ts:burst"));

    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id != "delegate.create:event:n2") {
            continue;
        }
        CHECK(entry.group == "events");
        CHECK(entry.node.type == "delegate.create");
        CHECK(entry.node.data["target"] == "event:n2");
        CHECK(entry.title == "Create Event fired");
    }

    const auto groupOf = [&entries](std::string_view id) {
        for (const gs::bp::CatalogEntry& entry : entries) {
            if (entry.id == id) {
                return entry.group;
            }
        }
        return std::string();
    };
    CHECK(groupOf("delegate.create:function:f1") == "functions");
    CHECK(groupOf("delegate.create:library:library.ts:burst") == "functions");

    const std::vector<gs::bp::CatalogEntry> found =
        gs::bp::catalog(*fixture.asset, *graph, *fixture.context, "", "", "create event burst");
    CHECK(hasEntry(found, "delegate.create:library:library.ts:burst"));
    CHECK_FALSE(hasEntry(found, "delegate.create:function:f1"));
}

TEST_CASE("R10: the details panel lists every target and refuses one that does not exist")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n9");
    const Json* target = detailField(details, "target");
    REQUIRE(target != nullptr);
    CHECK((*target)["kind"] == "choice");
    CHECK((*target)["value"] == "function:f1");
    CHECK(hasChoice(*target, ""));
    CHECK(hasChoice(*target, "function:f1"));
    CHECK(hasChoice(*target, "function:f2"));
    CHECK(hasChoice(*target, "event:n2"));
    CHECK(hasChoice(*target, "library:library.gsbp:reload"));
    CHECK(hasChoice(*target, "library:library.ts:burst"));
    CHECK((*target)["choices"].size() == 6);

    const gs::bp::Outcome renamed = fixture.blueprint->editDetail("g1", "n9", "target", "event:fired");
    REQUIRE(renamed.ok());
    fixture.adopt(renamed);
    CHECK(fixture.data("n9")["target"] == "event:fired");
    CHECK(fixture.spec("n9").title == "Create Event fired");

    const gs::bp::Outcome refused = fixture.blueprint->editDetail("g1", "n9", "target", "function:nope");
    CHECK_FALSE(refused.ok());
    CHECK(refused.reason.find("does not exist") != std::string::npos);

    const gs::bp::Outcome cleared = fixture.blueprint->editDetail("g1", "n9", "target", "");
    REQUIRE(cleared.ok());
    fixture.adopt(cleared);
    CHECK(fixture.data("n9")["target"] == "");
    CHECK(fixture.spec("n9").title == "Create Event None");
}

TEST_CASE("R10: a create event block compiles to a callable delegate of the function, the event or the library")
{
    Fixture fixture;
    const gs::bp::CompileResult result = compileOf(*fixture.asset, *fixture.context);
    INFO(textsOf(result));
    REQUIRE(result.ok);
    const std::string& javascript = result.javascript;
    CHECK(javascript.find("function __bpPn9(__f, __e) {") != std::string::npos);
    CHECK(javascript.find("__bp.delegates.of((...__a) => __bp.delegates.value(__bpFf1(__bp.delegates.frame(__f), "
                          "...__a), \"p5\"))")
          != std::string::npos);
    CHECK(javascript.find("return { delegate: __bpEn2 };") != std::string::npos);
    CHECK(javascript.find("__bp.delegates.of((...__a) => __bp.delegates.value(__bpFf2(__bp.delegates.frame(__f), "
                          "...__a), \"\"))")
          != std::string::npos);
    CHECK(javascript.find("[\"reload\"](...__a), \"\")") != std::string::npos);
    CHECK(javascript.find("[\"burst\"](...__a))") != std::string::npos);
    CHECK(javascript.find("import * as __bpM0 from \"./library.gsbp\";") != std::string::npos);
    CHECK(javascript.find("import * as __bpM1 from \"./library.ts\";") != std::string::npos);
}

TEST_CASE("R10: a create event block of a component blueprint reads the custom event of its own instance")
{
    Fixture fixture;
    auto component = std::make_shared<gs::bp::Asset>(*fixture.asset);
    component->kind = gs::bp::AssetKind::Component;
    component->component.name = "Comp";
    component->component.base = "builtin:none";
    const gs::bp::CompileResult result = compileOf(*component, *fixture.context, "component.gsbp");
    INFO(textsOf(result));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("return { delegate: __f.self.__bpEn2 };") != std::string::npos);
}

