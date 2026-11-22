#include "Fixture.h"

#include <gs/bp/Api.h>
#include <gs/bp/Asset.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

gs::bp::Asset objectsAsset()
{
    return bp_test::parse(R"({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "profile",
        "variables": [],
        "structs": [],
        "enums": [],
        "dispatchers": [],
        "graphs": [ { "id": "g1", "kind": "event", "nodes": [], "wires": [] } ]
    })");
}

gs::bp::Asset objectsAssetOf(std::string_view kind)
{
    nlohmann::json file = {{"format", "gamescrcpy.blueprint"},
                           {"version", 1},
                           {"kind", std::string(kind)},
                           {"variables", nlohmann::json::array()},
                           {"structs", nlohmann::json::array()},
                           {"enums", nlohmann::json::array()},
                           {"dispatchers", nlohmann::json::array()},
                           {"graphs", nlohmann::json::array({nlohmann::json{{"id", "g1"},
                                                                           {"kind", "event"},
                                                                           {"nodes", nlohmann::json::array()},
                                                                           {"wires", nlohmann::json::array()}}})}};
    if (kind == "component") {
        file["component"] = {{"name", "Mine"}, {"description", ""}, {"icon", "hold"}, {"category", ""},
                             {"base", "builtin:Hold"}};
    }
    if (kind == "control") {
        file["control"] = "holdF";
    }
    return bp_test::parse(file.dump());
}

void putNode(gs::bp::Asset& asset, std::string id, std::string type, nlohmann::json data = nlohmann::json::object())
{
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    gs::bp::Node node;
    node.id = std::move(id);
    node.type = std::move(type);
    node.data = std::move(data);
    node.values = nlohmann::json::object();
    graph->nodes.push_back(std::move(node));
}

void putWire(gs::bp::Asset& asset, std::string from, std::string fromPin, std::string to, std::string toPin)
{
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    graph->wires.push_back(gs::bp::Wire{.from = gs::bp::PinRef{std::move(from), std::move(fromPin)},
                                        .to = gs::bp::PinRef{std::move(to), std::move(toPin)}});
}

std::string compiledIn(const gs::bp::Asset& asset, const gs::bp::Context& context, std::string_view module)
{
    const gs::bp::CompileResult result = gs::bp::compile(
        asset, context, gs::bp::CompileOptions{.module = std::string(module), .debug = false});
    if (!result.ok) {
        std::string text;
        for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
            text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + "/" + diagnostic.pin + ": "
                  + diagnostic.text + "; ";
        }
        FAIL("the blueprint does not compile: " << text);
    }
    return result.javascript;
}

