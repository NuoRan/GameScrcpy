#include "Families.h"

#include <string>
#include <string_view>
#include <utility>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kPointType = "point";
constexpr std::string_view kRegionType = "region";
constexpr std::string_view kNumberType = "float";

[[nodiscard]] PinSpec pinOf(const Asset& asset, const Context& context, std::string id, std::string_view type,
                            std::string_view english, bool optional)
{
    std::string name = nodeText(context, "pin:" + id, english);
    return dataPinOf(std::move(id), std::move(name), std::string(type), optional, asset, context);
}

[[nodiscard]] PinSpec numberIn(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), kNumberType, name, true);
}

[[nodiscard]] PinSpec pointIn(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), kPointType, name, true);
}

[[nodiscard]] PinSpec regionIn(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), kRegionType, name, true);
}

[[nodiscard]] PinSpec pointOut(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), kPointType, name, false);
}

[[nodiscard]] PinSpec regionOut(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), kRegionType, name, false);
}

[[nodiscard]] PinSpec numberOut(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), kNumberType, name, false);
}

[[nodiscard]] PinSpec boolOut(const Asset& asset, const Context& context, std::string id, std::string_view name)
{
    return pinOf(asset, context, std::move(id), "bool", name, false);
}

void pureNode(NodeSpec& spec, const Context& context, std::string_view key, std::string_view english,
              std::string_view icon)
{
    spec.tone = Tone::Pure;
    spec.pure = true;
    spec.icon = std::string(icon);
    spec.title = nodeText(context, key, english);
}

