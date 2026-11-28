#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Starter.h>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using namespace gs::bp;
using namespace bp_test;

namespace {

std::shared_ptr<const Asset> shared(Asset asset)
{
    return std::make_shared<const Asset>(std::move(asset));
}

struct Session
{
    std::shared_ptr<const Context> context;
    Blueprint blueprint;
};

Session session(Asset asset, std::string fileName = "logic.gsbp")
{
    std::shared_ptr<const Context> ctx = context(std::move(fileName));
    Blueprint made(shared(std::move(asset)), ctx);
    return Session{.context = std::move(ctx), .blueprint = std::move(made)};
}

Blueprint applied(const Session& current, const Outcome& outcome)
{
    REQUIRE_MESSAGE(outcome.ok(), outcome.reason);
    REQUIRE_MESSAGE(outcome.asset != nullptr, "the edit should change the file");
    return Blueprint(outcome.asset, current.context);
}

std::string nodeOfType(const Asset& asset, std::string_view graph, std::string_view type, int index = 0)
{
    const Graph* found = findGraph(asset, graph);
    REQUIRE(found != nullptr);
    int seen = 0;
    for (const Node& node : found->nodes) {
        if (node.type == type) {
            if (seen == index) {
                return node.id;
            }
            ++seen;
        }
    }
    return {};
}

bool hasWire(const Asset& asset, std::string_view graph, std::string_view from, std::string_view fromPin,
             std::string_view to, std::string_view toPin)
{
    const Graph* found = findGraph(asset, graph);
    if (found == nullptr) {
        return false;
    }
    return std::ranges::any_of(found->wires, [&](const Wire& wire) {
        return wire.from.node == from && wire.from.pin == fromPin && wire.to.node == to && wire.to.pin == toPin;
    });
}

bool hasNode(const Asset& asset, std::string_view graph, std::string_view type)
{
    const Graph* found = findGraph(asset, graph);
    if (found == nullptr) {
        return false;
    }
    return std::ranges::any_of(found->nodes, [type](const Node& node) { return node.type == type; });
}

double nodeWidth(const Sizes& sizes, std::string_view id)
{
    const auto found = sizes.find(id);
    return found != sizes.end() && found->second.width > 0 ? found->second.width : 176;
}

double nodeHeight(const Sizes& sizes, std::string_view id)
{
    const auto found = sizes.find(id);
    return found != sizes.end() && found->second.height > 0 ? found->second.height : 80;
}

void checkSpreadOut(const Asset& asset, std::string_view graphId, const Sizes& sizes)
{
    const Graph* graph = findGraph(asset, graphId);
    REQUIRE(graph != nullptr);
    for (const Node& node : graph->nodes) {
        CHECK(node.x >= 0);
        CHECK(node.y >= 0);
    }
    for (std::size_t left = 0; left < graph->nodes.size(); ++left) {
        for (std::size_t right = left + 1; right < graph->nodes.size(); ++right) {
            const Node& one = graph->nodes[left];
            const Node& other = graph->nodes[right];
            const bool apart = one.x + nodeWidth(sizes, one.id) <= other.x
                            || other.x + nodeWidth(sizes, other.id) <= one.x
                            || one.y + nodeHeight(sizes, one.id) <= other.y
                            || other.y + nodeHeight(sizes, other.id) <= one.y;
            const std::string pair = one.id + " overlaps " + other.id;
            CHECK_MESSAGE(apart, pair);
        }
    }
}

std::string profileJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [
    { "id": "v1", "name": "count", "type": "int", "default": 0 },
    { "id": "v2", "name": "spot", "type": "point", "default": { "x": 0.5, "y": 0.5 } }
  ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "Twice", "public": true, "pure": false, "category": "", "description": "",
      "inputs": [ { "id": "p1", "name": "times", "type": "int", "default": 2 } ],
      "outputs": [ { "id": "p2", "name": "done", "type": "bool" } ],
      "locals": [],
      "nodes": [ { "id": "n20", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" } ],
      "wires": [], "comments": [] },
    { "id": "m1", "kind": "machine", "name": "M", "nodes": [], "wires": [], "comments": [] },
    { "id": "s1", "kind": "state", "name": "Idle", "machine": "m1", "nodes": [
        { "id": "n30", "type": "state.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})";
}

std::string ghostCanvasJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "control",
  "control": "camera",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.control", "x": 40, "y": 60,
          "data": { "event": "onEnabled", "ghost": true }, "values": {}, "comment": "" },
        { "id": "n2", "type": "event.load", "x": 40, "y": 240, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.doOnce", "x": 300, "y": 240,
          "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 560, "y": 240,
          "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] } ], "comments": [] }
  ]
})";
}

std::string chainJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [ { "id": "v1", "name": "count", "type": "int", "default": 0 } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doOnce", "x": 300, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.delay", "x": 560, "y": 60, "data": {}, "values": { "duration": 500 }, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 820, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] }
      ], "comments": [] }
  ]
})";
}

std::string convertJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.switch", "x": 400, "y": 60, "data": { "on": "text", "cases": [ "a", "b" ] }, "values": {}, "comment": "" },
        { "id": "n3", "type": "math.expression", "x": 160, "y": 200, "data": { "expression": "1+1" }, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ], "comments": [] }
  ]
})";
}

std::string branchJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [ { "id": "v2", "name": "spot", "type": "point", "default": { "x": 0.5, "y": 0.5 } } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.branch", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "var.get", "x": 40, "y": 220, "data": { "variable": "v2" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 560, "y": 20, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n5", "type": "flow.doOnce", "x": 560, "y": 160, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "true" ], "to": [ "n4", "exec" ] },
        { "from": [ "n2", "false" ], "to": [ "n5", "exec" ] }
      ], "comments": [] }
  ]
})";
}

