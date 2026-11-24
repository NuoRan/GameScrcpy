#include "Fixture.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::string_view kSamples[] = {"burst", "double-tap", "in-turn", "show-all-hints", "toggle-hold"};

constexpr std::string_view kComponentFile =
    "component.gsbp";

std::string componentJson(std::string_view name, std::string_view base)
{
    return std::format(
        R"({{"format":"gamescrcpy.blueprint","version":1,"kind":"component",)"
        R"("component":{{"name":"{}","description":"","icon":"pin","category":"","base":"{}"}},)"
        R"("variables":[{{"id":"v1","name":"key","type":"key","default":"F","category":"","description":"",)"
        R"("keep":false,"editable":true,"public":false,"label":"Key"}}],)"
        R"("structs":[],"enums":[],"dispatchers":[],)"
        R"("graphs":[{{"id":"g1","kind":"event","name":"Key pressed","nodes":[)"
        R"({{"id":"n1","type":"event.control","x":40,"y":60,"data":{{"event":"onPress"}},"values":{{}},"comment":""}},)"
        R"({{"id":"n2","type":"call.api","x":320,"y":60,"data":{{"member":"ui.toast"}},)"
        R"("values":{{"message":"said"}},"comment":""}}],)"
        R"("wires":[{{"from":["n1","then"],"to":["n2","exec"]}}],"comments":[]}}]}})",
        name, base);
}

class TempFolder
{
public:
    TempFolder()
        : m_root(std::filesystem::temp_directory_path()
                 / ("gs_bp_component_" + std::to_string(std::random_device{}())
                    + std::to_string(std::random_device{}())))
    {
        std::filesystem::create_directories(m_root);
    }

    ~TempFolder()
    {
        std::error_code error;
        std::filesystem::remove_all(m_root, error);
    }

    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;

    void write(std::string_view name, std::string_view text) const
    {
        const std::filesystem::path path = m_root / std::filesystem::path(std::string(name));
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return m_root; }

private:
    std::filesystem::path m_root;
};

std::string sampleFolder(std::string_view id)
{
    return (std::filesystem::path(GS_EXAMPLE_COMPONENTS_DIR) / std::string(id)).string();
}

std::string blockId(const gs::bp::Node& node)
{
    if (node.type == "event.control") {
        return "event.control:@this:" + node.data.value("event", std::string());
    }
    return node.type + ":@this:" + node.data.value("member", std::string());
}

nlohmann::json blockIdentity(const gs::bp::Node& node)
{
    nlohmann::json identity = nlohmann::json::object();
    if (node.type == "event.control") {
        identity["event"] = node.data.value("event", std::string());
    } else {
        identity["member"] = node.data.value("member", std::string());
    }
    return identity;
}

}

TEST_CASE("R10: every own block of the sample components can be picked again with the same type and data")
{
    for (const std::string_view id : kSamples) {
        const std::string folder = sampleFolder(id);
        CAPTURE(folder);
        const gs::bp::ReadResult read = gs::bp::readAsset(bp_test::readFile(std::filesystem::path(folder) / kComponentFile));
        REQUIRE(read.asset.has_value());
        const std::shared_ptr<const gs::bp::Context> context =
            gs::bp::readContext(folder, kComponentFile, bp_test::api(), &bp_test::labels());
        CHECK(context->baseShape == "Component");
        CHECK(context->baseRef.empty());
        std::size_t own = 0;
        for (const gs::bp::Graph& graph : read.asset->graphs) {
            for (const gs::bp::Node& node : graph.nodes) {
                if (node.type != "event.control" && node.type != "get.control" && node.type != "set.control"
                    && node.type != "call.control") {
                    continue;
                }
                const auto control = node.data.find("control");
                if (control != node.data.end() && control->is_string() && !control->get<std::string>().empty()) {
                    continue;
                }
                const std::string block = blockId(node);
                INFO(block);
                const std::optional<gs::bp::CatalogEntry> entry =
                    gs::bp::catalogEntry(*read.asset, graph, *context, block);
                REQUIRE(entry.has_value());
                ++own;
                CHECK(entry->node.type == node.type);
                CHECK(entry->node.data == blockIdentity(node));
                CHECK(gs::bp::specOf(*read.asset, graph, entry->node, *context).problem.empty());
            }
        }
        CHECK(own > 0);
    }
}

