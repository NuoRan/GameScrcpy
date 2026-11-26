#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/Rules.h"

#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

struct Size {
    double width = 0;
    double height = 0;
};

using Sizes = std::map<std::string, Size, std::less<>>;

struct Outcome {
    std::string reason;
    std::string notice;
    std::shared_ptr<const Asset> asset;
    std::string key;
    std::string page;

    [[nodiscard]] bool ok() const noexcept { return reason.empty(); }
};

struct MachineView {
    std::string state;
    double since = 0;
    std::string wire;
    std::set<std::string, std::less<>> visited;
    std::set<std::string, std::less<>> walked;
};

struct ViewState {
    std::set<std::string, std::less<>> breakpoints;
    std::set<std::string, std::less<>> disabledBreakpoints;
    std::string paused;
    std::set<std::string, std::less<>> reached;
    std::map<std::string, std::string, std::less<>> pinValues;
    std::map<std::string, MachineView, std::less<>> machines;
    std::optional<nlohmann::json> view;
};

struct Definition {
    std::string kind;
    std::string file;
    std::string page;
    std::string node;
    std::string symbol;
    std::string topic;
};

[[nodiscard]] std::string wireKey(const Wire& wire);
[[nodiscard]] std::optional<PinRef> wireFrom(std::string_view key);
[[nodiscard]] std::optional<PinRef> wireTo(std::string_view key);

class Blueprint
{
public:
    Blueprint(std::shared_ptr<const Asset> asset, std::shared_ptr<const Context> context, Sizes sizes = {});

    [[nodiscard]] static Asset starter(AssetKind kind, const Context& context);

    [[nodiscard]] const Asset& asset() const noexcept { return *m_asset; }
    [[nodiscard]] const std::shared_ptr<const Asset>& shared() const noexcept { return m_asset; }
    [[nodiscard]] const Context& context() const noexcept { return *m_context; }
    [[nodiscard]] const Sizes& sizes() const noexcept { return m_sizes; }
    void setSizes(Sizes sizes) { m_sizes = std::move(sizes); }
    [[nodiscard]] bool awaitsControl() const;
    [[nodiscard]] const std::vector<Diagnostic>& diagnostics() const;

    [[nodiscard]] nlohmann::ordered_json pages() const;
    [[nodiscard]] bool hasPage(std::string_view page) const;
    [[nodiscard]] std::string mainPage() const;
    [[nodiscard]] std::string pageOf(std::string_view key) const;
    [[nodiscard]] std::vector<std::string> keys(std::string_view page) const;
    [[nodiscard]] nlohmann::ordered_json graph(std::string_view page, const ViewState& state) const;
    [[nodiscard]] nlohmann::ordered_json crumbs(std::string_view page) const;
    [[nodiscard]] nlohmann::ordered_json sidebar(std::string_view page) const;
    [[nodiscard]] nlohmann::ordered_json details(std::string_view page, std::string_view key) const;
    [[nodiscard]] nlohmann::ordered_json catalog(std::string_view page, std::string_view node, std::string_view pin,
                                                 std::string_view query, const DocLookup& doc = {}) const;
    [[nodiscard]] nlohmann::ordered_json variable(std::string_view page, std::string_view key) const;
    [[nodiscard]] nlohmann::ordered_json newVariable(std::string_view page) const;
    [[nodiscard]] nlohmann::ordered_json typeInfo(std::string_view name) const;
    [[nodiscard]] nlohmann::ordered_json results() const;
    [[nodiscard]] nlohmann::ordered_json find(std::string_view query) const;
    [[nodiscard]] Definition definition(std::string_view node) const;
    [[nodiscard]] NodeHint hintOf(std::string_view node, const DocLookup& doc = {}) const;
    [[nodiscard]] NodeHint hintOfEntry(std::string_view id, const DocLookup& doc = {}) const;
    [[nodiscard]] std::string open(std::string_view node) const;
    [[nodiscard]] std::string copy(const std::vector<std::string>& keys) const;

