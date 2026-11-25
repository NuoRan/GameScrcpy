#include "TimelineShared.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <set>
#include <string>
#include <system_error>
#include <utility>

namespace gs::bp::detail {

namespace {

std::string said(const Labels* labels, std::string_view key, std::string_view english)
{
    if (labels != nullptr) {
        std::string made = labels->text(key);
        if (!made.empty()) {
            return made;
        }
    }
    return std::string(english);
}

void replaceMark(std::string& text, std::string_view mark, std::string_view value)
{
    if (const std::size_t at = text.find(mark); at != std::string::npos) {
        text.replace(at, mark.size(), value);
    }
}

std::string timelineNumber(double value)
{
    if (!std::isfinite(value)) {
        return "0";
    }
    if (std::floor(value) == value && std::fabs(value) < 1e15) {
        return std::to_string(static_cast<long long>(value));
    }
    std::string made = std::to_string(value);
    while (!made.empty() && made.back() == '0') {
        made.pop_back();
    }
    if (!made.empty() && made.back() == '.') {
        made.pop_back();
    }
    return made;
}

std::string memberText(const nlohmann::json& object, std::string_view key, std::string_view fallback = {})
{
    if (!object.is_object()) {
        return std::string(fallback);
    }
    const auto found = object.find(std::string(key));
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string(fallback);
}

double memberNumber(const nlohmann::json& object, std::string_view key, double fallback)
{
    if (!object.is_object()) {
        return fallback;
    }
    const auto found = object.find(std::string(key));
    return found != object.end() && found->is_number() ? found->get<double>() : fallback;
}

bool memberFlag(const nlohmann::json& object, std::string_view key, bool fallback)
{
    if (!object.is_object()) {
        return fallback;
    }
    const auto found = object.find(std::string(key));
    return found != object.end() && found->is_boolean() ? found->get<bool>() : fallback;
}

bool knownKind(std::string_view kind) noexcept
{
    return kind == "float" || kind == "point" || kind == "event";
}

bool knownInterp(std::string_view interp) noexcept
{
    return interp == "linear" || interp == "constant" || interp == "cubic";
}

bool trackIdShape(std::string_view id) noexcept
{
    if (id.size() < 2 || id.front() != 'k') {
        return false;
    }
    for (std::size_t at = 1; at < id.size(); ++at) {
        const char c = id[at];
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

std::string trackLabel(const TimelineTrack& track)
{
    return track.name.empty() ? track.id : track.name;
}

TimelineIssue issue(std::string key, std::string english, std::string first = {}, std::string second = {})
{
    TimelineIssue made;
    made.key = std::move(key);
    made.english = std::move(english);
    made.first = std::move(first);
    made.second = std::move(second);
    if (!made.first.empty()) {
        made.args.push_back(made.first);
    }
    if (!made.second.empty()) {
        made.args.push_back(made.second);
    }
    return made;
}

PinSpec execPin(std::string id, std::string label)
{
    PinSpec pin;
    pin.id = std::move(id);
    pin.label = std::move(label);
    pin.exec = true;
    pin.type = "exec";
    return pin;
}

PinSpec dataPin(const Asset& asset, std::string id, std::string label, std::string type)
{
    PinSpec pin;
    pin.id = std::move(id);
    pin.label = std::move(label);
    pin.type = std::move(type);
    pin.defaultValue = defaultValue(asset, pin.type);
    pin.editor = "number";
    return pin;
}

}

TimelineSpec timelineOf(const nlohmann::json& data)
{
    TimelineSpec spec;
    if (!data.is_object()) {
        return spec;
    }
    const std::string name = memberText(data, "name");
    if (!name.empty()) {
        spec.name = name;
    }
    const double length = memberNumber(data, "length", 0);
    if (length > 0 && std::isfinite(length)) {
        spec.length = length;
    }
    spec.loop = memberFlag(data, "loop", false);
    spec.autoPlay = memberFlag(data, "autoPlay", false);
    const auto tracks = data.find("tracks");
    if (tracks == data.end() || !tracks->is_array()) {
        return spec;
    }
    std::set<std::string, std::less<>> seen;
    for (const nlohmann::json& item : *tracks) {
        if (!item.is_object() || static_cast<int>(spec.tracks.size()) >= kMostTimelineTracks) {
            break;
        }
        TimelineTrack track;
        track.id = memberText(item, "id");
        track.name = memberText(item, "name");
        track.kind = memberText(item, "kind", "float");
        if (track.id.empty() || !knownKind(track.kind) || !seen.insert(track.id).second) {
            continue;
        }
        const auto keys = item.find("keys");
        if (keys != item.end() && keys->is_array()) {
            for (const nlohmann::json& keyItem : *keys) {
                if (!keyItem.is_object() || static_cast<int>(track.keys.size()) >= kMostTimelineKeys) {
                    break;
                }
                TimelineKey key;
                key.t = memberNumber(keyItem, "t", 0);
                key.interp = memberText(keyItem, "interp", "linear");
                if (!knownInterp(key.interp)) {
                    key.interp = "linear";
                }
                const auto value = keyItem.find("v");
                if (value != keyItem.end() && !value->is_null()) {
                    key.value = *value;
                }
                track.keys.push_back(std::move(key));
            }
        }
        spec.tracks.push_back(std::move(track));
    }
    return spec;
}

nlohmann::json timelineJson(const TimelineSpec& spec)
{
    nlohmann::json tracks = nlohmann::json::array();
    for (const TimelineTrack& track : spec.tracks) {
        nlohmann::json keptKeys = nlohmann::json::array();
        for (const TimelineKey& key : track.keys) {
            nlohmann::json entry = nlohmann::json::object();
            entry["t"] = key.t;
            if (!key.value.is_null()) {
                entry["v"] = key.value;
            }
            entry["interp"] = key.interp;
            keptKeys.push_back(std::move(entry));
        }
        nlohmann::json entry = nlohmann::json::object();
        entry["id"] = track.id;
        entry["name"] = track.name;
        entry["kind"] = track.kind;
        entry["keys"] = std::move(keptKeys);
        tracks.push_back(std::move(entry));
    }
    nlohmann::json made = nlohmann::json::object();
    made["name"] = spec.name;
    made["length"] = spec.length;
    made["loop"] = spec.loop;
    made["autoPlay"] = spec.autoPlay;
    made["tracks"] = std::move(tracks);
    return made;
}

std::optional<TimelineIssue> timelineIssue(const nlohmann::json& data)
{
    if (!data.is_object()) {
        return issue("reason:timelineData", "The timeline's settings cannot be read");
    }
    if (const auto name = data.find("name"); name != data.end()
        && (!name->is_string() || name->get<std::string>().empty())) {
        return issue("reason:timelineName", "A timeline needs a name");
    }
    double length = 1;
    if (const auto value = data.find("length"); value != data.end()) {
        if (!value->is_number()) {
            return issue("reason:timelineLength", "The timeline's length must be more than 0 seconds");
        }
        length = value->get<double>();
        if (!(length > 0) || !std::isfinite(length)) {
            return issue("reason:timelineLength", "The timeline's length must be more than 0 seconds");
        }
    }
    for (const std::string_view flag : {"loop", "autoPlay"}) {
        if (const auto value = data.find(std::string(flag)); value != data.end() && !value->is_boolean()) {
            return issue("reason:timelineFlag", "“%1” must be on or off",
                         flag == "loop" ? "Loop" : "Auto Play");
        }
    }
    const auto tracks = data.find("tracks");
    if (tracks == data.end()) {
        return std::nullopt;
    }
    if (!tracks->is_array()) {
        return issue("reason:timelineTracks", "The tracks of the timeline cannot be read");
    }
    if (static_cast<int>(tracks->size()) > kMostTimelineTracks) {
        return issue("reason:timelineMany", "A timeline can have at most %1 tracks",
                     std::to_string(kMostTimelineTracks));
    }
    std::set<std::string, std::less<>> ids;
    for (const nlohmann::json& item : *tracks) {
        if (!item.is_object()) {
            return issue("reason:timelineTrack", "A track of the timeline cannot be read");
        }
        if (const auto id = item.find("id"); id == item.end() || !id->is_string()) {
            return issue("reason:timelineTrackId", "A track id looks like k1");
        } else if (!trackIdShape(id->get<std::string>())) {
            return issue("reason:timelineTrackIdBad", "“%1” is not a track id", id->get<std::string>());
        } else if (!ids.insert(id->get<std::string>()).second) {
            return issue("reason:timelineTrackIdTwice", "Two tracks have the id “%1”", id->get<std::string>());
        }
        if (const auto name = item.find("name"); name != item.end() && !name->is_string()) {
            return issue("reason:timelineTrackName", "A track name must be text");
        }
        const std::string label = memberText(item, "name").empty() ? memberText(item, "id")
                                                                   : memberText(item, "name");
        const std::string kind = memberText(item, "kind", "float");
        if (!knownKind(kind)) {
            return issue("reason:timelineTrackKind", "The track “%1” has an unknown kind “%2”", label, kind);
        }
        const auto keys = item.find("keys");
        if (keys == item.end()) {
            continue;
        }
        if (!keys->is_array()) {
            return issue("reason:timelineKeys", "The keys of “%1” cannot be read", label);
        }
        if (static_cast<int>(keys->size()) > kMostTimelineKeys) {
            return issue("reason:timelineManyKeys", "A track can have at most %1 keys",
                         std::to_string(kMostTimelineKeys));
        }
        double previous = -1;
        for (const nlohmann::json& keyItem : *keys) {
            if (!keyItem.is_object()) {
                return issue("reason:timelineKey", "A key of “%1” cannot be read", label);
            }
            const auto at = keyItem.find("t");
            const double t = at != keyItem.end() && at->is_number() ? at->get<double>() : -1;
            if (!(t >= 0) || !std::isfinite(t) || t > length + 1e-9) {
                return issue("reason:timelineKeyTime", "The key at %1 s is outside 0 to %2 s",
                             timelineNumber(t), timelineNumber(length));
            }
            if (t < previous - 1e-9) {
                return issue("reason:timelineKeyOrder", "The keys of “%1” are not in time order", label);
            }
            previous = t;
            if (const auto interp = keyItem.find("interp");
                interp != keyItem.end() && (!interp->is_string() || !knownInterp(interp->get<std::string>()))) {
                return issue("reason:timelineInterp", "“%1” is not an interpolation this version knows",
                             interp->is_string() ? interp->get<std::string>() : std::string());
            }
            const auto value = keyItem.find("v");
            const bool given = value != keyItem.end() && !value->is_null();
            if (kind == "event") {
                if (given) {
                    return issue("reason:timelineEventValue", "An event key cannot have a value");
                }
                continue;
            }
            if (!given) {
                return issue("reason:timelineKeyValue", "The key at %1 s of “%2” needs a value",
                             timelineNumber(t), label);
            }
            if (kind == "float" && !value->is_number()) {
                return issue("reason:timelineKeyValue", "The key at %1 s of “%2” needs a value",
                             timelineNumber(t), label);
            }
            if (kind == "point"
                && (!value->is_object() || !value->contains("x") || !value->contains("y")
                    || !(*value)["x"].is_number() || !(*value)["y"].is_number())) {
                return issue("reason:timelineKeyPoint", "The key at %1 s of “%2” needs x and y",
                             timelineNumber(t), label);
            }
        }
    }
    return std::nullopt;
}

std::string timelineIssueText(const Labels* labels, const TimelineIssue& problem)
{
    std::string text = said(labels, problem.key, problem.english);
    replaceMark(text, "%1", problem.first);
    replaceMark(text, "%2", problem.second);
    return text;
}

std::string timelineIssueCode(const TimelineIssue& issue)
{
    constexpr std::string_view kPrefix = "reason:timeline";
    if (issue.key.starts_with(kPrefix)) {
        return "bp.timeline" + issue.key.substr(kPrefix.size());
    }
    return issue.key;
}

std::vector<std::string> timelineIssueArgs(const TimelineIssue& issue)
{
    return issue.args;
}

bool timelineGraphAllowed(GraphKind kind) noexcept
{
    return kind == GraphKind::Event;
}

bool timelineNameUsed(const Asset& asset, std::string_view name, std::string_view exceptNode)
{
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type != "flow.timeline" || node.id == exceptNode || !node.data.is_object()) {
                continue;
            }
            const auto found = node.data.find("name");
            if (found != node.data.end() && found->is_string() && found->get<std::string>() == name) {
                return true;
            }
        }
    }
    return false;
}

