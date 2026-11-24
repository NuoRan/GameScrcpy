#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

struct Context;

inline constexpr std::string_view kFormat = "gamescrcpy.blueprint";
inline constexpr int kVersion = 2;
inline constexpr std::string_view kExtension = ".gsbp";

inline constexpr std::string_view kGlobalFolder = "全局";
inline constexpr std::string_view kKeyFolder = "按键";
inline constexpr std::string_view kLibraryFolder = "函数库";

enum class AssetKind : std::uint8_t { Profile, Control, Library, Task, Component, Interface };

enum class Scope : std::uint8_t { Local, Global };

enum class GraphKind : std::uint8_t { Event, Function, Machine, State, Macro, Collapsed };

struct Param {
    std::string id;
    std::string name;
    std::string type;
    nlohmann::json defaultValue;
    nlohmann::json extra;
};

struct Variable {
    std::string id;
    std::string name;
    std::string type;
    nlohmann::json defaultValue;
    std::string category;
    std::string description;
    bool keep = false;
    bool editable = false;
    bool isPublic = false;
    nlohmann::json extra;
};

struct StructDef {
    std::string id;
    std::string name;
    std::vector<Param> fields;
    nlohmann::json extra;
};

struct EnumDef {
    std::string id;
    std::string name;
    std::vector<std::string> options;
    nlohmann::json extra;
};

struct Dispatcher {
    std::string id;
    std::string name;
    std::vector<Param> params;
    bool isPublic = false;
    nlohmann::json extra;
};

struct Node {
    std::string id;
    std::string type;
    double x = 0;
    double y = 0;
    nlohmann::json data = nlohmann::json::object();
    nlohmann::json values = nlohmann::json::object();
    std::string comment;
    nlohmann::json extra;
};

struct PinRef {
    std::string node;
    std::string pin;

    friend bool operator==(const PinRef&, const PinRef&) = default;
};

struct Wire {
    PinRef from;
    PinRef to;
    std::string label;
    nlohmann::json extra;

    friend bool operator==(const Wire& left, const Wire& right) noexcept
    {
        return left.from == right.from && left.to == right.to;
    }
};

struct Comment {
    std::string id;
    double x = 0;
    double y = 0;
    double width = 0;
    double height = 0;
    std::string title;
    std::string color = "neutral";
    nlohmann::json extra;
};

struct Graph {
    std::string id;
    GraphKind kind = GraphKind::Event;
    std::string name;
    std::string owner;
    std::string machine;
    bool isPublic = false;
    bool pure = false;
    std::string category;
    std::string description;
    std::vector<Param> inputs;
    std::vector<Param> outputs;
    std::vector<Variable> locals;
    std::vector<Node> nodes;
    std::vector<Wire> wires;
    std::vector<Comment> comments;
    std::string interfaceName;
    nlohmann::json extra;
};

struct ComponentInfo {
    std::string name;
    std::string description;
    std::string icon;
    std::string category;
    std::string base;
    nlohmann::json extra;
};

struct Asset {
    int version = kVersion;
    AssetKind kind = AssetKind::Profile;
    Scope scope = Scope::Local;
    bool upgraded = false;
    std::string control;
    ComponentInfo component;
    std::vector<Variable> variables;
    std::vector<StructDef> structs;
    std::vector<EnumDef> enums;
    std::vector<Dispatcher> dispatchers;
    std::vector<Graph> graphs;
    std::vector<std::string> interfaces;
    nlohmann::json extra;
};

struct ReadResult {
    std::optional<Asset> asset;
    std::string code;
    std::string error;
};

[[nodiscard]] ReadResult readAsset(std::string_view json);
[[nodiscard]] std::string writeAsset(const Asset& asset);

[[nodiscard]] std::string_view kindName(AssetKind kind) noexcept;
[[nodiscard]] std::optional<AssetKind> kindNamed(std::string_view name) noexcept;
[[nodiscard]] std::string_view scopeName(Scope scope) noexcept;
[[nodiscard]] std::optional<Scope> scopeNamed(std::string_view name) noexcept;
[[nodiscard]] std::string_view graphKindName(GraphKind kind) noexcept;
[[nodiscard]] std::optional<GraphKind> graphKindNamed(std::string_view name) noexcept;

[[nodiscard]] std::string freshId(const Asset& asset, char prefix);
[[nodiscard]] bool validName(std::string_view name);

[[nodiscard]] const Graph* findGraph(const Asset& asset, std::string_view id) noexcept;
[[nodiscard]] Graph* findGraph(Asset& asset, std::string_view id) noexcept;
[[nodiscard]] const Node* findNode(const Asset& asset, std::string_view id, const Graph** owner = nullptr) noexcept;
[[nodiscard]] Node* findNode(Asset& asset, std::string_view id, Graph** owner = nullptr) noexcept;
[[nodiscard]] const Node* findNode(const Graph& graph, std::string_view id) noexcept;
[[nodiscard]] Node* findNode(Graph& graph, std::string_view id) noexcept;
[[nodiscard]] bool isGhost(const Node& node) noexcept;
void clearGhost(Node& node);
[[nodiscard]] bool hasGhosts(const Asset& asset) noexcept;
[[nodiscard]] Asset withoutGhosts(const Asset& asset);
[[nodiscard]] const Variable* findVariable(const Asset& asset, std::string_view id,
                                           const Graph** function = nullptr) noexcept;
[[nodiscard]] const StructDef* findStruct(const Asset& asset, std::string_view id) noexcept;
[[nodiscard]] const EnumDef* findEnum(const Asset& asset, std::string_view id) noexcept;
[[nodiscard]] const Dispatcher* findDispatcher(const Asset& asset, std::string_view id) noexcept;

[[nodiscard]] nlohmann::json defaultValue(const Asset& asset, std::string_view type,
                                          const Context* context = nullptr);
[[nodiscard]] bool typeHasDefault(const Asset& asset, std::string_view type, const Context* context = nullptr);

}
