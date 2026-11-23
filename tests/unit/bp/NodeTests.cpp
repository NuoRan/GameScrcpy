#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {

gs::bp::Asset baseAsset()
{
    return bp_test::parse(R"({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "component",
        "component": { "name": "C", "description": "", "icon": "hold", "category": "", "base": "builtin:Hold" },
        "variables": [ { "id": "v1", "name": "In car", "type": "bool", "default": false } ],
        "structs": [ { "id": "t1", "name": "Target", "fields": [
            { "id": "p1", "name": "spot", "type": "point" },
            { "id": "p2", "name": "speed", "type": "float", "default": 1.5 } ] } ],
        "enums": [ { "id": "t2", "name": "Mode", "options": ["idle", "fight"] } ],
        "dispatchers": [ { "id": "d1", "name": "changed", "params": [ { "id": "p3", "name": "on", "type": "bool" } ],
                           "public": true } ],
        "graphs": [
            { "id": "g1", "kind": "event", "nodes": [ { "id": "n2", "type": "event.custom",
                "data": { "name": "fired", "params": [ { "id": "p6", "name": "count", "type": "int" } ],
                          "public": true } } ] },
            { "id": "f1", "kind": "function", "name": "combo",
              "inputs": [ { "id": "p4", "name": "times", "type": "int", "default": 3 } ],
              "outputs": [ { "id": "p5", "name": "done", "type": "bool" } ] },
            { "id": "m1", "kind": "machine", "name": "idle" },
            { "id": "s1", "kind": "state", "name": "lobby", "machine": "m1" }
        ]
    })");
}

gs::bp::Context baseContext()
{
    gs::bp::Context context = *bp_test::context();
    gs::bp::External library;
    library.file = "library.ts";
    library.name = "burst";
    library.kind = gs::bp::ExternalKind::Function;
    library.signature.inputs = {gs::bp::Param{.id = "times", .name = "times", .type = "int"}};
    library.signature.outputs = {gs::bp::Param{.id = "result", .name = "result", .type = "any"}};
    context.external.push_back(std::move(library));
    gs::bp::External blueprint;
    blueprint.file = "library.gsbp";
    blueprint.name = "reload";
    blueprint.kind = gs::bp::ExternalKind::Function;
    blueprint.signature.latent = true;
    context.external.push_back(std::move(blueprint));
    return context;
}

gs::bp::NodeSpec specOfNode(const gs::bp::Context& context, std::string_view type, nlohmann::json data = nullptr,
                            std::string_view graphId = "g1")
{
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, graphId);
    gs::bp::Node node;
    node.id = "n1";
    node.type = std::string(type);
    node.values = nlohmann::json::object();
    if (!data.is_null()) {
        node.data = std::move(data);
    }
    graph->nodes.push_back(std::move(node));
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

std::string joinIds(const std::vector<gs::bp::PinSpec>& pins)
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

std::string joinIds(const std::vector<std::string>& pins)
{
    std::string text;
    for (const std::string& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin;
    }
    return text;
}

struct Case {
    std::string_view type;
    nlohmann::json data;
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
    std::string_view graph = "g1";
};

}

TEST_CASE("R10: every built-in node has the pins of the contract")
{
    const gs::bp::Context context = baseContext();
    const std::vector<Case> cases{
        {"event.load", nullptr, {}, {"then"}, "g1"},
        {"event.key", nlohmann::json{{"key", "F"}, {"trigger", "onTap"}}, {}, {"then", "key", "heldMs"}, "g1"},
        {"event.control", nlohmann::json{{"control", "holdF"}, {"event", "onPress"}}, {}, {"then", "control"}, "g1"},
        {"event.api", nlohmann::json{{"member", "every"}}, {"intervalMs"}, {"then", "subscription"}, "g1"},
        {"event.custom", nlohmann::json{{"name", "x"}, {"params", nlohmann::json::array()}}, {},
         {"then", "delegate"}, "g1"},
        {"event.task", nullptr, {}, {"then"}, "g1"},
        {"event.ready", nullptr, {}, {"then"}, "g1"},
        {"event.override", nlohmann::json{{"event", "onPress"}}, {}, {"then", "control"}, "g1"},
        {"default.action", nullptr, {"exec"}, {"then"}, "g1"},
        {"function.entry", nullptr, {}, {"then", "p4"}, "f1"},
        {"function.return", nullptr, {"exec", "p5"}, {}, "f1"},
        {"machine.state", nlohmann::json{{"state", "s1"}, {"start", true}}, {"in"}, {"out"}, "m1"},
        {"state.entry", nullptr, {}, {"then"}, "s1"},
        {"state.goto", nlohmann::json{{"state", "s1"}}, {"exec", "reason"}, {}, "s1"},
        {"state.finish", nullptr, {"exec"}, {}, "s1"},
        {"flow.branch", nullptr, {"exec", "condition"}, {"true", "false"}, "g1"},
        {"flow.sequence", nlohmann::json{{"count", 3}}, {"exec"}, {"o0", "o1", "o2"}, "g1"},
        {"flow.forEach", nullptr, {"exec", "list"}, {"body", "item", "index", "done"}, "g1"},
        {"flow.forLoop", nullptr, {"exec", "first", "last"}, {"body", "index", "done"}, "g1"},
        {"flow.while", nullptr, {"exec", "condition"}, {"body", "done"}, "g1"},
        {"flow.break", nullptr, {"exec"}, {}, "g1"},
        {"flow.doOnce", nlohmann::json{{"startClosed", false}}, {"exec", "reset"}, {"then"}, "g1"},
        {"flow.doN", nullptr, {"exec", "n", "reset"}, {"then", "counter"}, "g1"},
        {"flow.flipFlop", nullptr, {"exec"}, {"a", "b", "isA"}, "g1"},
        {"flow.gate", nlohmann::json{{"startClosed", false}}, {"enter", "open", "close", "toggle"}, {"exit"}, "g1"},
        {"flow.multiGate", nlohmann::json{{"count", 2}}, {"exec", "reset"}, {"o0", "o1"}, "g1"},
        {"flow.switch", nlohmann::json{{"on", "int"}, {"cases", nlohmann::json::array({1, 2})}}, {"exec", "value"},
         {"c0", "c1", "default"}, "g1"},
        {"flow.switch", nlohmann::json{{"on", "enum:t2"}, {"cases", nlohmann::json::array()}}, {"exec", "value"},
         {"c0", "c1", "default"}, "g1"},
        {"flow.delay", nullptr, {"exec", "duration"}, {"then"}, "g1"},
        {"flow.retriggerableDelay", nullptr, {"exec", "duration"}, {"then"}, "g1"},
        {"flow.stop", nullptr, {"exec"}, {}, "g1"},
        {"flow.machine", nlohmann::json{{"machine", "m1"}}, {"exec"}, {"then"}, "g1"},
        {"var.get", nlohmann::json{{"variable", "v1"}}, {}, {"value"}, "g1"},
        {"var.set", nlohmann::json{{"variable", "v1"}}, {"exec", "value"}, {"then", "result"}, "g1"},
        {"convert", nlohmann::json{{"from", "int"}, {"to", "text"}}, {"value"}, {"result"}, "g1"},
        {"select", nullptr, {"condition", "whenTrue", "whenFalse"}, {"result"}, "g1"},
        {"math.expression", nlohmann::json{{"expression", "a + b * 2"}}, {"a", "b"}, {"result"}, "g1"},
        {"struct.make", nlohmann::json{{"struct", "t1"}}, {"p1", "p2"}, {"value"}, "g1"},
        {"struct.break", nlohmann::json{{"struct", "t1"}}, {"value"}, {"p1", "p2"}, "g1"},
        {"enum.value", nlohmann::json{{"enum", "t2"}, {"option", "idle"}}, {}, {"value"}, "g1"},
        {"reroute", nullptr, {"in"}, {"out"}, "g1"},
        {"call.api", nlohmann::json{{"member", "touch.tap"}}, {"exec", "x", "y", "durationMs"}, {"then"}, "g1"},
        {"get.api", nlohmann::json{{"member", "Finger.down"}}, {"object"}, {"value"}, "g1"},
        {"set.api", nlohmann::json{{"member", "Component.enabled"}}, {"exec", "object", "value"}, {"then"}, "g1"},
        {"call.control", nlohmann::json{{"control", "holdF"}, {"member", "press"}}, {"exec"}, {"then"}, "g1"},
        {"get.control", nlohmann::json{{"control", "holdF"}, {"member", "enabled"}}, {}, {"value"}, "g1"},
        {"set.control", nlohmann::json{{"control", "holdF"}, {"member", "enabled"}}, {"exec", "value"}, {"then"}, "g1"},
        {"call.function", nlohmann::json{{"function", "f1"}}, {"exec", "p4"}, {"then", "p5"}, "g1"},
        {"call.library", nlohmann::json{{"file", "library.ts"}, {"name", "burst"}}, {"exec", "times"},
         {"then", "result"}, "g1"},
        {"call.blueprint", nlohmann::json{{"file", "library.gsbp"}, {"name", "reload"}}, {"exec"}, {"then"}, "g1"},
        {"call.event", nlohmann::json{{"event", "n2"}}, {"exec", "p6"}, {"then"}, "g1"},
        {"dispatcher.call", nlohmann::json{{"dispatcher", "d1"}}, {"exec", "p3"}, {"then"}, "g1"},
        {"dispatcher.bind", nlohmann::json{{"dispatcher", "d1"}}, {"exec", "event"}, {"then"}, "g1"},
        {"dispatcher.unbind", nlohmann::json{{"dispatcher", "d1"}}, {"exec", "event"}, {"then"}, "g1"},
        {"dispatcher.unbindAll", nlohmann::json{{"dispatcher", "d1"}}, {"exec"}, {"then"}, "g1"},
    };
    for (const Case& item : cases) {
        CAPTURE(item.type);
        const gs::bp::NodeSpec spec = specOfNode(context, item.type, item.data, item.graph);
        CHECK(spec.known);
        CHECK(joinIds(spec.inputs) == joinIds(item.inputs));
        CHECK(joinIds(spec.outputs) == joinIds(item.outputs));
    }
}