std::string nextTimelineName(const Asset& asset)
{
    for (int index = 1; index < 10000; ++index) {
        const std::string name = index == 1 ? std::string("Timeline") : "Timeline" + std::to_string(index);
        if (!timelineNameUsed(asset, name, {})) {
            return name;
        }
    }
    return "Timeline";
}

std::string freshTrackId(const TimelineSpec& spec)
{
    long long most = 0;
    for (const TimelineTrack& track : spec.tracks) {
        if (track.id.size() < 2) {
            continue;
        }
        long long number = 0;
        const char* first = track.id.data() + 1;
        const char* last = track.id.data() + track.id.size();
        const auto parsed = std::from_chars(first, last, number);
        if (parsed.ec == std::errc() && parsed.ptr == last) {
            most = std::max(most, number);
        }
    }
    return "k" + std::to_string(most + 1);
}

std::string trackPinOf(const TimelineTrack& track)
{
    return "track." + track.id;
}

void timelinePins(const Asset& asset, const Context& context, const Node& node, std::vector<PinSpec>& inputs,
                  std::vector<PinSpec>& outputs)
{
    const TimelineSpec spec = timelineOf(node.data);
    const auto label = [&context](std::string_view key, std::string_view english) {
        return said(context.labels, key, english);
    };
    inputs.push_back(execPin("play", label("pin:play", "Play")));
    inputs.push_back(execPin("playFromStart", label("pin:playFromStart", "Play from Start")));
    inputs.push_back(execPin("stop", label("pin:stop", "Stop")));
    inputs.push_back(execPin("reverse", label("pin:reverse", "Reverse")));
    inputs.push_back(execPin("reverseFromEnd", label("pin:reverseFromEnd", "Reverse from End")));
    inputs.push_back(execPin("setNewTime", label("pin:setNewTime", "Set Time")));
    PinSpec moment = dataPin(asset, "newTime", label("pin:newTime", "New Time"), "float");
    moment.optional = true;
    inputs.push_back(std::move(moment));
    outputs.push_back(execPin("update", label("pin:update", "Update")));
    outputs.push_back(execPin("finished", label("pin:finished", "Finished")));
    for (const TimelineTrack& track : spec.tracks) {
        if (track.kind == "event") {
            outputs.push_back(execPin(trackPinOf(track), trackLabel(track)));
        }
    }
    outputs.push_back(dataPin(asset, "time", label("pin:time", "Time"), "float"));
    outputs.push_back(dataPin(asset, "direction", label("pin:direction", "Direction"), "text"));
    for (const TimelineTrack& track : spec.tracks) {
        if (track.kind == "float") {
            outputs.push_back(dataPin(asset, trackPinOf(track), trackLabel(track), "float"));
        } else if (track.kind == "point") {
            outputs.push_back(dataPin(asset, trackPinOf(track), trackLabel(track), "point"));
        }
    }
}

