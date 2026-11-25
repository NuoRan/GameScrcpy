#pragma once

#include "gs/bp/Api.h"
#include "gs/bp/Asset.h"
#include "gs/bp/Compile.h"
#include "gs/bp/Context.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/Rules.h"
#include "gs/bp/Types.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp::detail {

[[nodiscard]] std::string jsString(std::string_view text);
[[nodiscard]] std::string numberText(double value);
[[nodiscard]] std::string fillTemplate(std::string_view text, std::string_view first, std::string_view second = {});
[[nodiscard]] std::string joinName(std::string_view pattern, std::string_view name);
[[nodiscard]] std::filesystem::path pathOf(std::string_view utf8);

[[nodiscard]] inline std::string textData(const Node& node, std::string_view key, std::string_view fallback = {})
{
    const auto found = node.data.find(std::string(key));
    if (found == node.data.end() || !found->is_string()) {
        return std::string(fallback);
    }
    return found->get<std::string>();
}

[[nodiscard]] inline bool boolData(const Node& node, std::string_view key, bool fallback = false)
{
    const auto found = node.data.find(std::string(key));
    if (found == node.data.end() || !found->is_boolean()) {
        return fallback;
    }
    return found->get<bool>();
}

[[nodiscard]] inline double numberData(const Node& node, std::string_view key, double fallback = 0)
{
    const auto found = node.data.find(std::string(key));
    if (found == node.data.end() || !found->is_number()) {
        return fallback;
    }
    return found->get<double>();
}

[[nodiscard]] inline int intData(const Node& node, std::string_view key, int fallback = 0)
{
    const auto found = node.data.find(std::string(key));
    if (found == node.data.end() || !found->is_number()) {
        return fallback;
    }
    return static_cast<int>(found->get<double>());
}

struct Build {
    Build(const Asset& source, const Context& seeing, std::string at);

    const Asset& asset;
    const Context& context;
    std::string module;
    std::string runaway;
    bool debug = false;
    bool instance = false;
    bool awaiting = false;
    std::string text;
    int depth = 0;
    std::vector<Diagnostic> diagnostics;
    std::map<std::string, NodeSpec, std::less<>> specs;
    std::map<std::string, std::string, std::less<>> imports;
};

void put(Build& b, std::string_view text);
void putRaw(Build& b, std::string_view text);

[[nodiscard]] const NodeSpec& specOfNode(Build& b, const Graph& graph, const Node& node);
[[nodiscard]] std::string titleOf(Build& b, const Graph& graph, const Node& node);
[[nodiscard]] std::string say(Build& b, std::string_view key, std::string_view english);
void errorAt(Build& b, std::string_view code, std::string_view graph, std::string_view node, std::string_view pin,
             std::vector<std::string> args);
void errorMissing(Build& b, std::string_view code, std::string_view graph, std::string_view node,
                  std::string_view pin, const std::string& name);

[[nodiscard]] const Wire* wireFrom(const Graph& graph, std::string_view node, std::string_view pin);
[[nodiscard]] const Wire* wireTo(const Graph& graph, std::string_view node, std::string_view pin);
[[nodiscard]] bool execPin(Build& b, const Graph& graph, std::string_view node, std::string_view pin);

[[nodiscard]] std::string literalOf(Build& b, std::string_view type, const nlohmann::json& value);
[[nodiscard]] std::string defaultOf(Build& b, std::string_view type);
[[nodiscard]] std::string tsType(Build& b, std::string_view type);

[[nodiscard]] std::string inExpr(Build& b, const Graph& graph, const Node& node, std::string_view pin);
[[nodiscard]] std::string varRead(Build& b, const Graph& graph, const Node& node);
[[nodiscard]] std::string varTarget(Build& b, const Graph& graph, const Node& node);

[[nodiscard]] std::string runnerName(std::string_view graphId);
[[nodiscard]] std::string functionName(std::string_view graphId);
[[nodiscard]] std::string pureName(std::string_view nodeId);
[[nodiscard]] std::string eventName(std::string_view nodeId);
[[nodiscard]] std::string dispatcherName(std::string_view dispatcherId);
[[nodiscard]] std::string relativeModule(std::string_view from, std::string_view to);
[[nodiscard]] std::string variableExportName(std::string_view id);
[[nodiscard]] std::string variableCellName(std::string_view file, std::string_view id);

void emitGraph(Build& b, const Graph& graph);
[[nodiscard]] bool graphWaits(Build& b, const Graph& graph);
void emitCase(Build& b, const Graph& graph, const Node& node, std::string_view runner);
void emitPureBody(Build& b, const Graph& graph, const Node& node);
void emitNext(Build& b, const Graph& graph, const Node& node, std::string_view pin);
void emitEnd(Build& b);
void emitProbe(Build& b, const Graph& graph, const Node& node);
void emitTimelines(Build& b);
void emitTimelineFields(Build& b);
void emitTimelineAutoplay(Build& b);
void emitTimelineEntry(Build& b, const Graph& graph, const Node& node);

}