TEST_CASE("R10: the pins of API members carry the types and the defaults of the declaration")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec tap = specOfNode(context, "call.api", nlohmann::json{{"member", "touch.tap"}});
    REQUIRE(tap.inputs.size() == 4);
    CHECK(tap.inputs[0].exec);
    CHECK(tap.inputs[1].type == "point");
    CHECK(tap.inputs[2].type == "float");
    CHECK(tap.inputs[2].optional);
    CHECK(tap.inputs[3].type == "duration");
    CHECK(tap.inputs[3].optional);
    CHECK(tap.inputs[3].editor == "duration");
    CHECK(tap.latent);
    CHECK(tap.outputs.size() == 1);

    const gs::bp::NodeSpec find = specOfNode(context, "call.api", nlohmann::json{{"member", "vision.find"}});
    REQUIRE(find.inputs.size() == 3);
    CHECK(find.inputs[0].exec);
    CHECK(find.inputs[1].type == "image");
    CHECK(find.inputs[2].type == "object:FindOptions");
    CHECK(find.inputs[2].optional);
    REQUIRE(find.outputs.size() == 7);
    CHECK(find.outputs[1].id == "result");
    CHECK(find.outputs[1].type == "point");
    CHECK(joinIds(find.outputs) == "then,result,x,y,width,height,score");
    CHECK(find.outputs[2].type == "float");
    CHECK(find.title != "vision.find");

    const gs::bp::NodeSpec swipe = specOfNode(context, "call.api", nlohmann::json{{"member", "touch.swipe"}});
    CHECK(joinIds(swipe.inputs) == "exec,fromX,fromY,toX,toY,durationMs");
    CHECK(swipe.inputs[1].type == "point");
    CHECK(swipe.inputs[3].type == "float");
    CHECK(swipe.inputs[4].optional);
    CHECK(swipe.inputs[5].type == "duration");

    const gs::bp::NodeSpec numbers =
        specOfNode(context, "call.api", nlohmann::json{{"member", "touch.swipe"}, {"overload", 0}});
    CHECK(joinIds(numbers.inputs) == "exec,fromX,fromY,toX,toY,durationMs");
    CHECK(numbers.inputs[1].type == "float");
    CHECK_FALSE(numbers.inputs[4].optional);
    CHECK(numbers.inputs[5].optional);

    const gs::bp::NodeSpec points =
        specOfNode(context, "call.api", nlohmann::json{{"member", "touch.swipe"}, {"overload", 1}});
    CHECK(joinIds(points.inputs) == "exec,from,to,durationMs");
    CHECK(points.inputs[1].type == "point");
    CHECK(points.inputs[2].type == "point");

    const gs::bp::NodeSpec capture = specOfNode(context, "call.api", nlohmann::json{{"member", "vision.capture"}});
    REQUIRE(capture.outputs.size() == 5);
    CHECK(capture.outputs[1].id == "result");
    CHECK(capture.outputs[1].type == "object:CapturedImage");
    CHECK(capture.outputs[2].id == "region");
    CHECK(capture.outputs[3].id == "width");
    CHECK(capture.outputs[4].id == "height");

    const gs::bp::NodeSpec sleep = specOfNode(context, "call.api", nlohmann::json{{"member", "sleep"}});
    CHECK(sleep.title != "sleep");
    CHECK(sleep.latent);
    CHECK(sleep.inputs[1].type == "duration");

    const gs::bp::NodeSpec missing = specOfNode(context, "call.api", nlohmann::json{{"member", "touch.nothing"}});
    CHECK_FALSE(missing.problem.empty());
}

TEST_CASE("R10: keys, controls and events hand over their payload")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec key = specOfNode(context, "event.key", nlohmann::json{{"key", "F"}, {"trigger", "onLongPress"}});
    CHECK(joinIds(key.outputs) == "then,key,heldMs");
    CHECK(key.outputs[1].type == "key");
    CHECK(key.outputs[2].type == "duration");

    const gs::bp::NodeSpec press =
        specOfNode(context, "event.control", nlohmann::json{{"control", "holdF"}, {"event", "onPress"}});
    CHECK(joinIds(press.outputs) == "then,control");
    CHECK(press.outputs[1].type == "text");

    const gs::bp::NodeSpec watch = specOfNode(context, "event.api", nlohmann::json{{"member", "vision.watch"}});
    CHECK(joinIds(watch.inputs) == "image");
    CHECK(joinIds(watch.outputs) == "then,subscription,x,y,width,height,score");
    CHECK(watch.outputs[1].type == "object:Subscription");

    const gs::bp::NodeSpec gone =
        specOfNode(context, "event.control", nlohmann::json{{"control", "nope"}, {"event", "onPress"}});
    CHECK_FALSE(gone.problem.empty());
}

TEST_CASE("R10: a member that takes a handler and returns a promise handle is an event")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::Api& api = *context.api;
    const gs::bp::ApiMember* speech = api.find("speech.listen");
    REQUIRE(speech != nullptr);
    CHECK(gs::bp::isEventMember(api, *speech));
    const gs::bp::ApiMember* net = api.find("net.listen");
    REQUIRE(net != nullptr);
    CHECK(gs::bp::isEventMember(api, *net));
    const gs::bp::ApiMember* until = api.find("waitUntil");
    REQUIRE(until != nullptr);
    CHECK_FALSE(gs::bp::isEventMember(api, *until));
    const gs::bp::ApiMember* retry = api.find("retry");
    REQUIRE(retry != nullptr);
    CHECK_FALSE(gs::bp::isEventMember(api, *retry));
    const gs::bp::ApiMember* bind = api.member("Component", "bind");
    REQUIRE(bind != nullptr);
    CHECK_FALSE(gs::bp::isEventMember(api, *bind));

    const gs::bp::NodeSpec listen = specOfNode(context, "event.api", nlohmann::json{{"member", "speech.listen"}});
    CHECK(joinIds(listen.inputs) == "phrases");
    CHECK(joinIds(listen.outputs) == "then,subscription,phrase,text,confidence");
    CHECK(listen.outputs[1].type == "object:SpeechListener");

    const gs::bp::NodeSpec server = specOfNode(context, "event.api", nlohmann::json{{"member", "net.listen"}});
    CHECK(joinIds(server.inputs) == "port");
    CHECK(joinIds(server.outputs) == "then,subscription,method,path,query,headers,text,bytes");
    CHECK(server.outputs[1].type == "object:NetServer");
}

