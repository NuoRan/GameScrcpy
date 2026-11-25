#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace gs::bp;
using namespace bp_test;

namespace {

using Json = nlohmann::json;

Json keysAt(std::initializer_list<std::pair<double, Json>> entries)
{
    Json keys = Json::array();
    for (const auto& [at, value] : entries) {
        Json key = Json::object();
        key["t"] = at;
        if (!value.is_null()) {
            key["v"] = value;
        }
        key["interp"] = "linear";
        keys.push_back(std::move(key));
    }
    return keys;
}

Json track(std::string id, std::string name, std::string kind, Json keys)
{
    Json made = Json::object();
    made["id"] = std::move(id);
    made["name"] = std::move(name);
    made["kind"] = std::move(kind);
    made["keys"] = std::move(keys);
    return made;
}

Json timelineData(std::string name, Json tracks)
{
    Json made = Json::object();
    made["name"] = std::move(name);
    made["length"] = 1;
    made["loop"] = false;
    made["autoPlay"] = false;
    made["tracks"] = std::move(tracks);
    return made;
}

Json node(std::string id, std::string type, Json data = Json::object())
{
    Json made = Json::object();
    made["id"] = std::move(id);
    made["type"] = std::move(type);
    made["x"] = 0;
    made["y"] = 0;
    made["data"] = std::move(data);
    made["values"] = Json::object();
    made["comment"] = "";
    return made;
}

Json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return Json{{"from", Json::array({std::move(from), std::move(fromPin)})},
                {"to", Json::array({std::move(to), std::move(toPin)})}};
}

Json graphJson(std::string id, std::string kind, Json nodes, Json wires = Json::array())
{
    Json made = Json::object();
    made["id"] = std::move(id);
    made["kind"] = std::move(kind);
    made["name"] = "Graph";
    made["nodes"] = std::move(nodes);
    made["wires"] = std::move(wires);
    made["comments"] = Json::array();
    return made;
}

Json fileJson(Json graphs, std::string kind = "profile", Json variables = Json::array())
{
    Json made = Json::object();
    made["format"] = "gamescrcpy.blueprint";
    made["version"] = 1;
    made["kind"] = std::move(kind);
    made["variables"] = std::move(variables);
    made["structs"] = Json::array();
    made["enums"] = Json::array();
    made["dispatchers"] = Json::array();
    made["graphs"] = std::move(graphs);
    return made;
}

Json fullTracks()
{
    Json tracks = Json::array();
    tracks.push_back(track("k1", "Speed", "float", keysAt({{0.0, 0.0}, {1.0, 1.0}})));
    tracks.push_back(track("k2", "Place", "point", keysAt({{0.0, Json{{"x", 0.25}, {"y", 0.5}}}})));
    tracks.push_back(track("k3", "Boom", "event", keysAt({{0.5, nullptr}})));
    return tracks;
}

Json fullFile(std::string name = "Timeline")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "flow.timeline", timelineData(std::move(name), fullTracks())));
    nodes.push_back(node("n3", "var.set", Json{{"variable", "v1"}}));
    Json wires = Json::array();
    wires.push_back(wire("n1", "then", "n2", "play"));
    wires.push_back(wire("n2", "update", "n3", "exec"));
    wires.push_back(wire("n2", "track.k1", "n3", "value"));
    Json variables = Json::array();
    variables.push_back(Json{{"id", "v1"}, {"name", "speed"}, {"type", "float"}, {"default", 0}});
    return fileJson(Json::array({graphJson("g1", "event", std::move(nodes), std::move(wires))}), "profile",
                    std::move(variables));
}