gs::bp::NodeSpec specOfIn(const gs::bp::Asset& assetIn, const gs::bp::Context& context, std::string_view type,
                          nlohmann::json data = nlohmann::json::object())
{
    gs::bp::Asset asset = assetIn;
    putNode(asset, "n1", std::string(type), std::move(data));
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

gs::bp::NodeSpec specOfType(const gs::bp::Context& context, std::string_view type,
                            nlohmann::json data = nlohmann::json::object(), std::string_view graphId = "g1")
{
    gs::bp::Asset asset = objectsAsset();
    putNode(asset, "n1", std::string(type), std::move(data));
    gs::bp::Graph* graph = gs::bp::findGraph(asset, graphId);
    REQUIRE(graph != nullptr);
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

std::shared_ptr<gs::bp::Context> objectLabelsContext()
{
    static bp_test::KeyLabels labels = [] {
        bp_test::KeyLabels made;
        made.missingIsEmpty = true;
        made.texts["type:Component"] = "Component";
        made.texts["type:Finger"] = "Finger";
        made.texts["Component.enabled"] = "Enabled";
        made.texts["Component.onPress"] = "On Pressed";
        made.texts["Finger.move"] = "Move To";
        made.texts["node:objectGet"] = "Get %1";
        made.texts["node:objectSet"] = "Set %1";
        made.texts["param:Finger.move.x"] = "At X";
        made.texts["param:durationMs"] = "Time (ms)";
        return made;
    }();
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    context->labels = &labels;
    return context;
}

std::string pinIds(const std::vector<gs::bp::PinSpec>& pins)
{
    std::string text;
    for (const gs::bp::PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin.id;
    }
    return text;
}

std::string typeOf(const gs::bp::NodeSpec& spec, std::string_view id)
{
    if (const gs::bp::PinSpec* pin = gs::bp::inputPin(spec, id)) {
        return pin->type;
    }
    if (const gs::bp::PinSpec* pin = gs::bp::outputPin(spec, id)) {
        return pin->type;
    }
    return std::string();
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

const gs::bp::CatalogEntry* entryOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

bool hasCode(const std::vector<gs::bp::Diagnostic>& diagnostics, std::string_view code)
{
    for (const gs::bp::Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.code == code) {
            return true;
        }
    }
    return false;
}

}

TEST_CASE("R10: object.call takes a target of the owner's type and the member's parameters")
{
    const gs::bp::Context context = *objectLabelsContext();
    const gs::bp::NodeSpec move =
        specOfType(context, "object.call", {{"owner", "Finger"}, {"member", "move"}});
    REQUIRE(move.known);
    CHECK(move.problem.empty());
    CHECK(move.latent);
    CHECK_FALSE(move.pure);
    CHECK(pinIds(move.inputs) == "exec,target,x,y,durationMs");
    CHECK(pinIds(move.outputs) == "then");
    CHECK(typeOf(move, "target") == "object:Finger");
    CHECK(typeOf(move, "x") == "point");
    CHECK(typeOf(move, "y") == "float");
    CHECK(typeOf(move, "durationMs") == "duration");
    CHECK(move.title.starts_with("Finger · "));

    const gs::bp::NodeSpec dispose =
        specOfType(context, "object.call", {{"owner", "Subscription"}, {"member", "dispose"}});
    CHECK(dispose.problem.empty());
    CHECK_FALSE(dispose.latent);
    CHECK(pinIds(dispose.inputs) == "exec,target");
    CHECK(pinIds(dispose.outputs) == "then");
    CHECK(typeOf(dispose, "target") == "object:Subscription");

    const gs::bp::NodeSpec save =
        specOfType(context, "object.call", {{"owner", "CapturedImage"}, {"member", "save"}});
    CHECK(save.problem.empty());
    CHECK(save.latent);
    CHECK(pinIds(save.inputs) == "exec,target,name");
    CHECK(typeOf(save, "target") == "object:CapturedImage");
    CHECK(typeOf(save, "name") == "text");

    const gs::bp::NodeSpec json =
        specOfType(context, "object.call", {{"owner", "NetResponse"}, {"member", "json"}});
    CHECK(json.problem.empty());
    CHECK_FALSE(json.latent);
    CHECK(pinIds(json.inputs) == "exec,target");
    CHECK(pinIds(json.outputs) == "then,result");
    CHECK(typeOf(json, "target") == "object:NetResponse");
}

TEST_CASE("R10: object.get reads a property and object.set writes one")
{
    const gs::bp::Context context = *bp_test::context();
    const gs::bp::NodeSpec read =
        specOfType(context, "object.get", {{"owner", "Component"}, {"member", "enabled"}});
    CHECK(read.problem.empty());
    CHECK(read.pure);
    CHECK(pinIds(read.inputs) == "target");
    CHECK(pinIds(read.outputs) == "result");
    CHECK(typeOf(read, "target") == "component");
    CHECK(typeOf(read, "result") == "bool");

    const gs::bp::NodeSpec write =
        specOfType(context, "object.set", {{"owner", "Component"}, {"member", "enabled"}});
    CHECK(write.problem.empty());
    CHECK_FALSE(write.pure);
    CHECK(pinIds(write.inputs) == "exec,target,value");
    CHECK(pinIds(write.outputs) == "then");
    CHECK(typeOf(write, "value") == "bool");

    const gs::bp::NodeSpec text =
        specOfType(context, "object.get", {{"owner", "NetResponse"}, {"member", "text"}});
    CHECK(text.problem.empty());
    CHECK(pinIds(text.outputs) == "result");
    CHECK(typeOf(text, "target") == "object:NetResponse");
    CHECK(typeOf(text, "result") == "text");

    const gs::bp::NodeSpec readonly =
        specOfType(context, "object.set", {{"owner", "CapturedImage"}, {"member", "width"}});
    CHECK_FALSE(readonly.problem.empty());
    CHECK(pinIds(readonly.inputs) == "exec,target,value");
}

TEST_CASE("R10: object.bind takes a delegate and gives a subscription")
{
    const gs::bp::Context context = *bp_test::context();
    const gs::bp::NodeSpec press =
        specOfType(context, "object.bind", {{"owner", "Component"}, {"event", "onPress"}});
    REQUIRE(press.known);
    CHECK(press.problem.empty());
    CHECK_FALSE(press.pure);
    CHECK_FALSE(press.latent);
    CHECK(pinIds(press.inputs) == "exec,target,options,delegate");
    CHECK(pinIds(press.outputs) == "then,subscription");
    CHECK(typeOf(press, "target") == "component");
    CHECK(typeOf(press, "delegate") == "object:Delegate");
    CHECK(typeOf(press, "subscription") == "object:Subscription");

    const gs::bp::NodeSpec data =
        specOfType(context, "object.bind", {{"owner", "SerialDevice"}, {"event", "onData"}});
    CHECK(data.problem.empty());
    CHECK(pinIds(data.inputs) == "exec,target,options,delegate");
    CHECK(typeOf(data, "target") == "object:SerialDevice");

    const gs::bp::NodeSpec panel =
        specOfType(context, "object.bind", {{"owner", "UiPanel"}, {"event", "on"}});
    CHECK(panel.problem.empty());
    CHECK(pinIds(panel.inputs) == "exec,target,type,options,delegate");
    CHECK(typeOf(panel, "type") == "text");
    CHECK(typeOf(panel, "target") == "object:UiPanel");

    const gs::bp::NodeSpec subscription =
        specOfType(context, "object.bind", {{"owner", "BleDevice"}, {"event", "subscribe"}});
    CHECK(subscription.problem.empty());
    CHECK(subscription.latent);
    CHECK(pinIds(subscription.inputs) == "exec,target,service,characteristic,options,delegate");
    CHECK(pinIds(subscription.outputs) == "then,subscription");

    const gs::bp::NodeSpec wrong =
        specOfType(context, "object.bind", {{"owner", "Finger"}, {"event", "down"}});
    CHECK_FALSE(wrong.problem.empty());
}

TEST_CASE("R10: the members of an API value have no target")
{
    const gs::bp::Context context = *objectLabelsContext();
    const gs::bp::NodeSpec call = specOfType(context, "object.call", {{"owner", "ext"}, {"member", "call"}});
    CHECK(call.problem.empty());
    CHECK(call.latent);
    CHECK(pinIds(call.inputs) == "exec,service,args");
    CHECK(pinIds(call.outputs) == "then,result");
    CHECK(typeOf(call, "service") == "text");
    CHECK(typeOf(call, "args") == "any");
    CHECK(typeOf(call, "result") == "any");
    CHECK(call.title.starts_with("ext · "));

    const gs::bp::NodeSpec set = specOfType(context, "object.call", {{"owner", "globals"}, {"member", "set"}});
    CHECK(set.problem.empty());
    CHECK_FALSE(set.latent);
    CHECK(pinIds(set.inputs) == "exec,name,value");
    CHECK(pinIds(set.outputs) == "then");
    CHECK(typeOf(set, "name") == "text");

    const gs::bp::NodeSpec gone = specOfType(context, "object.call", {{"owner", "vars"}, {"member", "get"}});
    CHECK_FALSE(gone.problem.empty());
    CHECK(pinIds(gone.inputs) == "exec,target");
}

TEST_CASE("R10: the picker lists the members of the API objects")
{
    const gs::bp::Context context = *objectLabelsContext();
    gs::bp::Asset asset = objectsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, context, "", "", "");
    CHECK(hasEntry(all, "object.call:Finger:move"));
    CHECK(hasEntry(all, "object.call:Subscription:dispose"));
    CHECK(hasEntry(all, "object.get:NetResponse:text"));
    CHECK(hasEntry(all, "object.get:Component:enabled"));
    CHECK(hasEntry(all, "object.set:Component:enabled"));
    CHECK(hasEntry(all, "object.bind:Component:onPress"));
    CHECK(hasEntry(all, "object.bind:BleDevice:subscribe"));
    CHECK_FALSE(hasEntry(all, "object.call:BleDevice:subscribe"));
    CHECK(hasEntry(all, "object.call:ext:call"));
    CHECK(hasEntry(all, "object.call:globals:set"));
    CHECK_FALSE(hasEntry(all, "object.get:CapturedImage:save"));
    CHECK_FALSE(hasEntry(all, "object.call:Tap:tap"));
    CHECK_FALSE(hasEntry(all, "object.call:Component:setup"));
    CHECK_FALSE(hasEntry(all, "object.call:Component:child"));
    CHECK_FALSE(hasEntry(all, "object.call:Globals:get"));
    const gs::bp::CatalogEntry* move = entryOf(all, "object.call:Finger:move");
    REQUIRE(move != nullptr);
    CHECK(move->group == "objects");
    CHECK(move->node.type == "object.call");
    CHECK(move->node.data["owner"] == "Finger");
    CHECK(move->node.data["member"] == "move");
    CHECK(move->title.starts_with("Finger · "));
    for (const gs::bp::CatalogEntry& entry : all) {
        CHECK_FALSE(entry.id.starts_with("object.call:ComponentClass:"));
        CHECK_FALSE(entry.id.starts_with("object.call:Hold:"));
    }

    gs::bp::Node down;
    down.id = "n2";
    down.type = "call.api";
    down.data = nlohmann::json{{"member", "touch.down"}};
    down.values = nlohmann::json::object();
    down.values["x"] = nlohmann::json{{"x", 0.2}, {"y", 0.3}};
    graph->nodes.push_back(std::move(down));
    const std::vector<gs::bp::CatalogEntry> fromFinger = gs::bp::catalog(asset, *graph, context, "n2", "result", "");
    const gs::bp::CatalogEntry* carried = entryOf(fromFinger, "object.call:Finger:move");
    REQUIRE(carried != nullptr);
    CHECK(carried->pin == "target");
    CHECK(hasEntry(fromFinger, "object.get:Finger:down"));
    CHECK_FALSE(hasEntry(fromFinger, "object.call:CapturedImage:save"));
}