TEST_CASE("R10: the menu and global change events the API report misses have pins")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec menu = specOfNode(context, "event.api", nlohmann::json{{"member", "ui.menu.on"}});
    CHECK(menu.problem.empty());
    CHECK(joinIds(menu.inputs) == "type");
    CHECK(joinIds(menu.outputs) == "then,subscription,id,value");
    CHECK(menu.inputs[0].type == "text");

    const gs::bp::NodeSpec global = specOfNode(context, "event.api", nlohmann::json{{"member", "globals.onChange"}});
    CHECK(global.problem.empty());
    CHECK(joinIds(global.inputs) == "name");
    CHECK(joinIds(global.outputs) == "then,subscription,name,value");
    CHECK(global.title != "globals.onChange");
}

TEST_CASE("R10: a latent body makes its loop latent")
{
    gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node loop;
    loop.id = "n10";
    loop.type = "flow.forEach";
    graph->nodes.push_back(loop);
    gs::bp::Node wait;
    wait.id = "n11";
    wait.type = "flow.delay";
    graph->nodes.push_back(wait);
    gs::bp::Wire wire;
    wire.from = {.node = "n10", .pin = "body"};
    wire.to = {.node = "n11", .pin = "exec"};
    graph->wires.push_back(wire);
    const gs::bp::Node& loopNode = *gs::bp::findNode(*graph, "n10");
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *graph, loopNode, context);
    CHECK(spec.latent);
    CHECK(gs::bp::resolvedType(asset, *graph, *gs::bp::findNode(*graph, "n11"), "duration", context) == "duration");
}

TEST_CASE("R10: reroutes carry the type of what they join")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node getter;
    getter.id = "n20";
    getter.type = "var.get";
    getter.data = nlohmann::json{{"variable", "v1"}};
    graph->nodes.push_back(getter);
    gs::bp::Node knot;
    knot.id = "n21";
    knot.type = "reroute";
    graph->nodes.push_back(knot);
    gs::bp::Node branch;
    branch.id = "n22";
    branch.type = "flow.branch";
    graph->nodes.push_back(branch);
    gs::bp::Wire wire;
    wire.from = {.node = "n20", .pin = "value"};
    wire.to = {.node = "n21", .pin = "in"};
    graph->wires.push_back(wire);
    gs::bp::Wire onward;
    onward.from = {.node = "n21", .pin = "out"};
    onward.to = {.node = "n22", .pin = "condition"};
    graph->wires.push_back(onward);
    const gs::bp::Node& knotNode = *gs::bp::findNode(*graph, "n21");
    CHECK(gs::bp::resolvedType(asset, *graph, knotNode, "out", context) == "bool");
    CHECK(gs::bp::resolvedType(asset, *graph, knotNode, "in", context) == "bool");
}

TEST_CASE("R10: an unknown node keeps its wires and says so")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node future;
    future.id = "n30";
    future.type = "future.node";
    graph->nodes.push_back(future);
    gs::bp::Wire first;
    first.from = {.node = "n30", .pin = "out"};
    first.to = {.node = "n2", .pin = "then"};
    gs::bp::Wire second;
    second.from = {.node = "n2", .pin = "delegate"};
    second.to = {.node = "n30", .pin = "in"};
    graph->wires.push_back(first);
    graph->wires.push_back(second);
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
    CHECK_FALSE(spec.known);
    CHECK_FALSE(spec.problem.empty());
    CHECK(joinIds(spec.inputs) == "in");
    CHECK(joinIds(spec.outputs) == "out");
}

TEST_CASE("R10: select resolves its whole wildcard group from one wire")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node getter;
    getter.id = "n50";
    getter.type = "var.get";
    getter.data = nlohmann::json{{"variable", "v1"}};
    graph->nodes.push_back(getter);
    gs::bp::Node select;
    select.id = "n51";
    select.type = "select";
    graph->nodes.push_back(select);
    gs::bp::Wire wire;
    wire.from = {.node = "n50", .pin = "value"};
    wire.to = {.node = "n51", .pin = "whenTrue"};
    graph->wires.push_back(wire);
    const gs::bp::Node& made = *gs::bp::findNode(*graph, "n51");
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *graph, made, context);
    CHECK(spec.pure);
    CHECK(gs::bp::toneName(spec.tone) == "pure");
    REQUIRE(spec.inputs.size() == 3);
    CHECK(spec.inputs[0].type == "bool");
    CHECK(spec.inputs[1].group == spec.inputs[2].group);
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs[0].group == spec.inputs[1].group);
    CHECK(gs::bp::resolvedType(asset, *graph, made, "result", context) == "bool");
    CHECK(gs::bp::resolvedType(asset, *graph, made, "whenFalse", context) == "bool");
}

TEST_CASE("R10: a function is latent when it waits, directly or through another call")
{
    gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* plain = gs::bp::findGraph(asset, "f1");
    CHECK_FALSE(gs::bp::isLatentFunction(asset, *plain, context));
    gs::bp::Node wait;
    wait.id = "n40";
    wait.type = "flow.delay";
    plain->nodes.push_back(wait);
    CHECK(gs::bp::isLatentFunction(asset, *plain, context));

    gs::bp::Graph* caller = gs::bp::findGraph(asset, "m1");
    gs::bp::Node call;
    call.id = "n41";
    call.type = "call.function";
    call.data = nlohmann::json{{"function", "f1"}};
    caller->nodes.push_back(call);
    CHECK(gs::bp::isLatentFunction(asset, *caller, context));
}
namespace {

bool hasEntry(const std::vector<gs::bp::CatalogEntry>& list, std::string_view id)
{
    return std::any_of(list.begin(), list.end(),
                       [id](const gs::bp::CatalogEntry& entry) { return entry.id == id; });
}

std::string pinOf(const std::vector<gs::bp::CatalogEntry>& list, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : list) {
        if (entry.id == id) {
            return entry.pin;
        }
    }
    return {};
}

std::string joinParams(const std::vector<gs::bp::Param>& params)
{
    std::string text;
    for (const gs::bp::Param& param : params) {
        if (!text.empty()) {
            text += ",";
        }
        text += param.id;
    }
    return text;
}

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

}

TEST_CASE("R10: the catalog lists what fits the pin that is dragged")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node getter;
    getter.id = "n3";
    getter.type = "var.get";
    getter.data = nlohmann::json{{"variable", "v1"}};
    graph->nodes.push_back(getter);

    const std::vector<gs::bp::CatalogEntry> fromBool = gs::bp::catalog(asset, *graph, context, "n3", "value", "");
    CHECK(hasEntry(fromBool, "flow.branch"));
    CHECK_FALSE(hasEntry(fromBool, "flow.delay"));
    CHECK(pinOf(fromBool, "flow.branch") == "condition");
    CHECK(hasEntry(fromBool, "set.control:holdF:enabled"));

    const std::vector<gs::bp::CatalogEntry> fromExec = gs::bp::catalog(asset, *graph, context, "n2", "then", "");
    CHECK(hasEntry(fromExec, "flow.delay"));
    CHECK(pinOf(fromExec, "flow.delay") == "exec");
    CHECK_FALSE(hasEntry(fromExec, "var.get:v1"));

    const std::vector<gs::bp::CatalogEntry> whole = gs::bp::catalog(asset, *graph, context, "", "", "");
    CHECK(hasEntry(whole, "call.control:holdF:press"));
    CHECK(hasEntry(whole, "event.control:holdF:onPress"));
    CHECK(hasEntry(whole, "call.control:holdF:trigger"));
    CHECK_FALSE(hasEntry(whole, "call.control:holdF:hold"));
    CHECK_FALSE(hasEntry(whole, "call.control:holdF:child"));
    CHECK_FALSE(hasEntry(whole, "call.control:holdF:setup"));
    CHECK(hasEntry(whole, "call.api:touch.tap"));
    CHECK(hasEntry(whole, "var.get:v1"));
    CHECK(hasEntry(whole, "struct.make:t1"));
    CHECK(hasEntry(whole, "struct.break:t1"));
    CHECK(hasEntry(whole, "enum.value:t2"));
    CHECK(hasEntry(whole, "call.function:f1"));
    CHECK(hasEntry(whole, "call.event:n2"));
    CHECK(hasEntry(whole, "dispatcher.call:d1"));
    CHECK(hasEntry(whole, "call.library:library.ts:burst"));
    CHECK(hasEntry(whole, "call.library:library.gsbp:reload"));

    const std::vector<gs::bp::CatalogEntry> search = gs::bp::catalog(asset, *graph, context, "", "", "delay");
    CHECK(hasEntry(search, "flow.delay"));
    CHECK_FALSE(hasEntry(search, "flow.branch"));
    CHECK(hasEntry(gs::bp::catalog(asset, *graph, context, "", "", "touch.tap"), "call.api:touch.tap"));
}

