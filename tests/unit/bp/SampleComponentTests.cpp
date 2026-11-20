#include "Fixture.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::filesystem::path samples()
{
    return std::filesystem::path(GS_EXAMPLE_COMPONENTS_DIR);
}

gs::bp::Asset sample(std::string_view id)
{
    const std::filesystem::path file = samples() / std::string(id) / "component.gsbp";
    INFO("sample " << id);
    REQUIRE(std::filesystem::is_regular_file(file));
    const gs::bp::ReadResult read = gs::bp::readAsset(bp_test::readFile(file));
    INFO(read.error);
    REQUIRE(read.asset.has_value());
    REQUIRE(read.error.empty());
    return *read.asset;
}

const gs::bp::Variable* variableNamed(const gs::bp::Asset& asset, std::string_view name)
{
    for (const gs::bp::Variable& variable : asset.variables) {
        if (variable.name == name) {
            return &variable;
        }
    }
    return nullptr;
}

std::size_t nodeCountOfType(const gs::bp::Asset& asset, std::string_view type)
{
    std::size_t total = 0;
    for (const gs::bp::Graph& graph : asset.graphs) {
        for (const gs::bp::Node& node : graph.nodes) {
            if (node.type == type) {
                ++total;
            }
        }
    }
    return total;
}

bool hasWire(const gs::bp::Asset& asset, std::string_view from, std::string_view fromPin, std::string_view to,
             std::string_view toPin)
{
    for (const gs::bp::Graph& graph : asset.graphs) {
        for (const gs::bp::Wire& wire : graph.wires) {
            if (std::string_view(wire.from.node) == from && std::string_view(wire.from.pin) == fromPin
                && std::string_view(wire.to.node) == to && std::string_view(wire.to.pin) == toPin) {
                return true;
            }
        }
    }
    return false;
}

}

TEST_CASE("R10: the five sample components are blueprint components with the class names of their old code")
{
    const std::map<std::string, std::string, std::less<>> classes{{"burst", "Burst"},
                                                                 {"double-tap", "DoubleTap"},
                                                                 {"in-turn", "TapInTurn"},
                                                                 {"show-all-hints", "ShowAllHints"},
                                                                 {"toggle-hold", "ToggleHold"}};
    for (const auto& [id, className] : classes) {
        const gs::bp::Asset asset = sample(id);
        INFO(id);
        CHECK(asset.kind == gs::bp::AssetKind::Component);
        CHECK(asset.component.name == className);
        CHECK(asset.component.base == "builtin:Component");
        CHECK_FALSE(asset.component.description.empty());
        CHECK_FALSE(asset.component.icon.empty());
    }
    CHECK(sample("burst").component.icon == "zap");
    CHECK(sample("double-tap").component.icon == "mouse-pointer-click");
    CHECK(sample("in-turn").component.icon == "refresh-cw");
    CHECK(sample("show-all-hints").component.icon == "eye");
    CHECK(sample("toggle-hold").component.icon == "pin");
}

TEST_CASE("R10: every sample component loads and validates without a diagnostic")
{
    for (const char* id : {"burst", "double-tap", "in-turn", "show-all-hints", "toggle-hold"}) {
        const gs::bp::Asset asset = sample(id);
        INFO(id);
        const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, *bp_test::context("component.gsbp"));
        for (const gs::bp::Diagnostic& diagnostic : diagnostics) {
            INFO(diagnostic.code << " at " << diagnostic.graph << "/" << diagnostic.node << "/" << diagnostic.pin
                                 << ": " << diagnostic.text);
        }
        CHECK(diagnostics.empty());
        const gs::bp::CompileResult compiled =
            gs::bp::compile(asset, *bp_test::context("component.gsbp"),
                            gs::bp::CompileOptions{.module = "component.gsbp", .debug = false});
        CHECK(compiled.ok);
        CHECK_FALSE(compiled.javascript.empty());
    }
}

TEST_CASE("R10: burst keeps its key, times and gap settings with the same labels and limits")
{
    const gs::bp::Asset asset = sample("burst");
    REQUIRE(asset.variables.size() == 3);
    const gs::bp::Variable* key = variableNamed(asset, "key");
    REQUIRE(key != nullptr);
    CHECK(key->type == "key");
    CHECK(key->defaultValue == "F");
    CHECK(key->editable);
    CHECK(key->extra.value("label", std::string()) == "Key");
    const gs::bp::Variable* times = variableNamed(asset, "times");
    REQUIRE(times != nullptr);
    CHECK(times->type == "int");
    CHECK(times->defaultValue == 3);
    CHECK(times->editable);
    CHECK(times->extra.value("label", std::string()) == "Times");
    CHECK(times->extra.value("min", 0) == 1);
    CHECK(times->extra.value("max", 0) == 20);
    const gs::bp::Variable* gap = variableNamed(asset, "gapMs");
    REQUIRE(gap != nullptr);
    CHECK(gap->defaultValue == 80);
    CHECK(gap->extra.value("label", std::string()) == "Gap (ms)");
    CHECK(gap->extra.value("min", 0) == 20);
    CHECK(gap->extra.value("max", 0) == 1000);
    CHECK(nodeCountOfType(asset, "flow.forLoop") == 1);
    CHECK(nodeCountOfType(asset, "flow.delay") == 1);
    CHECK(nodeCountOfType(asset, "call.api") == 2);
    CHECK(hasWire(asset, "n5", "body", "n7", "exec"));
    CHECK(hasWire(asset, "n5", "index", "n9", "index"));
}

