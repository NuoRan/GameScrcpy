#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Context.h>

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

using namespace gs::bp;

namespace {

class ViewLabels final : public Labels
{
public:
    std::map<std::string, std::string, std::less<>> texts;

    ViewLabels()
    {
        texts = {{"page:events", "Event graph"},
                 {"page:function", "Function"},
                 {"page:machine", "State machine"},
                 {"page:state", "State"},
                 {"section:graphs", "Graphs"},
                 {"section:functions", "Functions"},
                 {"section:vars", "Variables"},
                 {"section:events", "Custom events"},
                 {"section:dispatchers", "Event dispatchers"},
                 {"section:structs", "Structures"},
                 {"section:enums", "Enums"},
                 {"section:controls", "Components"},
                 {"section:code", "Code"},
                 {"badge:global", "Global"},
                 {"badge:struct", "struct"},
                 {"badge:enum", "enum"},
                 {"badge:dispatcher", "dispatcher"},
                 {"node:comment", "Comment Box"},
                 {"node:customEvent", "Custom event"},
                 {"value:true", "Yes"},
                 {"value:false", "No"},
                 {"unit:seconds", "%1 s"},
                 {"variable:type:toggle", "Switch"},
                 {"type:Hold", "Hold"}};
    }

    [[nodiscard]] std::string text(std::string_view key) const override
    {
        const auto found = texts.find(key);
        return found == texts.end() ? std::string() : found->second;
    }

    [[nodiscard]] std::string english(std::string_view key) const override { return text(key); }

    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

const ViewLabels& viewLabels()
{
    static const ViewLabels instance;
    return instance;
}

std::string_view canvas()
{
    return R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [
    { "id": "v1", "name": "aiming", "type": "bool", "default": false }
  ],
  "graphs": [
    {
      "id": "g1",
      "kind": "event",
      "name": "",
      "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60 },
        { "id": "n2", "type": "flow.sequence", "x": 220, "y": 60, "data": { "count": 2 } },
        { "id": "n3", "type": "flow.doN", "x": 420, "y": 40 },
        { "id": "n4", "type": "flow.branch", "x": 640, "y": 40 },
        { "id": "n5", "type": "flow.delay", "x": 420, "y": 220, "values": { "duration": 1500 } },
        { "id": "n6", "type": "flow.delay", "x": 920, "y": 220 },
        { "id": "n7", "type": "var.get", "x": 200, "y": 320, "data": { "variable": "v1" } },
        { "id": "n8", "type": "event.control", "x": 40, "y": 420, "data": { "control": "holdF", "event": "onPress" } },
        { "id": "n9", "type": "default.action", "x": 260, "y": 420 },
        { "id": "n10", "type": "event.custom", "x": 40, "y": 540,
          "data": { "name": "ready", "params": [ { "id": "p1", "name": "on", "type": "bool" } ] } }
      ],
      "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n2", "o0" ], "to": [ "n3", "exec" ] },
        { "from": [ "n2", "o1" ], "to": [ "n4", "exec" ] },
        { "from": [ "n3", "counter" ], "to": [ "n4", "condition" ] },
        { "from": [ "n3", "then" ], "to": [ "n5", "exec" ] },
        { "from": [ "n8", "then" ], "to": [ "n9", "exec" ] }
      ],
      "comments": [
        { "id": "c1", "x": 20, "y": 20, "width": 300, "height": 120, "title": "Fire control", "color": "blue" }
      ]
    },
    {
      "id": "f1",
      "kind": "function",
      "name": "Combo",
      "public": true,
      "inputs": [ { "id": "p4", "name": "times", "type": "int", "default": 3 } ],
      "outputs": [ { "id": "p5", "name": "done", "type": "bool" } ],
      "locals": [ { "id": "v2", "name": "left", "type": "int", "default": 0 } ],
      "nodes": [ { "id": "n20", "type": "function.entry", "x": 40, "y": 60 } ],
      "wires": []
    },
    {
      "id": "m1",
      "kind": "machine",
      "name": "Idle",
      "nodes": [
        { "id": "n30", "type": "machine.state", "x": 40, "y": 60, "data": { "state": "s1", "start": true } },
        { "id": "n31", "type": "machine.state", "x": 340, "y": 60, "data": { "state": "s2" } }
      ],
      "wires": [ { "from": [ "n30", "out" ], "to": [ "n31", "in" ], "label": "start" } ]
    },
    {
      "id": "s1",
      "kind": "state",
      "name": "Lobby",
      "machine": "m1",
      "nodes": [ { "id": "n40", "type": "state.entry", "x": 40, "y": 40 } ],
      "wires": []
    },
    {
      "id": "s2",
      "kind": "state",
      "name": "Fight",
      "machine": "m1",
      "nodes": [ { "id": "n41", "type": "state.entry", "x": 40, "y": 40 } ],
      "wires": []
    }
  ]
})json";
}

std::shared_ptr<Context> viewContext()
{
    std::shared_ptr<Context> made = bp_test::context();
    made->labels = &viewLabels();
    made->files = {"logic.ts", "library.gsbp", "controls/holdF.gsbp", "controls/tapG.ts"};
    return made;
}

std::shared_ptr<const Asset> canvasAsset()
{
    static const std::shared_ptr<const Asset> made = std::make_shared<const Asset>(bp_test::parse(canvas()));
    return made;
}

Blueprint document(const std::shared_ptr<const Asset>& asset, std::shared_ptr<Context> context)
{
    return Blueprint(asset, std::move(context));
}

const nlohmann::ordered_json* nodeOf(const nlohmann::ordered_json& page, std::string_view key)
{
    for (const nlohmann::ordered_json& node : page["nodes"]) {
        if (node["key"].get<std::string>() == key) {
            return &node;
        }
    }
    return nullptr;
}

