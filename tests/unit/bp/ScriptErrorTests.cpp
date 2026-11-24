#include "Fixture.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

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

nlohmann::json graphOf(std::string id, std::string kind, nlohmann::json nodes, nlohmann::json wires)
{
    return {{"id", std::move(id)},
            {"kind", std::move(kind)},
            {"name", "Graph"},
            {"nodes", std::move(nodes)},
            {"wires", std::move(wires)},
            {"comments", nlohmann::json::array()}};
}

nlohmann::json componentFile(std::string base, nlohmann::json graphs = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "component"},
            {"component", {{"name", "Child"}, {"description", ""}, {"icon", "hold"}, {"category", ""}, {"base", std::move(base)}}},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

nlohmann::json profileFile(nlohmann::json graphs)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

class TempFolder
{
public:
    TempFolder()
    {
        static int count = 0;
        m_root = std::filesystem::temp_directory_path() / ("gs_bp_r11_c24_" + std::to_string(++count));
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
        const std::filesystem::path path(m_root / std::filesystem::path(std::u8string(
            reinterpret_cast<const char8_t*>(name.data()), name.size())));
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path, std::ios::binary);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return m_root; }

private:
    std::filesystem::path m_root;
};

bool mentions(const std::vector<gs::bp::Diagnostic>& diagnostics, std::string_view part)
{
    return std::any_of(diagnostics.begin(), diagnostics.end(), [part](const gs::bp::Diagnostic& item) {
        return item.code.find(part) != std::string::npos;
    });
}

}

TEST_CASE("R11: a component whose base does not exist is a problem, not a class that extends nothing")
{
    TempFolder folder;
    folder.write("component.gsbp", componentFile("builtin:NoSuchClass").dump());
    const std::shared_ptr<const gs::bp::Context> context =
        gs::bp::readContext(folder.path(), "component.gsbp", bp_test::api(), &bp_test::labels());
    CHECK(context->baseShape.empty());
    CHECK(context->baseProblem == "NoSuchClass");

    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(componentFile("builtin:NoSuchClass").dump()), *context,
                        gs::bp::CompileOptions{.module = "component.gsbp"});
    CHECK_FALSE(result.ok);
    CHECK(result.javascript.empty());
    CHECK(mentions(result.diagnostics, "bp.unknownBase"));
    CHECK(std::any_of(result.diagnostics.begin(), result.diagnostics.end(), [](const gs::bp::Diagnostic& item) {
        return item.text.find("NoSuchClass") != std::string::npos;
    }));

    folder.write("component.gsbp", componentFile("garbage").dump());
    const std::shared_ptr<const gs::bp::Context> broken =
        gs::bp::readContext(folder.path(), "component.gsbp", bp_test::api(), &bp_test::labels());
    CHECK(broken->baseProblem == "garbage");
    CHECK(mentions(gs::bp::validate(bp_test::parse(componentFile("garbage").dump()), *broken), "bp.unknownBase"));

    folder.write("component.gsbp", componentFile("builtin:none").dump());
    const std::shared_ptr<const gs::bp::Context> plain =
        gs::bp::readContext(folder.path(), "component.gsbp", bp_test::api(), &bp_test::labels());
    CHECK(plain->baseProblem.empty());
    CHECK(plain->baseShape.empty());
}

TEST_CASE("R11: an object block without the script API is a problem instead of a default value")
{
    const nlohmann::json file = profileFile(nlohmann::json::array(
        {graphOf("g1", "event",
                 nlohmann::json::array({node("n1", "event.load"),
                                        node("n2", "object.get", {{"owner", "Hint"}, {"member", "visible"}})}),
                 nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    auto context = gs::bp::Context{};
    context.fileName = "logic.gsbp";
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), context, gs::bp::CompileOptions{.module = "logic.gsbp"});
    CHECK_FALSE(result.ok);
    CHECK(mentions(result.diagnostics, "bp.noApi"));
}

TEST_CASE("R11: a count or a start index outside its range is refused with the range in the sentence")
{
    const nlohmann::json file = profileFile(nlohmann::json::array(
        {graphOf("g1", "event",
                 nlohmann::json::array({node("n1", "event.load"),
                                        node("n2", "flow.multiGate", {{"count", 99}, {"startIndex", 20}})}),
                 nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::Asset asset = bp_test::parse(file.dump());
    const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, *bp_test::context("logic.gsbp"));
    CHECK(mentions(diagnostics, "bp.countRange"));
    CHECK(mentions(diagnostics, "bp.startIndexRange"));

    const gs::bp::Asset counting = bp_test::parse(
        profileFile(nlohmann::json::array({graphOf("g1", "event",
                                                   nlohmann::json::array(
                                                       {node("n1", "event.load"),
                                                        node("n2", "math.add", {{"count", 99}})}),
                                                   nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}))
            .dump());
    CHECK(mentions(gs::bp::validate(counting, *bp_test::context("logic.gsbp")), "bp.countRange"));

    const gs::bp::EditResult edited =
        gs::bp::editField(asset, "n2", "count", nlohmann::json(99), *bp_test::context("logic.gsbp"));
    CHECK_FALSE(edited.reason.empty());
    CHECK(edited.reason.find("2") != std::string::npos);
    CHECK(edited.reason.find("16") != std::string::npos);

    const gs::bp::EditResult index =
        gs::bp::editField(asset, "n2", "startIndex", nlohmann::json(20), *bp_test::context("logic.gsbp"));
    CHECK_FALSE(index.reason.empty());
}

TEST_CASE("R11: an interface call with nothing to call is a problem at the block, not null at run time")
{
    const nlohmann::json file = profileFile(nlohmann::json::array(
        {graphOf("g1", "event",
                 nlohmann::json::array(
                     {node("n1", "event.load"),
                      node("n2", "call.interface", {{"interface", "fire"}, {"function", "fire"}})}),
                 nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    auto context = bp_test::context("logic.gsbp");
    gs::bp::InterfaceInfo iface;
    iface.name = "fire";
    iface.file = "interfaces/fire.gsbp";
    iface.functions.push_back(gs::bp::InterfaceFunction{.name = "fire"});
    context->interfaces.push_back(iface);
    context->ownControl.clear();

    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *context, gs::bp::CompileOptions{.module = "logic.gsbp"});
    CHECK_FALSE(result.ok);
    CHECK(result.javascript.empty());
    CHECK(mentions(result.diagnostics, "bp.noInterfaceTarget"));
}