TEST_CASE("R10: the picker lists Break right after Make for the user's own structure")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["node:make"] = "Make %1";
    labels.texts["node:breakStruct"] = "Break %1";
    gs::bp::Context context = baseContext();
    context.labels = &labels;
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node maker;
    maker.id = "n60";
    maker.type = "struct.make";
    maker.data = nlohmann::json{{"struct", "t1"}};
    graph->nodes.push_back(maker);

    const std::vector<gs::bp::CatalogEntry> whole =
        gs::bp::catalog(asset, *graph, context, "", "", "");
    const auto find = [&whole](std::string_view id) -> const gs::bp::CatalogEntry* {
        for (const gs::bp::CatalogEntry& entry : whole) {
            if (entry.id == id) {
                return &entry;
            }
        }
        return nullptr;
    };
    const gs::bp::CatalogEntry* made = find("struct.make:t1");
    const gs::bp::CatalogEntry* split = find("struct.break:t1");
    REQUIRE(split != nullptr);
    REQUIRE(made != nullptr);
    CHECK(split == made + 1);
    CHECK(split->title == "Break Target");
    CHECK(split->group == "types");
    CHECK(split->node.type == "struct.break");

    const std::vector<gs::bp::CatalogEntry> fromValue =
        gs::bp::catalog(asset, *graph, context, "n60", "value", "");
    CHECK(hasEntry(fromValue, "struct.break:t1"));
    CHECK(pinOf(fromValue, "struct.break:t1") == "value");
    const std::vector<gs::bp::CatalogEntry> searched =
        gs::bp::catalog(asset, *graph, context, "", "", "break split");
    CHECK(hasEntry(searched, "struct.break:t1"));
}

TEST_CASE("R10: Break joins a Chinese name without a space and an English name with one")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["node:breakStruct"] = "拆分 %1";
    labels.texts["node:make"] = "构建 %1";
    gs::bp::Context context = baseContext();
    context.labels = &labels;
    context.codeStructs.push_back(gs::bp::StructDef{.id = "code:Stats", .name = "Stats", .fields = {}});
    context.codeStructs.push_back(gs::bp::StructDef{.id = "code:Keys", .name = "按键事件", .fields = {}});

    const gs::bp::NodeSpec english = specOfNode(context, "struct.break", {{"struct", "code:Stats"}});
    CHECK(english.title == "拆分 Stats");
    const gs::bp::NodeSpec chinese = specOfNode(context, "struct.break", {{"struct", "code:Keys"}});
    CHECK(chinese.title == "拆分按键事件");
    const gs::bp::NodeSpec made = specOfNode(context, "struct.make", {{"struct", "code:Stats"}});
    CHECK(made.title == "构建 Stats");
}

TEST_CASE("R10: a name that starts with an accented letter still takes the space an English name takes")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["node:make"] = "Make %1";
    labels.texts["node:breakStruct"] = "拆分 %1";
    gs::bp::Context context = baseContext();
    context.labels = &labels;
    context.codeStructs.push_back(gs::bp::StructDef{.id = "code:Accent", .name = "États", .fields = {}});
    context.codeStructs.push_back(gs::bp::StructDef{.id = "code:Dot", .name = "A · B", .fields = {}});

    CHECK(specOfNode(context, "struct.make", {{"struct", "code:Accent"}}).title == "Make États");
    CHECK(specOfNode(context, "struct.make", {{"struct", "code:Dot"}}).title == "Make A · B");
    CHECK(specOfNode(context, "struct.break", {{"struct", "code:Accent"}}).title == "拆分 États");
}

TEST_CASE("R10: searching 拆分 finds the break block of a user structure by its translated title")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["node:breakStruct"] = "拆分 %1";
    gs::bp::Context context = baseContext();
    context.labels = &labels;
    context.codeStructs.push_back(gs::bp::StructDef{.id = "code:Stats", .name = "Stats", .fields = {}});
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> found =
        gs::bp::catalog(asset, *graph, context, "", "", "拆分");
    REQUIRE(hasEntry(found, "struct.break:code:Stats"));
    for (const gs::bp::CatalogEntry& entry : found) {
        if (entry.id == "struct.break:code:Stats") {
            CHECK(entry.title == "拆分 Stats");
        }
    }
}

TEST_CASE("R10: the picker names a key event after its key and the event it waits for")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["node:keyEvent"] = "按键事件";
    labels.texts["type:Key"] = "按键";
    labels.texts["Key.onDoubleTap"] = "双击时";
    labels.texts["Key.onPress"] = "按下时";
    gs::bp::Context context = baseContext();
    context.labels = &labels;
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> entries = gs::bp::catalog(asset, *graph, context, "", "", "");
    bool doubled = false;
    for (const gs::bp::CatalogEntry& entry : entries) {
        CHECK(entry.title != "按键事件 · 双击");
        if (entry.id == "event.key:onDoubleTap") {
            doubled = true;
            CHECK(entry.title == "按键 · 双击时");
        }
        if (entry.id == "event.key:onPress") {
            CHECK(entry.title == "按键 · 按下时");
        }
    }
    CHECK(doubled);
}

TEST_CASE("R10: the picker puts the block named exactly like the search first, like Unreal's")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    const std::vector<gs::bp::CatalogEntry> add = gs::bp::catalog(asset, *graph, context, "", "", "add");
    REQUIRE_FALSE(add.empty());
    CHECK(add.front().id == "math.add");
    CHECK(hasEntry(add, "object.call:AbortSignal:addEventListener"));
    const std::vector<gs::bp::CatalogEntry> delay = gs::bp::catalog(asset, *graph, context, "", "", "Delay");
    REQUIRE_FALSE(delay.empty());
    CHECK(delay.front().id == "flow.delay");
    const std::vector<gs::bp::CatalogEntry> whole = gs::bp::catalog(asset, *graph, context, "", "", "");
    REQUIRE_FALSE(whole.empty());
    CHECK(whole.front().group == "events");
}

TEST_CASE("R10: a catalog entry carries the node to place")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    const std::optional<gs::bp::CatalogEntry> tap =
        gs::bp::catalogEntry(asset, *graph, context, "call.api:touch.tap");
    REQUIRE(tap.has_value());
    CHECK(tap->node.type == "call.api");
    CHECK(tap->node.data["member"] == "touch.tap");
    CHECK(tap->node.id.empty());
    CHECK(tap->node.x == 0);
    CHECK_FALSE(tap->title.empty());
    CHECK(tap->latent);
    const std::optional<gs::bp::CatalogEntry> hold =
        gs::bp::catalogEntry(asset, *graph, context, "call.control:holdF:press");
    REQUIRE(hold.has_value());
    CHECK(hold->node.data["control"] == "holdF");
    CHECK(hold->node.data["member"] == "press");
    CHECK_FALSE(hold->controlTitle.empty());
    CHECK_FALSE(gs::bp::catalogEntry(asset, *graph, context, "nope").has_value());
}

TEST_CASE("R10: the code library lists exported functions with their signatures")
{
    const std::string text = "/**\n"
                             " * Adds two numbers.\n"
                             " * More words here.\n"
                             " * @category Math\n"
                             " */\n"
                             "export function add(a: number, b: number = 2): number { return a + b; }\n"
                             "\n"
                             "/** Waits a while. */\n"
                             "export async function waitSome(ms: number, tag?: string) { await sleep(ms); }\n"
                             "\n"
                             "export async function count(): Promise<number> { return 1; }\n"
                             "\n"
                             "function hidden(value: number) { return value; }\n"
                             "export const notAFunction = 1;\n";
    const std::vector<gs::bp::External> functions = gs::bp::codeLibraryFunctions(text);
    REQUIRE(functions.size() == 3);
    CHECK(functions[0].file == "library.ts");
    CHECK(functions[0].name == "add");
    CHECK(functions[0].kind == gs::bp::ExternalKind::Function);
    CHECK(joinParams(functions[0].signature.inputs) == "a,b");
    CHECK_FALSE(functions[0].signature.inputs[0].extra.contains("optional"));
    CHECK(functions[0].signature.inputs[1].extra["optional"] == true);
    CHECK(functions[0].signature.outputs.front().id == "result");
    CHECK(functions[0].signature.outputs.front().type == "float");
    CHECK(functions[0].signature.description == "Adds two numbers");
    CHECK(functions[0].signature.category == "Math");
    CHECK_FALSE(functions[0].signature.latent);
    CHECK(functions[1].name == "waitSome");
    CHECK(joinParams(functions[1].signature.inputs) == "ms,tag");
    CHECK(functions[1].signature.inputs[1].extra["optional"] == true);
    CHECK(functions[1].signature.latent);
    CHECK(functions[1].signature.description == "Waits a while");
    CHECK(functions[1].signature.category.empty());
    CHECK(functions[1].signature.outputs.front().type == "any");
    CHECK(functions[2].name == "count");
    CHECK(functions[2].signature.outputs.front().type == "float");
    CHECK(functions[2].signature.latent);
    CHECK(gs::bp::codeLibraryFunctions("export enum Mode { A, B }").empty());
}