std::string machineJson()
{
    return R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.machine", "x": 300, "y": 60, "data": { "machine": "m1" }, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ], "comments": [] },
    { "id": "m1", "kind": "machine", "name": "M", "nodes": [], "wires": [], "comments": [] },
    { "id": "s1", "kind": "state", "name": "Idle", "machine": "m1", "nodes": [
        { "id": "n10", "type": "state.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})";
}

}

TEST_CASE("R10: the starter writes the default graph of each kind")
{
    const Asset profile = Blueprint::starter(AssetKind::Profile, *context());
    CHECK(profile.kind == AssetKind::Profile);
    REQUIRE(profile.graphs.size() == 1);
    CHECK(profile.graphs.front().id == "g1");
    CHECK(profile.graphs.front().kind == GraphKind::Event);
    REQUIRE(profile.graphs.front().nodes.size() == 1);
    CHECK(profile.graphs.front().nodes.front().type == "event.load");
    CHECK(profile.graphs.front().nodes.front().x == 40);

    const Asset task = Blueprint::starter(AssetKind::Task, *context());
    REQUIRE(task.graphs.size() == 1);
    REQUIRE(task.graphs.front().nodes.size() == 1);
    CHECK(task.graphs.front().nodes.front().type == "event.task");

    const Asset component = Blueprint::starter(AssetKind::Component, *context());
    REQUIRE(component.graphs.size() == 1);
    REQUIRE(component.graphs.front().nodes.size() == 1);
    CHECK(component.graphs.front().nodes.front().type == "event.ready");

    CHECK(Blueprint::starter(AssetKind::Library, *context()).graphs.empty());

    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Asset control = Blueprint::starter(AssetKind::Control, *hold);
    CHECK(control.kind == AssetKind::Control);
    CHECK(control.control == "holdF");
    REQUIRE(control.graphs.size() == 1);
    REQUIRE(control.graphs.front().nodes.size() == 5);
    CHECK(control.graphs.front().nodes[0].type == "event.control");
    CHECK(control.graphs.front().nodes[0].data["event"] == "onPress");
    CHECK(control.graphs.front().nodes[1].type == "default.action");
    CHECK(control.graphs.front().nodes[2].data["event"] == "onRelease");
    CHECK(control.graphs.front().nodes[3].type == "default.action");
    CHECK(control.graphs.front().nodes[4].type == "get.control");
    REQUIRE(control.graphs.front().wires.size() == 2);
    CHECK(control.graphs.front().wires[0].from.node == control.graphs.front().nodes[0].id);

    std::shared_ptr<Context> tap = context("controls/tapG.gsbp");
    const Asset pressed = Blueprint::starter(AssetKind::Control, *tap);
    REQUIRE(pressed.graphs.size() == 1);
    REQUIRE(pressed.graphs.front().nodes.size() == 3);
    CHECK(pressed.graphs.front().nodes[0].data["event"] == "onPress");
    CHECK(pressed.graphs.front().nodes[2].type == "get.control");
}

TEST_CASE("R12: the default logic comment keeps an untranslated title in the file and shows it translated")
{
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Asset plain = Blueprint::starter(AssetKind::Control, *hold);
    REQUIRE(plain.graphs.size() == 1);
    REQUIRE(plain.graphs.front().comments.size() == 1);
    CHECK(plain.graphs.front().comments.front().title == "Fire · Default logic");
    CHECK(plain.graphs.front().comments.front().extra["titleKey"] == "starter:defaultLogicTitle");
    CHECK(plain.graphs.front().comments.front().extra["titleName"] == "Fire");

    KeyLabels translated;
    translated.texts["starter:defaultLogicTitle"] = "%1 · 默认逻辑";
    std::shared_ptr<Context> localized = context("controls/holdF.gsbp");
    localized->labels = &translated;
    const nlohmann::ordered_json page =
        Blueprint(std::make_shared<const Asset>(plain), localized).graph("g1", {});
    REQUIRE(page["comments"].size() == 1);
    CHECK(page["comments"][0]["title"] == "Fire · 默认逻辑");
    CHECK(isControlStarter(plain, *localized));
    CHECK(isControlStarter(parse(writeAsset(plain)), *localized));

    Asset retitled = plain;
    retitled.graphs.front().comments.front().title = "Mine";
    CHECK_FALSE(isControlStarter(retitled, *localized));
    CHECK_FALSE(isControlStarter(retitled, *hold));

    const nlohmann::ordered_json found = Blueprint(std::make_shared<const Asset>(plain), localized).find("默认");
    REQUIRE(found.size() == 1);
    CHECK(found[0]["node"] == "c1");
    CHECK(found[0]["text"] == "Fire · 默认逻辑");
    CHECK(Blueprint(std::make_shared<const Asset>(plain), hold).find("默认").empty());
}

TEST_CASE("R11: the starter of each control shape is the same thing the profile does without a blueprint")
{
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Asset pressed = Blueprint::starter(AssetKind::Control, *hold);
    REQUIRE(pressed.graphs.size() == 1);
    const Graph& holdCanvas = pressed.graphs.front();
    REQUIRE(holdCanvas.nodes.size() == 5);
    CHECK(holdCanvas.nodes[0].type == "event.control");
    CHECK(holdCanvas.nodes[0].data["event"] == "onPress");
    CHECK(holdCanvas.nodes[1].type == "default.action");
    CHECK(holdCanvas.nodes[2].data["event"] == "onRelease");
    CHECK(holdCanvas.nodes[3].type == "default.action");
    REQUIRE(holdCanvas.wires.size() == 2);
    CHECK(holdCanvas.wires[0].from.node == holdCanvas.nodes[0].id);
    CHECK(holdCanvas.wires[0].to.node == holdCanvas.nodes[1].id);
    const Node& place = holdCanvas.nodes.back();
    CHECK(place.type == "get.control");
    CHECK(place.data["control"] == "holdF");
    CHECK(place.data["member"] == "position");

    std::shared_ptr<Context> tap = context("controls/tapG.gsbp");
    const Asset tapped = Blueprint::starter(AssetKind::Control, *tap);
    REQUIRE(tapped.graphs.size() == 1);
    REQUIRE(tapped.graphs.front().nodes.size() == 3);
    CHECK(tapped.graphs.front().nodes[0].data["event"] == "onPress");
    CHECK(tapped.graphs.front().nodes[1].type == "default.action");

    std::shared_ptr<Context> camera = context("controls/camera.gsbp");
    const Asset looked = Blueprint::starter(AssetKind::Control, *camera);
    REQUIRE(looked.graphs.size() == 1);
    const Graph& lookCanvas = looked.graphs.front();
    REQUIRE(lookCanvas.nodes.size() == 4);
    CHECK(lookCanvas.nodes[0].data["event"] == "onTurnStart");
    CHECK(lookCanvas.nodes[2].data["event"] == "onTurnEnd");
    for (const Node& node : lookCanvas.nodes) {
        CHECK_FALSE(isGhost(node));
    }
    REQUIRE(lookCanvas.wires.size() == 2);
}

TEST_CASE("R11: each control shape gets the events it really has, and no others")
{
    std::shared_ptr<Context> stick = context("controls/moveWASD.gsbp");
    const Asset joystick = Blueprint::starter(AssetKind::Control, *stick);
    REQUIRE(joystick.graphs.size() == 1);
    const Graph& stickCanvas = joystick.graphs.front();
    REQUIRE(stickCanvas.nodes.size() == 2);
    CHECK(stickCanvas.nodes[0].data["event"] == "onDirectionChange");
    CHECK(stickCanvas.nodes[1].type == "default.action");
    CHECK(stickCanvas.wires.size() == 1);

    std::shared_ptr<Context> turbo = context("controls/turboMouseLeft.gsbp");
    const Asset burst = Blueprint::starter(AssetKind::Control, *turbo);
    REQUIRE(burst.graphs.size() == 1);
    REQUIRE(burst.graphs.front().nodes.size() == 5);
    CHECK(burst.graphs.front().nodes[0].data["event"] == "onPress");
    CHECK(burst.graphs.front().nodes[2].data["event"] == "onRelease");

    for (const std::string& module : {"controls/holdF.gsbp", "controls/tapG.gsbp", "controls/turboMouseLeft.gsbp",
                                      "controls/moveWASD.gsbp", "controls/camera.gsbp"}) {
        std::shared_ptr<Context> each = context(module);
        const Asset made = Blueprint::starter(AssetKind::Control, *each);
        CHECK(validate(made, *each).empty());
        const ControlInfo* info = nullptr;
        for (const ControlInfo& candidate : each->controls) {
            if (candidate.id == each->ownControl) {
                info = &candidate;
            }
        }
        REQUIRE(info != nullptr);
        int events = 0;
        for (const Node& node : made.graphs.front().nodes) {
            if (node.type == "event.control") {
                ++events;
                CHECK(each->api->member(info->type, node.data["event"].get<std::string>()) != nullptr);
            }
        }
        CHECK(events > 0);
    }
}

TEST_CASE("R11: a starter is recognised as unchanged, and any edit is not")
{
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Asset made = Blueprint::starter(AssetKind::Control, *hold);
    CHECK(isControlStarter(made, *hold));
    CHECK(isControlStarter(parse(writeAsset(made)), *hold));

    Asset edited = made;
    edited.graphs.front().nodes.pop_back();
    CHECK_FALSE(isControlStarter(edited, *hold));

    Asset renamed = made;
    renamed.graphs.front().nodes[0].data["event"] = "onRelease";
    CHECK_FALSE(isControlStarter(renamed, *hold));

    Asset moved = made;
    moved.graphs.front().nodes[0].x = 41;
    CHECK_FALSE(isControlStarter(moved, *hold));

    const Asset library = Blueprint::starter(AssetKind::Library, *hold);
    CHECK_FALSE(isControlStarter(library, *hold));

    std::shared_ptr<Context> camera = context("controls/camera.gsbp");
    const Asset looked = Blueprint::starter(AssetKind::Control, *camera);
    CHECK(isControlStarter(looked, *camera));
    CHECK(writeAsset(looked) != writeAsset(made));

    Asset retitled = looked;
    retitled.graphs.front().comments.front().title = "Mine";
    CHECK_FALSE(isControlStarter(retitled, *camera));

    Asset widened = looked;
    widened.graphs.front().comments.front().width = 900;
    CHECK_FALSE(isControlStarter(widened, *camera));
}

TEST_CASE("R12: a starter made before the control field existed still counts as the default, for older files")
{
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Asset made = Blueprint::starter(AssetKind::Control, *hold);
    CHECK(isControlStarter(made, *hold));

    Asset older = made;
    for (Node& node : older.graphs.front().nodes) {
        if (node.type == "event.control" || node.type == "get.control") {
            REQUIRE(node.data.contains("control"));
            node.data.erase("control");
        }
    }
    CHECK(isControlStarter(older, *hold));
    CHECK(isControlStarter(parse(writeAsset(older)), *hold));

    Asset elsewhere = older;
    bool changed = false;
    for (Node& node : elsewhere.graphs.front().nodes) {
        if (!changed && node.type == "event.control") {
            node.data["control"] = "anotherControl";
            changed = true;
        }
    }
    REQUIRE(changed);
    CHECK_FALSE(isControlStarter(elsewhere, *hold));

    std::shared_ptr<Context> camera = context("controls/camera.gsbp");
    const Asset looked = Blueprint::starter(AssetKind::Control, *camera);
    CHECK(isControlStarter(looked, *camera));
    Asset olderLook = looked;
    for (Node& node : olderLook.graphs.front().nodes) {
        if (node.type == "event.control" || node.type == "get.control") {
            node.data.erase("control");
        }
    }
    CHECK(isControlStarter(olderLook, *camera));
    Asset unnamed = olderLook;
    unnamed.control.clear();
    CHECK(isControlStarter(unnamed, *camera));
    CHECK_FALSE(isControlStarter(unnamed, *hold));
}

TEST_CASE("R11: an untouched key file says it is the default, and a changed one says it is not")
{
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Blueprint fresh(std::make_shared<const Asset>(Blueprint::starter(AssetKind::Control, *hold)), hold);
    CHECK(fresh.isDefault());
    CHECK(fresh.canRestoreDefault());

    const Outcome added = fresh.add("g1", "call.api:ui.toast", 620, 60, {}, {});
    REQUIRE_MESSAGE(added.ok(), added.reason);
    const Blueprint edited(added.asset, hold);
    CHECK_FALSE(edited.isDefault());
    CHECK(edited.canRestoreDefault());

    const Blueprint profileFile(std::make_shared<const Asset>(Blueprint::starter(AssetKind::Profile, *hold)), hold);
    CHECK_FALSE(profileFile.isDefault());
    CHECK_FALSE(profileFile.canRestoreDefault());

    std::shared_ptr<Context> blind = context("controls/holdF.gsbp");
    blind->controls.clear();
    const Blueprint waiting(std::make_shared<const Asset>(Blueprint::starter(AssetKind::Control, *blind)), blind);
    CHECK_FALSE(waiting.isDefault());
    CHECK_FALSE(waiting.canRestoreDefault());
}

TEST_CASE("R12: every event of the default logic names the component it belongs to")
{
    for (const std::string& module : {"controls/holdF.gsbp", "controls/tapG.gsbp", "controls/turboMouseLeft.gsbp",
                                      "controls/moveWASD.gsbp", "controls/camera.gsbp"}) {
        std::shared_ptr<Context> each = context(module);
        const Asset made = Blueprint::starter(AssetKind::Control, *each);
        REQUIRE(made.graphs.size() == 1);
        for (const Node& node : made.graphs.front().nodes) {
            if (node.type != "event.control") {
                continue;
            }
            REQUIRE(node.data.contains("control"));
            CHECK(node.data["control"] == each->ownControl);
        }
    }
}

TEST_CASE("R11: a control blueprint made before its component is known fills in its default logic when it arrives")
{
    std::shared_ptr<Context> blind = context("controls/camera.gsbp");
    blind->controls.clear();
    const Asset empty = Blueprint::starter(AssetKind::Control, *blind);
    REQUIRE(empty.graphs.size() == 1);
    CHECK(empty.graphs.front().nodes.empty());

    Blueprint waiting(std::make_shared<const Asset>(empty), blind);
    CHECK(waiting.awaitsControl());
    CHECK(waiting.asset().graphs.front().nodes.empty());
    CHECK(waiting.graph("g1", {}).value("awaitingComponent", false));

    std::shared_ptr<Context> ready = context("controls/camera.gsbp");
    Blueprint healed(std::make_shared<const Asset>(empty), std::move(ready));
    CHECK_FALSE(healed.awaitsControl());
    REQUIRE(healed.asset().graphs.size() == 1);
    REQUIRE(healed.asset().graphs.front().nodes.size() == 4);
    CHECK(healed.asset().graphs.front().nodes.front().data["event"] == "onTurnStart");
    CHECK_FALSE(healed.graph("g1", {}).contains("awaitingComponent"));
}

TEST_CASE("R12: a control blueprint whose component details have not arrived reports bp.controlNotReady")
{
    std::shared_ptr<Context> blind = context("controls/camera.gsbp");
    blind->controls.clear();
    const Asset empty = Blueprint::starter(AssetKind::Control, *blind);
    const Blueprint waiting(std::make_shared<const Asset>(empty), blind);
    std::size_t told = 0;
    for (const Diagnostic& each : waiting.diagnostics()) {
        if (each.code != "bp.controlNotReady") {
            continue;
        }
        ++told;
        CHECK(each.severity == Severity::Warning);
        CHECK(each.graph == "g1");
        CHECK(each.text == "The details of this component have not arrived yet; the blueprint shows its events once "
                           "they do");
    }
    CHECK(told == 1);

    std::shared_ptr<Context> unlabelled = context("controls/camera.gsbp");
    unlabelled->controls.clear();
    unlabelled->labels = nullptr;
    const Blueprint english(std::make_shared<const Asset>(empty), std::move(unlabelled));
    bool written = false;
    for (const Diagnostic& each : english.diagnostics()) {
        if (each.code == "bp.controlNotReady") {
            written = each.text.starts_with("The details of this component have not arrived yet");
        }
    }
    CHECK(written);

    std::shared_ptr<Context> ready = context("controls/camera.gsbp");
    const Blueprint healed(std::make_shared<const Asset>(empty), std::move(ready));
    for (const Diagnostic& each : healed.diagnostics()) {
        CHECK(each.code != "bp.controlNotReady");
    }
}

TEST_CASE("R10: a wire from a ghost event turns it into a real block")
{
    Session current = session(parse(ghostCanvasJson()), "controls/camera.gsbp");
    REQUIRE(findNode(current.blueprint.asset(), "n1") != nullptr);
    CHECK(isGhost(*findNode(current.blueprint.asset(), "n1")));

    const Outcome wired = current.blueprint.connect("n1", "then", "n4", "exec");
    REQUIRE_MESSAGE(wired.ok(), wired.reason);
    REQUIRE(wired.asset != nullptr);
    const Node* ghost = findNode(*wired.asset, "n1");
    REQUIRE(ghost != nullptr);
    CHECK_FALSE(isGhost(*ghost));
    CHECK(hasWire(*wired.asset, "g1", "n1", "then", "n4", "exec"));
    CHECK(isGhost(*findNode(current.blueprint.asset(), "n1")));

    Session other = session(parse(ghostCanvasJson()), "controls/camera.gsbp");
    const Outcome dropped = other.blueprint.drop("g1", nlohmann::json{{"place", "call.api:ui.toast"}}, 400, 60, "n1",
                                                 "then");
    REQUIRE_MESSAGE(dropped.ok(), dropped.reason);
    REQUIRE(dropped.asset != nullptr);
    CHECK_FALSE(isGhost(*findNode(*dropped.asset, "n1")));
    CHECK(hasWire(*dropped.asset, "g1", "n1", "then", dropped.key, "exec"));

    const Outcome moved = other.blueprint.move("g1", {"n1"}, 40, 40);
    REQUIRE_MESSAGE(moved.ok(), moved.reason);
    REQUIRE(moved.asset != nullptr);
    CHECK(isGhost(*findNode(*moved.asset, "n1")));

    const Outcome pasted = other.blueprint.paste("g1", other.blueprint.copy({"n1"}), 700, 60);
    REQUIRE_MESSAGE(pasted.ok(), pasted.reason);
    REQUIRE(pasted.asset != nullptr);
    const Node* copy = findNode(*pasted.asset, pasted.key);
    REQUIRE(copy != nullptr);
    CHECK(isGhost(*copy));
}

TEST_CASE("R10: pages are graph ids and the copy text holds the selected nodes and their wires")
{
    Session current = session(bp_test::parse(chainJson()));
    const Blueprint& blueprint = current.blueprint;
    CHECK(blueprint.hasPage("g1"));
    CHECK_FALSE(blueprint.hasPage("n1"));
    CHECK(blueprint.mainPage() == "g1");
    CHECK(blueprint.pageOf("n2") == "g1");
    CHECK(blueprint.pageOf("g1") == "g1");
    CHECK(blueprint.pageOf("nope").empty());
    const std::vector<std::string> keys = blueprint.keys("g1");
    REQUIRE(keys.size() == 4);
    CHECK(keys[0] == "n1");
    CHECK(keys[3] == "n4");
    CHECK(blueprint.open("n1").empty());

    const std::string text = blueprint.copy({"n1", "n2"});
    const nlohmann::json root = nlohmann::json::parse(text);
    CHECK(root["format"] == "gamescrcpy.blueprint.nodes");
    CHECK(root["version"] == 1);
    REQUIRE(root["nodes"].size() == 2);
    REQUIRE(root["wires"].size() == 1);
    CHECK(root["wires"][0]["from"][0] == "n1");
    CHECK(root["wires"][0]["to"][0] == "n2");

    const std::string single = blueprint.copy({"n3"});
    CHECK(nlohmann::json::parse(single)["wires"].empty());
}

TEST_CASE("R10: open follows a function call, a machine and a state")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "call.function", "x": 300, "y": 60, "data": { "function": "f1" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.machine", "x": 300, "y": 200, "data": { "machine": "m1" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "F", "public": false, "pure": false, "category": "", "description": "",
      "inputs": [], "outputs": [], "locals": [], "nodes": [
        { "id": "n10", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" } ], "wires": [], "comments": [] },
    { "id": "m1", "kind": "machine", "name": "M", "nodes": [
        { "id": "n11", "type": "machine.state", "x": 40, "y": 60, "data": { "state": "s1", "start": true }, "values": {}, "comment": "" } ], "wires": [], "comments": [] },
    { "id": "s1", "kind": "state", "name": "S", "machine": "m1", "nodes": [
        { "id": "n12", "type": "state.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" } ], "wires": [], "comments": [] }
  ]
})");
    Session current = session(asset);
    CHECK(current.blueprint.open("n2") == "f1");
    CHECK(current.blueprint.open("n3") == "m1");
    CHECK(current.blueprint.open("n11") == "s1");
    CHECK(current.blueprint.open("n1").empty());
    CHECK(current.blueprint.diagnostics().size() == current.blueprint.diagnostics().size());
}

TEST_CASE("R10: connect converts a float into a text pin")
{
    Session current = session(bp_test::parse(convertJson()));
    const Outcome wire = current.blueprint.connect("n3", "result", "n2", "value");
    REQUIRE_MESSAGE(wire.ok(), wire.reason);
    Blueprint blueprint = applied(current, wire);
    CHECK(hasNode(blueprint.asset(), "g1", "convert"));
    const std::string convert = nodeOfType(blueprint.asset(), "g1", "convert");
    REQUIRE(!convert.empty());
    const Node* made = findNode(blueprint.asset(), convert);
    REQUIRE(made != nullptr);
    CHECK(made->data["from"] == "float");
    CHECK(made->data["to"] == "text");
    CHECK(hasWire(blueprint.asset(), "g1", "n3", "result", convert, "value"));
    CHECK(hasWire(blueprint.asset(), "g1", convert, "result", "n2", "value"));

    const Outcome replacement = blueprint.setValue("n2", "value", "x");
    CHECK_FALSE(replacement.ok());

    const Outcome bad = current.blueprint.connect("n1", "then", "n1", "exec");
    CHECK_FALSE(bad.ok());
    CHECK(bad.asset == nullptr);

    Session plain = session(bp_test::parse(profileJson()));
    const Outcome across = plain.blueprint.connect("n1", "then", "n20", "then");
    CHECK_FALSE(across.ok());
    CHECK(across.asset == nullptr);
}

TEST_CASE("R10: a second data wire replaces the first with a notice")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "count", "type": "int", "default": 0 } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doN", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "var.get", "x": 40, "y": 220, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "var.get", "x": 40, "y": 340, "data": { "variable": "v1" }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n3", "value" ], "to": [ "n2", "n" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome replaced = current.blueprint.connect("n4", "value", "n2", "n");
    REQUIRE_MESSAGE(replaced.ok(), replaced.reason);
    CHECK_FALSE(replaced.notice.empty());
    CHECK(hasWire(*replaced.asset, "g1", "n4", "value", "n2", "n"));
    CHECK_FALSE(hasWire(*replaced.asset, "g1", "n3", "value", "n2", "n"));
}