const nlohmann::ordered_json* pinOf(const nlohmann::ordered_json& node, std::string_view side, std::string_view name)
{
    for (const nlohmann::ordered_json& pin : node[std::string(side)]) {
        if (pin["name"].get<std::string>() == name) {
            return &pin;
        }
    }
    return nullptr;
}

const nlohmann::ordered_json* wireOf(const nlohmann::ordered_json& page, std::string_view from, std::string_view fromPin,
                             std::string_view to, std::string_view toPin)
{
    for (const nlohmann::ordered_json& wire : page["wires"]) {
        if (wire["from"].get<std::string>() == from && wire["fromPin"].get<std::string>() == fromPin
            && wire["to"].get<std::string>() == to && wire["toPin"].get<std::string>() == toPin) {
            return &wire;
        }
    }
    return nullptr;
}

const nlohmann::ordered_json* sectionOf(const nlohmann::ordered_json& sidebar, std::string_view key)
{
    for (const nlohmann::ordered_json& section : sidebar) {
        if (section["key"].get<std::string>() == key) {
            return &section;
        }
    }
    return nullptr;
}

const nlohmann::ordered_json* itemOf(const nlohmann::ordered_json& section, std::string_view key)
{
    for (const nlohmann::ordered_json& item : section["items"]) {
        if (item["key"].get<std::string>() == key) {
            return &item;
        }
    }
    return nullptr;
}

const nlohmann::ordered_json* catalogEntry(const nlohmann::ordered_json& list, std::string_view id)
{
    for (const nlohmann::ordered_json& entry : list) {
        if (entry["id"].get<std::string>() == id) {
            return &entry;
        }
    }
    return nullptr;
}

bool hasRow(const nlohmann::ordered_json& rows, std::string_view node, std::string_view text)
{
    for (const nlohmann::ordered_json& row : rows) {
        if (row["node"].get<std::string>() == node && row["text"].get<std::string>() == text) {
            return true;
        }
    }
    return false;
}

bool hasNode(const nlohmann::ordered_json& rows, std::string_view node)
{
    for (const nlohmann::ordered_json& row : rows) {
        if (row["node"].get<std::string>() == node) {
            return true;
        }
    }
    return false;
}

}

TEST_CASE("R10: blueprint wire keys round trip")
{
    Wire wire;
    wire.from = PinRef{"n1", "then"};
    wire.to = PinRef{"n2", "exec"};
    CHECK(wireKey(wire) == "n1:then>n2:exec");
    const std::optional<PinRef> from = wireFrom(wireKey(wire));
    REQUIRE(from.has_value());
    CHECK(from->node == "n1");
    CHECK(from->pin == "then");
    const std::optional<PinRef> to = wireTo(wireKey(wire));
    REQUIRE(to.has_value());
    CHECK(to->node == "n2");
    CHECK(to->pin == "exec");
    CHECK_FALSE(wireFrom("").has_value());
    CHECK_FALSE(wireFrom("n1:then").has_value());
    CHECK_FALSE(wireFrom("n1>n2:exec").has_value());
    CHECK_FALSE(wireTo("n1:then>n2").has_value());
    CHECK_FALSE(wireTo("n1:then>").has_value());
}

TEST_CASE("R10: blueprint pages list graphs and nest states")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const nlohmann::ordered_json pages = bp.pages();
    REQUIRE(pages.size() == 3);
    CHECK(pages[0]["key"] == "g1");
    CHECK(pages[0]["title"] == "Event graph");
    CHECK(pages[0]["kind"] == "events");
    CHECK(pages[1]["key"] == "f1");
    CHECK(pages[1]["title"] == "Combo");
    CHECK(pages[1]["kind"] == "function");
    CHECK(pages[1]["icon"] == "puzzle");
    CHECK(pages[2]["key"] == "m1");
    CHECK(pages[2]["kind"] == "machine");
    const nlohmann::ordered_json crumbs = bp.crumbs("s1");
    REQUIRE(crumbs.size() == 2);
    CHECK(crumbs[0]["key"] == "m1");
    CHECK(crumbs[0]["title"] == "Idle");
    CHECK(crumbs[1]["key"] == "s1");
    CHECK(crumbs[1]["title"] == "Lobby");
    CHECK(bp.crumbs("g1").size() == 1);
    CHECK(bp.crumbs("nope").empty());
}

TEST_CASE("R10: a blueprint graph marks a ghost block")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "control", "control": "holdF",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "",
      "nodes": [
        { "id": "n1", "type": "event.control", "x": 40, "y": 60, "data": { "event": "onEnabled", "ghost": true } },
        { "id": "n2", "type": "event.control", "x": 40, "y": 240, "data": { "event": "onPress" } }
      ],
      "wires": [], "comments": [] }
  ]
})");
    std::shared_ptr<Context> context = viewContext();
    context->ownControl = "holdF";
    const Blueprint bp = document(std::make_shared<const Asset>(asset), context);
    const nlohmann::ordered_json page = bp.graph("g1", ViewState{});
    const nlohmann::ordered_json* ghost = nodeOf(page, "n1");
    REQUIRE(ghost != nullptr);
    CHECK((*ghost)["ghost"] == true);
    const nlohmann::ordered_json* real = nodeOf(page, "n2");
    REQUIRE(real != nullptr);
    CHECK((*real)["ghost"] == false);
}