TEST_CASE("R10: the code library reads the JSDoc tags that Unreal calls meta specifiers")
{
    const std::string text =
        "/**\n"
        " * Fires the boss beam.\n"
        " * @category Combat|Bosses\n"
        " * @displayName Boss Beam\n"
        " * @keywords zinger\n"
        " */\n"
        "export function beam(power: number): number { return power; }\n"
        "\n"
        "/**\n"
        " * Adds up.\n"
        " * @pure\n"
        " */\n"
        "export function sum(a: number, b: number): number { return a + b; }\n"
        "\n"
        "/**\n"
        " * Waits, so it cannot be pure.\n"
        " * @pure\n"
        " */\n"
        "export async function waitThen(): Promise<void> { await sleep(1); }\n"
        "\n"
        "/**\n"
        " * Old block.\n"
        " * @deprecated use beam instead\n"
        " */\n"
        "export function stale(): void {}\n"
        "\n"
        "/**\n"
        " * Older block.\n"
        " * @deprecated\n"
        " */\n"
        "export function older(): void {}\n";
    const std::vector<gs::bp::External> functions = gs::bp::codeLibraryFunctions(text);
    REQUIRE(functions.size() == 5);
    CHECK(functions[0].signature.displayName == "Boss Beam");
    CHECK(functions[0].signature.category == "Combat|Bosses");
    REQUIRE(functions[0].signature.keywords.size() == 1);
    CHECK(functions[0].signature.keywords[0] == "zinger");
    CHECK_FALSE(functions[0].signature.pure);
    CHECK(functions[1].signature.pure);
    CHECK_FALSE(functions[1].signature.pureIgnored);
    CHECK_FALSE(functions[1].signature.latent);
    CHECK(functions[2].signature.latent);
    CHECK_FALSE(functions[2].signature.pure);
    CHECK(functions[2].signature.pureIgnored);
    CHECK(functions[3].signature.deprecated);
    CHECK(functions[3].signature.deprecatedNote == "use beam instead");
    CHECK(functions[4].signature.deprecated);
    CHECK(functions[4].signature.deprecatedNote.empty());
    CHECK_FALSE(functions[0].signature.deprecated);
}

TEST_CASE("R10: a code function's tags reach the picker, its block and its pins")
{
    const std::string text =
        "/**\n"
        " * Fires the boss beam.\n"
        " * @category Combat|Bosses\n"
        " * @displayName Boss Beam\n"
        " * @keywords zinger\n"
        " */\n"
        "export function beam(power: number): number { return power; }\n"
        "\n"
        "/**\n"
        " * Adds up.\n"
        " * @pure\n"
        " */\n"
        "export function sum(a: number, b: number): number { return a + b; }\n"
        "\n"
        "/**\n"
        " * Old block.\n"
        " * @category Combat|Bosses\n"
        " * @deprecated use beam instead\n"
        " */\n"
        "export function stale(): void {}\n";
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Context context = baseContext();
    context.external = gs::bp::codeLibraryFunctions(text);

    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, context, "", "", "");
    const auto entryOf = [&all](std::string_view id) -> const gs::bp::CatalogEntry* {
        for (const gs::bp::CatalogEntry& entry : all) {
            if (entry.id == id) {
                return &entry;
            }
        }
        return nullptr;
    };
    const gs::bp::CatalogEntry* beam = entryOf("call.library:library.ts:beam");
    REQUIRE(beam != nullptr);
    CHECK(beam->title == "Boss Beam");
    CHECK(beam->groupTitle == "Bosses");
    const std::vector<gs::bp::CatalogEntry> byKeyword = gs::bp::catalog(asset, *graph, context, "", "", "zinger");
    CHECK(hasEntry(byKeyword, "call.library:library.ts:beam"));
    const std::vector<gs::bp::CatalogEntry> byCategory = gs::bp::catalog(asset, *graph, context, "", "", "combat|bosses");
    CHECK(hasEntry(byCategory, "call.library:library.ts:beam"));
    const std::vector<gs::bp::CatalogEntry> byName = gs::bp::catalog(asset, *graph, context, "", "", "beam");
    CHECK(hasEntry(byName, "call.library:library.ts:beam"));
    REQUIRE(hasEntry(all, "call.library:library.ts:stale"));
    const auto indexOf = [&all](std::string_view id) {
        for (std::size_t at = 0; at < all.size(); ++at) {
            if (all[at].id == id) {
                return at;
            }
        }
        return all.size();
    };
    CHECK(indexOf("call.library:library.ts:stale") > indexOf("call.library:library.ts:beam"));
    const gs::bp::CatalogEntry* stale = entryOf("call.library:library.ts:stale");
    REQUIRE(stale != nullptr);
    CHECK(stale->deprecated);
    CHECK(stale->groupTitle == "Bosses");

    gs::bp::Node node;
    node.id = "n1";
    node.type = "call.library";
    node.data = nlohmann::json{{"file", "library.ts"}, {"name", "beam"}};
    node.values = nlohmann::json::object();
    graph->nodes.push_back(node);
    const gs::bp::NodeSpec shown = gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
    CHECK(shown.title == "Boss Beam");
    CHECK(shown.badge == "Code");

    gs::bp::Node pure;
    pure.id = "n2";
    pure.type = "call.library";
    pure.data = nlohmann::json{{"file", "library.ts"}, {"name", "sum"}};
    pure.values = nlohmann::json::object();
    graph->nodes.push_back(pure);
    const gs::bp::NodeSpec made = gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
    CHECK(made.pure);
    CHECK(joinIds(made.inputs) == "a,b");
    for (const gs::bp::PinSpec& pin : made.inputs) {
        CHECK_FALSE(pin.exec);
    }
    CHECK(joinIds(made.outputs) == "result");
    CHECK_FALSE(made.outputs.front().exec);

    gs::bp::Node old;
    old.id = "n3";
    old.type = "call.library";
    old.data = nlohmann::json{{"file", "library.ts"}, {"name", "stale"}};
    old.values = nlohmann::json::object();
    graph->nodes.push_back(old);
    const gs::bp::NodeSpec staleSpec = gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
    CHECK(staleSpec.deprecated);
    CHECK(staleSpec.deprecatedNote == "use beam instead");
}

