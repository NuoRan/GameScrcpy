#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::string_view kCode = R"ts(
export default class CodeParent extends Component {
    static props = { key: prop.key("F") };
    /** Runs when a combo lands. @blueprintEvent */
    onCombo(hits: number): void {
        log.info(hits);
    }
    /** How strong the next hit is. @blueprintEvent */
    strength(hits: number): number {
        return hits * 2;
    }
    /**
     * Only the blueprint does this.
     * @blueprintEvent
     */
    extra(): void {}
    plain(): number {
        return 1;
    }
}
)ts";

nlohmann::json node(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                    nlohmann::json values = nlohmann::json::object())
{
    return {{"id", std::move(id)},
            {"type", std::move(type)},
            {"x", 0},
            {"y", 0},
            {"data", std::move(data)},
            {"values", std::move(values)},
            {"comment", ""}};
}

nlohmann::json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json graph(std::string id, std::string kind, nlohmann::json nodes, nlohmann::json wires,
                     nlohmann::json extra = nlohmann::json::object())
{
    nlohmann::json made = {{"id", std::move(id)},
                           {"kind", std::move(kind)},
                           {"name", "Graph"},
                           {"nodes", std::move(nodes)},
                           {"wires", std::move(wires)},
                           {"comments", nlohmann::json::array()}};
    for (auto& [key, value] : extra.items()) {
        made[key] = value;
    }
    return made;
}

nlohmann::json componentFile(nlohmann::json graphs)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "component"},
            {"component", {{"name", "Child"}, {"description", ""}, {"icon", "pin"}, {"category", ""},
                           {"base", "component:mine/parent"}}},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

std::shared_ptr<gs::bp::Context> componentContext()
{
    auto made = bp_test::context("component.gsbp");
    made->baseRef = "mine/parent";
    made->baseShape = "Component";
    made->codeMethods = gs::bp::codeOverrideMethods(kCode);
    return made;
}

class TempFolder
{
public:
    TempFolder()
    {
        static int count = 0;
        m_root = std::filesystem::temp_directory_path() / ("gs_bp_override_" + std::to_string(++count));
        std::filesystem::remove_all(m_root);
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

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return m_root; }

private:
    std::filesystem::path m_root;
};

}

TEST_CASE("R10: @blueprintEvent methods of a code component are read with their parameters and return types")
{
    const std::vector<gs::bp::CodeMethod> methods = gs::bp::codeOverrideMethods(kCode);
    REQUIRE(methods.size() == 3);
    CHECK(methods[0].name == "onCombo");
    CHECK(methods[0].returnType.empty());
    CHECK(methods[0].hasDefault);
    REQUIRE(methods[0].params.size() == 1);
    CHECK(methods[0].params[0].name == "hits");
    CHECK(methods[0].params[0].type == "float");
    CHECK(methods[1].name == "strength");
    CHECK(methods[1].returnType == "float");
    CHECK(methods[1].hasDefault);
    CHECK(methods[2].name == "extra");
    CHECK_FALSE(methods[2].hasDefault);
    for (const gs::bp::CodeMethod& method : methods) {
        CHECK(method.name != "plain");
        CHECK(method.name != "constructor");
    }
}

TEST_CASE("R10: reading a component folder finds the base code component on the same shelf")
{
    TempFolder folder;
    folder.write("mine/parent/component.ts", kCode);
    folder.write("mine/child/component.gsbp", componentFile(nlohmann::json::array()).dump());
    const std::shared_ptr<const gs::bp::Context> context = gs::bp::readContext(
        folder.root() / "mine" / "child", "component.gsbp", bp_test::api(), &bp_test::labels());
    REQUIRE(context != nullptr);
    CHECK(context->baseRef == "mine/parent");
    REQUIRE(context->codeMethods.size() == 3);
    CHECK(context->codeMethods.front().name == "onCombo");
    CHECK(gs::bp::findCodeMethod(*context, "strength") != nullptr);
    CHECK(gs::bp::findCodeMethod(*context, "plain") == nullptr);
}

TEST_CASE("R10: a component blueprint in the components folder finds its code base by the ref's name")
{
    TempFolder folder;
    folder.write("components/combo/component.ts", kCode);
    nlohmann::json file = componentFile(nlohmann::json::array());
    file["component"]["base"] = "component:mine/combo";
    folder.write("components/combo-bp/component.gsbp", file.dump());
    const std::shared_ptr<const gs::bp::Context> context = gs::bp::readContext(
        folder.root() / "components" / "combo-bp", "component.gsbp", bp_test::api(), &bp_test::labels());
    REQUIRE(context != nullptr);
    CHECK(context->baseRef == "mine/combo");
    REQUIRE(context->codeMethods.size() == 3);
    CHECK(context->codeMethods.front().name == "onCombo");
    CHECK(gs::bp::findCodeMethod(*context, "strength") != nullptr);
}

