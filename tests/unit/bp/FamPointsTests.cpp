#include "Fixture.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

gs::bp::Asset pointsAsset()
{
    return bp_test::parse(R"({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "profile",
        "variables": [
            { "id": "v1", "name": "spot", "type": "point", "default": { "x": 0.25, "y": 0.75 } },
            { "id": "v2", "name": "area", "type": "region", "default": { "x": 0, "y": 0, "width": 1, "height": 1 } },
            { "id": "v3", "name": "amount", "type": "float", "default": 0.5 }
        ],
        "graphs": [ { "id": "g1", "kind": "event", "name": "Event", "nodes": [], "wires": [],
                      "comments": [] } ]
    })");
}

gs::bp::NodeSpec specOfType(const std::string& type)
{
    gs::bp::Asset asset = pointsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    gs::bp::Node node;
    node.id = "n1";
    node.type = type;
    graph->nodes.push_back(std::move(node));
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), *bp_test::context());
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

std::string joinIdsOf(const std::vector<std::string>& pins)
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

bool hasEntry(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return true;
        }
    }
    return false;
}

std::string pinOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return entry.pin;
        }
    }
    return {};
}

std::string groupOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return entry.group;
        }
    }
    return {};
}

struct Case {
    std::string type;
    std::string title;
    std::vector<std::string> inputs;
    std::vector<std::string> outputs;
};

}

TEST_CASE("R10: the point and region blocks have the pins of the contract")
{
    const std::vector<Case> cases{
        {"point.make", "node:pointMake", {"x", "y"}, {"point"}},
        {"point.break", "node:pointBreak", {"point"}, {"x", "y"}},
        {"point.add", "node:pointAdd", {"a", "b"}, {"point"}},
        {"point.subtract", "node:pointSubtract", {"a", "b"}, {"point"}},
        {"point.scale", "node:pointScale", {"point", "factor"}, {"point"}},
        {"point.lerp", "node:pointLerp", {"from", "to", "alpha"}, {"point"}},
        {"point.distance", "node:pointDistance", {"from", "to"}, {"distance"}},
        {"point.offset", "node:pointOffset", {"point", "dx", "dy"}, {"point"}},
        {"region.make", "node:regionMake", {"x", "y", "width", "height"}, {"region"}},
        {"region.fromCorners", "node:regionFromCorners", {"a", "b"}, {"region"}},
        {"region.break", "node:regionBreak", {"region"}, {"x", "y", "width", "height"}},
        {"region.center", "node:regionCenter", {"region"}, {"point"}},
        {"region.size", "node:regionSize", {"region"}, {"width", "height"}},
        {"region.contains", "node:regionContains", {"region", "point"}, {"result"}},
        {"region.expand", "node:regionExpand", {"region", "by"}, {"region"}},
        {"region.randomPoint", "node:regionRandomPoint", {"region"}, {"point"}},
        {"region.intersect", "node:regionIntersect", {"a", "b"}, {"region", "overlaps"}},
    };
    for (const Case& one : cases) {
        const gs::bp::NodeSpec spec = specOfType(one.type);
        INFO(one.type);
        CHECK(spec.known);
        CHECK(spec.pure);
        CHECK(spec.tone == gs::bp::Tone::Pure);
        CHECK_FALSE(spec.latent);
        CHECK_FALSE(spec.event);
        CHECK_FALSE(spec.icon.empty());
        CHECK(spec.title == one.title);
        CHECK(joinIds(spec.inputs) == joinIdsOf(one.inputs));
        CHECK(joinIds(spec.outputs) == joinIdsOf(one.outputs));
        for (const gs::bp::PinSpec& input : spec.inputs) {
            INFO(input.id);
            CHECK_FALSE(input.exec);
            CHECK(input.optional);
        }
    }
}