TEST_CASE("R10: adding from a connected execution output puts the node in between")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome added = current.blueprint.add("g1", "flow.doN", 400, 300, "n1", "then");
    REQUIRE_MESSAGE(added.ok(), added.reason);
    const Asset after = *added.asset;
    const std::string addedId = added.key;
    CHECK(hasWire(after, "g1", "n1", "then", addedId, "exec"));
    CHECK(hasWire(after, "g1", addedId, "then", "n2", "exec"));
    CHECK_FALSE(hasWire(after, "g1", "n1", "then", "n2", "exec"));
    CHECK_FALSE(hasNode(after, "g1", "flow.sequence"));
}

TEST_CASE("R10: adding a machine node makes the machine and its start state")
{
    Session current = session(bp_test::parse(profileJson()));
    const Outcome added = current.blueprint.add("g1", "flow.machine", 300, 200, {}, {});
    REQUIRE_MESSAGE(added.ok(), added.reason);
    const Asset after = *added.asset;
    const Node* node = findNode(after, added.key);
    REQUIRE(node != nullptr);
    const std::string machineId = node->data["machine"].get<std::string>();
    CHECK(!machineId.empty());
    const Graph* machine = findGraph(after, machineId);
    REQUIRE(machine != nullptr);
    CHECK(machine->kind == GraphKind::Machine);
    REQUIRE(machine->nodes.size() == 1);
    CHECK(machine->nodes.front().type == "machine.state");
    CHECK(machine->nodes.front().data["start"] == true);
    const std::string stateId = machine->nodes.front().data["state"].get<std::string>();
    const Graph* state = findGraph(after, stateId);
    REQUIRE(state != nullptr);
    CHECK(state->kind == GraphKind::State);
    CHECK(state->machine == machineId);
    REQUIRE(state->nodes.size() == 1);
    CHECK(state->nodes.front().type == "state.entry");
}

TEST_CASE("R10: events are refused outside event graphs and entries are never added")
{
    Session current = session(bp_test::parse(profileJson()));
    const Outcome event = current.blueprint.add("f1", "event.key", 100, 100, {}, {});
    CHECK_FALSE(event.ok());
    CHECK(event.asset == nullptr);
    const Outcome entry = current.blueprint.add("f1", "function.entry", 100, 100, {}, {});
    CHECK_FALSE(entry.ok());
}

TEST_CASE("R10: drop uses placeSet for a variable in set mode")
{
    Session current = session(bp_test::parse(profileJson()));
    const nlohmann::json item{{"mode", "set"}, {"place", "var.get:v1"}, {"placeSet", "var.set:v1"}};
    const Outcome dropped = current.blueprint.drop("g1", item, 200, 200, {}, {});
    REQUIRE_MESSAGE(dropped.ok(), dropped.reason);
    const Node* node = findNode(*dropped.asset, dropped.key);
    REQUIRE(node != nullptr);
    CHECK(node->type == "var.set");
    CHECK(node->data["variable"] == "v1");
    const nlohmann::json get{{"mode", "get"}, {"place", "var.get:v1"}};
    const Outcome fetched = current.blueprint.drop("g1", get, 200, 300, {}, {});
    REQUIRE_MESSAGE(fetched.ok(), fetched.reason);
    CHECK(findNode(*fetched.asset, fetched.key)->type == "var.get");
}

TEST_CASE("R10: setValue writes, clears and refuses")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome value = current.blueprint.setValue("n3", "duration", 800);
    REQUIRE_MESSAGE(value.ok(), value.reason);
    CHECK(findNode(*value.asset, "n3")->values["duration"] == 800);

    const Outcome cleared = applied(current, value).setValue("n3", "duration", nullptr);
    REQUIRE_MESSAGE(cleared.ok(), cleared.reason);
    CHECK_FALSE(findNode(*cleared.asset, "n3")->values.contains("duration"));

    const Outcome bad = current.blueprint.setValue("n3", "duration", "soon");
    CHECK_FALSE(bad.ok());
    CHECK(bad.asset == nullptr);

    const Outcome missing = current.blueprint.setValue("n3", "exec", 1);
    CHECK_FALSE(missing.ok());
}