TEST_CASE("R10: blueprint graph draws nodes and pins")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    ViewState state;
    state.breakpoints = {"n5"};
    state.disabledBreakpoints = {"n1"};
    state.pinValues["n3.counter"] = "7";
    const nlohmann::ordered_json page = bp.graph("g1", state);
    CHECK(page["key"] == "g1");
    CHECK(page["kind"] == "events");
    CHECK(page["title"] == "Event graph");
    CHECK(page["readOnly"] == false);
    CHECK(page["problem"] == "");
    CHECK(page["problemLine"] == 0);
    CHECK_FALSE(page.contains("view"));

    const nlohmann::ordered_json* delay = nodeOf(page, "n5");
    REQUIRE(delay != nullptr);
    CHECK((*delay)["latent"] == true);
    CHECK((*delay)["pure"] == false);
    CHECK_FALSE((*delay).contains("dead"));
    CHECK((*delay)["breakpoint"] == "on");
    const nlohmann::ordered_json* duration = pinOf(*delay, "inputs", "duration");
    REQUIRE(duration != nullptr);
    CHECK((*duration)["name"] == "duration");
    CHECK((*duration)["type"] == "duration");
    CHECK((*duration)["value"] == "1.5 s");
    CHECK((*duration)["raw"] == 1500);

    const nlohmann::ordered_json* lonely = nodeOf(page, "n6");
    REQUIRE(lonely != nullptr);
    CHECK_FALSE((*lonely).contains("dead"));
    CHECK((*lonely)["latent"] == true);

    const nlohmann::ordered_json* branch = nodeOf(page, "n4");
    REQUIRE(branch != nullptr);
    const nlohmann::ordered_json* condition = pinOf(*branch, "inputs", "condition");
    REQUIRE(condition != nullptr);
    CHECK_FALSE(condition->contains("warning"));
    CHECK((*condition)["value"] == "No");
    CHECK((*condition)["type"] == "bool");

    const nlohmann::ordered_json* doN = nodeOf(page, "n3");
    REQUIRE(doN != nullptr);
    const nlohmann::ordered_json* counter = pinOf(*doN, "outputs", "counter");
    REQUIRE(counter != nullptr);
    CHECK((*counter)["value"] == "7");
    CHECK((*counter)["type"] == "number");

    const nlohmann::ordered_json* load = nodeOf(page, "n1");
    REQUIRE(load != nullptr);
    CHECK((*load)["breakpoint"] == "off");
    CHECK((*load)["kind"] == "event");
    CHECK((*load)["tone"].get<std::string>().empty() == false);

    const nlohmann::ordered_json* getter = nodeOf(page, "n7");
    REQUIRE(getter != nullptr);
    CHECK((*getter)["pure"] == true);
    const nlohmann::ordered_json* value = pinOf(*getter, "outputs", "value");
    REQUIRE(value != nullptr);
    CHECK((*value)["type"] == "bool");

    const nlohmann::ordered_json* action = nodeOf(page, "n9");
    REQUIRE(action != nullptr);
    CHECK((*action)["fixed"] == true);
    CHECK((*action)["kind"] == "action");

    const nlohmann::ordered_json* exec = wireOf(page, "n1", "then", "n2", "exec");
    REQUIRE(exec != nullptr);
    CHECK((*exec)["key"] == "n1:then>n2:exec");
    CHECK((*exec)["type"] == "exec");
    CHECK((*exec)["active"] == false);
    CHECK((*exec)["dashed"] == false);
    const nlohmann::ordered_json* data = wireOf(page, "n3", "counter", "n4", "condition");
    REQUIRE(data != nullptr);
    CHECK((*data)["type"] == "number");

    REQUIRE(page["comments"].size() == 1);
    CHECK(page["comments"][0]["key"] == "c1");
    CHECK(page["comments"][0]["title"] == "Fire control");
    CHECK(page["comments"][0]["color"] == "blue");
    CHECK_FALSE(page["nodes"][0].contains("code"));
    CHECK_FALSE(page["nodes"][0].contains("floating"));

    ViewState viewed;
    viewed.view = nlohmann::ordered_json{{"x", 12}, {"y", 34}, {"zoom", 1.5}};
    const nlohmann::ordered_json withView = bp.graph("g1", viewed);
    REQUIRE(withView.contains("view"));
    CHECK(withView["view"]["x"] == 12);
    const nlohmann::ordered_json missing = bp.graph("nope", {});
    CHECK(missing["readOnly"] == true);
    CHECK(missing["key"] == "nope");
}

TEST_CASE("R10: blueprint machine page shows the current state")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    ViewState state;
    MachineView run;
    run.state = "s2";
    run.since = 1234;
    run.wire = "n30:out>n31:in";
    run.visited = {"s1"};
    run.walked = {"n30:out>n31:in"};
    state.machines["m1"] = run;
    const nlohmann::ordered_json page = bp.graph("m1", state);
    CHECK(page["kind"] == "machine");
    const nlohmann::ordered_json* first = nodeOf(page, "n30");
    REQUIRE(first != nullptr);
    CHECK((*first)["start"] == true);
    CHECK((*first)["active"] == false);
    CHECK((*first)["visited"] == true);
    const nlohmann::ordered_json* second = nodeOf(page, "n31");
    REQUIRE(second != nullptr);
    CHECK((*second)["active"] == true);
    CHECK((*second)["activeSince"] == 1234);
    const nlohmann::ordered_json* transition = wireOf(page, "n30", "out", "n31", "in");
    REQUIRE(transition != nullptr);
    CHECK((*transition)["type"] == "transition");
    CHECK((*transition)["label"] == "start");
    CHECK((*transition)["active"] == true);
    CHECK((*transition)["walked"] == true);
    const nlohmann::ordered_json fresh = bp.graph("m1", ViewState{});
    const nlohmann::ordered_json* unwalked = wireOf(fresh, "n30", "out", "n31", "in");
    REQUIRE(unwalked != nullptr);
    CHECK((*unwalked)["walked"] == false);
    CHECK((*unwalked)["active"] == false);
    const nlohmann::ordered_json lobby = bp.graph("s1", {});
    CHECK(lobby["kind"] == "state");
    const nlohmann::ordered_json* entry = nodeOf(lobby, "n40");
    REQUIRE(entry != nullptr);
    CHECK((*entry)["kind"] == "entry");
}