TEST_CASE("R10: point and region pins carry the picture units")
{
    const gs::bp::NodeSpec make = specOfType("point.make");
    REQUIRE(make.inputs.size() == 2);
    CHECK(make.inputs[0].type == "float");
    CHECK(make.inputs[1].type == "float");
    REQUIRE(make.outputs.size() == 1);
    CHECK(make.outputs[0].type == "point");
    CHECK(make.inputs[0].editor == "number");

    const gs::bp::NodeSpec region = specOfType("region.make");
    REQUIRE(region.outputs.size() == 1);
    CHECK(region.outputs[0].type == "region");
    CHECK(region.outputs[0].editor == "region");
    CHECK(region.outputs[0].defaultValue == nlohmann::json{{"x", 0}, {"y", 0}, {"width", 1}, {"height", 1}});

    const gs::bp::NodeSpec center = specOfType("region.center");
    REQUIRE(center.inputs.size() == 1);
    CHECK(center.inputs[0].type == "region");
    CHECK(center.inputs[0].editor == "region");
    REQUIRE(center.outputs.size() == 1);
    CHECK(center.outputs[0].defaultValue == nlohmann::json{{"x", 0.5}, {"y", 0.5}});

    const gs::bp::NodeSpec contains = specOfType("region.contains");
    REQUIRE(contains.outputs.size() == 1);
    CHECK(contains.outputs[0].type == "bool");

    const gs::bp::NodeSpec intersect = specOfType("region.intersect");
    REQUIRE(intersect.outputs.size() == 2);
    CHECK(intersect.outputs[1].id == "overlaps");
    CHECK(intersect.outputs[1].type == "bool");
}

TEST_CASE("R10: the picker offers the point and region blocks in their own group")
{
    gs::bp::Asset asset = pointsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> whole =
        gs::bp::catalog(asset, *graph, *bp_test::context(), "", "", "");
    for (const std::string_view id : {"point.make", "point.break", "point.add", "point.subtract", "point.scale",
                                      "point.lerp", "point.distance", "point.offset", "region.make",
                                      "region.fromCorners", "region.break", "region.center", "region.size",
                                      "region.contains", "region.expand", "region.randomPoint",
                                      "region.intersect"}) {
        INFO(id);
        CHECK(hasEntry(whole, id));
        CHECK(groupOf(whole, id) == "points");
    }
    CHECK_FALSE(hasEntry(whole, "call.api:point"));
    CHECK_FALSE(hasEntry(whole, "call.api:math.distance"));
    CHECK_FALSE(hasEntry(whole, "call.api:math.randomIn"));

    const std::vector<gs::bp::CatalogEntry> search = gs::bp::catalog(asset, *graph, *bp_test::context(), "", "", "region");
    CHECK(hasEntry(search, "region.make"));
    CHECK(hasEntry(search, "region.intersect"));
    CHECK_FALSE(hasEntry(search, "point.add"));

    const std::optional<gs::bp::CatalogEntry> entry =
        gs::bp::catalogEntry(asset, *graph, *bp_test::context(), "region.center");
    REQUIRE(entry.has_value());
    CHECK(entry->node.type == "region.center");
    CHECK(entry->node.id.empty());
    CHECK_FALSE(entry->latent);
}

TEST_CASE("R10: dragging from a point pin offers the blocks that take a point")
{
    gs::bp::Asset asset = pointsAsset();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    gs::bp::Node spot;
    spot.id = "n1";
    spot.type = "var.get";
    spot.data = nlohmann::json{{"variable", "v1"}};
    graph->nodes.push_back(spot);
    gs::bp::Node amount;
    amount.id = "n2";
    amount.type = "var.get";
    amount.data = nlohmann::json{{"variable", "v3"}};
    graph->nodes.push_back(amount);

    const std::vector<gs::bp::CatalogEntry> fromPoint =
        gs::bp::catalog(asset, *graph, *bp_test::context(), "n1", "value", "");
    CHECK(hasEntry(fromPoint, "point.add"));
    CHECK(pinOf(fromPoint, "point.add") == "a");
    CHECK(hasEntry(fromPoint, "region.fromCorners"));
    CHECK(pinOf(fromPoint, "region.fromCorners") == "a");
    CHECK(hasEntry(fromPoint, "region.contains"));
    CHECK(pinOf(fromPoint, "region.contains") == "point");
    CHECK_FALSE(hasEntry(fromPoint, "point.make"));
    CHECK_FALSE(hasEntry(fromPoint, "region.make"));

    const std::vector<gs::bp::CatalogEntry> fromNumber =
        gs::bp::catalog(asset, *graph, *bp_test::context(), "n2", "value", "");
    CHECK(hasEntry(fromNumber, "point.make"));
    CHECK(pinOf(fromNumber, "point.make") == "x");
    CHECK(hasEntry(fromNumber, "region.make"));
    CHECK(pinOf(fromNumber, "region.make") == "x");
    CHECK(hasEntry(fromNumber, "region.expand"));
    CHECK(pinOf(fromNumber, "region.expand") == "by");
    CHECK_FALSE(hasEntry(fromNumber, "region.contains"));
}