TEST_CASE("R10: setValue refuses a connected pin and checks points and enums")
{
    const Asset connected = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v2", "name": "spot", "type": "point", "default": { "x": 0.5, "y": 0.5 } } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "var.set", "x": 300, "y": 60, "data": { "variable": "v2" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "math.expression", "x": 300, "y": 200, "data": { "expression": "1" }, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n4", "result" ], "to": [ "n2", "value" ] } ], "comments": [] }
  ]
})");
    Session current = session(connected);
    const Outcome refused = current.blueprint.setValue("n2", "value", 3);
    CHECK_FALSE(refused.ok());
    CHECK(refused.asset == nullptr);

    const Asset literals = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [
    { "id": "v2", "name": "spot", "type": "point", "default": { "x": 0.5, "y": 0.5 } },
    { "id": "v3", "name": "mode", "type": "enum:t2", "default": "idle" }
  ],
  "enums": [ { "id": "t2", "name": "Mode", "options": [ "idle", "fight" ] } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "var.set", "x": 300, "y": 60, "data": { "variable": "v2" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "var.set", "x": 300, "y": 160, "data": { "variable": "v3" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})");
    Session clean = session(literals);
    const Outcome picked = clean.blueprint.setValue("n2", "value", nlohmann::json{{"x", 0.2}, {"y", 0.3}});
    REQUIRE_MESSAGE(picked.ok(), picked.reason);
    CHECK(findNode(*picked.asset, "n2")->values["value"]["x"] == 0.2);
    const Outcome named = clean.blueprint.setValue("n2", "value", nlohmann::json{{"point", "door"}});
    REQUIRE_MESSAGE(named.ok(), named.reason);
    CHECK_FALSE(clean.blueprint.setValue("n2", "value", 3).ok());
    const Outcome option = clean.blueprint.setValue("n3", "value", "fight");
    REQUIRE_MESSAGE(option.ok(), option.reason);
    CHECK_FALSE(clean.blueprint.setValue("n3", "value", "run").ok());
}

TEST_CASE("R10: promoting an input and an output pin")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome promoted = current.blueprint.promoteToVariable("g1", "n3", "duration");
    REQUIRE_MESSAGE(promoted.ok(), promoted.reason);
    const Asset after = *promoted.asset;
    REQUIRE(after.variables.size() == 2);
    const Variable& variable = after.variables.back();
    CHECK(variable.type == "duration");
    CHECK(variable.defaultValue == 500);
    CHECK_FALSE(variable.name.empty());
    CHECK(validName(variable.name));
    const std::string get = nodeOfType(after, "g1", "var.get");
    REQUIRE(!get.empty());
    CHECK(findNode(after, get)->data["variable"] == variable.id);
    CHECK(hasWire(after, "g1", get, "value", "n3", "duration"));
    CHECK_FALSE(findNode(after, "n3")->values.contains("duration"));

    const Outcome output = current.blueprint.promoteToVariable("g1", "n3", "then");
    CHECK_FALSE(output.ok());
    const Outcome unknown = current.blueprint.promoteToVariable("g1", "n3", "missing");
    CHECK_FALSE(unknown.ok());
    const Outcome exec = current.blueprint.promoteToVariable("g1", "n3", "exec");
    CHECK_FALSE(exec.ok());
}

TEST_CASE("R10: promoting an output pin puts a set after its node")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doN", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.doOnce", "x": 560, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome promoted = current.blueprint.promoteToVariable("g1", "n2", "counter");
    REQUIRE_MESSAGE(promoted.ok(), promoted.reason);
    const Asset& after = *promoted.asset;
    REQUIRE(after.variables.size() == 1);
    CHECK(after.variables.front().type == "int");
    const std::string set = nodeOfType(after, "g1", "var.set");
    REQUIRE(!set.empty());
    CHECK(findNode(after, set)->data["variable"] == after.variables.front().id);
    CHECK(hasWire(after, "g1", "n2", "then", set, "exec"));
    CHECK(hasWire(after, "g1", set, "then", "n3", "exec"));
    CHECK(hasWire(after, "g1", "n2", "counter", set, "value"));
    CHECK_FALSE(hasWire(after, "g1", "n2", "then", "n3", "exec"));
}

TEST_CASE("R10: removing a middle node joins its neighbours")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome removed = current.blueprint.remove("g1", {"n3"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    const Asset& after = *removed.asset;
    CHECK(findNode(after, "n3") == nullptr);
    CHECK(hasWire(after, "g1", "n2", "then", "n4", "exec"));
    CHECK_FALSE(hasWire(after, "g1", "n2", "then", "n3", "exec"));
    CHECK(findNode(current.blueprint.asset(), "n3") != nullptr);
}

TEST_CASE("R10: removing a branch leaves its successors unconnected")
{
    const Asset asset = bp_test::parse(branchJson());
    Session current = session(asset);
    const Outcome removed = current.blueprint.remove("g1", {"n2"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(findNode(*removed.asset, "n2") == nullptr);
    CHECK_FALSE(hasWire(*removed.asset, "g1", "n1", "then", "n4", "exec"));
    CHECK_FALSE(hasWire(*removed.asset, "g1", "n1", "then", "n5", "exec"));
    CHECK(findNode(*removed.asset, "n4") != nullptr);
    CHECK(findNode(*removed.asset, "n5") != nullptr);
}

TEST_CASE("R10: removing a loop leaves its successors unconnected")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.forEach", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.delay", "x": 560, "y": 20, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 560, "y": 220, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "body" ], "to": [ "n3", "exec" ] },
        { "from": [ "n2", "done" ], "to": [ "n4", "exec" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome removed = current.blueprint.remove("g1", {"n2"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK_FALSE(hasWire(*removed.asset, "g1", "n1", "then", "n4", "exec"));
    CHECK_FALSE(hasWire(*removed.asset, "g1", "n1", "then", "n3", "exec"));
    CHECK(findNode(*removed.asset, "n3") != nullptr);
    CHECK(findNode(*removed.asset, "n4") != nullptr);
}

TEST_CASE("R10: a middle default action is healed")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.control", "x": 40, "y": 60, "data": { "event": "onPress" }, "values": {}, "comment": "" },
        { "id": "n2", "type": "default.action", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.doOnce", "x": 560, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] }
      ], "comments": [] }
  ]
})");
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    Session current{.context = hold, .blueprint = Blueprint(shared(asset), hold)};
    const Outcome removed = current.blueprint.remove("g1", {"n2"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(findNode(*removed.asset, "n2") == nullptr);
    CHECK(hasWire(*removed.asset, "g1", "n1", "then", "n3", "exec"));
}

TEST_CASE("R10: a reroute is healed for execution and for data")
{
    const Asset exec = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doOnce", "x": 300, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.doOnce", "x": 820, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n4", "type": "reroute", "x": 560, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n4", "in" ] },
        { "from": [ "n4", "out" ], "to": [ "n3", "exec" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(exec);
    const Outcome removed = current.blueprint.remove("g1", {"n4"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(hasWire(*removed.asset, "g1", "n2", "then", "n3", "exec"));

    const Asset data = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "count", "type": "int", "default": 0 } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doN", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "reroute", "x": 560, "y": 220, "data": {}, "values": {}, "comment": "" },
        { "id": "n5", "type": "var.get", "x": 40, "y": 220, "data": { "variable": "v1" }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n5", "value" ], "to": [ "n4", "in" ] },
        { "from": [ "n4", "out" ], "to": [ "n2", "n" ] }
      ], "comments": [] }
  ]
})");
    Session second = session(data);
    const Outcome dropped = second.blueprint.remove("g1", {"n4"});
    REQUIRE_MESSAGE(dropped.ok(), dropped.reason);
    CHECK(hasWire(*dropped.asset, "g1", "n5", "value", "n2", "n"));
}