TEST_CASE("R10: object blocks and the picker read type and member names from the labels")
{
    const gs::bp::Context context = *objectLabelsContext();
    const gs::bp::NodeSpec read =
        specOfType(context, "object.get", {{"owner", "Component"}, {"member", "enabled"}});
    CHECK(read.title == "Get Component · Enabled");
    CHECK(read.subtitle == "Component");
    const gs::bp::NodeSpec write =
        specOfType(context, "object.set", {{"owner", "Component"}, {"member", "enabled"}});
    CHECK(write.title == "Set Component · Enabled");
    const gs::bp::NodeSpec call = specOfType(context, "object.call", {{"owner", "Finger"}, {"member", "move"}});
    CHECK(call.title == "Finger · Move To");
    const gs::bp::NodeSpec press =
        specOfType(context, "object.bind", {{"owner", "Component"}, {"event", "onPress"}});
    CHECK(press.title == "Component · On Pressed");

    gs::bp::Asset asset = objectsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, context, "", "", "");
    const gs::bp::CatalogEntry* get = entryOf(all, "object.get:Component:enabled");
    REQUIRE(get != nullptr);
    CHECK(get->title == "Get Component · Enabled");
    const gs::bp::CatalogEntry* set = entryOf(all, "object.set:Component:enabled");
    REQUIRE(set != nullptr);
    CHECK(set->title == "Set Component · Enabled");
    const gs::bp::CatalogEntry* move = entryOf(all, "object.call:Finger:move");
    REQUIRE(move != nullptr);
    CHECK(move->title == "Finger · Move To");
    const gs::bp::CatalogEntry* bind = entryOf(all, "object.bind:Component:onPress");
    REQUIRE(bind != nullptr);
    CHECK(bind->title == "Component · On Pressed");
}