TEST_CASE("R10: JSDoc tags work on one line as they do on separate lines")
{
    const std::string oneLine =
        "/** Says hello. @displayName Say Hello @category Talk|Greetings @keywords hi hey @pure */\n"
        "export function greet(name: string): string { return name; }\n"
        "\n"
        "/** Adds the old way. @deprecated Use Add Two. */\n"
        "export function oldAdd(a: number, b: number): number { return a + b; }\n";
    const std::string severalLines =
        "/**\n"
        " * Says hello.\n"
        " * @displayName Say Hello\n"
        " * @category Talk|Greetings\n"
        " * @keywords hi hey\n"
        " * @pure\n"
        " */\n"
        "export function greet(name: string): string { return name; }\n"
        "\n"
        "/**\n"
        " * Adds the old way.\n"
        " * @deprecated Use Add Two.\n"
        " */\n"
        "export function oldAdd(a: number, b: number): number { return a + b; }\n";
    const std::vector<gs::bp::External> one = gs::bp::codeLibraryFunctions(oneLine);
    const std::vector<gs::bp::External> many = gs::bp::codeLibraryFunctions(severalLines);
    REQUIRE(one.size() == 2);
    REQUIRE(many.size() == 2);
    for (std::size_t at = 0; at < 2; ++at) {
        CHECK(one[at].name == many[at].name);
        CHECK(one[at].signature.description == many[at].signature.description);
        CHECK(one[at].signature.displayName == many[at].signature.displayName);
        CHECK(one[at].signature.category == many[at].signature.category);
        CHECK(one[at].signature.keywords == many[at].signature.keywords);
        CHECK(one[at].signature.pure == many[at].signature.pure);
        CHECK(one[at].signature.deprecated == many[at].signature.deprecated);
        CHECK(one[at].signature.deprecatedNote == many[at].signature.deprecatedNote);
    }
    CHECK(one[0].signature.description == "Says hello");
    CHECK(one[0].signature.displayName == "Say Hello");
    CHECK(one[0].signature.category == "Talk|Greetings");
    CHECK(one[0].signature.keywords == std::vector<std::string>{"hi", "hey"});
    CHECK(one[0].signature.pure);
    CHECK(one[1].signature.deprecated);
    CHECK(one[1].signature.deprecatedNote == "Use Add Two.");
}

TEST_CASE("R10: the context reads the profile, the resources, the library and the blueprints")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "gs-bp-r10-context";
    std::error_code failure;
    std::filesystem::remove_all(folder, failure);
    writeFile(folder / "profile.json",
              R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"T"},
                  "controls":[{"id":"fire","name":"Fire","type":"hold","anchor":"bottomRight",
                               "offset":[-0.1,-0.2],"inputs":{"press":"KeyF"}}],
                  "vars":[{"id":"aiming","name":"Aiming"}]})");
    writeFile(folder / "res" / "resources.json",
              R"({"format":"gamescrcpy.resources","version":1,
                  "templates":[{"name":"startButton","file":"startButton.png","threshold":0.9,"match":"color",
                                "region":"bottomRight","source":{"width":1080,"height":2400}}],
                  "regions":[{"name":"bottomRight","x":0.5,"y":0.6,"width":0.5,"height":0.4}],
                  "points":[{"name":"活动入口","x":0.12,"y":0.08}]})");
    writeFile(folder / "library.ts",
              "/**\n * Fires twice.\n * @category Combat\n */\n"
              "export function burst(times: number): void {}\n"
              "export async function prepare(): Promise<void> {}\n");
    writeFile(folder / "library.gsbp",
              R"({"format":"gamescrcpy.blueprint","version":1,"kind":"library","graphs":[
                  {"id":"f1","kind":"function","name":"reload","public":true,
                   "nodes":[{"id":"n1","type":"flow.delay"}]},
                  {"id":"g2","kind":"event","nodes":[{"id":"n2","type":"event.custom",
                    "data":{"name":"ready","public":true}}]}]})");
    writeFile(folder / "logic.gsbp",
              R"({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
                  {"id":"f1","kind":"function","name":"helper","public":true,"nodes":[]}]})");
    writeFile(folder / "controls" / "fire.gsbp",
              R"({"format":"gamescrcpy.blueprint","version":1,"kind":"control","control":"fire","graphs":[]})");

    const std::shared_ptr<gs::bp::Context> context =
        gs::bp::readContext(folder, "controls/fire.gsbp", bp_test::api(), &bp_test::labels());
    REQUIRE(context != nullptr);
    CHECK(context->fileName == "controls/fire.gsbp");
    CHECK(context->ownControl == "fire");
    REQUIRE(context->controls.size() == 1);
    CHECK(context->controls[0].id == "fire");
    CHECK(context->controls[0].name == "Fire");
    CHECK(context->controls[0].type == "Hold");
    CHECK(context->controls[0].key == "F");
    REQUIRE(context->vars.size() == 1);
    CHECK(context->vars[0].id == "aiming");
    CHECK(context->vars[0].kind == "toggle");
    REQUIRE(context->images.size() == 1);
    CHECK(context->images[0].name == "startButton");
    CHECK(context->images[0].preview.ends_with("startButton.png"));
    CHECK(joinIds(context->regions) == "bottomRight");
    CHECK(joinIds(context->points) == "活动入口");
    const auto listed = [&context](std::string_view file) {
        return std::find(context->files.begin(), context->files.end(), file) != context->files.end();
    };
    CHECK(listed("logic.gsbp"));
    CHECK(listed("library.ts"));
    CHECK(listed("library.gsbp"));
    CHECK(listed("controls/fire.gsbp"));
    const auto external = [&context](std::string_view file, std::string_view name) -> const gs::bp::External* {
        for (const gs::bp::External& item : context->external) {
            if (item.file == file && item.name == name) {
                return &item;
            }
        }
        return nullptr;
    };
    const gs::bp::External* burst = external("library.ts", "burst");
    REQUIRE(burst != nullptr);
    CHECK(burst->signature.category == "Combat");
    CHECK(burst->signature.description == "Fires twice");
    CHECK(joinParams(burst->signature.inputs) == "times");
    const gs::bp::External* prepare = external("library.ts", "prepare");
    REQUIRE(prepare != nullptr);
    CHECK(prepare->signature.latent);
    const gs::bp::External* reload = external("library.gsbp", "reload");
    REQUIRE(reload != nullptr);
    CHECK(reload->signature.latent);
    const gs::bp::External* ready = external("library.gsbp", "ready");
    REQUIRE(ready != nullptr);
    CHECK(ready->kind == gs::bp::ExternalKind::Event);
    const gs::bp::External* helper = external("logic.gsbp", "helper");
    REQUIRE(helper != nullptr);
    CHECK_FALSE(helper->signature.latent);
    CHECK(external("controls/fire.gsbp", "anything") == nullptr);
    std::filesystem::remove_all(folder, failure);
}

TEST_CASE("R10: a module name says which control it belongs to")
{
    CHECK(gs::bp::ownControlOf("controls/fire.gsbp") == "fire");
    CHECK(gs::bp::ownControlOf("controls/fire.ts") == "fire");
    CHECK(gs::bp::ownControlOf("logic.gsbp").empty());
    CHECK(gs::bp::ownControlOf("controls/.gsbp").empty());
    CHECK(gs::bp::ownControlOf("controls/a/b.gsbp").empty());
    CHECK(gs::bp::ownControlOf("").empty());
}

TEST_CASE("R10: tone and type titles read from the labels")
{
    bp_test::KeyLabels labels;
    labels.texts["type:bool"] = "Switch";
    labels.texts["type:number"] = "Number";
    labels.texts["variable:listOf"] = "%1 list";
    gs::bp::Context context = baseContext();
    context.labels = &labels;
    const gs::bp::Asset asset = baseAsset();
    CHECK(gs::bp::toneName(gs::bp::Tone::Event) == "event");
    CHECK(gs::bp::toneName(gs::bp::Tone::Action) == "action");
    CHECK(gs::bp::toneName(gs::bp::Tone::Wait) == "wait");
    CHECK(gs::bp::toneName(gs::bp::Tone::Vision) == "vision");
    CHECK(gs::bp::toneName(gs::bp::Tone::Flow) == "flow");
    CHECK(gs::bp::toneName(gs::bp::Tone::Custom) == "custom");
    CHECK(gs::bp::toneName(gs::bp::Tone::Pure) == "pure");
    CHECK(gs::bp::toneName(gs::bp::Tone::Function) == "custom");
    CHECK(gs::bp::typeTitle(asset, context, "bool") == "Switch");
    CHECK(gs::bp::typeTitle(asset, context, "int") == "Number");
    CHECK(gs::bp::typeTitle(asset, context, "list<int>") == "Number list");
    CHECK(gs::bp::typeTitle(asset, context, "struct:t1") == "Target");
    CHECK(gs::bp::typeTitle(asset, context, "enum:t2") == "Mode");
    CHECK(gs::bp::typeTitle(asset, context, "object:Finger") == "Finger");
    CHECK(gs::bp::typeTitle(asset, context, "nonsense") == "nonsense");
}