    [[nodiscard]] std::string check(std::string_view from, std::string_view fromPin, std::string_view to,
                                    std::string_view toPin) const;
    [[nodiscard]] Outcome connect(std::string_view from, std::string_view fromPin, std::string_view to,
                                  std::string_view toPin) const;
    [[nodiscard]] Outcome rewire(std::string_view node, std::string_view pin, std::string_view toNode,
                                 std::string_view toPin) const;
    [[nodiscard]] Outcome disconnect(std::string_view node, std::string_view pin) const;
    [[nodiscard]] Outcome removeWire(std::string_view wire) const;
    [[nodiscard]] Outcome setValue(std::string_view node, std::string_view pin, const nlohmann::json& value) const;
    [[nodiscard]] Outcome add(std::string_view page, std::string_view id, double x, double y, std::string_view fromNode,
                              std::string_view fromPin) const;
    [[nodiscard]] Outcome drop(std::string_view page, const nlohmann::json& item, double x, double y,
                               std::string_view node, std::string_view pin) const;
    [[nodiscard]] Outcome insertOnWire(std::string_view wire, std::string_view node) const;
    [[nodiscard]] Outcome insertBlockOnWire(std::string_view wire, std::string_view block) const;
    [[nodiscard]] Outcome remove(std::string_view page, const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome removeAndReconnect(std::string_view page,
                                             const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome paste(std::string_view page, std::string_view text, double x, double y) const;
    [[nodiscard]] Outcome duplicate(std::string_view page, const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome replaceControl(std::string_view node, std::string_view from, std::string_view to) const;
    [[nodiscard]] Outcome collapse(std::string_view page, const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome editDetail(std::string_view page, std::string_view key, std::string_view name,
                                     const nlohmann::json& value) const;
    [[nodiscard]] Outcome createVariable(std::string_view page, const nlohmann::json& spec) const;
    [[nodiscard]] Outcome saveVariable(std::string_view page, std::string_view key, const nlohmann::json& spec) const;
    [[nodiscard]] Outcome deleteVariable(std::string_view page, std::string_view key) const;
    [[nodiscard]] Outcome promoteToVariable(std::string_view page, std::string_view node, std::string_view pin) const;
    [[nodiscard]] Outcome addType(std::string_view kind, std::string_view name) const;
    [[nodiscard]] Outcome editType(std::string_view name, std::string_view field,
                                   const nlohmann::json& value = {}) const;
    [[nodiscard]] Outcome move(std::string_view page, const std::vector<std::string>& keys, double dx, double dy) const;
    [[nodiscard]] Outcome addComment(std::string_view page, const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome editComment(std::string_view page, std::string_view key, const nlohmann::json& changes) const;
    [[nodiscard]] Outcome addReroute(std::string_view page, std::string_view wire, double x, double y) const;
    [[nodiscard]] Outcome arrange(std::string_view page) const;
    [[nodiscard]] Outcome align(std::string_view page, const std::vector<std::string>& keys,
                                std::string_view mode) const;
    [[nodiscard]] Outcome addState(std::string_view page, double x, double y) const;
    [[nodiscard]] Outcome connectStates(std::string_view from, std::string_view to) const;
    [[nodiscard]] Outcome setTransitionLabel(std::string_view wire, std::string_view text) const;
    [[nodiscard]] Outcome renameState(std::string_view node, std::string_view name) const;
    [[nodiscard]] Outcome setStart(std::string_view node) const;
    [[nodiscard]] Outcome renameControl(std::string_view from, std::string_view to) const;
    [[nodiscard]] Outcome removeControlUses(std::string_view control) const;

    [[nodiscard]] nlohmann::ordered_json references(std::string_view what) const;
    [[nodiscard]] Outcome collapseNodes(std::string_view page, const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome expandNode(std::string_view node) const;
    [[nodiscard]] Outcome collapseToMacro(std::string_view page, const std::vector<std::string>& keys) const;
    [[nodiscard]] Outcome addInterface(std::string_view name) const;
    [[nodiscard]] Outcome removeInterface(std::string_view name) const;

    [[nodiscard]] bool isDefault() const;
    [[nodiscard]] bool canRestoreDefault() const;

private:
    std::shared_ptr<const Asset> m_asset;
    std::shared_ptr<const Context> m_context;
    Sizes m_sizes;
    mutable std::optional<std::vector<Diagnostic>> m_diagnostics;
    std::vector<Diagnostic> m_interfaceProblems;
};

[[nodiscard]] Asset syncInterfaces(const Asset& asset, const Context& context,
                                   std::vector<Diagnostic>* problems = nullptr);
[[nodiscard]] Asset syncCodeOverrides(const Asset& asset, const Context& context,
                                      std::vector<Diagnostic>* problems = nullptr);

}