TEST_CASE("R10: the override event of a code method shows its parameters and the picker lists the method")
{
    const std::shared_ptr<gs::bp::Context> context = componentContext();
    const gs::bp::Asset asset = bp_test::parse(componentFile(nlohmann::json::array()).dump());
    const gs::bp::Graph page{.id = "g1", .kind = gs::bp::GraphKind::Event, .name = "Events"};
    gs::bp::Node overrideNode;
    overrideNode.id = "n1";
    overrideNode.type = "event.override";
    overrideNode.data = {{"event", "onCombo"}};
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, page, overrideNode, *context);
    CHECK(spec.event);
    CHECK(spec.problem.empty());
    REQUIRE(spec.outputs.size() == 2);
    CHECK(spec.outputs[0].id == "then");
    CHECK(spec.outputs[0].exec);
    CHECK(spec.outputs[1].id == "hits");
    CHECK(spec.outputs[1].type == "float");
    CHECK(gs::bp::catalogEntry(asset, page, *context, "event.override:onCombo").has_value());
    CHECK_FALSE(gs::bp::catalogEntry(asset, page, *context, "event.override:strength").has_value());
    CHECK(gs::bp::catalogEntry(asset, page, *context, "call.super:strength").has_value());
    CHECK_FALSE(gs::bp::catalogEntry(asset, page, *context, "call.super:extra").has_value());
}

TEST_CASE("R10: adding an override page for a method with a value gives the method's signature")
{
    const std::shared_ptr<gs::bp::Context> context = componentContext();
    const gs::bp::Asset asset = bp_test::parse(componentFile(nlohmann::json::array()).dump());
    gs::bp::Blueprint blueprint(std::make_shared<const gs::bp::Asset>(asset), context);
    const gs::bp::Outcome made = blueprint.addType("override", "strength");
    REQUIRE(made.ok());
    const gs::bp::Graph* page = gs::bp::findGraph(*made.asset, made.page);
    REQUIRE(page != nullptr);
    CHECK(page->kind == gs::bp::GraphKind::Function);
    CHECK(page->name == "strength");
    CHECK(gs::bp::codeOverrideOf(*page) == "strength");
    REQUIRE(page->inputs.size() == 1);
    CHECK(page->inputs[0].name == "hits");
    CHECK(page->inputs[0].type == "float");
    REQUIRE(page->outputs.size() == 1);
    CHECK(page->outputs[0].type == "float");
    REQUIRE(page->nodes.size() == 2);
    CHECK(page->nodes[0].type == "function.entry");
    CHECK(page->nodes[1].type == "function.return");
    CHECK_FALSE(blueprint.addType("override", "onCombo").ok());
    CHECK_FALSE(blueprint.addType("override", "plain").ok());
}

TEST_CASE("R10: overriding a method with a value compiles to a class method that calls the page")
{
    nlohmann::json nodes = nlohmann::json::array(
        {node("n1", "function.entry"), node("n2", "call.super", {{"method", "strength"}}) , node("n3", "function.return")});
    nlohmann::json wires = nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n1", "p1", "n2", "hits"),
                                                  wire("n2", "then", "n3", "exec"), wire("n2", "result", "n3", "p2")});
    nlohmann::json inputs = nlohmann::json::array();
    inputs.push_back({{"id", "p1"}, {"name", "hits"}, {"type", "float"}});
    nlohmann::json outputs = nlohmann::json::array();
    outputs.push_back({{"id", "p2"}, {"name", "result"}, {"type", "float"}});
    nlohmann::json page = {{"id", "f1"},
                           {"kind", "function"},
                           {"name", "strength"},
                           {"inputs", std::move(inputs)},
                           {"outputs", std::move(outputs)},
                           {"nodes", std::move(nodes)},
                           {"wires", std::move(wires)},
                           {"comments", nlohmann::json::array()},
                           {"override", "strength"}};
    nlohmann::json eventNodes = nlohmann::json::array({node("n4", "event.override", {{"event", "onCombo"}})});
    nlohmann::json file = componentFile(nlohmann::json::array({graph("g1", "event", eventNodes, nlohmann::json::array()),
                                                               page}));
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *componentContext(), {.module = "component.gsbp"});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    const std::string& code = result.javascript;
    CHECK(code.find("onCombo(hits) {") != std::string::npos);
    CHECK(code.find(", \"\", [hits]);") != std::string::npos);
    CHECK(code.find("strength(hits) {") != std::string::npos);
    CHECK(code.find("return __step(__bp.path(__f), \"n2\", \"exec\", undefined);") != std::string::npos);
    CHECK(code.find("__f.self.__bpSuper.strength(hits)") != std::string::npos);
    CHECK(code.find("return __o[\"p2\"];") != std::string::npos);
    CHECK(code.find("strength: (...__a) => super.strength(...__a),") != std::string::npos);
}

