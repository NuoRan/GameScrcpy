#include "CompileShared.h"

#include "TimelineShared.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

std::string timelineVar(const Asset& asset, const Node& node)
{
    int index = 0;
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& each : graph.nodes) {
            if (each.type != "flow.timeline") {
                continue;
            }
            if (each.id == node.id) {
                return "__tl" + std::to_string(index);
            }
            ++index;
        }
    }
    return "__tl0";
}

std::string timelineAccess(Build& b, const Node& node)
{
    const std::string name = timelineVar(b.asset, node);
    return b.instance ? "__f.self." + name : name;
}

void emitTimelineStart(Build& b, const Graph& graph, const Node& node, bool field)
{
    const TimelineSpec spec = timelineOf(node.data);
    const std::string name = timelineVar(b.asset, node);
    const std::string specText = timelineJson(spec).dump();
    put(b, std::string(field ? "" : "const ") + name + " = __bp.timeline(" + specText
            + ", (__pinOut, __values) => {");
    ++b.depth;
    put(b, "const __tf = __bp.frame(" + jsString(b.runaway) + ", "
            + (b.instance ? "this.__bpInst" : "__bpInst") + ");");
    if (b.instance) {
        put(b, "__tf.self = this;");
    }
    put(b, "__tf.out[" + jsString(node.id) + "] = __values;");
    std::vector<std::pair<std::string, const Wire*>> starts;
    for (const PinSpec& pin : specOfNode(b, graph, node).outputs) {
        if (!pin.exec) {
            continue;
        }
        const Wire* wire = wireFrom(graph, node.id, pin.id);
        if (wire != nullptr) {
            starts.emplace_back(pin.id, wire);
        }
    }
    if (!starts.empty()) {
        put(b, "switch (__pinOut) {");
        ++b.depth;
        for (const auto& [pin, wire] : starts) {
            put(b, "case " + jsString(pin) + ": {");
            ++b.depth;
            put(b, runnerName(graph.id) + "(__tf, __bp.path(__tf), " + jsString(wire->to.node) + ", "
                    + jsString(wire->to.pin) + ", undefined);");
            put(b, "break;");
            --b.depth;
            put(b, "}");
        }
        --b.depth;
        put(b, "}");
    }
    --b.depth;
    put(b, field ? "};" : "});");
}

}

void emitTimelines(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type != "flow.timeline") {
                continue;
            }
            emitTimelineStart(b, graph, node, false);
            if (boolData(node, "autoPlay")) {
                put(b, timelineVar(b.asset, node) + ".play(true);");
            }
        }
    }
}

void emitTimelineFields(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "flow.timeline") {
                emitTimelineStart(b, graph, node, true);
            }
        }
    }
}

void emitTimelineAutoplay(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "flow.timeline" && boolData(node, "autoPlay")) {
                put(b, "this." + timelineVar(b.asset, node) + ".play(true);");
            }
        }
    }
}

void emitTimelineEntry(Build& b, const Graph& graph, const Node& node)
{
    const std::string access = timelineAccess(b, node);
    put(b, "switch (__pin) {");
    ++b.depth;
    put(b, "case \"play\": {");
    ++b.depth;
    put(b, access + ".play(false);");
    put(b, "break;");
    --b.depth;
    put(b, "}");
    put(b, "case \"playFromStart\": {");
    ++b.depth;
    put(b, access + ".play(true);");
    put(b, "break;");
    --b.depth;
    put(b, "}");
    put(b, "case \"stop\": {");
    ++b.depth;
    put(b, access + ".stop();");
    put(b, "break;");
    --b.depth;
    put(b, "}");
    put(b, "case \"reverse\": {");
    ++b.depth;
    put(b, access + ".reverse(false);");
    put(b, "break;");
    --b.depth;
    put(b, "}");
    put(b, "case \"reverseFromEnd\": {");
    ++b.depth;
    put(b, access + ".reverse(true);");
    put(b, "break;");
    --b.depth;
    put(b, "}");
    put(b, "case \"setNewTime\": {");
    ++b.depth;
    put(b, access + ".seek(" + inExpr(b, graph, node, "newTime") + ");");
    put(b, "break;");
    --b.depth;
    put(b, "}");
    --b.depth;
    put(b, "}");
    emitEnd(b);
}

}