KeyLabels& labelsWithTexts()
{
    static KeyLabels made = [] {
        KeyLabels labels;
        labels.texts["node:timeline"] = "Timeline";
        labels.texts["detail:name"] = "Name";
        labels.texts["detail:length"] = "Length";
        labels.texts["detail:loop"] = "Loop";
        labels.texts["detail:autoPlay"] = "Auto Play";
        labels.texts["detail:editTimeline"] = "Edit Timeline";
        labels.texts["unit:s"] = "s";
        labels.texts["pin:play"] = "Play";
        labels.texts["pin:playFromStart"] = "Play from Start";
        labels.texts["pin:stop"] = "Stop";
        labels.texts["pin:reverse"] = "Reverse";
        labels.texts["pin:reverseFromEnd"] = "Reverse from End";
        labels.texts["pin:setNewTime"] = "Set Time";
        labels.texts["pin:newTime"] = "New Time";
        labels.texts["pin:update"] = "Update";
        labels.texts["pin:finished"] = "Finished";
        labels.texts["pin:time"] = "Time";
        labels.texts["pin:direction"] = "Direction";
        return labels;
    }();
    return made;
}

std::shared_ptr<Context> makeContext(std::string fileName = "logic.gsbp")
{
    std::shared_ptr<Context> made = context(std::move(fileName));
    made->labels = &labelsWithTexts();
    return made;
}

std::shared_ptr<const Asset> shared(Asset asset)
{
    return std::make_shared<const Asset>(std::move(asset));
}

Blueprint blueprintOf(const Asset& asset)
{
    return Blueprint(shared(asset), makeContext());
}

std::vector<std::string> idsOf(const std::vector<PinSpec>& pins)
{
    std::vector<std::string> ids;
    ids.reserve(pins.size());
    for (const PinSpec& pin : pins) {
        ids.push_back(pin.id);
    }
    return ids;
}

bool hasDiagnostic(const std::vector<Diagnostic>& diagnostics, std::string_view code)
{
    return std::ranges::any_of(diagnostics, [code](const Diagnostic& item) { return item.code == code; });
}

const PinSpec* pinOf(const NodeSpec& spec, std::string_view id, bool input)
{
    return input ? inputPin(spec, id) : outputPin(spec, id);
}

}

TEST_CASE("R10: a timeline has the pins, title and values of the contract")
{
    const Asset asset = parse(fullFile().dump());
    const Graph* graph = findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const Node* node = findNode(*graph, "n2");
    REQUIRE(node != nullptr);
    const NodeSpec spec = specOf(asset, *graph, *node, *makeContext());
    CHECK(spec.known);
    CHECK(spec.title == "Timeline");
    CHECK(spec.subtitle == "Timeline");
    CHECK(spec.problem.empty());
    CHECK_FALSE(spec.pure);
    CHECK_FALSE(spec.latent);
    const std::vector<std::string> inputs = idsOf(spec.inputs);
    REQUIRE(inputs.size() == 7);
    CHECK(inputs[0] == "play");
    CHECK(inputs[1] == "playFromStart");
    CHECK(inputs[2] == "stop");
    CHECK(inputs[3] == "reverse");
    CHECK(inputs[4] == "reverseFromEnd");
    CHECK(inputs[5] == "setNewTime");
    CHECK(inputs[6] == "newTime");
    for (const std::string& id : {"play", "playFromStart", "stop", "reverse", "reverseFromEnd", "setNewTime"}) {
        const PinSpec* pin = pinOf(spec, id, true);
        REQUIRE(pin != nullptr);
        CHECK(pin->exec);
    }
    const PinSpec* newTime = pinOf(spec, "newTime", true);
    REQUIRE(newTime != nullptr);
    CHECK_FALSE(newTime->exec);
    CHECK(newTime->type == "float");
    const std::vector<std::string> outputs = idsOf(spec.outputs);
    REQUIRE(outputs.size() == 7);
    CHECK(outputs[0] == "update");
    CHECK(outputs[1] == "finished");
    CHECK(outputs[2] == "track.k3");
    CHECK(outputs[3] == "time");
    CHECK(outputs[4] == "direction");
    CHECK(outputs[5] == "track.k1");
    CHECK(outputs[6] == "track.k2");
    const PinSpec* eventPin = pinOf(spec, "track.k3", false);
    REQUIRE(eventPin != nullptr);
    CHECK(eventPin->exec);
    CHECK(eventPin->label == "Boom");
    const PinSpec* time = pinOf(spec, "time", false);
    REQUIRE(time != nullptr);
    CHECK(time->type == "float");
    const PinSpec* direction = pinOf(spec, "direction", false);
    REQUIRE(direction != nullptr);
    CHECK(direction->type == "text");
    const PinSpec* floatPin = pinOf(spec, "track.k1", false);
    REQUIRE(floatPin != nullptr);
    CHECK(floatPin->type == "float");
    CHECK(floatPin->label == "Speed");
    const PinSpec* pointPin = pinOf(spec, "track.k2", false);
    REQUIRE(pointPin != nullptr);
    CHECK(pointPin->type == "point");
}