TEST_CASE("R10: double tap keeps its key and gap settings and taps, waits, taps")
{
    const gs::bp::Asset asset = sample("double-tap");
    REQUIRE(asset.variables.size() == 2);
    const gs::bp::Variable* key = variableNamed(asset, "key");
    REQUIRE(key != nullptr);
    CHECK(key->type == "key");
    CHECK(key->defaultValue == "F");
    CHECK(key->extra.value("label", std::string()) == "Key");
    const gs::bp::Variable* gap = variableNamed(asset, "gapMs");
    REQUIRE(gap != nullptr);
    CHECK(gap->type == "int");
    CHECK(gap->defaultValue == 80);
    CHECK(gap->extra.value("min", 0) == 20);
    CHECK(gap->extra.value("max", 0) == 1000);
    CHECK(nodeCountOfType(asset, "call.api") == 2);
    CHECK(nodeCountOfType(asset, "flow.delay") == 1);
    CHECK(hasWire(asset, "n5", "then", "n6", "exec"));
    CHECK(hasWire(asset, "n6", "then", "n7", "exec"));
}

TEST_CASE("R10: tap in turn keeps its key and two places and keeps the next place in a variable")
{
    const gs::bp::Asset asset = sample("in-turn");
    REQUIRE(asset.variables.size() == 4);
    const gs::bp::Variable* second = variableNamed(asset, "second");
    REQUIRE(second != nullptr);
    CHECK(second->type == "point");
    CHECK(second->defaultValue.is_null());
    CHECK(second->editable);
    CHECK(second->extra.value("label", std::string()) == "Second place");
    const gs::bp::Variable* third = variableNamed(asset, "third");
    REQUIRE(third != nullptr);
    CHECK(third->type == "point");
    CHECK(third->editable);
    CHECK(third->extra.value("label", std::string()) == "Third place");
    const gs::bp::Variable* next = variableNamed(asset, "next");
    REQUIRE(next != nullptr);
    CHECK(next->type == "float");
    CHECK(next->defaultValue == 0);
    CHECK_FALSE(next->editable);
    CHECK_FALSE(next->isPublic);
    CHECK(nodeCountOfType(asset, "call.api") == 3);
    CHECK(hasWire(asset, "n9", "then", "n10", "exec"));
    CHECK(hasWire(asset, "n29", "result", "n10", "value"));
}

TEST_CASE("R10: show all hints keeps its optional key and listens to press, release and turning off")
{
    const gs::bp::Asset asset = sample("show-all-hints");
    REQUIRE(asset.variables.size() == 1);
    const gs::bp::Variable* key = variableNamed(asset, "key");
    REQUIRE(key != nullptr);
    CHECK(key->type == "key");
    CHECK(key->defaultValue.is_null());
    CHECK(key->editable);
    CHECK(key->extra.value("label", std::string()) == "Key");
    CHECK(asset.graphs.size() == 3);
    std::vector<std::string> events;
    for (const gs::bp::Graph& graph : asset.graphs) {
        for (const gs::bp::Node& node : graph.nodes) {
            if (node.type == "event.control") {
                events.push_back(node.data.value("event", std::string()));
            }
        }
    }
    CHECK(events == std::vector<std::string>{"onPress", "onRelease", "onDisabled"});
    CHECK(nodeCountOfType(asset, "call.api") == 3);
    CHECK(nodeCountOfType(asset, "get.control") == 1);
}

TEST_CASE("R10: toggle hold keeps its key, holds and lets go and calls its two dispatchers")
{
    const gs::bp::Asset asset = sample("toggle-hold");
    REQUIRE(asset.variables.size() == 2);
    const gs::bp::Variable* holding = variableNamed(asset, "holding");
    REQUIRE(holding != nullptr);
    CHECK(holding->type == "bool");
    CHECK(holding->defaultValue == false);
    CHECK_FALSE(holding->editable);
    CHECK_FALSE(holding->isPublic);
    REQUIRE(asset.dispatchers.size() == 2);
    CHECK(asset.dispatchers[0].name == "pressed");
    CHECK(asset.dispatchers[1].name == "released");
    CHECK(asset.dispatchers[0].params.empty());
    CHECK(nodeCountOfType(asset, "dispatcher.call") == 2);
    CHECK(nodeCountOfType(asset, "var.set") == 2);
    CHECK(nodeCountOfType(asset, "flow.while") == 1);
    CHECK(hasWire(asset, "n6", "then", "n7", "exec"));
    CHECK(hasWire(asset, "n8", "then", "n9", "exec"));
    CHECK(hasWire(asset, "n9", "then", "n11", "exec"));
    CHECK(hasWire(asset, "n11", "then", "n12", "exec"));
    CHECK(hasWire(asset, "n12", "body", "n13", "exec"));
}