TEST_CASE("R10: a gate heals from enter and ignores its control pins")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.gate", "x": 300, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.doOnce", "x": 560, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 300, "y": 220, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "enter" ] },
        { "from": [ "n2", "exit" ], "to": [ "n3", "exec" ] },
        { "from": [ "n4", "then" ], "to": [ "n2", "open" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome removed = current.blueprint.remove("g1", {"n2"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(hasWire(*removed.asset, "g1", "n1", "then", "n3", "exec"));
    CHECK_FALSE(hasWire(*removed.asset, "g1", "n4", "then", "n3", "exec"));
}

TEST_CASE("R10: an entry is kept while the rest is removed")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "F", "public": false, "pure": false, "category": "", "description": "",
      "inputs": [], "outputs": [], "locals": [], "nodes": [
        { "id": "n10", "type": "function.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n11", "type": "function.return", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n10", "then" ], "to": [ "n11", "exec" ] } ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome alone = current.blueprint.remove("f1", {"n10"});
    CHECK_FALSE(alone.ok());
    CHECK(alone.asset == nullptr);
    const Outcome both = current.blueprint.remove("f1", {"n10", "n11"});
    REQUIRE_MESSAGE(both.ok(), both.reason);
    CHECK(findNode(*both.asset, "n10") != nullptr);
    CHECK(findNode(*both.asset, "n11") == nullptr);
    CHECK_FALSE(both.notice.empty());
}

TEST_CASE("R10: removing a default action leaves the event running only its logic")
{
    std::shared_ptr<Context> hold = context("controls/holdF.gsbp");
    const Asset starter = Blueprint::starter(AssetKind::Control, *hold);
    const std::string action = findGraph(starter, "g1")->nodes[1].id;
    Session current{.context = hold, .blueprint = Blueprint(shared(starter), hold)};
    const Outcome removed = current.blueprint.remove("g1", {action});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    const Graph* after = findGraph(*removed.asset, "g1");
    REQUIRE(after != nullptr);
    CHECK(after->nodes.size() == 4);
    CHECK(after->wires.size() == 1);
    CHECK_FALSE(hasWire(*removed.asset, "g1", "n1", "then", action, "exec"));
}

TEST_CASE("R10: pasting keeps the inside wires and gives fresh ids")
{
    Session current = session(bp_test::parse(chainJson()));
    const std::string text = current.blueprint.copy({"n2", "n3"});
    const Outcome pasted = current.blueprint.paste("g1", text, 100, 500);
    REQUIRE_MESSAGE(pasted.ok(), pasted.reason);
    const Asset& after = *pasted.asset;
    const Graph* graph = findGraph(after, "g1");
    REQUIRE(graph != nullptr);
    CHECK(graph->nodes.size() == 6);
    CHECK(!pasted.key.empty());
    CHECK(pasted.key != "n2");
    const auto delays = std::ranges::count_if(graph->nodes, [](const Node& node) { return node.type == "flow.delay"; });
    CHECK(delays == 2);
    const auto pastedWires = std::ranges::count_if(graph->wires, [](const Wire& wire) {
        return wire.from.node != "n1" && wire.from.node != "n2" && wire.from.node != "n3" && wire.from.node != "n4";
    });
    CHECK(pastedWires >= 1);
    const Outcome bad = current.blueprint.paste("g1", "not json", 0, 0);
    CHECK_FALSE(bad.ok());
    CHECK(bad.asset == nullptr);
    const std::string eventText = current.blueprint.copy({"n1"});
    CHECK_FALSE(current.blueprint.paste("f1", eventText, 0, 0).ok());
}

TEST_CASE("R10: duplicating puts a copy down and right")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome duplicated = current.blueprint.duplicate("g1", {"n2"});
    REQUIRE_MESSAGE(duplicated.ok(), duplicated.reason);
    const Node* copy = findNode(*duplicated.asset, duplicated.key);
    REQUIRE(copy != nullptr);
    CHECK(copy->type == "flow.doOnce");
    CHECK(copy->x == 330);
    CHECK(copy->y == 90);
    CHECK_FALSE(current.blueprint.duplicate("g1", {}).ok());
}

TEST_CASE("R12: a block picked on an execution wire is placed between and connected on both sides")
{
    Session current = session(bp_test::parse(chainJson()));
    const Wire wire{.from = PinRef{.node = "n2", .pin = "then"}, .to = PinRef{.node = "n3", .pin = "exec"}};
    const Outcome inserted = current.blueprint.insertBlockOnWire(wireKey(wire), "flow.doOnce");
    REQUIRE_MESSAGE(inserted.ok(), inserted.reason);
    REQUIRE(inserted.asset != nullptr);
    const Asset& after = *inserted.asset;
    const Node* placed = findNode(after, inserted.key);
    REQUIRE(placed != nullptr);
    CHECK(placed->type == "flow.doOnce");
    CHECK(placed->x > findNode(after, "n2")->x);
    CHECK(placed->x < findNode(after, "n3")->x);
    CHECK(hasWire(after, "g1", "n2", "then", inserted.key, "exec"));
    CHECK(hasWire(after, "g1", inserted.key, "then", "n3", "exec"));
    CHECK_FALSE(hasWire(after, "g1", "n2", "then", "n3", "exec"));
}

TEST_CASE("R12: a block picked on a data wire connects only the pins whose types fit")
{
    const Asset start = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "label", "type": "text", "default": "" } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "var.get", "x": 40, "y": 240, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "text.print", "x": 560, "y": 240, "data": {}, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n2", "value" ], "to": [ "n3", "text" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(start);
    const Wire wire{.from = PinRef{.node = "n2", .pin = "value"}, .to = PinRef{.node = "n3", .pin = "text"}};
    const Outcome inserted = current.blueprint.insertBlockOnWire(wireKey(wire), "text.reverse");
    REQUIRE_MESSAGE(inserted.ok(), inserted.reason);
    REQUIRE(inserted.asset != nullptr);
    const Asset& after = *inserted.asset;
    const Node* placed = findNode(after, inserted.key);
    REQUIRE(placed != nullptr);
    CHECK(placed->type == "text.reverse");
    CHECK(hasWire(after, "g1", "n2", "value", inserted.key, "text"));
    CHECK(hasWire(after, "g1", inserted.key, "result", "n3", "text"));
    CHECK_FALSE(hasWire(after, "g1", "n2", "value", "n3", "text"));

    const Outcome number = current.blueprint.insertBlockOnWire(wireKey(wire), "math.sqrt");
    REQUIRE_MESSAGE(number.ok(), number.reason);
    const Node* other = findNode(*number.asset, number.key);
    REQUIRE(other != nullptr);
    CHECK(other->type == "math.sqrt");
    CHECK_FALSE(hasWire(*number.asset, "g1", "n2", "value", number.key, "value"));
    CHECK_FALSE(hasWire(*number.asset, "g1", number.key, "result", "n3", "text"));
    CHECK(hasWire(*number.asset, "g1", "n2", "value", "n3", "text"));
}

TEST_CASE("R12: deleting a middle block keeps the blocks after it and their wires")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome removed = current.blueprint.remove("g1", {"n3"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    const Asset& after = *removed.asset;
    CHECK(findNode(after, "n3") == nullptr);
    CHECK(findNode(after, "n4") != nullptr);
    CHECK(hasWire(after, "g1", "n2", "then", "n4", "exec"));
    CHECK(findNode(after, "n4")->x == 820);
}

TEST_CASE("R12: deleting and reconnecting joins the execution wire and the data wire that fits")
{
    const Asset start = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "label", "type": "text", "default": "" } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "var.set", "x": 300, "y": 60, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "text.print", "x": 560, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "var.get", "x": 40, "y": 240, "data": { "variable": "v1" }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n4", "value" ], "to": [ "n2", "value" ] },
        { "from": [ "n2", "result" ], "to": [ "n3", "text" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(start);
    const Outcome removed = current.blueprint.removeAndReconnect("g1", {"n2"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    const Asset& after = *removed.asset;
    CHECK(findNode(after, "n2") == nullptr);
    CHECK(hasWire(after, "g1", "n1", "then", "n3", "exec"));
    CHECK(hasWire(after, "g1", "n4", "value", "n3", "text"));
    CHECK(findNode(after, "n3") != nullptr);
    CHECK(findNode(after, "n4") != nullptr);
    CHECK_FALSE(hasWire(after, "g1", "n4", "value", "n3", "exec"));
}

TEST_CASE("R12: deleting without reconnecting keeps the wires of the blocks that stay apart")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome removed = current.blueprint.remove("g1", {"n3"});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(findNode(*removed.asset, "n3") == nullptr);
    CHECK(findNode(*removed.asset, "n4") != nullptr);
    CHECK(findNode(*removed.asset, "n4")->x == 820);
    CHECK_FALSE(current.blueprint.removeAndReconnect("g1", {"missing"}).asset != nullptr);
}

TEST_CASE("R12: every block the picker offers starts with values its own rules accept")
{
    const Asset empty = bp_test::parse(R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile",
        "graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
        {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""}],
        "wires":[],"comments":[]}]})json");
    Session current = session(empty);
    const Graph* page = findGraph(current.blueprint.asset(), "g1");
    REQUIRE(page != nullptr);
    const std::vector<CatalogEntry> entries = gs::bp::catalog(current.blueprint.asset(), *page, *current.context, {},
                                                              {}, {});
    REQUIRE_FALSE(entries.empty());

    int checked = 0;
    for (const CatalogEntry& entry : entries) {
        CAPTURE(entry.id);
        if (entry.node.type.empty()) {
            continue;
        }
        const Outcome added = current.blueprint.add("g1", entry.id, 200.0, 40.0, {}, {});
        if (!added.ok()) {
            continue;
        }
        const Asset& asset = *added.asset;
        const Graph* graph = findGraph(asset, "g1");
        REQUIRE(graph != nullptr);
        const Node* node = findNode(asset, added.key);
        REQUIRE(node != nullptr);
        const NodeSpec spec = specOf(asset, *graph, *node, *current.context);
        bool everyRequiredPinHasDefault = true;
        for (const PinSpec& pin : spec.inputs) {
            if (pin.exec || pin.optional) {
                continue;
            }
            if (!typeHasDefault(asset, pin.type, current.context.get())) {
                everyRequiredPinHasDefault = false;
                continue;
            }
            if (!pin.defaultValue.is_number()) {
                continue;
            }
            const double value = pin.defaultValue.get<double>();
            CAPTURE(pin.id);
            if (pin.min.has_value()) {
                CHECK_MESSAGE(value >= *pin.min, entry.id);
            }
            if (pin.max.has_value()) {
                CHECK_MESSAGE(value <= *pin.max, entry.id);
            }
        }
        if (!everyRequiredPinHasDefault) {
            continue;
        }
        ++checked;
        for (const Diagnostic& diagnostic : validate(asset, *current.context)) {
            if (diagnostic.code != "bp.requiredPin" || diagnostic.node != added.key) {
                continue;
            }
            CAPTURE(diagnostic.pin);
            CHECK_MESSAGE(false, entry.id);
        }
    }
    CHECK(checked > 20);
}

TEST_CASE("R12: an event waiting block added from the picker waits an interval the runtime accepts")
{
    const Asset empty = bp_test::parse(R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile",
        "graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
        {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""}],
        "wires":[],"comments":[]}]})json");
    Session current = session(empty);
    for (const auto& [id, member, pin] :
         {std::tuple{"event.api:after", "after", "delayMs"}, std::tuple{"event.api:every", "every", "intervalMs"}}) {
        CAPTURE(id);
        const Outcome added = current.blueprint.add("g1", id, 200.0, 40.0, {}, {});
        REQUIRE_MESSAGE(added.ok(), added.reason);
        const Asset& asset = *added.asset;
        const Node* node = findNode(asset, added.key);
        REQUIRE(node != nullptr);
        const Graph* graph = findGraph(asset, "g1");
        REQUIRE(graph != nullptr);
        const NodeSpec spec = specOf(asset, *graph, *node, *current.context);
        const PinSpec* declared = inputPin(spec, pin);
        REQUIRE(declared != nullptr);
        REQUIRE(declared->defaultValue.is_number());
        CHECK(declared->min.has_value());
        CHECK(declared->max.has_value());
        if (declared->min.has_value() && declared->max.has_value()) {
            CHECK(declared->defaultValue.get<double>() >= *declared->min);
            CHECK(declared->defaultValue.get<double>() <= *declared->max);
            CHECK(declared->defaultValue.get<double>() >= 1.0);
        }

        const gs::bp::CompileResult compiled =
            gs::bp::compile(asset, *current.context, {.module = std::string("logic.gsbp")});
        const std::string firstProblem =
            compiled.diagnostics.empty() ? std::string() : compiled.diagnostics.front().text;
        INFO(firstProblem);
        REQUIRE(compiled.ok);
        CHECK(compiled.javascript.find("globalThis." + std::string(member) + "(0,") == std::string::npos);
        CHECK(compiled.javascript.find("globalThis." + std::string(member) + "(undefined,") == std::string::npos);
    }
}

TEST_CASE("R12: a waiting block whose constant is 0 is reported before the logic runs")
{
    for (const auto& [type, member, pin] :
         {std::tuple{"event.api:after", "after", "delayMs"}, std::tuple{"event.api:every", "every", "intervalMs"}}) {
        CAPTURE(type);
        nlohmann::json file = nlohmann::json::parse(R"json({"format":"gamescrcpy.blueprint","version":1,
            "kind":"profile","graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
            {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""}],
            "wires":[],"comments":[]}]})json");
        nlohmann::json node{{"id", "n2"},
                            {"type", "event.api"},
                            {"x", 200.0},
                            {"y", 40.0},
                            {"data", {{"member", member}}},
                            {"values", {{pin, 0}}},
                            {"comment", ""}};
        file["graphs"][0]["nodes"].push_back(node);
        const Asset asset = bp_test::parse(file.dump());
        const std::vector<Diagnostic> diagnostics = validate(asset, *bp_test::context());
        const auto reported = std::ranges::find(diagnostics, std::string("bp.valueRange"), &Diagnostic::code);
        REQUIRE_MESSAGE(reported != diagnostics.end(), type);
        CHECK(reported->node == "n2");
        CHECK(reported->pin == pin);
        CHECK(reported->severity == Severity::Error);

        const Asset empty = bp_test::parse(R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile",
            "graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
            {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""}],
            "wires":[],"comments":[]}]})json");
        Session current = session(empty);
        const Outcome added = current.blueprint.add("g1", type, 200.0, 40.0, {}, {});
        REQUIRE_MESSAGE(added.ok(), added.reason);
        const Outcome refused = current.blueprint.setValue(added.key, pin, 0);
        CHECK_FALSE(refused.ok());
        CHECK_FALSE(refused.reason.empty());
    }
}

TEST_CASE("R12: a constant a wire covers is not reported for its range, since the wire supplies the value")
{
    const Asset asset = bp_test::parse(R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile",
        "variables":[{"id":"v1","name":"wait","type":"int","default":250}],
        "graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
        {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""},
        {"id":"n2","type":"event.api","x":200,"y":40,"data":{"member":"after"},"values":{"delayMs":0},"comment":""},
        {"id":"n3","type":"var.get","x":40,"y":160,"data":{"variable":"v1"},"values":{},"comment":""}],
        "wires":[{"from":["n1","then"],"to":["n2","exec"]},{"from":["n3","value"],"to":["n2","delayMs"]}],
        "comments":[]}]})json");

    const std::vector<Diagnostic> covered = validate(asset, *bp_test::context());
    CHECK(std::ranges::find(covered, std::string("bp.valueRange"), &Diagnostic::code) == covered.end());

    nlohmann::json bare = nlohmann::json::parse(R"json({"format":"gamescrcpy.blueprint","version":1,
        "kind":"profile","graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
        {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""},
        {"id":"n2","type":"event.api","x":200,"y":40,"data":{"member":"after"},"values":{"delayMs":0},"comment":""}],
        "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json");
    const std::vector<Diagnostic> alone = validate(bp_test::parse(bare.dump()), *bp_test::context());
    CHECK(std::ranges::find(alone, std::string("bp.valueRange"), &Diagnostic::code) != alone.end());
}