TEST_CASE("R10: a timeline with broken settings shows the first problem and refuses to run")
{
    Json data = timelineData("Timeline", Json::array());
    data["length"] = 0;
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "flow.timeline", data));
    const Asset asset = parse(fileJson(Json::array({graphJson("g1", "event", std::move(nodes))})).dump());
    const Graph* graph = findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const NodeSpec spec = specOf(asset, *graph, graph->nodes.back(), *makeContext());
    CHECK(spec.known);
    CHECK_FALSE(spec.problem.empty());
    CHECK(hasDiagnostic(validate(asset, *makeContext()), "bp.timelineLength"));

    Json unsorted = fullTracks();
    unsorted[0]["keys"] = keysAt({{1.0, 1.0}, {0.0, 0.0}});
    Json second = timelineData("Other", unsorted);
    Json secondNodes = Json::array();
    secondNodes.push_back(node("n1", "event.load"));
    secondNodes.push_back(node("n2", "flow.timeline", second));
    const Asset ordered = parse(fileJson(Json::array({graphJson("g1", "event", std::move(secondNodes))})).dump());
    const std::vector<Diagnostic> diagnostics = validate(ordered, *makeContext());
    const auto found = std::ranges::find_if(diagnostics, [](const Diagnostic& item) {
        return item.code == "bp.timelineKeyOrder";
    });
    REQUIRE(found != diagnostics.end());
    CHECK_FALSE(found->text.empty());
    CHECK(found->text == "The keys of “Speed” are not in time order");
}

TEST_CASE("R10: a timeline is refused outside an event graph")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "function.entry"));
    nodes.push_back(node("n2", "flow.timeline", timelineData("Timeline", Json::array())));
    Json wires = Json::array();
    wires.push_back(wire("n1", "then", "n2", "play"));
    const Asset asset = parse(fileJson(Json::array({graphJson("f1", "function", std::move(nodes), std::move(wires))})).dump());
    CHECK(hasDiagnostic(validate(asset, *makeContext()), "bp.timelineHere"));

    const Blueprint blueprint = blueprintOf(asset);
    Json copied = Json::object();
    copied["format"] = "gamescrcpy.blueprint.nodes";
    copied["version"] = 1;
    copied["nodes"] = Json::array({node("n9", "flow.timeline", timelineData("Timeline", Json::array()))});
    copied["wires"] = Json::array();
    const Outcome pasted = blueprint.paste("f1", copied.dump(), 0, 0);
    CHECK_FALSE(pasted.ok());
    CHECK(pasted.reason == "A timeline works only in an event graph");
}