TEST_CASE("R10: the parameters of an object member read their names from the labels")
{
    const gs::bp::Context context = *objectLabelsContext();
    const gs::bp::NodeSpec move = specOfType(context, "object.call", {{"owner", "Finger"}, {"member", "move"}});
    const gs::bp::PinSpec* x = gs::bp::inputPin(move, "x");
    REQUIRE(x != nullptr);
    CHECK(x->label == "At X");
    const gs::bp::PinSpec* duration = gs::bp::inputPin(move, "durationMs");
    REQUIRE(duration != nullptr);
    CHECK(duration->label == "Time (ms)");
    const gs::bp::PinSpec* y = gs::bp::inputPin(move, "y");
    REQUIRE(y != nullptr);
    CHECK(y->label == "y");
}

TEST_CASE("R10: an object output fits an object input of a base interface")
{
    const std::shared_ptr<const gs::bp::Api> api = bp_test::api();
    CHECK(gs::bp::fit("object:SerialDevice", "object:HardwareDevice", api.get()) == gs::bp::Fit::Same);
    CHECK(gs::bp::fit("object:HidDevice", "object:HardwareDevice", api.get()) == gs::bp::Fit::Same);
    CHECK(gs::bp::fit("object:HardwareDevice", "object:SerialDevice", api.get()) == gs::bp::Fit::None);
    CHECK(gs::bp::fit("object:Finger", "object:CapturedImage", api.get()) == gs::bp::Fit::None);
    CHECK(gs::bp::fit("object:PadStick", "component", api.get()) == gs::bp::Fit::Same);
    CHECK(gs::bp::fit("object:SerialDevice", "object:HardwareDevice") == gs::bp::Fit::None);
    CHECK(gs::bp::fit("list<object:SerialDevice>", "list<object:HardwareDevice>", api.get()) == gs::bp::Fit::Same);
    CHECK(gs::bp::fit("any", "object:Finger", api.get()) == gs::bp::Fit::Wildcard);
}