TEST_CASE("R10 WF: a container variable shows an icon that the icon set has")
{
    const std::shared_ptr<const Asset> asset = std::make_shared<const Asset>(bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "variables": [ { "id": "v1", "name": "spots", "type": "list<point>", "default": [] },
                     { "id": "v2", "name": "flags", "type": "bool", "default": false } ],
      "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [], "wires": [], "comments": [] } ]
    })json"));
    const Blueprint bp = document(asset, viewContext());
    const nlohmann::ordered_json bar = bp.sidebar("g1");
    const nlohmann::ordered_json* vars = sectionOf(bar, "vars");
    REQUIRE(vars != nullptr);
    const nlohmann::ordered_json* spots = itemOf(*vars, "variable:v1");
    REQUIRE(spots != nullptr);
    CHECK((*spots)["icon"] == "layers");
    CHECK((*spots)["icon"] != "list");
    const nlohmann::ordered_json* flags = itemOf(*vars, "variable:v2");
    REQUIRE(flags != nullptr);
    CHECK((*flags)["icon"] == "power");
}

TEST_CASE("R10: blueprint sidebar carries places and actions")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const nlohmann::ordered_json bar = bp.sidebar("g1");
    REQUIRE(bar.size() == 10);
    CHECK(bar[0]["key"] == "graphs");
    CHECK(bar[1]["key"] == "functions");
    CHECK(bar[2]["key"] == "macros");
    CHECK(bar[3]["key"] == "vars");
    CHECK(bar[4]["key"] == "events");
    CHECK(bar[5]["key"] == "dispatchers");
    CHECK(bar[6]["key"] == "structs");
    CHECK(bar[7]["key"] == "enums");
    CHECK(bar[8]["key"] == "controls");
    CHECK(bar[9]["key"] == "code");

    const nlohmann::ordered_json* graphs = sectionOf(bar, "graphs");
    REQUIRE(graphs != nullptr);
    CHECK((*graphs)["addable"] == true);
    CHECK((*graphs)["action"] == "addType");
    CHECK((*graphs)["actionKind"] == "graph");
    CHECK(itemOf(*graphs, "g1") != nullptr);
    CHECK(itemOf(*graphs, "m1") != nullptr);

    const nlohmann::ordered_json* functions = sectionOf(bar, "functions");
    REQUIRE(functions != nullptr);
    const nlohmann::ordered_json* combo = itemOf(*functions, "f1");
    REQUIRE(combo != nullptr);
    CHECK((*combo)["place"] == "call.function:f1");

    const nlohmann::ordered_json* macros = sectionOf(bar, "macros");
    REQUIRE(macros != nullptr);
    CHECK((*macros)["addable"] == true);
    CHECK((*macros)["action"] == "addType");
    CHECK((*macros)["actionKind"] == "macro");

    const nlohmann::ordered_json* vars = sectionOf(bar, "vars");    REQUIRE(vars != nullptr);
    CHECK((*vars)["action"] == "newVariable");
    const nlohmann::ordered_json* aiming = itemOf(*vars, "variable:v1");
    REQUIRE(aiming != nullptr);
    CHECK((*aiming)["place"] == "var.get:v1");
    CHECK((*aiming)["placeSet"] == "var.set:v1");
    CHECK((*aiming)["dot"] == "variable");
    CHECK((*aiming)["title"] == "aiming");
    CHECK(itemOf(*vars, "local:v2") == nullptr);
    const nlohmann::ordered_json* profile = itemOf(*vars, "var:inCar");
    REQUIRE(profile != nullptr);
    CHECK((*profile)["place"] == "var.get:vars.inCar");
    CHECK((*profile)["placeSet"] == "var.set:vars.inCar");

    const nlohmann::ordered_json* events = sectionOf(bar, "events");
    REQUIRE(events != nullptr);
    const nlohmann::ordered_json* custom = itemOf(*events, "event:n10");
    REQUIRE(custom != nullptr);
    CHECK((*custom)["place"] == "call.event:n10");
    CHECK((*custom)["title"] == "ready");
    CHECK((*custom)["dot"] == "event");
    REQUIRE((*custom)["members"].size() == 1);
    CHECK((*custom)["members"][0]["title"] == "on");

    const nlohmann::ordered_json* structs = sectionOf(bar, "structs");
    REQUIRE(structs != nullptr);
    CHECK((*structs)["actionKind"] == "struct");
    const nlohmann::ordered_json* enums = sectionOf(bar, "enums");
    REQUIRE(enums != nullptr);
    CHECK((*enums)["actionKind"] == "enum");

    const nlohmann::ordered_json* controls = sectionOf(bar, "controls");
    REQUIRE(controls != nullptr);
    CHECK((*controls)["addable"] == false);
    const nlohmann::ordered_json* hold = itemOf(*controls, "control:holdF");
    REQUIRE(hold != nullptr);
    CHECK((*hold)["blueprint"] == true);
    CHECK((*hold)["code"] == false);
    CHECK((*hold)["file"] == "controls/holdF.gsbp");
    REQUIRE_FALSE((*hold)["members"].empty());
    for (const nlohmann::ordered_json& member : (*hold)["members"]) {
        CHECK_FALSE(member["place"].get<std::string>().empty());
        CHECK_FALSE(member["kind"].get<std::string>().empty());
    }
    const nlohmann::ordered_json* tap = itemOf(*controls, "control:tapG");
    REQUIRE(tap != nullptr);
    CHECK((*tap)["blueprint"] == false);
    CHECK((*tap)["code"] == true);

    const nlohmann::ordered_json* code = sectionOf(bar, "code");
    REQUIRE(code != nullptr);
    CHECK(itemOf(*code, "file:logic.ts") != nullptr);
    CHECK(itemOf(*code, "file:controls/holdF.gsbp") == nullptr);
    CHECK(itemOf(*code, "file:library.gsbp") == nullptr);

    const nlohmann::ordered_json functionBar = bp.sidebar("f1");
    const nlohmann::ordered_json* functionVars = sectionOf(functionBar, "vars");
    REQUIRE(functionVars != nullptr);
    const nlohmann::ordered_json* local = itemOf(*functionVars, "local:v2");
    REQUIRE(local != nullptr);
    CHECK((*local)["place"] == "var.get:v2");
    CHECK((*local)["dot"] == "local");
}