bool editTimelineData(Asset& asset, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                      const Context& context, std::string& reason)
{
    const auto fail = [&context, &reason](std::string key, std::string english, std::string first = {},
                                          std::string second = {}) {
        reason = timelineIssueText(context.labels, issue(std::move(key), std::move(english), std::move(first),
                                                         std::move(second)));
        return false;
    };
    TimelineSpec spec = timelineOf(node.data);
    if (field == "name") {
        if (!value.is_string() || value.get<std::string>().empty()) {
            return fail("reason:timelineName", "A timeline needs a name");
        }
        const std::string name = value.get<std::string>();
        if (timelineNameUsed(asset, name, node.id)) {
            return fail("reason:timelineNameTwice", "Another timeline is already called “%1”", name);
        }
        spec.name = name;
    } else if (field == "length") {
        if (!value.is_number()) {
            return fail("reason:timelineLength", "The timeline's length must be more than 0 seconds");
        }
        const double length = value.get<double>();
        if (!(length > 0) || !std::isfinite(length)) {
            return fail("reason:timelineLength", "The timeline's length must be more than 0 seconds");
        }
        for (const TimelineTrack& track : spec.tracks) {
            for (const TimelineKey& key : track.keys) {
                if (key.t > length + 1e-9) {
                    return fail("reason:timelineLengthKey",
                                "There is a key at %1 s, past the new length %2 s", timelineNumber(key.t),
                                timelineNumber(length));
                }
            }
        }
        spec.length = length;
    } else if (field == "loop" || field == "autoPlay") {
        if (!value.is_boolean()) {
            return fail("reason:timelineFlag", "“%1” must be on or off",
                        field == "loop" ? "Loop" : "Auto Play");
        }
        if (field == "loop") {
            spec.loop = value.get<bool>();
        } else {
            spec.autoPlay = value.get<bool>();
        }
    } else if (field == "tracks") {
        nlohmann::json probe = node.data.is_object() ? node.data : nlohmann::json::object();
        probe["tracks"] = value;
        if (const std::optional<TimelineIssue> problem = timelineIssue(probe)) {
            reason = timelineIssueText(context.labels, *problem);
            return false;
        }
        const TimelineSpec next = timelineOf(probe);
        std::set<std::string, std::less<>> kept;
        for (const TimelineTrack& track : next.tracks) {
            kept.insert(trackPinOf(track));
        }
        std::erase_if(graph.wires, [&node, &kept](const Wire& wire) {
            return wire.from.node == node.id && wire.from.pin.starts_with("track.")
                && !kept.contains(wire.from.pin);
        });
        spec.tracks = next.tracks;
    } else {
        return false;
    }
    const nlohmann::json made = timelineJson(spec);
    if (!node.data.is_object()) {
        node.data = nlohmann::json::object();
    }
    for (auto it = made.begin(); it != made.end(); ++it) {
        node.data[it.key()] = it.value();
    }
    return true;
}

}