TEST_CASE("R10: object blocks that do not match the member are reported")
{
    const gs::bp::Context context = *bp_test::context();
    gs::bp::Asset asset = objectsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const auto add = [graph](std::string id, std::string type, nlohmann::json data) {
        gs::bp::Node node;
        node.id = std::move(id);
        node.type = std::move(type);
        node.data = std::move(data);
        node.values = nlohmann::json::object();
        graph->nodes.push_back(std::move(node));
    };
    add("n1", "object.call", {{"owner", "Finger"}, {"member", "nope"}});
    add("n2", "object.set", {{"owner", "CapturedImage"}, {"member", "width"}});
    add("n3", "object.get", {{"owner", "Finger"}, {"member", "move"}});
    add("n4", "object.bind", {{"owner", "Finger"}, {"event", "down"}});
    add("n5", "object.call", {{"owner", "Nowhere"}, {"member", "x"}});
    const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, context);
    CHECK(hasCode(diagnostics, "bp.missingMember"));
    CHECK(hasCode(diagnostics, "bp.readOnlyMember"));
    CHECK(hasCode(diagnostics, "bp.notProperty"));
    CHECK(hasCode(diagnostics, "bp.notEvent"));
}

TEST_CASE("R10: the self block stands for the component or control a blueprint runs as")
{
    const std::shared_ptr<gs::bp::Context> component = bp_test::context("component.gsbp");
    component->baseShape = "Hold";
    const gs::bp::NodeSpec inComponent = specOfIn(objectsAssetOf("component"), *component, "self");
    REQUIRE(inComponent.known);
    CHECK(inComponent.problem.empty());
    CHECK(inComponent.pure);
    CHECK(pinIds(inComponent.inputs).empty());
    CHECK(pinIds(inComponent.outputs) == "self");
    CHECK(typeOf(inComponent, "self") == "component");
    CHECK(inComponent.subtitle == "Hold");

    const gs::bp::NodeSpec inControl =
        specOfIn(objectsAssetOf("control"), *bp_test::context("controls/holdF.gsbp"), "self");
    CHECK(inControl.problem.empty());
    CHECK(inControl.pure);
    CHECK(pinIds(inControl.outputs) == "self");
    CHECK(typeOf(inControl, "self") == "component");
    CHECK(inControl.subtitle == "Hold");

    const gs::bp::NodeSpec inProfile = specOfIn(objectsAsset(), *bp_test::context(), "self");
    CHECK_FALSE(inProfile.problem.empty());
    CHECK(pinIds(inProfile.outputs) == "self");

    gs::bp::Asset profile = objectsAsset();
    putNode(profile, "s1", "self");
    CHECK(hasCode(gs::bp::validate(profile, *bp_test::context()), "bp.selfHere"));

    gs::bp::Asset own = objectsAssetOf("component");
    putNode(own, "s1", "self");
    CHECK_FALSE(hasCode(gs::bp::validate(own, *component), "bp.selfHere"));
}