TEST_CASE("R10: the picker lists the blocks of the base class and of the parent component")
{
    const gs::bp::Asset asset = bp_test::parse(componentJson("Child", "builtin:Hold"));
    const gs::bp::Graph graph{.id = "g1", .kind = gs::bp::GraphKind::Event, .name = "Key pressed"};
    auto context = bp_test::context(std::string(kComponentFile));
    context->baseShape = "Hold";
    CHECK(gs::bp::catalogEntry(asset, graph, *context, "get.control:@this:holding").has_value());
    CHECK(gs::bp::catalogEntry(asset, graph, *context, "call.control:@this:holdFor").has_value());
    CHECK(gs::bp::catalogEntry(asset, graph, *context, "call.control:@this:toggleHold").has_value());
    CHECK_FALSE(gs::bp::catalogEntry(asset, graph, *context, "set.control:@this:holding").has_value());
    const std::optional<gs::bp::CatalogEntry> holding =
        gs::bp::catalogEntry(asset, graph, *context, "get.control:@this:holding");
    REQUIRE(holding.has_value());
    CHECK(holding->node.data == nlohmann::json{{"member", "holding"}});
    CHECK(holding->title.find("Child") != std::string::npos);

    auto parented = bp_test::context(std::string(kComponentFile));
    parented->baseRef = "mine/parent";
    parented->baseShape = "Hold";
    CHECK(gs::bp::catalogEntry(asset, graph, *parented, "call.control:@this:toggleHold").has_value());

    auto plain = bp_test::context(std::string(kComponentFile));
    CHECK(gs::bp::catalogEntry(asset, graph, *plain, "get.control:@this:enabled").has_value());
    CHECK(gs::bp::catalogEntry(asset, graph, *plain, "event.control:@this:onPress").has_value());
}

TEST_CASE("R10: a block that gets a member of the component says Get before the component and the member")
{
    static bp_test::KeyLabels labels = [] {
        bp_test::KeyLabels made;
        made.texts["node:get"] = "Get %1";
        made.texts["Component.heldMs"] = "Held Duration";
        made.missingIsEmpty = true;
        return made;
    }();
    const gs::bp::Asset asset = bp_test::parse(componentJson("Child", "builtin:Hold"));
    const gs::bp::Graph graph{.id = "g1", .kind = gs::bp::GraphKind::Event, .name = "Key pressed"};
    auto context = bp_test::context(std::string(kComponentFile));
    context->baseShape = "Hold";
    context->labels = &labels;
    const std::optional<gs::bp::CatalogEntry> held =
        gs::bp::catalogEntry(asset, graph, *context, "get.control:@this:heldMs");
    REQUIRE(held.has_value());
    CHECK(held->title == "Get Child · Held Duration");
    CHECK(gs::bp::specOf(asset, graph, held->node, *context).title == "Get Child · Held Duration");
}

TEST_CASE("R10: reading a component folder tells the base class and the component it is based on")
{
    TempFolder folder;
    folder.write("component.gsbp", componentJson("Child", "builtin:Hold"));
    const std::shared_ptr<const gs::bp::Context> builtin =
        gs::bp::readContext(folder.path(), kComponentFile, bp_test::api(), &bp_test::labels());
    CHECK(builtin->baseShape == "Hold");
    CHECK(builtin->baseRef.empty());
    CHECK(gs::bp::baseShapeOf(*builtin) == "Hold");

    folder.write("component.gsbp", componentJson("Child", "component:mine/parent"));
    const std::shared_ptr<const gs::bp::Context> component =
        gs::bp::readContext(folder.path(), kComponentFile, bp_test::api(), &bp_test::labels());
    CHECK(component->baseShape.empty());
    CHECK(component->baseRef == "mine/parent");
    CHECK(gs::bp::baseShapeOf(*component) == "Component");

    folder.write("component.gsbp", componentJson("Child", "builtin:MadeUp"));
    const std::shared_ptr<const gs::bp::Context> unknown =
        gs::bp::readContext(folder.path(), kComponentFile, bp_test::api(), &bp_test::labels());
    CHECK(unknown->baseShape.empty());
    CHECK(unknown->baseProblem == "MadeUp");
}