TEST_CASE("R12: a sidebar section a user can add to stays listed while it is empty")
{
    const std::shared_ptr<const Asset> asset = std::make_shared<const Asset>(bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [], "wires": [], "comments": [] } ]
    })json"));
    const std::shared_ptr<Context> context = viewContext();
    context->controls.clear();
    context->vars.clear();
    context->files.clear();
    const Blueprint bp = document(asset, context);
    const nlohmann::ordered_json bar = bp.sidebar("g1");
    REQUIRE(bar.size() == 9);
    const std::string keys[] = {"graphs", "functions", "macros", "vars", "events", "dispatchers", "structs", "enums",
                                "code"};
    for (std::size_t index = 0; index < bar.size(); ++index) {
        CHECK(bar[index]["key"] == keys[index]);
        CHECK(bar[index]["addable"] == true);
        CHECK_FALSE(bar[index]["action"].get<std::string>().empty());
    }
    for (std::size_t index = 1; index < bar.size(); ++index) {
        CHECK(bar[index]["items"].empty());
    }
    CHECK(bar[8]["action"] == "newCode");
    CHECK(sectionOf(bar, "interfaces") == nullptr);
    CHECK(sectionOf(bar, "controls") == nullptr);
    CHECK(sectionOf(bar, "codeTypes") == nullptr);
}

TEST_CASE("R12: a control without interfaces still lists the empty interfaces section")
{
    const std::shared_ptr<const Asset> asset = std::make_shared<const Asset>(bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "control", "control": "holdF",
      "variables": [ { "id": "v1", "name": "held", "type": "bool", "default": false } ],
      "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [], "wires": [], "comments": [] } ]
    })json"));
    const std::shared_ptr<Context> context = viewContext();
    context->ownControl = "holdF";
    const Blueprint bp = document(asset, context);
    const nlohmann::ordered_json bar = bp.sidebar("g1");
    const nlohmann::ordered_json* interfaces = sectionOf(bar, "interfaces");
    REQUIRE(interfaces != nullptr);
    CHECK((*interfaces)["addable"] == true);
    CHECK((*interfaces)["action"] == "addInterface");
    CHECK((*interfaces)["items"].empty());
}

TEST_CASE("R10: a new event graph is unnamed and numbered like Unreal")
{
    std::shared_ptr<const Asset> asset = std::make_shared<const Asset>(bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
      "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [], "wires": [], "comments": [] } ]
    })json"));
    const std::shared_ptr<Context> context = viewContext();
    auto bp = std::make_unique<Blueprint>(asset, context);
    const Outcome first = bp->addType("graph", "");
    REQUIRE(first.ok());
    REQUIRE(first.asset != nullptr);
    const Graph* made = findGraph(*first.asset, first.key);
    REQUIRE(made != nullptr);
    CHECK(made->kind == GraphKind::Event);
    CHECK(made->name.empty());
    asset = first.asset;
    bp = std::make_unique<Blueprint>(asset, context);
    const Outcome second = bp->addType("graph", "");
    REQUIRE(second.ok());
    asset = second.asset;
    bp = std::make_unique<Blueprint>(asset, context);

    const nlohmann::ordered_json bar = bp->sidebar("g1");
    const nlohmann::ordered_json* graphs = sectionOf(bar, "graphs");
    REQUIRE(graphs != nullptr);
    const nlohmann::ordered_json* one = itemOf(*graphs, first.key);
    REQUIRE(one != nullptr);
    CHECK((*one)["title"] == "Event graph 2");
    const nlohmann::ordered_json* two = itemOf(*graphs, second.key);
    REQUIRE(two != nullptr);
    CHECK((*two)["title"] == "Event graph 3");
}

TEST_CASE("R10: blueprint catalog lists entries for a dragged pin")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const nlohmann::ordered_json search = bp.catalog("g1", "", "", "");
    bool found = false;
    for (const nlohmann::ordered_json& entry : search) {
        CHECK_FALSE(entry["id"].get<std::string>().empty());
        CHECK_FALSE(entry["title"].get<std::string>().empty());
        CHECK(entry["tone"].is_string());
        CHECK(entry.contains("groupTitle"));
        CHECK(entry.contains("latent"));
        CHECK(entry.contains("pin"));
        CHECK(entry.contains("description"));
        if (entry["id"] == "flow.branch") {
            found = true;
        }
    }
    CHECK(found);
    const nlohmann::ordered_json dragged = bp.catalog("g1", "n4", "condition", "");
    CHECK(dragged.is_array());
    CHECK_FALSE(dragged.empty());
    for (const nlohmann::ordered_json& entry : dragged) {
        CHECK_FALSE(entry["id"].get<std::string>().empty());
        CHECK(entry.contains("api"));
        CHECK(entry.contains("controlTitle"));
    }
    CHECK(bp.catalog("nope", "", "", "").empty());
}