TEST_CASE("R12: a pin the rules only bound on one side says which side, not a range with an empty end")
{
    const std::vector<std::tuple<std::string, std::string, std::string, double>> wanted{
        {"flow.waitUntil", "interval", "bp.valueAtLeast", 0.0}};
    for (const auto& [type, pin, code, value] : wanted) {
        CAPTURE(type);
        nlohmann::json file = nlohmann::json::parse(R"json({"format":"gamescrcpy.blueprint","version":1,
            "kind":"profile","graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
            {"id":"n1","type":"event.load","x":0,"y":0,"data":{},"values":{},"comment":""},
            {"id":"n2","type":"flow.waitUntil","x":200,"y":40,"data":{},"values":{},"comment":""}],
            "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json");
        file["graphs"][0]["nodes"][1]["type"] = type;
        file["graphs"][0]["nodes"][1]["values"][pin] = value;
        const std::vector<Diagnostic> found = validate(bp_test::parse(file.dump()), *bp_test::context());
        const auto reported = std::ranges::find(found, code, &Diagnostic::code);
        REQUIRE(reported != found.end());
        CHECK(reported->pin == pin);
        CHECK(reported->args.size() == std::size_t{1});
        CAPTURE(reported->text);
        CHECK(reported->text.find("This value must be") == 0);
        CHECK(reported->text.find(" to ") == std::string::npos);
        CHECK(std::ranges::find(found, std::string("bp.valueRange"), &Diagnostic::code) == found.end());
    }
}

TEST_CASE("R12: a block cannot be spliced between an event and its default action, and the wire after it still takes one")
{
    Session current = session(bp_test::parse(R"json({"format":"gamescrcpy.blueprint","version":1,
        "kind":"control","control":"fire","graphs":[{"id":"g1","kind":"event","name":"Events","nodes":[
        {"id":"n1","type":"event.control","x":40,"y":60,"data":{"event":"onPress"},"values":{},"comment":""},
        {"id":"n2","type":"default.action","x":300,"y":60,"data":{},"values":{},"comment":""},
        {"id":"n3","type":"flow.stop","x":560,"y":60,"data":{},"values":{},"comment":""}],
        "wires":[{"from":["n1","then"],"to":["n2","exec"]},{"from":["n2","then"],"to":["n3","exec"]}],
        "comments":[]}]})json"));
    const std::string eventToDefault = "n1:then>n2:exec";
    const Outcome blocked = current.blueprint.insertBlockOnWire(eventToDefault, "flow.doOnce");
    CHECK_FALSE(blocked.ok());
    CHECK(blocked.reason == "The default action always comes first in its event");

    const Outcome added = current.blueprint.add("g1", "flow.doOnce", 450, 200, {}, {});
    REQUIRE_MESSAGE(added.ok(), added.reason);
    const Blueprint withBlock = applied(current, added);
    const Outcome nodeBlocked = withBlock.insertOnWire(eventToDefault, added.key);
    CHECK_FALSE(nodeBlocked.ok());
    CHECK(nodeBlocked.reason == "The default action always comes first in its event");

    const Outcome after = current.blueprint.insertBlockOnWire("n2:then>n3:exec", "flow.doOnce");
    REQUIRE_MESSAGE(after.ok(), after.reason);
}

TEST_CASE("R12: a block goes on a wire that exists, and the wire it replaced is gone")
{
    Session current = session(bp_test::parse(chainJson()));
    const Wire wire{.from = PinRef{.node = "n2", .pin = "then"}, .to = PinRef{.node = "n3", .pin = "exec"}};
    CHECK(current.blueprint.insertBlockOnWire("n2:then>n9:exec", "flow.doOnce").reason == "reason:notFound");
    const Outcome spliced = current.blueprint.insertBlockOnWire(wireKey(wire), "flow.doOnce");
    REQUIRE_MESSAGE(spliced.ok(), spliced.reason);
    CHECK_FALSE(hasWire(*spliced.asset, "g1", "n2", "then", "n3", "exec"));
}

TEST_CASE("R10: a node dropped on a wire sits between and pushes what overlaps")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome added = current.blueprint.add("g1", "flow.doOnce", 450, 60, {}, {});
    REQUIRE_MESSAGE(added.ok(), added.reason);
    Blueprint blueprint = applied(current, added);
    const Wire wire{.from = PinRef{.node = "n2", .pin = "then"}, .to = PinRef{.node = "n3", .pin = "exec"}};
    const Outcome inserted = blueprint.insertOnWire(wireKey(wire), added.key);
    REQUIRE_MESSAGE(inserted.ok(), inserted.reason);
    const Asset& after = *inserted.asset;
    CHECK(hasWire(after, "g1", "n2", "then", added.key, "exec"));
    CHECK(hasWire(after, "g1", added.key, "then", "n3", "exec"));
    CHECK_FALSE(hasWire(after, "g1", "n2", "then", "n3", "exec"));
    CHECK(findNode(after, "n3")->x > 560);
    CHECK(findNode(after, "n4")->x == 820);
}

TEST_CASE("R10: comments wrap the selected nodes and follow an edit")
{
    Session current = session(bp_test::parse(chainJson()));
    const Outcome added = current.blueprint.addComment("g1", {"n2", "n3"});
    REQUIRE_MESSAGE(added.ok(), added.reason);
    const Graph* graph = findGraph(*added.asset, "g1");
    REQUIRE(graph != nullptr);
    REQUIRE(graph->comments.size() == 1);
    const Comment& comment = graph->comments.front();
    CHECK(comment.id == added.key);
    CHECK(comment.x <= 300 - 24);
    CHECK(comment.y <= 60 - 54);
    CHECK(comment.width > 300);
    CHECK(comment.height > 80);
    CHECK_FALSE(comment.title.empty());

    Blueprint blueprint = applied(current, added);
    const Outcome edited = blueprint.editComment("g1", added.key,
                                                 nlohmann::json{{"title", "Fight"}, {"color", "red"}, {"width", 400}});
    REQUIRE_MESSAGE(edited.ok(), edited.reason);
    const Comment& changed = findGraph(*edited.asset, "g1")->comments.front();
    CHECK(changed.title == "Fight");
    CHECK(changed.color == "red");
    CHECK(changed.width == 400);
    CHECK_FALSE(blueprint.editComment("g1", "c99", nlohmann::json{{"title", "x"}}).ok());
}

TEST_CASE("R10: moving shifts nodes and leaves the file it came from alone")
{
    Session current = session(bp_test::parse(chainJson()));
    const double before = findNode(current.blueprint.asset(), "n2")->x;
    const double top = findNode(current.blueprint.asset(), "n3")->y;
    const Outcome moved = current.blueprint.move("g1", {"n2", "n3"}, 10.4, -10.4);
    REQUIRE_MESSAGE(moved.ok(), moved.reason);
    CHECK(findNode(*moved.asset, "n2")->x == before + 10);
    CHECK(findNode(*moved.asset, "n3")->y == top - 10);
    CHECK(findNode(current.blueprint.asset(), "n2")->x == before);
    CHECK(moved.asset.get() != &current.blueprint.asset());
    CHECK(current.blueprint.move("g1", {"n2"}, 0, 0).ok());
    CHECK(current.blueprint.move("g1", {"n2"}, 0, 0).asset == nullptr);
}

TEST_CASE("R10: a reroute splits a wire")
{
    Session current = session(bp_test::parse(chainJson()));
    const Wire wire{.from = PinRef{.node = "n2", .pin = "then"}, .to = PinRef{.node = "n3", .pin = "exec"}};
    const Outcome split = current.blueprint.addReroute("g1", wireKey(wire), 400, 120);
    REQUIRE_MESSAGE(split.ok(), split.reason);
    const Node* reroute = findNode(*split.asset, split.key);
    REQUIRE(reroute != nullptr);
    CHECK(reroute->type == "reroute");
    CHECK(reroute->x == 400);
    CHECK(reroute->y == 120);
    CHECK(hasWire(*split.asset, "g1", "n2", "then", split.key, "in"));
    CHECK(hasWire(*split.asset, "g1", split.key, "out", "n3", "exec"));
    CHECK_FALSE(current.blueprint.addReroute("g1", "n2:then>n9:exec", 0, 0).ok());
}

TEST_CASE("R10: arranging lays an event out left to right and twice changes nothing")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 700, "y": 400, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doOnce", "x": 100, "y": 20, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.delay", "x": 500, "y": 700, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 20, "y": 300, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome arranged = current.blueprint.arrange("g1");
    REQUIRE_MESSAGE(arranged.ok(), arranged.reason);
    const Asset& after = *arranged.asset;
    const double x1 = findNode(after, "n1")->x;
    const double x2 = findNode(after, "n2")->x;
    const double x3 = findNode(after, "n3")->x;
    const double x4 = findNode(after, "n4")->x;
    CHECK(x1 < x2);
    CHECK(x2 < x3);
    CHECK(x3 < x4);
    Session again{.context = current.context, .blueprint = Blueprint(arranged.asset, current.context)};
    const Outcome twice = again.blueprint.arrange("g1");
    REQUIRE_MESSAGE(twice.ok(), twice.reason);
    CHECK(findNode(*twice.asset, "n1")->x == x1);
    CHECK(findNode(*twice.asset, "n4")->x == x4);
}

TEST_CASE("R10: arranging keeps pure blocks beside their consumer and spreads the loose ones in a grid")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "count", "type": "int", "default": 0 } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 40, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doOnce", "x": 300, "y": 40, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.delay", "x": 560, "y": 40, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.branch", "x": 820, "y": 40, "data": {}, "values": {}, "comment": "" },
        { "id": "n5", "type": "flow.doOnce", "x": 1080, "y": 40, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "p1", "type": "math.expression", "x": 820, "y": 300, "data": { "expression": "a+b" }, "values": {}, "comment": "" },
        { "id": "p2", "type": "var.get", "x": 560, "y": 300, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "p3", "type": "var.get", "x": 560, "y": 420, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "p4", "type": "var.get", "x": 300, "y": 420, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "l1", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l2", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l3", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l4", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l5", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l6", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l7", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l8", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l9", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l10", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l11", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l12", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l13", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l14", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l15", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l16", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l17", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l18", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l19", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "l20", "type": "flow.doOnce", "x": 0, "y": 0, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n4", "true" ], "to": [ "n5", "exec" ] },
        { "from": [ "p1", "result" ], "to": [ "n4", "condition" ] },
        { "from": [ "p2", "value" ], "to": [ "p1", "a" ] },
        { "from": [ "p3", "value" ], "to": [ "p1", "b" ] },
        { "from": [ "p4", "value" ], "to": [ "n3", "duration" ] }
      ], "comments": [] }
  ]
})");
    Sizes sizes;
    sizes["n3"] = Size{.width = 240, .height = 90};
    sizes["n4"] = Size{.width = 300, .height = 140};
    sizes["p1"] = Size{.width = 220, .height = 120};
    sizes["p4"] = Size{.width = 200, .height = 100};
    sizes["l1"] = Size{.width = 400, .height = 120};
    std::shared_ptr<const Context> ctx = context();
    Blueprint blueprint(shared(asset), ctx, sizes);
    const Outcome arranged = blueprint.arrange("g1");
    REQUIRE_MESSAGE(arranged.ok(), arranged.reason);
    const Asset& after = *arranged.asset;
    checkSpreadOut(after, "g1", sizes);

    const Node* delay = findNode(after, "n3");
    const Node* branch = findNode(after, "n4");
    const Node* first = findNode(after, "p1");
    const Node* second = findNode(after, "p2");
    const Node* third = findNode(after, "p3");
    const Node* fourth = findNode(after, "p4");
    REQUIRE(delay != nullptr);
    REQUIRE(branch != nullptr);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(third != nullptr);
    REQUIRE(fourth != nullptr);
    CHECK(first->x > delay->x + 240);
    CHECK(first->x + 220 <= branch->x);
    CHECK(second->x + 176 <= first->x);
    CHECK(third->x + 176 <= first->x);
    CHECK(fourth->x + 200 <= delay->x);

    std::set<double> looseColumns;
    for (int index = 1; index <= 20; ++index) {
        const Node* loose = findNode(after, "l" + std::to_string(index));
        REQUIRE(loose != nullptr);
        looseColumns.insert(loose->x);
    }
    CHECK(looseColumns.size() > 1);
}