TEST_CASE("R10: editing a timeline changes its settings and removes the wires of deleted tracks")
{
    const Asset base = parse(fullFile().dump());
    const Blueprint blueprint = blueprintOf(base);
    const Node* node = findNode(base, "n2");
    REQUIRE(node != nullptr);
    CHECK(node->data["name"] == "Timeline");

    const Outcome renamed = blueprint.editDetail("g1", "n2", "name", "Swipe");
    REQUIRE_MESSAGE(renamed.ok(), renamed.reason);
    const Blueprint afterName = Blueprint(renamed.asset, makeContext());
    CHECK(afterName.asset().graphs.front().nodes[1].data["name"] == "Swipe");

    const Outcome longer = afterName.editDetail("g1", "n2", "length", 2.5);
    REQUIRE_MESSAGE(longer.ok(), longer.reason);
    CHECK(longer.asset->graphs.front().nodes[1].data["length"].get<double>() == doctest::Approx(2.5));

    const Blueprint afterLength = Blueprint(longer.asset, makeContext());
    CHECK_FALSE(afterLength.editDetail("g1", "n2", "length", 0.25).ok());
    CHECK_FALSE(afterLength.editDetail("g1", "n2", "length", -1).ok());

    const Outcome looping = afterLength.editDetail("g1", "n2", "loop", true);
    REQUIRE_MESSAGE(looping.ok(), looping.reason);
    CHECK(looping.asset->graphs.front().nodes[1].data["loop"] == true);
    CHECK_FALSE(Blueprint(looping.asset, makeContext()).editDetail("g1", "n2", "loop", "yes").ok());

    const Blueprint afterLoop = Blueprint(looping.asset, makeContext());
    const Outcome automatic = afterLoop.editDetail("g1", "n2", "autoPlay", true);
    REQUIRE_MESSAGE(automatic.ok(), automatic.reason);
    CHECK(automatic.asset->graphs.front().nodes[1].data["autoPlay"] == true);

    const Blueprint afterAuto = Blueprint(automatic.asset, makeContext());
    Json kept = Json::array();
    kept.push_back(track("k2", "Place", "point", keysAt({{0.0, Json{{"x", 0.25}, {"y", 0.5}}}})));
    const Outcome trimmed = afterAuto.editDetail("g1", "n2", "tracks", kept);
    REQUIRE_MESSAGE(trimmed.ok(), trimmed.reason);
    const Graph& edited = trimmed.asset->graphs.front();
    CHECK(edited.wires.size() == 2);
    for (const Wire& keptWire : edited.wires) {
        CHECK_FALSE(keptWire.from.pin.starts_with("track."));
    }
    CHECK(edited.wires.front().to.pin == "play");
    CHECK(edited.nodes[1].data["tracks"].size() == 1);
    CHECK(edited.nodes[1].data["tracks"][0]["id"] == "k2");

    const Blueprint afterTracks = Blueprint(trimmed.asset, makeContext());
    Json unsorted = Json::array();
    unsorted.push_back(track("k1", "Speed", "float", keysAt({{1.0, 1.0}, {0.0, 0.0}})));
    CHECK_FALSE(afterTracks.editDetail("g1", "n2", "tracks", unsorted).ok());
    Json wrongKind = Json::array();
    wrongKind.push_back(track("k1", "Speed", "colour", keysAt({{0.0, 1.0}})));
    CHECK_FALSE(afterTracks.editDetail("g1", "n2", "tracks", wrongKind).ok());
    Json eventWithValue = Json::array();
    eventWithValue.push_back(track("k1", "Boom", "event", keysAt({{0.5, 1.0}})));
    CHECK_FALSE(afterTracks.editDetail("g1", "n2", "tracks", eventWithValue).ok());
    Json tooLate = Json::array();
    tooLate.push_back(track("k1", "Speed", "float", keysAt({{3.0, 1.0}})));
    CHECK_FALSE(afterTracks.editDetail("g1", "n2", "tracks", tooLate).ok());
    Json twice = Json::array();
    twice.push_back(track("k1", "One", "float", keysAt({{0.0, 0.0}})));
    twice.push_back(track("k1", "Two", "float", keysAt({{0.0, 0.0}})));
    CHECK_FALSE(afterTracks.editDetail("g1", "n2", "tracks", twice).ok());

    const Outcome collapsed = blueprint.collapse("g1", {"n2"});
    CHECK_FALSE(collapsed.ok());
    CHECK(collapsed.reason == "reason:collapseTimeline");
}