TEST_CASE("R12: a node hint carries the kind and both pin lists")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const NodeHint hint = bp.hintOf("n2");
    CHECK_FALSE(hint.title.empty());
    CHECK(hint.kind == "flow");
    CHECK(hint.tone == "flow");
    CHECK_FALSE(hint.inputs.empty());
    CHECK(hint.inputs.front().exec);
    CHECK_FALSE(hint.outputs.empty());
    CHECK(bp.hintOf("nope").title.empty());
}

TEST_CASE("R12: a picker entry hint carries its pins")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const NodeHint hint = bp.hintOfEntry("flow.branch");
    CHECK_FALSE(hint.title.empty());
    CHECK_FALSE(hint.inputs.empty());
    CHECK_FALSE(hint.outputs.empty());
    CHECK(bp.hintOfEntry("nope").title.empty());
}

TEST_CASE("R12: the picker finds blocks by the words of their description")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const Graph& graph = bp.asset().graphs.front();
    std::string label;
    for (const CatalogEntry& entry : gs::bp::catalog(bp.asset(), graph, bp.context(), "", "", "")) {
        if (!entry.api.empty() && !entry.inputs.empty()) {
            label = entry.api;
            break;
        }
    }
    REQUIRE_FALSE(label.empty());
    const DocLookup doc = [label](std::string_view asked) {
        DocText found;
        if (asked == label) {
            found.description = "Turns the picture upside down.";
        }
        return found;
    };
    const std::vector<CatalogEntry> hits = gs::bp::catalog(bp.asset(), graph, bp.context(), "", "", "upside", doc);
    bool tapped = false;
    for (const CatalogEntry& entry : hits) {
        CHECK(entry.api == label);
        CHECK(entry.description == "Turns the picture upside down.");
        CHECK_FALSE(entry.inputs.empty());
        tapped = true;
    }
    CHECK(tapped);
    CHECK(gs::bp::catalog(bp.asset(), graph, bp.context(), "", "", "upside").empty());
}

TEST_CASE("R10: the picker offers members that take a handler and return a promise handle as events")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const nlohmann::ordered_json list = bp.catalog("g1", "", "", "");
    const nlohmann::ordered_json* speech = catalogEntry(list, "event.api:speech.listen");
    REQUIRE(speech != nullptr);
    CHECK((*speech)["groupTitle"] == "events");
    CHECK((*speech)["api"] == "speech.listen");
    const nlohmann::ordered_json* net = catalogEntry(list, "event.api:net.listen");
    REQUIRE(net != nullptr);
    CHECK((*net)["api"] == "net.listen");
    CHECK(catalogEntry(list, "call.api:speech.listen") == nullptr);
    CHECK(catalogEntry(list, "call.api:net.listen") == nullptr);
    CHECK(catalogEntry(list, "call.api:waitUntil") != nullptr);
}

TEST_CASE("R10: the picker offers the menu event and the global change event")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const nlohmann::ordered_json list = bp.catalog("g1", "", "", "");
    const nlohmann::ordered_json* menu = catalogEntry(list, "event.api:ui.menu.on");
    REQUIRE(menu != nullptr);
    CHECK((*menu)["api"] == "ui.menu.on");
    CHECK((*menu)["groupTitle"] == "events");
    const nlohmann::ordered_json* global = catalogEntry(list, "event.api:globals.onChange");
    REQUIRE(global != nullptr);
    CHECK((*global)["api"] == "globals.onChange");
}

TEST_CASE("R10: blueprint results list diagnostics")
{
    const std::string_view broken = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "graphs": [
    {
      "id": "g1",
      "kind": "event",
      "name": "",
      "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60 },
        { "id": "n2", "type": "no.such", "x": 240, "y": 60 }
      ],
      "wires": []
    }
  ]
})json";
    const Blueprint bp = document(std::make_shared<const Asset>(bp_test::parse(broken)), viewContext());
    const nlohmann::ordered_json rows = bp.results();
    REQUIRE_FALSE(rows.empty());
    bool found = false;
    for (const nlohmann::ordered_json& row : rows) {
        CHECK(row.contains("severity"));
        CHECK(row.contains("code"));
        CHECK(row.contains("page"));
        CHECK(row.contains("node"));
        CHECK(row.contains("pin"));
        CHECK(row.contains("title"));
        CHECK(row.contains("pageTitle"));
        CHECK(row.contains("detail"));
        CHECK(row.contains("text"));
        CHECK(row["page"] == "g1");
        if (row["node"] == "n2") {
            found = true;
            CHECK(row["severity"] == "error");
            CHECK_FALSE(row["code"].get<std::string>().empty());
            CHECK_FALSE(row["text"].get<std::string>().empty());
            CHECK(row["title"] == "Unknown Node");
            CHECK(row["detail"].get<std::string>().find("n2") != std::string::npos);
        }
    }
    CHECK(found);
}