TEST_CASE("R10: arranging puts a second event below the first row")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "count", "type": "int", "default": 0 } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 40, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.delay", "x": 300, "y": 40, "data": {}, "values": {}, "comment": "" },
        { "id": "p1", "type": "var.get", "x": 40, "y": 200, "data": { "variable": "v1" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "event.task", "x": 40, "y": 400, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doN", "x": 300, "y": 400, "data": {}, "values": {}, "comment": "" },
        { "id": "p2", "type": "var.get", "x": 40, "y": 560, "data": { "variable": "v1" }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "p1", "value" ], "to": [ "n2", "duration" ] },
        { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "p2", "value" ], "to": [ "n4", "n" ] }
      ], "comments": [] }
  ]
})");
    Sizes sizes;
    sizes["n2"] = Size{.width = 260, .height = 120};
    sizes["p1"] = Size{.width = 200, .height = 90};
    sizes["n4"] = Size{.width = 220, .height = 80};
    sizes["p2"] = Size{.width = 180, .height = 100};
    std::shared_ptr<const Context> ctx = context();
    Blueprint blueprint(shared(asset), ctx, sizes);
    const Outcome arranged = blueprint.arrange("g1");
    REQUIRE_MESSAGE(arranged.ok(), arranged.reason);
    const Asset& after = *arranged.asset;
    checkSpreadOut(after, "g1", sizes);

    double firstBottom = 0;
    for (const std::string_view id : {"n1", "n2", "p1"}) {
        const Node* node = findNode(after, id);
        REQUIRE(node != nullptr);
        firstBottom = std::max(firstBottom, node->y + nodeHeight(sizes, id));
    }
    for (const std::string_view id : {"n3", "n4", "p2"}) {
        const Node* node = findNode(after, id);
        REQUIRE(node != nullptr);
        CHECK(node->y >= firstBottom + 120);
    }
}

TEST_CASE("R10: arranging a machine page sizes its grid by the widest and tallest state")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "m1", "kind": "machine", "name": "M", "nodes": [
        { "id": "s1", "type": "machine.state", "x": 0, "y": 0, "data": { "start": true }, "values": {}, "comment": "" },
        { "id": "s2", "type": "machine.state", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" },
        { "id": "s3", "type": "machine.state", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" },
        { "id": "s4", "type": "machine.state", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" },
        { "id": "s5", "type": "machine.state", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})");
    Sizes sizes;
    sizes["s1"] = Size{.width = 420, .height = 260};
    std::shared_ptr<const Context> ctx = context();
    Blueprint blueprint(shared(asset), ctx, sizes);
    const Outcome arranged = blueprint.arrange("m1");
    REQUIRE_MESSAGE(arranged.ok(), arranged.reason);
    const Asset& after = *arranged.asset;
    checkSpreadOut(after, "m1", sizes);
    const Node* first = findNode(after, "s1");
    const Node* second = findNode(after, "s2");
    const Node* fifth = findNode(after, "s5");
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(fifth != nullptr);
    CHECK(second->x >= first->x + 420 + 80);
    CHECK(fifth->y >= first->y + 260 + 80);
}

TEST_CASE("R10: the machine page adds states, transitions, labels and a start")
{
    Session current = session(bp_test::parse(machineJson()));
    const Outcome first = current.blueprint.addState("m1", 120, 140);
    REQUIRE_MESSAGE(first.ok(), first.reason);
    Blueprint blueprint = applied(current, first);
    const Node* firstNode = findNode(*first.asset, first.key);
    REQUIRE(firstNode != nullptr);
    CHECK(firstNode->type == "machine.state");
    CHECK(firstNode->data["start"] == true);
    const std::string firstState = firstNode->data["state"].get<std::string>();
    const Graph* stateGraph = findGraph(*first.asset, firstState);
    REQUIRE(stateGraph != nullptr);
    CHECK(stateGraph->kind == GraphKind::State);
    CHECK(stateGraph->machine == "m1");
    REQUIRE(stateGraph->nodes.size() == 1);
    CHECK(stateGraph->nodes.front().type == "state.entry");

    const Outcome second = blueprint.addState("m1", 480, 140);
    REQUIRE_MESSAGE(second.ok(), second.reason);
    blueprint = applied(current, second);
    CHECK(findNode(*second.asset, second.key)->data["start"] == false);
    const Outcome join = blueprint.connectStates(first.key, second.key);
    REQUIRE_MESSAGE(join.ok(), join.reason);
    blueprint = applied(current, join);
    CHECK(hasWire(*join.asset, "m1", first.key, "out", second.key, "in"));
    CHECK_FALSE(blueprint.connectStates(first.key, second.key).ok());

    const Wire transition{.from = PinRef{.node = first.key, .pin = "out"},
                          .to = PinRef{.node = second.key, .pin = "in"}};
    const Outcome label = blueprint.setTransitionLabel(wireKey(transition), "fight");
    REQUIRE_MESSAGE(label.ok(), label.reason);
    CHECK(findGraph(*label.asset, "m1")->wires.front().label == "fight");
    Blueprint labelled = applied(current, label);
    const Outcome cleared = labelled.setTransitionLabel(wireKey(transition), "");
    REQUIRE_MESSAGE(cleared.ok(), cleared.reason);
    CHECK(findGraph(*cleared.asset, "m1")->wires.front().label.empty());

    const Outcome renamed = blueprint.renameState(second.key, "Running");
    REQUIRE_MESSAGE(renamed.ok(), renamed.reason);
    CHECK(findGraph(*renamed.asset, findNode(*renamed.asset, second.key)->data["state"].get<std::string>())->name
          == "Running");
    CHECK_FALSE(blueprint.renameState(second.key, "1bad").ok());
    CHECK_FALSE(blueprint.renameState(second.key, "Idle").ok());
    const Outcome start = blueprint.setStart(second.key);
    REQUIRE_MESSAGE(start.ok(), start.reason);
    CHECK(findNode(*start.asset, second.key)->data["start"] == true);
    CHECK(findNode(*start.asset, first.key)->data["start"] == false);
}

TEST_CASE("R10: replacing, renaming and removing a control")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "get.control", "x": 300, "y": 60, "data": { "control": "holdF", "member": "pressed" }, "values": {}, "comment": "" },
        { "id": "n3", "type": "get.control", "x": 300, "y": 160, "data": { "control": "gone", "member": "pressed" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome replaced = current.blueprint.replaceControl("n3", "gone", "tapG");
    REQUIRE_MESSAGE(replaced.ok(), replaced.reason);
    CHECK(findNode(*replaced.asset, "n3")->data["control"] == "tapG");
    CHECK_FALSE(current.blueprint.replaceControl("n3", "gone", "missing").ok());
    CHECK_FALSE(current.blueprint.replaceControl("n2", "gone", "tapG").ok());

    const Outcome renamed = current.blueprint.renameControl("holdF", "tapG");
    REQUIRE_MESSAGE(renamed.ok(), renamed.reason);
    CHECK(findNode(*renamed.asset, "n2")->data["control"] == "tapG");
    CHECK(current.blueprint.renameControl("nothing", "tapG").asset == nullptr);

    const Outcome removed = current.blueprint.removeControlUses("holdF");
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(findNode(*removed.asset, "n2") == nullptr);
    CHECK(findNode(*removed.asset, "n3") != nullptr);
    CHECK(current.blueprint.removeControlUses("nothing").asset == nullptr);
}

TEST_CASE("R10: a read-only context refuses every edit")
{
    std::shared_ptr<Context> locked = context();
    locked->readOnly = true;
    const Asset asset = bp_test::parse(chainJson());
    Session current{.context = locked, .blueprint = Blueprint(shared(asset), locked)};
    CHECK(current.blueprint.connect("n1", "then", "n2", "exec").reason == "reason:readOnly");
    CHECK(current.blueprint.add("g1", "flow.branch", 0, 0, {}, {}).reason == "reason:readOnly");
    CHECK(current.blueprint.remove("g1", {"n2"}).reason == "reason:readOnly");
    CHECK(current.blueprint.removeAndReconnect("g1", {"n2"}).reason == "reason:readOnly");
    CHECK(current.blueprint.insertBlockOnWire("n1:then>n2:exec", "flow.doOnce").reason == "reason:readOnly");
    CHECK(current.blueprint.setValue("n3", "duration", 1).reason == "reason:readOnly");
    CHECK(current.blueprint.move("g1", {"n2"}, 1, 1).reason == "reason:readOnly");
    CHECK(current.blueprint.paste("g1", current.blueprint.copy({"n2"}), 0, 0).reason == "reason:readOnly");
}

TEST_CASE("R10: collapsing two blocks into a function keeps both kinds of values")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "count", "type": "int", "default": 0 } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doN", "x": 300, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "flow.delay", "x": 560, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 900, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" },
        { "id": "n5", "type": "math.expression", "x": 100, "y": 300, "data": { "expression": "1+1" }, "values": {}, "comment": "" },
        { "id": "n6", "type": "var.set", "x": 600, "y": 300, "data": { "variable": "v1" }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n3", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n5", "result" ], "to": [ "n3", "duration" ] },
        { "from": [ "n2", "counter" ], "to": [ "n6", "value" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome collapsed = current.blueprint.collapse("g1", {"n2", "n3"});
    REQUIRE_MESSAGE(collapsed.ok(), collapsed.reason);
    const Asset& after = *collapsed.asset;
    const Node* call = findNode(after, collapsed.key);
    REQUIRE(call != nullptr);
    CHECK(call->type == "call.function");
    CHECK(call->x == 300);
    CHECK(call->y == 60);
    const std::string functionId = call->data["function"].get<std::string>();
    const Graph* function = findGraph(after, functionId);
    REQUIRE(function != nullptr);
    CHECK(function->kind == GraphKind::Function);
    REQUIRE(function->inputs.size() == 1);
    CHECK(function->inputs.front().type == "float");
    REQUIRE(function->outputs.size() == 1);
    CHECK(function->outputs.front().type == "int");
    CHECK(findNode(*function, "n2") != nullptr);
    CHECK(findNode(*function, "n3") != nullptr);
    CHECK(findNode(*findGraph(after, "g1"), "n2") == nullptr);
    CHECK(hasWire(after, "g1", "n1", "then", collapsed.key, "exec"));
    CHECK(hasWire(after, "g1", collapsed.key, "then", "n4", "exec"));
    CHECK(hasWire(after, "g1", "n5", "result", collapsed.key, function->inputs.front().id));
    CHECK(hasWire(after, "g1", collapsed.key, function->outputs.front().id, "n6", "value"));
    const std::string entry = nodeOfType(after, functionId, "function.entry");
    REQUIRE(!entry.empty());
    CHECK(hasWire(after, functionId, entry, function->inputs.front().id, "n3", "duration"));
    CHECK(hasWire(after, functionId, "n2", "then", "n3", "exec"));

    const Outcome noEntry = current.blueprint.collapse("g1", {"n5"});
    CHECK_FALSE(noEntry.ok());
    const Outcome event = current.blueprint.collapse("g1", {"n1"});
    CHECK_FALSE(event.ok());
    CHECK(current.blueprint.collapse("g1", {}).asset == nullptr);
}

TEST_CASE("R10: collapsing blocks into a collapsed graph keeps the tunnels and expanding brings the blocks back")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.delay", "x": 300, "y": 60, "data": {}, "values": { "duration": 500 }, "comment": "" },
        { "id": "n3", "type": "math.expression", "x": 100, "y": 260, "data": { "expression": "1+1" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 620, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n3", "result" ], "to": [ "n2", "duration" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome collapsed = current.blueprint.collapseNodes("g1", {"n2", "n3"});
    REQUIRE_MESSAGE(collapsed.ok(), collapsed.reason);
    const Asset& after = *collapsed.asset;
    const Node* node = findNode(after, collapsed.key);
    REQUIRE(node != nullptr);
    CHECK(node->type == "graph.collapsed");
    CHECK(node->x == 100);
    CHECK(node->y == 60);
    const std::string nestedId = node->data["graph"].get<std::string>();
    const Graph* nested = findGraph(after, nestedId);
    REQUIRE(nested != nullptr);
    CHECK(nested->kind == GraphKind::Collapsed);
    CHECK(nested->owner == collapsed.key);
    const std::string entry = nodeOfType(after, nestedId, "tunnel.entry");
    const std::string exitNode = nodeOfType(after, nestedId, "tunnel.exit");
    REQUIRE(!entry.empty());
    REQUIRE(!exitNode.empty());
    REQUIRE(nested->inputs.size() == 1);
    REQUIRE(nested->outputs.size() == 1);
    CHECK(nested->inputs.front().type == "exec");
    CHECK(nested->outputs.front().type == "exec");
    CHECK(findNode(*nested, "n2") != nullptr);
    CHECK(findNode(*nested, "n3") != nullptr);
    CHECK(findNode(*findGraph(after, "g1"), "n2") == nullptr);
    CHECK(hasWire(after, "g1", "n1", "then", collapsed.key, nested->inputs.front().id));
    CHECK(hasWire(after, "g1", collapsed.key, nested->outputs.front().id, "n4", "exec"));
    CHECK(hasWire(after, nestedId, entry, nested->inputs.front().id, "n2", "exec"));
    CHECK(hasWire(after, nestedId, "n2", "then", exitNode, nested->outputs.front().id));
    CHECK(hasWire(after, nestedId, "n3", "result", "n2", "duration"));

    const Blueprint second(collapsed.asset, current.context);
    const Outcome expanded = second.expandNode(collapsed.key);
    REQUIRE_MESSAGE(expanded.ok(), expanded.reason);
    CHECK(findGraph(*expanded.asset, nestedId) == nullptr);
    CHECK_FALSE(hasNode(*expanded.asset, "g1", "graph.collapsed"));
    CHECK(findNode(*expanded.asset, "n2") != nullptr);
    CHECK(hasWire(*expanded.asset, "g1", "n1", "then", "n2", "exec"));
    CHECK(hasWire(*expanded.asset, "g1", "n2", "then", "n4", "exec"));
    CHECK(hasWire(*expanded.asset, "g1", "n3", "result", "n2", "duration"));
    const Blueprint third(expanded.asset, current.context);
    const Outcome again = third.expandNode(collapsed.key);
    CHECK_FALSE(again.ok());
}

TEST_CASE("R10: collapsing blocks into a macro needs an execution input and an execution output")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.delay", "x": 300, "y": 60, "data": {}, "values": { "duration": 500 }, "comment": "" },
        { "id": "n3", "type": "math.expression", "x": 100, "y": 260, "data": { "expression": "1+1" }, "values": {}, "comment": "" },
        { "id": "n4", "type": "flow.doOnce", "x": 620, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n3", "result" ], "to": [ "n2", "duration" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome made = current.blueprint.collapseToMacro("g1", {"n2", "n3"});
    REQUIRE_MESSAGE(made.ok(), made.reason);
    const Node* call = findNode(*made.asset, made.key);
    REQUIRE(call != nullptr);
    CHECK(call->type == "call.macro");
    CHECK(call->x == 100);
    CHECK(call->y == 60);
    const std::string macroId = call->data["macro"].get<std::string>();
    const Graph* macro = findGraph(*made.asset, macroId);
    REQUIRE(macro != nullptr);
    CHECK(macro->kind == GraphKind::Macro);
    REQUIRE(macro->inputs.size() == 1);
    REQUIRE(macro->outputs.size() == 1);
    CHECK(macro->inputs.front().type == "exec");
    CHECK(macro->outputs.front().type == "exec");
    const std::string entry = nodeOfType(*made.asset, macroId, "macro.entry");
    const std::string exitNode = nodeOfType(*made.asset, macroId, "macro.exit");
    REQUIRE(!entry.empty());
    REQUIRE(!exitNode.empty());
    CHECK(hasWire(*made.asset, macroId, entry, macro->inputs.front().id, "n2", "exec"));
    CHECK(hasWire(*made.asset, macroId, "n2", "then", exitNode, macro->outputs.front().id));
    CHECK(hasWire(*made.asset, "g1", "n1", "then", made.key, macro->inputs.front().id));
    CHECK(hasWire(*made.asset, "g1", made.key, macro->outputs.front().id, "n4", "exec"));

    const Outcome noOutput = current.blueprint.collapseToMacro("g1", {"n3"});
    CHECK_FALSE(noOutput.ok());
    CHECK_FALSE(noOutput.reason.empty());
    CHECK_FALSE(current.blueprint.collapseNodes("g1", {"n1"}).ok());
}

TEST_CASE("R10: removing a collapsed node removes its graph and a collapsed node cannot be pasted")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "flow.doOnce", "x": 300, "y": 60, "data": { "startClosed": false }, "values": {}, "comment": "" }
      ], "wires": [ { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] } ], "comments": [] }
  ]
})");
    Session current = session(asset);
    const Outcome collapsed = current.blueprint.collapseNodes("g1", {"n2"});
    REQUIRE_MESSAGE(collapsed.ok(), collapsed.reason);
    const Blueprint second(collapsed.asset, current.context);
    const Node* node = findNode(*collapsed.asset, collapsed.key);
    REQUIRE(node != nullptr);
    const std::string nestedId = node->data["graph"].get<std::string>();
    const Outcome pasted = second.paste("g1", second.copy({collapsed.key}), 10, 10);
    CHECK_FALSE(pasted.ok());
    const Outcome removed = second.remove("g1", {collapsed.key});
    REQUIRE_MESSAGE(removed.ok(), removed.reason);
    CHECK(findGraph(*removed.asset, nestedId) == nullptr);
    CHECK(findNode(*removed.asset, "n2") == nullptr);
}