TEST_CASE("R10: a library function's JSDoc sentence is its hover text and its category the group")
{
    gs::bp::Context context = *bp_test::context();
    gs::bp::External library;
    library.file = "library.ts";
    library.name = "burst";
    library.kind = gs::bp::ExternalKind::Function;
    library.signature.inputs = {gs::bp::Param{.id = "times", .name = "times", .type = "int"}};
    library.signature.description = "Fires the burst.";
    library.signature.category = "Fight";
    context.external.push_back(std::move(library));
    gs::bp::External plain;
    plain.file = "library.ts";
    plain.name = "plain";
    plain.kind = gs::bp::ExternalKind::Function;
    context.external.push_back(std::move(plain));

    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> whole = gs::bp::catalog(asset, *graph, context, "", "", "");
    const auto found = std::find_if(whole.begin(), whole.end(), [](const gs::bp::CatalogEntry& entry) {
        return entry.id == "call.library:library.ts:burst";
    });
    REQUIRE(found != whole.end());
    CHECK(found->description == "Fires the burst.");
    CHECK(found->group == "category:Fight");
    CHECK(found->groupTitle == "Fight");
    const auto without = std::find_if(whole.begin(), whole.end(), [](const gs::bp::CatalogEntry& entry) {
        return entry.id == "call.library:library.ts:plain";
    });
    REQUIRE(without != whole.end());
    CHECK(without->description.empty());
    CHECK(without->group == "functions");
}

TEST_CASE("R10: a macro call shows the macro's pins with execution among them")
{
    gs::bp::Asset asset = bp_test::parse(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
        "graphs": [
            { "id": "g1", "kind": "event", "nodes": [
                { "id": "n2", "type": "call.macro", "data": { "macro": "x1" } } ] },
            { "id": "x1", "kind": "macro", "name": "Shoot",
              "inputs": [ { "id": "p1", "name": "Exec", "type": "exec" },
                          { "id": "p2", "name": "times", "type": "int", "default": 2 } ],
              "outputs": [ { "id": "p3", "name": "Completed", "type": "exec" },
                           { "id": "p4", "name": "left", "type": "int" } ],
              "nodes": [ { "id": "n5", "type": "macro.entry" }, { "id": "n6", "type": "macro.exit" } ] }
        ]
    })");
    const gs::bp::Graph* sheet = gs::bp::findGraph(asset, "g1");
    REQUIRE(sheet != nullptr);
    const gs::bp::Node* call = gs::bp::findNode(*sheet, "n2");
    REQUIRE(call != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *sheet, *call, *bp_test::context());
    CHECK(spec.title == "Shoot");
    REQUIRE(spec.inputs.size() == 2);
    CHECK(spec.inputs[0].id == "p1");
    CHECK(spec.inputs[0].exec);
    CHECK(spec.inputs[1].id == "p2");
    CHECK(spec.inputs[1].type == "int");
    CHECK(spec.inputs[1].optional);
    REQUIRE(spec.outputs.size() == 2);
    CHECK(spec.outputs[0].id == "p3");
    CHECK(spec.outputs[0].exec);
    CHECK(spec.outputs[1].id == "p4");
    CHECK_FALSE(spec.outputs[1].exec);
}

TEST_CASE("R10: a macro entry and exit carry the macro's own pins as fixed nodes")
{
    gs::bp::Asset asset = bp_test::parse(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
        "graphs": [
            { "id": "x1", "kind": "macro", "name": "Shoot",
              "inputs": [ { "id": "p1", "name": "Exec", "type": "exec" },
                          { "id": "p2", "name": "times", "type": "int" } ],
              "outputs": [ { "id": "p3", "name": "Completed", "type": "exec" } ],
              "nodes": [ { "id": "n1", "type": "macro.entry" }, { "id": "n2", "type": "macro.exit" } ] }
        ]
    })");
    const gs::bp::Graph* macro = gs::bp::findGraph(asset, "x1");
    REQUIRE(macro != nullptr);
    const gs::bp::Node* entryNode = gs::bp::findNode(*macro, "n1");
    const gs::bp::Node* exitNode = gs::bp::findNode(*macro, "n2");
    REQUIRE(entryNode != nullptr);
    REQUIRE(exitNode != nullptr);
    const gs::bp::NodeSpec entry = gs::bp::specOf(asset, *macro, *entryNode, *bp_test::context());
    CHECK(entry.fixed);
    CHECK_FALSE(entry.removable);
    REQUIRE(entry.outputs.size() == 2);
    CHECK(entry.outputs[0].exec);
    CHECK(entry.outputs[1].type == "int");
    const gs::bp::NodeSpec exit = gs::bp::specOf(asset, *macro, *exitNode, *bp_test::context());
    CHECK(exit.fixed);
    REQUIRE(exit.inputs.size() == 1);
    CHECK(exit.inputs[0].exec);
}

TEST_CASE("R10: a collapsed graph node takes the tunnel's pins and its title")
{
    gs::bp::Asset asset = bp_test::parse(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
        "graphs": [
            { "id": "g1", "kind": "event", "nodes": [
                { "id": "n1", "type": "graph.collapsed", "data": { "graph": "y1" } } ] },
            { "id": "y1", "kind": "collapsed", "name": "Steps", "owner": "n1",
              "inputs": [ { "id": "p1", "name": "Exec", "type": "exec" },
                          { "id": "p2", "name": "speed", "type": "float" } ],
              "outputs": [ { "id": "p3", "name": "done", "type": "bool" } ],
              "nodes": [ { "id": "n2", "type": "tunnel.entry" }, { "id": "n3", "type": "tunnel.exit" } ] }
        ]
    })");
    const gs::bp::Graph* sheet = gs::bp::findGraph(asset, "g1");
    REQUIRE(sheet != nullptr);
    const gs::bp::Node* node = gs::bp::findNode(*sheet, "n1");
    REQUIRE(node != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *sheet, *node, *bp_test::context());
    CHECK(spec.title == "Steps");
    REQUIRE(spec.inputs.size() == 2);
    CHECK(spec.inputs[0].exec);
    CHECK(spec.inputs[1].type == "float");
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs[0].type == "bool");
    CHECK_FALSE(spec.outputs[0].exec);
}

TEST_CASE("R10: the default execution pins carry no text")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec call = specOfNode(context, "call.api", nlohmann::json{{"member", "touch.tap"}});
    REQUIRE_FALSE(call.inputs.empty());
    CHECK(call.inputs.front().id == "exec");
    CHECK(call.inputs.front().label.empty());
    const gs::bp::PinSpec* then = gs::bp::outputPin(call, "then");
    REQUIRE(then != nullptr);
    CHECK(then->label.empty());

    const gs::bp::NodeSpec delay = specOfNode(context, "flow.delay");
    REQUIRE_FALSE(delay.inputs.empty());
    CHECK(delay.inputs.front().id == "exec");
    CHECK(delay.inputs.front().label.empty());
    const gs::bp::PinSpec* delayed = gs::bp::outputPin(delay, "then");
    REQUIRE(delayed != nullptr);
    CHECK(delayed->label.empty());

    const gs::bp::NodeSpec branch = specOfNode(context, "flow.branch");
    const gs::bp::PinSpec* yes = gs::bp::outputPin(branch, "true");
    REQUIRE(yes != nullptr);
    CHECK_FALSE(yes->label.empty());
    const gs::bp::PinSpec* no = gs::bp::outputPin(branch, "false");
    REQUIRE(no != nullptr);
    CHECK_FALSE(no->label.empty());

    const gs::bp::NodeSpec loop = specOfNode(context, "flow.forEach");
    const gs::bp::PinSpec* body = gs::bp::outputPin(loop, "body");
    REQUIRE(body != nullptr);
    CHECK_FALSE(body->label.empty());
    const gs::bp::PinSpec* done = gs::bp::outputPin(loop, "done");
    REQUIRE(done != nullptr);
    CHECK_FALSE(done->label.empty());
}

TEST_CASE("R10: a parallel or race block of an older file is an unknown block")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec parallel = specOfNode(context, "flow.parallel");
    CHECK_FALSE(parallel.known);
    CHECK_FALSE(parallel.problem.empty());
    const gs::bp::NodeSpec race = specOfNode(context, "flow.race");
    CHECK_FALSE(race.known);
    CHECK_FALSE(race.problem.empty());
    gs::bp::Asset asset = baseAsset();
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> listed = gs::bp::catalog(asset, *graph, context, "", "", "");
    CHECK_FALSE(hasEntry(listed, "flow.parallel"));
    CHECK_FALSE(hasEntry(listed, "flow.race"));
}

