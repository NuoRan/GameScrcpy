#include "Fixture.h"

#include <gs/bp/Api.h>
#include <gs/bp/Asset.h>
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

gs::bp::NodeSpec specOfType(const gs::bp::Context& context, std::string_view type,
                            nlohmann::json data = nlohmann::json::object(), std::string_view graphId = "g1")
{
    gs::bp::Asset asset = objectsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, graphId);
    REQUIRE(graph != nullptr);
    gs::bp::Node node;
    node.id = "n1";
    node.type = std::string(type);
    node.data = std::move(data);
    node.values = nlohmann::json::object();
    graph->nodes.push_back(std::move(node));
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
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
    const gs::bp::Context context = *bp_test::context();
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
    const gs::bp::Context context = *bp_test::context();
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
    const gs::bp::Context context = *bp_test::context();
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