TEST_CASE("R10: a second wire from one execution output replaces the old one")
{
    Session current = session(bp_test::parse(profileJson()));
    Blueprint blueprint = current.blueprint;
    Outcome branch = blueprint.add("g1", "flow.branch", 300, 60, {}, {});
    REQUIRE_MESSAGE(branch.ok(), branch.reason);
    blueprint = applied(current, branch);
    const std::string branchId = branch.key;

    Outcome first = blueprint.connect("n1", "then", branchId, "exec");
    REQUIRE_MESSAGE(first.ok(), first.reason);
    blueprint = applied(current, first);

    Outcome doOnce = blueprint.add("g1", "flow.doOnce", 600, 60, {}, {});
    REQUIRE_MESSAGE(doOnce.ok(), doOnce.reason);
    blueprint = applied(current, doOnce);
    Outcome second = blueprint.connect("n1", "then", doOnce.key, "exec");
    REQUIRE_MESSAGE(second.ok(), second.reason);
    CHECK_FALSE(second.notice.empty());
    const Asset after = *second.asset;
    CHECK_FALSE(hasNode(after, "g1", "flow.sequence"));
    CHECK(hasWire(after, "g1", "n1", "then", doOnce.key, "exec"));
    CHECK_FALSE(hasWire(after, "g1", "n1", "then", branchId, "exec"));
}

TEST_CASE("R10: a value from another event connects and stays wired")
{
    const Asset start = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [ { "id": "v3", "name": "flag", "type": "bool", "default": false } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "event.load", "x": 40, "y": 260, "data": {}, "values": {}, "comment": "" },
        { "id": "n3", "type": "call.api", "x": 300, "y": 60, "data": { "member": "ui.confirm" }, "values": { "question": "ok" }, "comment": "" },
        { "id": "n4", "type": "var.set", "x": 640, "y": 260, "data": { "variable": "v3" }, "values": {}, "comment": "" }
      ], "wires": [
        { "from": [ "n1", "then" ], "to": [ "n3", "exec" ] },
        { "from": [ "n2", "then" ], "to": [ "n4", "exec" ] }
      ], "comments": [] }
  ]
})");
    Session current = session(start);
    const Outcome linked = current.blueprint.connect("n3", "result", "n4", "value");
    REQUIRE_MESSAGE(linked.ok(), linked.reason);
    CHECK(linked.notice.empty());
    CHECK(hasWire(*linked.asset, "g1", "n3", "result", "n4", "value"));
}

TEST_CASE("R10: setValue writes a json object and refuses what its type does not take")
{
    const Asset start = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 60,
          "data": { "member": "vision.find" }, "values": { "image": "pickup" }, "comment": "" }
      ], "wires": [], "comments": [] }
  ]
})");
    Session current = session(start);
    const Outcome written = current.blueprint.setValue("n1", "options", nlohmann::json{{"threshold", 0.8}});
    REQUIRE_MESSAGE(written.ok(), written.reason);
    CHECK(findNode(*written.asset, "n1")->values["options"]["threshold"] == 0.8);

    const Outcome wrongNumber = current.blueprint.setValue("n1", "options", nlohmann::json{{"threshold", "high"}});
    CHECK_FALSE(wrongNumber.ok());
    CHECK(wrongNumber.asset == nullptr);
    CHECK(wrongNumber.reason.find("threshold") != std::string::npos);

    CHECK_FALSE(current.blueprint.setValue("n1", "options", "high").ok());
    CHECK_FALSE(current.blueprint.setValue("n1", "options", nlohmann::json::array({0.8})).ok());
}