bool pointsSpec(const Asset& asset, [[maybe_unused]] const Graph& graph, const Node& node, const Context& context,
                NodeSpec& spec)
{
    const std::string& type = node.type;
    if (type == "point.make") {
        pureNode(spec, context, "node:pointMake", "Make Point", "crosshair");
        spec.inputs.push_back(numberIn(asset, context, "x", "X"));
        spec.inputs.push_back(numberIn(asset, context, "y", "Y"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "point.break") {
        pureNode(spec, context, "node:pointBreak", "Break Point", "crosshair");
        spec.inputs.push_back(pointIn(asset, context, "point", "Point"));
        spec.outputs.push_back(numberOut(asset, context, "x", "X"));
        spec.outputs.push_back(numberOut(asset, context, "y", "Y"));
        return true;
    }
    if (type == "point.add" || type == "point.subtract") {
        const bool add = type == "point.add";
        pureNode(spec, context, add ? "node:pointAdd" : "node:pointSubtract",
                 add ? "Add Points" : "Subtract Points", "move");
        spec.inputs.push_back(pointIn(asset, context, "a", "A"));
        spec.inputs.push_back(pointIn(asset, context, "b", "B"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "point.scale") {
        pureNode(spec, context, "node:pointScale", "Scale Point", "move");
        spec.inputs.push_back(pointIn(asset, context, "point", "Point"));
        spec.inputs.push_back(numberIn(asset, context, "factor", "Factor"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "point.lerp") {
        pureNode(spec, context, "node:pointLerp", "Lerp Points", "crosshair");
        spec.inputs.push_back(pointIn(asset, context, "from", "From"));
        spec.inputs.push_back(pointIn(asset, context, "to", "To"));
        spec.inputs.push_back(numberIn(asset, context, "alpha", "Alpha"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "point.distance") {
        pureNode(spec, context, "node:pointDistance", "Distance between Points", "magnet");
        spec.inputs.push_back(pointIn(asset, context, "from", "From"));
        spec.inputs.push_back(pointIn(asset, context, "to", "To"));
        spec.outputs.push_back(numberOut(asset, context, "distance", "Distance"));
        return true;
    }
    if (type == "point.offset") {
        pureNode(spec, context, "node:pointOffset", "Offset Point", "move");
        spec.inputs.push_back(pointIn(asset, context, "point", "Point"));
        spec.inputs.push_back(numberIn(asset, context, "dx", "X offset"));
        spec.inputs.push_back(numberIn(asset, context, "dy", "Y offset"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "region.make") {
        pureNode(spec, context, "node:regionMake", "Make Region", "square");
        spec.inputs.push_back(numberIn(asset, context, "x", "X"));
        spec.inputs.push_back(numberIn(asset, context, "y", "Y"));
        spec.inputs.push_back(numberIn(asset, context, "width", "Width"));
        spec.inputs.push_back(numberIn(asset, context, "height", "Height"));
        spec.outputs.push_back(regionOut(asset, context, "region", "Region"));
        return true;
    }
    if (type == "region.fromCorners") {
        pureNode(spec, context, "node:regionFromCorners", "Region from Corners", "square");
        spec.inputs.push_back(pointIn(asset, context, "a", "A"));
        spec.inputs.push_back(pointIn(asset, context, "b", "B"));
        spec.outputs.push_back(regionOut(asset, context, "region", "Region"));
        return true;
    }
    if (type == "region.break") {
        pureNode(spec, context, "node:regionBreak", "Break Region", "square");
        spec.inputs.push_back(regionIn(asset, context, "region", "Region"));
        spec.outputs.push_back(numberOut(asset, context, "x", "X"));
        spec.outputs.push_back(numberOut(asset, context, "y", "Y"));
        spec.outputs.push_back(numberOut(asset, context, "width", "Width"));
        spec.outputs.push_back(numberOut(asset, context, "height", "Height"));
        return true;
    }
    if (type == "region.center") {
        pureNode(spec, context, "node:regionCenter", "Region Center", "target");
        spec.inputs.push_back(regionIn(asset, context, "region", "Region"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "region.size") {
        pureNode(spec, context, "node:regionSize", "Region Size", "maximize-2");
        spec.inputs.push_back(regionIn(asset, context, "region", "Region"));
        spec.outputs.push_back(numberOut(asset, context, "width", "Width"));
        spec.outputs.push_back(numberOut(asset, context, "height", "Height"));
        return true;
    }
    if (type == "region.contains") {
        pureNode(spec, context, "node:regionContains", "Region Contains", "circle-check");
        spec.inputs.push_back(regionIn(asset, context, "region", "Region"));
        spec.inputs.push_back(pointIn(asset, context, "point", "Point"));
        spec.outputs.push_back(boolOut(asset, context, "result", "Result"));
        return true;
    }
    if (type == "region.expand") {
        pureNode(spec, context, "node:regionExpand", "Expand Region", "expand");
        spec.inputs.push_back(regionIn(asset, context, "region", "Region"));
        spec.inputs.push_back(numberIn(asset, context, "by", "By"));
        spec.outputs.push_back(regionOut(asset, context, "region", "Region"));
        return true;
    }
    if (type == "region.randomPoint") {
        pureNode(spec, context, "node:regionRandomPoint", "Random Point in Region", "sparkles");
        spec.inputs.push_back(regionIn(asset, context, "region", "Region"));
        spec.outputs.push_back(pointOut(asset, context, "point", "Point"));
        return true;
    }
    if (type == "region.intersect") {
        pureNode(spec, context, "node:regionIntersect", "Intersect Regions", "layers");
        spec.inputs.push_back(regionIn(asset, context, "a", "A"));
        spec.inputs.push_back(regionIn(asset, context, "b", "B"));
        spec.outputs.push_back(regionOut(asset, context, "region", "Region"));
        spec.outputs.push_back(boolOut(asset, context, "overlaps", "Overlaps"));
        return true;
    }
    return false;
}

void pointsCatalog([[maybe_unused]] const Asset& asset, [[maybe_unused]] const Graph& graph,
                   [[maybe_unused]] const Context& context, std::vector<FamilyEntry>& entries)
{
    const auto add = [&entries](const char* id, const char* english, const char* keywords) {
        Node node;
        node.type = id;
        entries.push_back(FamilyEntry{.id = id, .group = "points", .node = std::move(node), .english = english,
                                      .keywords = keywords});
    };
    add("point.make", "Make Point", "point make vector position x y");
    add("point.break", "Break Point", "point break split vector x y");
    add("point.add", "Add Points", "point add plus move vector");
    add("point.subtract", "Subtract Points", "point subtract minus difference vector");
    add("point.scale", "Scale Point", "point scale multiply times vector");
    add("point.lerp", "Lerp Points", "point lerp between blend interpolate");
    add("point.distance", "Distance between Points", "point distance length between");
    add("point.offset", "Offset Point", "point offset shift move nudge");
    add("region.make", "Make Region", "region make box area rect x y width height");
    add("region.fromCorners", "Region from Corners", "region box corners two points");
    add("region.break", "Break Region", "region break split box x y width height");
    add("region.center", "Region Center", "region center middle box");
    add("region.size", "Region Size", "region size width height box");
    add("region.contains", "Region Contains", "region contains inside box point");
    add("region.expand", "Expand Region", "region expand grow larger box margin");
    add("region.randomPoint", "Random Point in Region", "region random point pick box");
    add("region.intersect", "Intersect Regions", "region intersect overlap box");
}

bool pointsPure(Build& b, const Graph& graph, const Node& node)
{
    const std::string& type = node.type;
    const auto read = [&b, &graph, &node](std::string_view pin) { return inExpr(b, graph, node, pin); };
    if (type == "point.make") {
        put(b, "return { point: __bp.points.make(" + read("x") + ", " + read("y") + ") };");
        return true;
    }
    if (type == "point.break") {
        put(b, "const __p = __bp.points.of(" + read("point") + ");");
        put(b, "return { x: __p.x, y: __p.y };");
        return true;
    }
    if (type == "point.add") {
        put(b, "return { point: __bp.points.add(" + read("a") + ", " + read("b") + ") };");
        return true;
    }
    if (type == "point.subtract") {
        put(b, "return { point: __bp.points.subtract(" + read("a") + ", " + read("b") + ") };");
        return true;
    }
    if (type == "point.scale") {
        put(b, "return { point: __bp.points.scale(" + read("point") + ", " + read("factor") + ") };");
        return true;
    }
    if (type == "point.lerp") {
        put(b, "return { point: __bp.points.lerp(" + read("from") + ", " + read("to") + ", " + read("alpha")
                + ") };");
        return true;
    }
    if (type == "point.distance") {
        put(b, "return { distance: __bp.points.distance(" + read("from") + ", " + read("to") + ") };");
        return true;
    }
    if (type == "point.offset") {
        put(b, "return { point: __bp.points.offset(" + read("point") + ", " + read("dx") + ", " + read("dy")
                + ") };");
        return true;
    }
    if (type == "region.make") {
        put(b, "return { region: __bp.points.region(" + read("x") + ", " + read("y") + ", " + read("width") + ", "
                + read("height") + ") };");
        return true;
    }
    if (type == "region.fromCorners") {
        put(b, "return { region: __bp.points.box(" + read("a") + ", " + read("b") + ") };");
        return true;
    }
    if (type == "region.break") {
        put(b, "const __r = __bp.points.ofRegion(" + read("region") + ");");
        put(b, "return { x: __r.x, y: __r.y, width: __r.width, height: __r.height };");
        return true;
    }
    if (type == "region.center") {
        put(b, "return { point: __bp.points.center(" + read("region") + ") };");
        return true;
    }
    if (type == "region.size") {
        put(b, "const __r = __bp.points.ofRegion(" + read("region") + ");");
        put(b, "return { width: __r.width, height: __r.height };");
        return true;
    }
    if (type == "region.contains") {
        put(b, "return { result: __bp.points.contains(" + read("region") + ", " + read("point") + ") };");
        return true;
    }
    if (type == "region.expand") {
        put(b, "return { region: __bp.points.expand(" + read("region") + ", " + read("by") + ") };");
        return true;
    }
    if (type == "region.randomPoint") {
        put(b, "return { point: __bp.points.random(" + read("region") + ") };");
        return true;
    }
    if (type == "region.intersect") {
        put(b, "const __r = __bp.points.intersect(" + read("a") + ", " + read("b") + ");");
        put(b, "return { region: __r.region, overlaps: __r.overlaps };");
        return true;
    }
    return false;
}

bool pointsHidesApi(std::string_view member)
{
    return member == "point" || member == "math.distance" || member == "math.randomIn";
}

}

const Family& pointsFamily()
{
    static const Family family{.spec = &pointsSpec,
                               .catalog = &pointsCatalog,
                               .pure = &pointsPure,
                               .hidesApi = &pointsHidesApi};
    return family;
}

}