TEST_CASE("R10: blueprint find searches titles, notes and comments")
{
    const Blueprint bp = document(canvasAsset(), viewContext());
    const nlohmann::ordered_json byComment = bp.find("fire");
    CHECK(hasRow(byComment, "c1", "Fire control"));
    CHECK(hasNode(byComment, "n8"));
    const nlohmann::ordered_json byName = bp.find("aiming");
    REQUIRE_FALSE(byName.empty());
    CHECK(byName[0]["node"] == "n7");
    CHECK(byName[0]["page"] == "g1");
    const nlohmann::ordered_json byValue = bp.find("1.5");
    REQUIRE_FALSE(byValue.empty());
    CHECK(byValue[0]["node"] == "n5");
    CHECK(byValue[0]["text"] == "1.5 s");
    CHECK(bp.find("").empty());
    CHECK(bp.find("nothing-matches-this").empty());
}

TEST_CASE("R10: macros are pages, collapsed graphs open under their parent, the sidebar lists both")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "event.load", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n50", "type": "graph.collapsed", "x": 300, "y": 60, "data": { "graph": "y1" }, "values": {}, "comment": "" },
        { "id": "n60", "type": "call.macro", "x": 300, "y": 260, "data": { "macro": "x1" }, "values": {}, "comment": "" }
      ], "wires": [], "comments": [] },
    { "id": "x1", "kind": "macro", "name": "Shoot",
      "inputs": [ { "id": "p1", "name": "Exec", "type": "exec" } ],
      "outputs": [ { "id": "p2", "name": "Completed", "type": "exec" } ],
      "nodes": [
        { "id": "n70", "type": "macro.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n71", "type": "macro.exit", "x": 420, "y": 60, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [ { "from": [ "n70", "p1" ], "to": [ "n71", "p2" ] } ] },
    { "id": "y1", "kind": "collapsed", "name": "Steps", "owner": "n50",
      "nodes": [
        { "id": "n51", "type": "tunnel.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n52", "type": "tunnel.exit", "x": 420, "y": 60, "data": {}, "values": {}, "comment": "" }
      ],
      "wires": [] }
  ]
})");
    const Blueprint bp(std::make_shared<const Asset>(asset), viewContext());
    const nlohmann::ordered_json pages = bp.pages();
    REQUIRE(pages.size() == 2);
    CHECK(pages[0]["key"] == "g1");
    CHECK(pages[1]["key"] == "x1");
    CHECK(pages[1]["kind"] == "macro");
    CHECK(pages[1]["title"] == "Shoot");
    CHECK(pages[1]["icon"] == "layout-grid");
    CHECK(bp.hasPage("y1"));
    const nlohmann::ordered_json crumbs = bp.crumbs("y1");
    REQUIRE(crumbs.size() == 2);
    CHECK(crumbs[0]["key"] == "g1");
    CHECK(crumbs[0]["title"] == "Event graph");
    CHECK(crumbs[1]["key"] == "y1");
    CHECK(crumbs[1]["title"] == "Steps");
    CHECK(bp.open("n50") == "y1");
    CHECK(bp.open("n60") == "x1");
    CHECK(bp.open("n1").empty());

    const nlohmann::ordered_json bar = bp.sidebar("g1");
    const nlohmann::ordered_json* macros = sectionOf(bar, "macros");
    REQUIRE(macros != nullptr);
    const nlohmann::ordered_json* item = itemOf(*macros, "macro:x1");
    REQUIRE(item != nullptr);
    CHECK((*item)["place"] == "call.macro:x1");
    CHECK((*item)["kind"] == "macro");
    CHECK((*item)["title"] == "Shoot");

    const nlohmann::ordered_json page = bp.graph("y1", ViewState{});
    CHECK(page["kind"] == "collapsed");
    CHECK(page["title"] == "Steps");
    const nlohmann::ordered_json* entry = nodeOf(page, "n51");
    REQUIRE(entry != nullptr);
    CHECK((*entry)["kind"] == "entry");
    CHECK((*entry)["fixed"] == true);
    const nlohmann::ordered_json* exit = nodeOf(page, "n52");
    REQUIRE(exit != nullptr);
    CHECK((*exit)["kind"] == "return");

    const nlohmann::ordered_json macroPage = bp.graph("x1", ViewState{});
    CHECK(macroPage["kind"] == "macro");
    const nlohmann::ordered_json* macroEntry = nodeOf(macroPage, "n70");
    REQUIRE(macroEntry != nullptr);
    const nlohmann::ordered_json* entryPin = nullptr;
    for (const nlohmann::ordered_json& pin : (*macroEntry)["outputs"]) {
        if (pin["name"].get<std::string>() == "p1") {
            entryPin = &pin;
        }
    }
    REQUIRE(entryPin != nullptr);
    CHECK((*entryPin)["type"] == "exec");
}

