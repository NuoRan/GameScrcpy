#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

enum class Tone : std::uint8_t { Event, Action, Wait, Vision, Flow, Custom, Pure, Code, Function };

struct Choice {
    std::string value;
    std::string text;
};

struct PinSpec {
    std::string id;
    std::string label;
    bool exec = false;
    std::string type;
    bool optional = false;
    bool alwaysShown = false;
    bool advanced = false;
    nlohmann::json defaultValue;
    std::string editor;
    std::vector<Choice> choices;
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> step;
    std::string unit;
    std::string group;
};

struct NodeSpec {
    bool known = true;
    std::string title;
    std::string subtitle;
    std::string badge;
    Tone tone = Tone::Action;
    std::string icon;
    bool pure = false;
    bool latent = false;
    bool event = false;
    bool fixed = false;
    bool removable = true;
    bool deprecated = false;
    std::string deprecatedNote;
    std::string apiMember;
    std::vector<PinSpec> inputs;
    std::vector<PinSpec> outputs;
    std::string problem;
};

struct HintPin {
    std::string name;
    std::string type;
    std::string typeName;
    std::string fallback;
    bool exec = false;
    bool required = false;
};

struct NodeHint {
    std::string title;
    std::string kind;
    std::string tone;
    std::string api;
    std::string description;
    std::string example;
    std::vector<HintPin> inputs;
    std::vector<HintPin> outputs;
};

struct DocText {
    std::string description;
    std::string example;
};

using DocLookup = std::function<DocText(std::string_view)>;

struct CatalogEntry {
    std::string id;
    std::string title;
    std::string group;
    std::string groupTitle;
    std::string icon;
    Tone tone = Tone::Action;
    std::string api;
    std::string controlTitle;
    bool latent = false;
    bool deprecated = false;
    Node node;
    std::string pin;
    std::string description;
    std::string kind;
    std::vector<HintPin> inputs;
    std::vector<HintPin> outputs;
};

[[nodiscard]] NodeHint nodeHint(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                                const DocLookup& doc = {});
[[nodiscard]] NodeHint catalogHint(const Asset& asset, const Graph& graph, const Context& context, std::string_view id,
                                   const DocLookup& doc = {});
[[nodiscard]] std::vector<HintPin> hintPins(const Asset& asset, const Context& context, const NodeSpec& spec,
                                            bool inputs);

[[nodiscard]] NodeSpec specOf(const Asset& asset, const Graph& graph, const Node& node, const Context& context);
[[nodiscard]] const PinSpec* inputPin(const NodeSpec& spec, std::string_view pin) noexcept;
[[nodiscard]] const PinSpec* outputPin(const NodeSpec& spec, std::string_view pin) noexcept;
[[nodiscard]] bool isLatentFunction(const Asset& asset, const Graph& function, const Context& context);
[[nodiscard]] std::string resolvedType(const Asset& asset, const Graph& graph, const Node& node, std::string_view pin,
                                       const Context& context);

[[nodiscard]] std::vector<CatalogEntry> catalog(const Asset& asset, const Graph& graph, const Context& context,
                                                std::string_view fromNode, std::string_view fromPin,
                                                std::string_view query, const DocLookup& doc = {});
[[nodiscard]] std::optional<CatalogEntry> catalogEntry(const Asset& asset, const Graph& graph, const Context& context,
                                                       std::string_view id);

[[nodiscard]] std::string toneName(Tone tone);
[[nodiscard]] std::string nodeKindOf(const NodeSpec& spec, std::string_view type);
[[nodiscard]] std::string typeTitle(const Asset& asset, const Context& context, std::string_view type);
[[nodiscard]] std::string literalText(const Context& context, std::string_view type, const nlohmann::json& raw,
                                      const std::vector<Choice>& choices);

namespace detail {

[[nodiscard]] std::string settingKindOf(std::string_view type);
[[nodiscard]] bool readableSetting(std::string_view kind);
[[nodiscard]] std::string settingPinType(std::string_view kind);

}

struct InterfaceTargets {
    std::string fallback;
    std::vector<std::string> implementers;
};

[[nodiscard]] InterfaceTargets interfaceTargetsOf(const Asset& asset, const Context& context,
                                                  std::string_view interfaceName);

}