TEST_CASE("R10: the picker offers self in a component or control blueprint only")
{
    const std::shared_ptr<gs::bp::Context> component = bp_test::context("component.gsbp");
    component->baseShape = "Hold";
    gs::bp::Asset asset = objectsAssetOf("component");
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, *component, "", "", "");
    const gs::bp::CatalogEntry* self = entryOf(all, "self");
    REQUIRE(self != nullptr);
    CHECK(self->node.type == "self");
    CHECK(self->group == "objects");
    CHECK(self->node.data == nlohmann::json::object());

    gs::bp::Asset control = objectsAssetOf("control");
    gs::bp::Graph* controlGraph = gs::bp::findGraph(control, "g1");
    REQUIRE(controlGraph != nullptr);
    CHECK(hasEntry(gs::bp::catalog(control, *controlGraph, *bp_test::context("controls/holdF.gsbp"), "", "", ""),
                   "self"));

    gs::bp::Asset profile = objectsAsset();
    gs::bp::Graph* profileGraph = gs::bp::findGraph(profile, "g1");
    REQUIRE(profileGraph != nullptr);
    CHECK_FALSE(
        hasEntry(gs::bp::catalog(profile, *profileGraph, *bp_test::context(), "", "", ""), "self"));
}

TEST_CASE("R10: an object target that is left empty points at self")
{
    const auto targetOptional = [](const gs::bp::NodeSpec& spec) {
        const gs::bp::PinSpec* pin = gs::bp::inputPin(spec, "target");
        return pin != nullptr && pin->optional;
    };
    const std::shared_ptr<gs::bp::Context> component = bp_test::context("component.gsbp");
    component->baseShape = "Hold";
    CHECK(targetOptional(
        specOfIn(objectsAssetOf("component"), *component, "object.get", {{"owner", "Component"}, {"member", "name"}})));
    CHECK_FALSE(targetOptional(
        specOfIn(objectsAsset(), *bp_test::context(), "object.get", {{"owner", "Component"}, {"member", "name"}})));

    const std::shared_ptr<gs::bp::Context> control = bp_test::context("controls/holdF.gsbp");
    CHECK(targetOptional(
        specOfIn(objectsAssetOf("control"), *control, "object.call", {{"owner", "Component"}, {"member", "press"}})));
    CHECK_FALSE(
        targetOptional(specOfIn(objectsAssetOf("control"), *control, "object.get", {{"owner", "Finger"},
                                                                                     {"member", "down"}})));
    CHECK_FALSE(
        targetOptional(specOfIn(objectsAssetOf("component"), *component, "object.call", {{"owner", "Finger"},
                                                                                           {"member", "move"}})));

    gs::bp::Asset own = objectsAssetOf("component");
    putNode(own, "n1", "event.load");
    putNode(own, "n2", "object.get", {{"owner", "Component"}, {"member", "name"}});
    putNode(own, "n3", "call.api", {{"member", "ui.toast"}});
    putWire(own, "n1", "then", "n3", "exec");
    putWire(own, "n2", "result", "n3", "message");
    CHECK(compiledIn(own, *component, "component.gsbp").find("__ot = __f.self") != std::string::npos);

    gs::bp::Asset placed = objectsAssetOf("control");
    putNode(placed, "n1", "event.load");
    putNode(placed, "n2", "object.get", {{"owner", "Component"}, {"member", "name"}});
    putNode(placed, "n3", "call.api", {{"member", "ui.toast"}});
    putWire(placed, "n1", "then", "n3", "exec");
    putWire(placed, "n2", "result", "n3", "message");
    const std::string controlText = compiledIn(placed, *control, "controls/holdF.gsbp");
    CHECK(controlText.find("__ot = globalThis.controls[\"holdF\"]") != std::string::npos);
}

TEST_CASE("R10: the picker offers a finger only for a component placed in the profile")
{
    const std::shared_ptr<gs::bp::Context> context = bp_test::context();
    context->controls.push_back(
        {.id = "part", .name = "Part", .type = "Component", .key = {}, .component = "mine/part", .settings = {}});
    gs::bp::Asset asset = objectsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, *context, "", "", "");
    CHECK(hasEntry(all, "get.control:part:finger"));
    CHECK_FALSE(hasEntry(all, "get.control:tapG:finger"));
    CHECK_FALSE(hasEntry(all, "get.control:holdF:finger"));
    CHECK(hasEntry(all, "get.control:tapG:enabled"));
}
