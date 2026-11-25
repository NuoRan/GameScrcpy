#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Nodes.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

struct TimelineKey {
    double t = 0;
    nlohmann::json value;
    std::string interp = "linear";
};

struct TimelineTrack {
    std::string id;
    std::string name;
    std::string kind = "float";
    std::vector<TimelineKey> keys;
};

struct TimelineSpec {
    std::string name = "Timeline";
    double length = 1;
    bool loop = false;
    bool autoPlay = false;
    std::vector<TimelineTrack> tracks;
};

struct TimelineIssue {
    std::string key;
    std::string english;
    std::string first;
    std::string second;
    std::vector<std::string> args;
};

namespace detail {

inline constexpr int kMostTimelineTracks = 64;
inline constexpr int kMostTimelineKeys = 512;

[[nodiscard]] TimelineSpec timelineOf(const nlohmann::json& data);
    [[nodiscard]] nlohmann::json timelineJson(const TimelineSpec& spec);
    [[nodiscard]] std::optional<TimelineIssue> timelineIssue(const nlohmann::json& data);
    [[nodiscard]] std::string timelineIssueText(const Labels* labels, const TimelineIssue& issue);
    [[nodiscard]] std::string timelineIssueCode(const TimelineIssue& issue);
    [[nodiscard]] std::vector<std::string> timelineIssueArgs(const TimelineIssue& issue);
[[nodiscard]] bool timelineGraphAllowed(GraphKind kind) noexcept;
[[nodiscard]] bool timelineNameUsed(const Asset& asset, std::string_view name, std::string_view exceptNode);
[[nodiscard]] std::string nextTimelineName(const Asset& asset);
[[nodiscard]] std::string freshTrackId(const TimelineSpec& spec);
[[nodiscard]] std::string trackPinOf(const TimelineTrack& track);
void timelinePins(const Asset& asset, const Context& context, const Node& node, std::vector<PinSpec>& inputs,
                  std::vector<PinSpec>& outputs);
bool editTimelineData(Asset& asset, Graph& graph, Node& node, const std::string& field,
                      const nlohmann::json& value, const Context& context, std::string& reason);

}
}