TEST_CASE("R10: an API result gives one output per readable property of its type")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec readText =
        specOfNode(context, "call.api", nlohmann::json{{"member", "vision.readText"}});
    REQUIRE(joinIds(readText.outputs) == "then,result,text,lines,language");
    CHECK(readText.outputs[2].type == "text");
    CHECK(readText.outputs[3].type == "list<region>");
    CHECK(readText.outputs[4].type == "text");

    const gs::bp::NodeSpec fetch = specOfNode(context, "call.api", nlohmann::json{{"member", "net.fetch"}});
    REQUIRE(joinIds(fetch.outputs) == "then,result,status,url,headers,text,bytes");
    CHECK(fetch.outputs[2].type == "float");
    CHECK(fetch.outputs[3].type == "text");
    CHECK(fetch.outputs[5].type == "text");

    const gs::bp::NodeSpec info = specOfNode(context, "call.api", nlohmann::json{{"member", "device.info"}});
    CHECK(info.pure);
    REQUIRE(joinIds(info.outputs) == "result,model,android,width,height,rotation");
    CHECK(info.outputs[1].type == "text");
    CHECK(info.outputs[2].type == "float");

    const gs::bp::NodeSpec path = specOfNode(context, "call.api", nlohmann::json{{"member", "res.path"}});
    REQUIRE(joinIds(path.outputs) == "result,points,durationMs");
    CHECK(path.outputs[1].type == "list<point>");
    CHECK(path.outputs[2].type == "duration");
}

TEST_CASE("R10: res.point and res.path take the name of a point and of a path")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec point = specOfNode(context, "call.api", nlohmann::json{{"member", "res.point"}});
    REQUIRE(point.inputs.size() == 1);
    CHECK(point.inputs[0].id == "name");
    CHECK(point.inputs[0].type == "text");
    CHECK(point.inputs[0].editor == "choice");
    REQUIRE(point.inputs[0].choices.size() == 1);
    CHECK(point.inputs[0].choices[0].value == "door");
    CHECK(joinIds(point.outputs) == "result,x,y");
    CHECK(point.outputs[0].type == "point");
    CHECK(point.outputs[1].type == "float");

    const gs::bp::NodeSpec path = specOfNode(context, "call.api", nlohmann::json{{"member", "res.path"}});
    REQUIRE(path.inputs.size() == 1);
    CHECK(path.inputs[0].id == "name");
    CHECK(path.inputs[0].type == "text");
    CHECK(path.inputs[0].editor == "text");
}

TEST_CASE("R10: a function parameter of an API member is a delegate input")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec wait = specOfNode(context, "call.api", nlohmann::json{{"member", "waitUntil"}});
    REQUIRE(joinIds(wait.inputs) == "exec,condition,options");
    CHECK(wait.inputs[1].type == "object:Delegate");
    CHECK_FALSE(wait.inputs[1].optional);
    CHECK(wait.inputs[1].editor.empty());

    const gs::bp::NodeSpec listen = specOfNode(context, "call.api", nlohmann::json{{"member", "net.listen"}});
    REQUIRE(joinIds(listen.inputs) == "exec,port,handler,options");
    CHECK(listen.inputs[2].type == "object:Delegate");

    const gs::bp::NodeSpec every = specOfNode(context, "call.api", nlohmann::json{{"member", "every"}});
    REQUIRE(joinIds(every.inputs) == "intervalMs,handler,options");
    CHECK(every.inputs[1].type == "object:Delegate");

    const gs::bp::NodeSpec tool = specOfNode(context, "call.api", nlohmann::json{{"member", "mcp.tool"}});
    REQUIRE(joinIds(tool.inputs) == "name,spec,handler");
    CHECK(tool.pure);
    CHECK(tool.inputs[2].type == "object:Delegate");
}

TEST_CASE("R10: a call that gives a subscription keeps it on the result pin")
{
    const gs::bp::Context context = baseContext();
    const gs::bp::NodeSpec every = specOfNode(context, "call.api", nlohmann::json{{"member", "every"}});
    REQUIRE(every.outputs.size() == 1);
    CHECK(every.outputs[0].id == "result");
    CHECK(every.outputs[0].type == "object:Subscription");

    const gs::bp::NodeSpec watch =
        specOfNode(context, "call.api", nlohmann::json{{"member", "vision.onChange"}});
    REQUIRE_FALSE(watch.outputs.empty());
    CHECK(watch.outputs.back().id == "result");
    CHECK(watch.outputs.back().type == "object:Subscription");

    const gs::bp::NodeSpec server = specOfNode(context, "call.api", nlohmann::json{{"member", "net.listen"}});
    const gs::bp::PinSpec* handle = gs::bp::outputPin(server, "result");
    REQUIRE(handle != nullptr);
    CHECK(handle->type == "object:NetServer");

    const gs::bp::NodeSpec tool = specOfNode(context, "call.api", nlohmann::json{{"member", "mcp.tool"}});
    REQUIRE_FALSE(tool.outputs.empty());
    CHECK(tool.outputs.back().type == "object:Subscription");
}

TEST_CASE("R10: a touch block from the picker starts in the point form")
{
    const gs::bp::Context context = baseContext();
    gs::bp::Asset asset = baseAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");

    const std::optional<gs::bp::CatalogEntry> tap = gs::bp::catalogEntry(asset, *graph, context, "call.api:touch.tap");
    REQUIRE(tap.has_value());
    REQUIRE(tap->node.data.contains("overload"));
    CHECK(tap->node.data["overload"] == 1);
    const gs::bp::NodeSpec tapSpec = gs::bp::specOf(asset, *graph, tap->node, context);
    CHECK(joinIds(tapSpec.inputs) == "exec,x,durationMs");
    CHECK(tapSpec.inputs[1].type == "point");
    CHECK(tapSpec.inputs[2].type == "duration");

    const std::optional<gs::bp::CatalogEntry> press =
        gs::bp::catalogEntry(asset, *graph, context, "call.api:touch.longPress");
    REQUIRE(press.has_value());
    CHECK(press->node.data["overload"] == 1);
    CHECK(joinIds(gs::bp::specOf(asset, *graph, press->node, context).inputs) == "exec,x,durationMs");

    const std::optional<gs::bp::CatalogEntry> swipe =
        gs::bp::catalogEntry(asset, *graph, context, "call.api:touch.swipe");
    REQUIRE(swipe.has_value());
    CHECK(swipe->node.data["overload"] == 1);
    const gs::bp::NodeSpec swipeSpec = gs::bp::specOf(asset, *graph, swipe->node, context);
    CHECK(joinIds(swipeSpec.inputs) == "exec,from,to,durationMs");
    CHECK(swipeSpec.inputs[1].type == "point");
    CHECK(swipeSpec.inputs[2].type == "point");

    CHECK(joinIds(specOfNode(context, "call.api", nlohmann::json{{"member", "touch.tap"}}).inputs)
          == "exec,x,y,durationMs");
}

TEST_CASE("R10: one API model answers type questions from several threads at once")
{
    const auto describe = [](const gs::bp::NodeSpec& spec) {
        std::string text;
        for (const gs::bp::PinSpec& pin : spec.outputs) {
            text += pin.id + ":" + pin.type + ",";
        }
        return text;
    };
    const std::vector<std::string> members{"vision.readText", "net.fetch", "device.info", "res.path", "vision.find",
                                           "every"};
    const gs::bp::Context warm = baseContext();
    std::vector<std::string> expected;
    for (const std::string& member : members) {
        expected.push_back(describe(specOfNode(warm, "call.api", nlohmann::json{{"member", member}})));
    }
    gs::bp::Context cold = baseContext();
    cold.api = gs::bp::loadApi(bp_test::readFile(std::filesystem::path(GS_SDK_DIR) / "api-report.json"),
                               bp_test::readFile(std::filesystem::path(GS_SDK_DIR) / "types" / "gamescrcpy.d.ts"))
                   .api;
    std::atomic<int> mismatches{0};
    std::vector<std::thread> threads;
    for (int worker = 0; worker < 8; ++worker) {
        threads.emplace_back([&] {
            for (int round = 0; round < 20; ++round) {
                for (std::size_t index = 0; index < members.size(); ++index) {
                    const gs::bp::NodeSpec spec =
                        specOfNode(cold, "call.api", nlohmann::json{{"member", members[index]}});
                    if (describe(spec) != expected[index]) {
                        ++mismatches;
                    }
                }
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    CHECK(mismatches.load() == 0);
}