TEST_CASE("R10: a function page named after a code method becomes its override")
{
    nlohmann::json outputs = nlohmann::json::array();
    outputs.push_back({{"id", "p9"}, {"name", "result"}, {"type", "float"}});
    nlohmann::json page = {{"id", "f1"},
                           {"kind", "function"},
                           {"name", "strength"},
                           {"inputs", nlohmann::json::array()},
                           {"outputs", std::move(outputs)},
                           {"nodes", nlohmann::json::array({node("n1", "function.entry"),
                                                            node("n2", "function.return", nlohmann::json::object(),
                                                                 {{"p9", 5}})})},
                           {"wires", nlohmann::json::array({wire("n1", "then", "n2", "exec")})},
                           {"comments", nlohmann::json::array()}};
    const nlohmann::json file = componentFile(nlohmann::json::array({page}));
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *componentContext(), {.module = "component.gsbp"});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    const std::string& code = result.javascript;
    CHECK(code.find("function __bpFf1(__f, hits) {") != std::string::npos);
    CHECK(code.find("strength(hits) {") != std::string::npos);
    CHECK(code.find("return __o[\"p9\"];") != std::string::npos);
    CHECK(code.find("strength: (...__a) => super.strength(...__a),") != std::string::npos);
}

TEST_CASE("R10: the sidebar and the picker offer the override page of a method that returns a value")
{
    const std::shared_ptr<gs::bp::Context> context = componentContext();
    const nlohmann::json graphs = nlohmann::json::array(
        {graph("g1", "event", nlohmann::json::array({node("n1", "event.ready")}), nlohmann::json::array())});
    const std::shared_ptr<const gs::bp::Asset> asset =
        std::make_shared<const gs::bp::Asset>(bp_test::parse(componentFile(graphs).dump()));
    const gs::bp::Blueprint blueprint(asset, context);

    const nlohmann::ordered_json bar = blueprint.sidebar("g1");
    const nlohmann::ordered_json* functions = nullptr;
    for (const nlohmann::ordered_json& section : bar) {
        if (section.value("key", std::string()) == "functions") {
            functions = &section;
        }
    }
    REQUIRE(functions != nullptr);
    bool listed = false;
    for (const nlohmann::ordered_json& item : (*functions)["items"]) {
        if (item.value("key", std::string()) != "override:strength") {
            continue;
        }
        listed = true;
        CHECK(item.value("title", std::string()) == "strength");
        CHECK(item.value("place", std::string()) == "override:strength");
        CHECK(item.value("kind", std::string()) == "function");
    }
    CHECK(listed);

    const gs::bp::Graph* page = gs::bp::findGraph(*asset, "g1");
    REQUIRE(page != nullptr);
    const auto entry = gs::bp::catalogEntry(*asset, *page, *context, "override:strength");
    REQUIRE(entry.has_value());
    CHECK(entry->title.find("strength") != std::string::npos);
    CHECK_FALSE(gs::bp::catalogEntry(*asset, *page, *context, "override:onCombo").has_value());

    const gs::bp::Outcome made = blueprint.add("g1", "override:strength", 0, 0, "", "");
    REQUIRE(made.ok());
    CHECK(made.page == made.key);
    const gs::bp::Blueprint after(made.asset, context);
    bool replaced = false;
    bool stillListed = false;
    for (const nlohmann::ordered_json& section : after.sidebar("g1")) {
        if (section.value("key", std::string()) != "functions") {
            continue;
        }
        for (const nlohmann::ordered_json& item : section["items"]) {
            replaced = replaced || item.value("key", std::string()) == made.key;
            stillListed = stillListed || item.value("key", std::string()) == "override:strength";
        }
    }
    CHECK(replaced);
    CHECK_FALSE(stillListed);
    const gs::bp::Graph* strength = gs::bp::findGraph(*made.asset, made.page);
    REQUIRE(strength != nullptr);
    CHECK(strength->name == "strength");
    CHECK(gs::bp::codeOverrideOf(*strength) == "strength");
}

TEST_CASE("R10: Call Parent is refused outside an override and on a method without a default")
{
    const std::shared_ptr<gs::bp::Context> context = componentContext();
    nlohmann::json outside = componentFile(nlohmann::json::array(
        {graph("g1", "event", nlohmann::json::array({node("n1", "event.load"), node("n2", "call.super", {{"method", "strength"}})}),
               nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    std::vector<gs::bp::Diagnostic> problems =
        gs::bp::validate(bp_test::parse(outside.dump()), *context);
    const bool refused = std::ranges::any_of(problems, [](const gs::bp::Diagnostic& each) {
        return each.code == "bp.superOutsideOverride" && each.severity == gs::bp::Severity::Error;
    });
    CHECK(refused);

    nlohmann::json noDefault = componentFile(nlohmann::json::array(
        {graph("g1", "event", nlohmann::json::array({node("n1", "event.override", {{"event", "extra"}}),
                                                     node("n2", "call.super", {{"method", "extra"}})}),
               nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    problems = gs::bp::validate(bp_test::parse(noDefault.dump()), *context);
    const bool noParent = std::ranges::any_of(problems, [](const gs::bp::Diagnostic& each) {
        return each.code == "bp.superNoDefault" && each.severity == gs::bp::Severity::Error;
    });
    CHECK(noParent);
}