TEST_CASE("R10: every block says where its definition lives")
{
    const Asset asset = bp_test::parse(R"({
  "format": "gamescrcpy.blueprint", "version": 1, "kind": "profile",
  "variables": [ { "id": "v1", "name": "aiming", "type": "bool", "default": false } ],
  "dispatchers": [ { "id": "d1", "name": "Swapped", "params": [] } ],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Event Graph", "nodes": [
        { "id": "n1", "type": "call.function", "x": 40, "y": 40, "data": { "function": "f1" } },
        { "id": "n2", "type": "flow.machine", "x": 40, "y": 160, "data": { "machine": "m1" } },
        { "id": "n3", "type": "machine.state", "x": 40, "y": 280, "data": { "state": "s1" } },
        { "id": "n4", "type": "graph.collapsed", "x": 40, "y": 400, "data": { "graph": "y1" } },
        { "id": "n5", "type": "call.macro", "x": 40, "y": 520, "data": { "macro": "x1" } },
        { "id": "n6", "type": "call.macro", "x": 40, "y": 640,
          "data": { "file": "library.gsbp", "macro": "x9" } },
        { "id": "n7", "type": "call.blueprint", "x": 40, "y": 760,
          "data": { "file": "library.gsbp", "name": "Shoot" } },
        { "id": "n8", "type": "call.library", "x": 40, "y": 880, "data": { "name": "Pick" } },
        { "id": "n9", "type": "call.event", "x": 300, "y": 40, "data": { "event": "e1" } },
        { "id": "n10", "type": "delegate.create", "x": 300, "y": 160, "data": { "target": "event:e1" } },
        { "id": "n11", "type": "delegate.create", "x": 300, "y": 280,
          "data": { "target": "library:library.ts:Aim" } },
        { "id": "n12", "type": "dispatcher.call", "x": 300, "y": 400, "data": { "dispatcher": "d1" } },
        { "id": "n13", "type": "var.get", "x": 300, "y": 520, "data": { "variable": "v1" } },
        { "id": "n14", "type": "var.get", "x": 300, "y": 640, "data": { "profileVar": "vars.inCar" } },
        { "id": "n15", "type": "var.set", "x": 300, "y": 760, "data": { "profileVar": "globals.afk" } },
        { "id": "n16", "type": "event.control", "x": 300, "y": 880, "data": { "control": "holdF" } },
        { "id": "n17", "type": "call.api", "x": 560, "y": 40, "data": { "member": "touch.tap" } },
        { "id": "n18", "type": "object.call", "x": 560, "y": 160,
          "data": { "owner": "Hold", "member": "holdFor" } },
        { "id": "n19", "type": "math.expression", "x": 560, "y": 280, "data": {} },
        { "id": "n20", "type": "var.get", "x": 560, "y": 400, "data": { "variable": "v2" } },
        { "id": "n21", "type": "state.goto", "x": 560, "y": 640, "data": { "state": "s1" } },
        { "id": "e1", "type": "event.custom", "x": 560, "y": 520, "data": { "name": "Found" } }
      ], "wires": [], "comments": [] },
    { "id": "f1", "kind": "function", "name": "Combo",
      "locals": [ { "id": "v2", "name": "left", "type": "int", "default": 0 } ],
      "nodes": [], "wires": [], "comments": [] },
    { "id": "m1", "kind": "machine", "name": "Idle", "nodes": [], "wires": [], "comments": [] },
    { "id": "s1", "kind": "state", "name": "Lobby", "machine": "m1", "nodes": [], "wires": [], "comments": [] },
    { "id": "x1", "kind": "macro", "name": "Shoot", "nodes": [], "wires": [], "comments": [] },
    { "id": "y1", "kind": "collapsed", "name": "Steps", "nodes": [], "wires": [], "comments": [] }
  ]
})");
    const Blueprint bp(std::make_shared<const Asset>(asset), viewContext());

    const Definition function = bp.definition("n1");
    CHECK(function.kind == "page");
    CHECK(function.page == "f1");
    CHECK(bp.open("n1") == "f1");

    CHECK(bp.definition("n2").page == "m1");
    CHECK(bp.definition("n3").page == "s1");
    CHECK(bp.definition("n21").page == "s1");
    CHECK(bp.definition("n4").page == "y1");
    CHECK(bp.definition("n5").page == "x1");

    const Definition other = bp.definition("n6");
    CHECK(other.kind == "file");
    CHECK(other.file == "library.gsbp");
    CHECK(other.page == "x9");
    CHECK(bp.open("n6") == "file:library.gsbp");

    const Definition call = bp.definition("n7");
    CHECK(call.kind == "file");
    CHECK(call.file == "library.gsbp");
    CHECK(call.symbol == "Shoot");
    CHECK(call.page.empty());

    const Definition code = bp.definition("n8");
    CHECK(code.kind == "code");
    CHECK(code.file == "library.ts");
    CHECK(code.symbol == "Pick");

    const Definition event = bp.definition("n9");
    CHECK(event.kind == "node");
    CHECK(event.node == "e1");
    CHECK(bp.definition("n10").node == "e1");
    CHECK(bp.definition("n11").kind == "code");
    CHECK(bp.definition("n11").file == "library.ts");
    CHECK(bp.definition("n11").symbol == "Aim");

    const Definition dispatcher = bp.definition("n12");
    CHECK(dispatcher.kind == "dispatcher");
    CHECK(dispatcher.symbol == "d1");

    const Definition variable = bp.definition("n13");
    CHECK(variable.kind == "variable");
    CHECK(variable.node == "variable:v1");
    CHECK(variable.symbol == "v1");
    const Definition local = bp.definition("n20");
    CHECK(local.kind == "variable");
    CHECK(local.node == "local:v2");
    CHECK(bp.definition("n14").node == "var:inCar");
    CHECK(bp.definition("n15").node == "global:afk");

    const Definition control = bp.definition("n16");
    CHECK(control.kind == "control");
    CHECK(control.symbol == "holdF");
    CHECK(control.file == "controls/holdF.gsbp");
    Context withCode = *viewContext();
    withCode.files = {"controls/holdF.ts"};
    const Blueprint coded(std::make_shared<const Asset>(asset), std::make_shared<Context>(withCode));
    CHECK(coded.definition("n16").file == "controls/holdF.ts");

    const Definition api = bp.definition("n17");
    CHECK(api.kind == "help");
    CHECK(api.topic == "touch.tap");
    CHECK(api.symbol == "touch.tap");
    const Definition member = bp.definition("n18");
    CHECK(member.kind == "help");
    CHECK(member.topic == "Hold.holdFor");
    CHECK(member.symbol == "Hold.holdFor");

    CHECK(bp.definition("n19").kind.empty());
    CHECK(bp.definition("e1").kind.empty());
    CHECK(bp.definition("missing").kind.empty());
    CHECK(bp.open("n19").empty());
}