namespace {

nlohmann::json pointsNode(std::string id, std::string type, nlohmann::json values = nlohmann::json::object(),
                          nlohmann::json data = nlohmann::json::object())
{
    return {{"id", std::move(id)},
            {"type", std::move(type)},
            {"x", 0},
            {"y", 0},
            {"data", std::move(data)},
            {"values", std::move(values)},
            {"comment", ""}};
}

nlohmann::json pointsWire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json pointsFile(nlohmann::json nodes, nlohmann::json wires)
{
    nlohmann::json graph;
    graph["id"] = "g1";
    graph["kind"] = "event";
    graph["name"] = "Event";
    graph["nodes"] = std::move(nodes);
    graph["wires"] = std::move(wires);
    graph["comments"] = nlohmann::json::array();
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({graph})}};
}

gs::bp::CompileResult compilePoints(const nlohmann::json& file)
{
    return gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(),
                           gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
}

}

TEST_CASE("R10: the point and region blocks compile into the runtime calls")
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(pointsNode("n1", "event.load"));
    nodes.push_back(pointsNode("n2", "call.api", {{"values", {"ok"}}}, {{"member", "log.info"}}));
    const std::vector<std::pair<std::string, std::string>> calls{
        {"point.make", "__bp.points.make("},
        {"point.break", "__bp.points.of("},
        {"point.add", "__bp.points.add("},
        {"point.subtract", "__bp.points.subtract("},
        {"point.scale", "__bp.points.scale("},
        {"point.lerp", "__bp.points.lerp("},
        {"point.distance", "__bp.points.distance("},
        {"point.offset", "__bp.points.offset("},
        {"region.make", "__bp.points.region("},
        {"region.fromCorners", "__bp.points.box("},
        {"region.break", "__bp.points.ofRegion("},
        {"region.center", "__bp.points.center("},
        {"region.contains", "__bp.points.contains("},
        {"region.expand", "__bp.points.expand("},
        {"region.randomPoint", "__bp.points.random("},
        {"region.intersect", "__bp.points.intersect("},
    };
    int index = 3;
    for (const auto& [type, call] : calls) {
        nodes.push_back(pointsNode("n" + std::to_string(index), type));
        ++index;
    }
    const gs::bp::CompileResult result = compilePoints(pointsFile(nodes, nlohmann::json::array(
        {pointsWire("n1", "then", "n2", "exec")})));
    REQUIRE(result.ok);
    for (const auto& [type, call] : calls) {
        INFO(type);
        CHECK(result.javascript.find(call) != std::string::npos);
    }
}

TEST_CASE("R10: a made region reaches a call through its center as a point")
{
    const nlohmann::json nodes = nlohmann::json::array(
        {pointsNode("n1", "event.load"),
         pointsNode("n2", "region.make", {{"x", 0.25}, {"y", 0.25}, {"width", 0.5}, {"height", 0.5}}),
         pointsNode("n3", "region.center"),
         pointsNode("n4", "call.api", nlohmann::json::object(), {{"member", "ui.toast"}})});
    const gs::bp::CompileResult result = compilePoints(pointsFile(nodes, nlohmann::json::array(
        {pointsWire("n1", "then", "n4", "exec"), pointsWire("n2", "region", "n3", "region"),
         pointsWire("n3", "point", "n4", "message")})));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.points.region(") != std::string::npos);
    CHECK(result.javascript.find("__bp.points.center(") != std::string::npos);
    CHECK(result.javascript.find("__bp.convert(\"point\", \"text\"") != std::string::npos);
}