TEST_CASE("R10: a timeline name is unique in the blueprint")
{
    Json nodes = Json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "flow.timeline", timelineData("Timeline", Json::array())));
    nodes.push_back(node("n3", "flow.timeline", timelineData("Timeline2", Json::array())));
    const Asset asset = parse(fileJson(Json::array({graphJson("g1", "event", std::move(nodes))})).dump());
    const Blueprint blueprint = blueprintOf(asset);
    const Outcome clash = blueprint.editDetail("g1", "n2", "name", "Timeline2");
    CHECK_FALSE(clash.ok());
    const Outcome empty = blueprint.editDetail("g1", "n2", "name", "");
    CHECK_FALSE(empty.ok());
    const Outcome fine = blueprint.editDetail("g1", "n2", "name", "Swipe");
    CHECK(fine.ok());

    Json duplicated = Json::array();
    duplicated.push_back(node("n1", "event.load"));
    duplicated.push_back(node("n2", "flow.timeline", timelineData("Same", Json::array())));
    duplicated.push_back(node("n3", "flow.timeline", timelineData("Same", Json::array())));
    const Asset repeated = parse(fileJson(Json::array({graphJson("g1", "event", std::move(duplicated))})).dump());
    CHECK(hasDiagnostic(validate(repeated, *makeContext()), "bp.timelineNameTwice"));

    const Outcome copied = blueprint.duplicate("g1", {"n2"});
    REQUIRE_MESSAGE(copied.ok(), copied.reason);
    const Graph& doubled = copied.asset->graphs.front();
    REQUIRE(doubled.nodes.size() == 4);
    CHECK(doubled.nodes.back().data["name"] == "Timeline3");
}

TEST_CASE("R10: the catalog offers a timeline with fresh names only in event graphs")
{
    Json eventNodes = Json::array();
    eventNodes.push_back(node("n1", "flow.timeline", timelineData("Timeline", Json::array())));
    eventNodes.push_back(node("n2", "flow.timeline", timelineData("Timeline2", Json::array())));
    Json functionNodes = Json::array();
    functionNodes.push_back(node("n3", "function.entry"));
    const Asset asset = parse(fileJson(Json::array({graphJson("g1", "event", std::move(eventNodes)),
                                                    graphJson("f1", "function", std::move(functionNodes))}))
                                   .dump());
    const Graph* event = findGraph(asset, "g1");
    const Graph* function = findGraph(asset, "f1");
    REQUIRE(event != nullptr);
    REQUIRE(function != nullptr);
    const std::vector<CatalogEntry> events = catalog(asset, *event, *makeContext(), "", "", "timeline");
    REQUIRE(events.size() == 1);
    CHECK(events.front().id == "flow.timeline");
    CHECK(events.front().node.type == "flow.timeline");
    CHECK(events.front().node.data["name"] == "Timeline3");
    CHECK(events.front().node.data["tracks"].size() == 1);
    CHECK(events.front().node.data["tracks"][0]["kind"] == "float");
    CHECK(catalog(asset, *function, *makeContext(), "", "", "timeline").empty());
}

TEST_CASE("R10: the details of a timeline show its settings and the editor button")
{
    const Asset asset = parse(fullFile("Swipe").dump());
    const Blueprint blueprint = blueprintOf(asset);
    const nlohmann::ordered_json details = blueprint.details("g1", "n2");
    REQUIRE(details.contains("groups"));
    const nlohmann::ordered_json& fields = details["groups"][0]["fields"];
    const auto byName = [&fields](std::string_view name) -> const nlohmann::ordered_json* {
        for (const nlohmann::ordered_json& item : fields) {
            if (item.value("name", std::string()) == name) {
                return &item;
            }
        }
        return nullptr;
    };
    const nlohmann::ordered_json* name = byName("name");
    REQUIRE(name != nullptr);
    CHECK((*name)["kind"] == "text");
    CHECK((*name)["value"] == "Swipe");
    const nlohmann::ordered_json* length = byName("length");
    REQUIRE(length != nullptr);
    CHECK((*length)["kind"] == "number");
    CHECK((*length)["value"].get<double>() == doctest::Approx(1.0));
    CHECK((*length)["unit"] == "s");
    const nlohmann::ordered_json* loop = byName("loop");
    REQUIRE(loop != nullptr);
    CHECK((*loop)["kind"] == "toggle");
    const nlohmann::ordered_json* autoPlay = byName("autoPlay");
    REQUIRE(autoPlay != nullptr);
    CHECK((*autoPlay)["kind"] == "toggle");
    const nlohmann::ordered_json* action = byName("editTimeline");
    REQUIRE(action != nullptr);
    CHECK((*action)["kind"] == "action");
    CHECK_FALSE((*action)["label"].get<std::string>().empty());
}
