#pragma once

#include "CompileShared.h"

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Nodes.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp::detail {

struct FamilyEntry {
    std::string id;
    std::string group;
    Node node;
    std::string english;
    std::string keywords;
    std::string groupTitle;
};

struct FamilyEdit {
    bool handled = false;
    std::string reason;
};

using FamilyNames = std::set<std::string, std::less<>>;

struct Family {
    bool (*spec)(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                 NodeSpec& spec) = nullptr;
    void (*catalog)(const Asset& asset, const Graph& graph, const Context& context,
                    std::vector<FamilyEntry>& entries) = nullptr;
    void (*fields)(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                   nlohmann::ordered_json& fields, FamilyNames& named) = nullptr;
    FamilyEdit (*edit)(Asset& asset, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                       const Context& context) = nullptr;
    bool (*pure)(Build& b, const Graph& graph, const Node& node) = nullptr;
    bool (*exec)(Build& b, const Graph& graph, const Node& node, std::string_view runner) = nullptr;
    bool (*hidesApi)(std::string_view member) = nullptr;
    void (*check)(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                  std::vector<Diagnostic>& out) = nullptr;
};

[[nodiscard]] const Family& objectsFamily();
[[nodiscard]] const Family& makeFamily();
[[nodiscard]] const Family& validFamily();
[[nodiscard]] const Family& timersFamily();
[[nodiscard]] const Family& delegatesFamily();
[[nodiscard]] const Family& compareFamily();
[[nodiscard]] const Family& textFamily();
[[nodiscard]] const Family& collectionsFamily();
[[nodiscard]] const Family& pointsFamily();
[[nodiscard]] const Family& flowFamily();
[[nodiscard]] const Family& mathFamily();
[[nodiscard]] const Family& timeFamily();
[[nodiscard]] const Family& codeEventsFamily();

[[nodiscard]] bool familySpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                              NodeSpec& spec);
void familyCatalog(const Asset& asset, const Graph& graph, const Context& context, std::vector<FamilyEntry>& entries);
void familyFields(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                  nlohmann::ordered_json& fields, FamilyNames& named);
[[nodiscard]] FamilyEdit familyEdit(Asset& asset, Graph& graph, Node& node, const std::string& field,
                                    const nlohmann::json& value, const Context& context);
[[nodiscard]] bool familyPure(Build& b, const Graph& graph, const Node& node);
[[nodiscard]] bool familyExec(Build& b, const Graph& graph, const Node& node, std::string_view runner);
[[nodiscard]] bool familyHidesApi(std::string_view member);
void familyCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                 std::vector<Diagnostic>& out);

[[nodiscard]] std::string nodeText(const Context& context, std::string_view key, std::string_view english);
[[nodiscard]] std::string fieldLabel(const Context& context, std::string_view owner, std::string_view name);
[[nodiscard]] PinSpec execPinOf(std::string id, std::string label);
[[nodiscard]] PinSpec dataPinOf(std::string id, std::string label, std::string type, bool optional,
                                const Asset& asset, const Context& context);
[[nodiscard]] PinSpec paramPinOf(const Asset& asset, const Context& context, const Param& param, bool optional);
[[nodiscard]] PinSpec apiPinOf(const Asset& asset, const Context& context, std::string id, std::string label,
                               const TypeRef& type, bool optional);
[[nodiscard]] nlohmann::ordered_json detailField(std::string name, std::string label, std::string kind,
                                                 nlohmann::ordered_json value);
[[nodiscard]] nlohmann::ordered_json detailChoice(std::string value, std::string text);

}
