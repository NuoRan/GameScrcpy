#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

const char* kLibrary = "export enum Mode { Easy, Hard }\n"
                       "export enum Weapon { Rifle = \"rifle\", Bow = \"bow\" }\n"
                       "export interface Loot { name: string; count: number; rare?: boolean }\n"
                       "export type Spot = { x: number; y: number };\n"
                       "export function pick(mode: Mode, loot: Loot): Spot { return { x: 0, y: 0 }; }\n";

class CodeFixture
{
public:
    explicit CodeFixture(std::string_view library = kLibrary)
    {
        m_folder = std::filesystem::temp_directory_path() / "gs-bp-r10-code-types";
        std::error_code failure;
        std::filesystem::remove_all(m_folder, failure);
        writeFile(m_folder / "library.ts", library);
        m_context = gs::bp::readContext(m_folder, "logic.gsbp", bp_test::api(), &bp_test::labels());
        m_context->labels = &emptyLabels();
    }

    ~CodeFixture()
    {
        std::error_code failure;
        std::filesystem::remove_all(m_folder, failure);
    }

    CodeFixture(const CodeFixture&) = delete;
    CodeFixture& operator=(const CodeFixture&) = delete;

    [[nodiscard]] const gs::bp::Context& context() const noexcept { return *m_context; }
    [[nodiscard]] std::shared_ptr<gs::bp::Context> shared() const { return m_context; }

    static const bp_test::KeyLabels& emptyLabels()
    {
        static const bp_test::KeyLabels labels = [] {
            bp_test::KeyLabels made;
            made.missingIsEmpty = true;
            made.texts["reason:notFound"] = "Not Found";
            made.texts["reason:noField"] = "There is no field “%1”";
            made.texts["reason:paramOption"] = "“%1” is not an option of “%2”";
            return made;
        }();
        return labels;
    }

private:
    std::filesystem::path m_folder;
    std::shared_ptr<gs::bp::Context> m_context;
};

gs::bp::Asset assetOf(std::vector<nlohmann::json> nodes = {}, std::vector<gs::bp::Wire> wires = {})
{
    gs::bp::Asset asset = bp_test::parse(R"json({
        "format": "gamescrcpy.blueprint",
        "version": 1,
        "kind": "profile",
        "variables": [
            { "id": "v1", "name": "loot", "type": "struct:code:Loot" },
            { "id": "v2", "name": "mode", "type": "enum:code:Mode" }
        ],
        "structs": [],
        "enums": [],
        "dispatchers": [],
        "graphs": [ { "id": "g1", "kind": "event", "name": "Events", "nodes": [], "wires": [], "comments": [] } ]
    })json");
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    for (nlohmann::json& entry : nodes) {
        gs::bp::Node node;
        node.id = entry.value("id", std::string());
        node.type = entry.value("type", std::string());
        node.data = entry.value("data", nlohmann::json::object());
        node.values = entry.value("values", nlohmann::json::object());
        graph->nodes.push_back(std::move(node));
    }
    graph->wires = std::move(wires);
    return asset;
}

nlohmann::json nodeOf(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                      nlohmann::json values = nlohmann::json::object())
{
    return {{"id", std::move(id)}, {"type", std::move(type)}, {"data", std::move(data)}, {"values", std::move(values)}};
}

gs::bp::Wire wireOf(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    gs::bp::Wire wire;
    wire.from = gs::bp::PinRef{.node = std::move(from), .pin = std::move(fromPin)};
    wire.to = gs::bp::PinRef{.node = std::move(to), .pin = std::move(toPin)};
    return wire;
}

std::string problemsOf(const gs::bp::CompileResult& result)
{
    std::string text;
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == gs::bp::Severity::Error) {
            text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + "/" + diagnostic.pin + "; ";
        }
    }
    return text;
}

const gs::bp::PinSpec* pinOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    for (const gs::bp::PinSpec& pin : pins) {
        if (pin.id == std::string(id)) {
            return &pin;
        }
    }
    return nullptr;
}

std::string typeOfPin(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin == nullptr ? std::string() : pin->type;
}

bool hasEntry(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    return std::ranges::any_of(entries, [id](const gs::bp::CatalogEntry& entry) { return entry.id == std::string(id); });
}

const nlohmann::json* detailFieldOf(const nlohmann::json& details, const std::string& name)
{
    if (!details.is_object() || !details.contains("groups")) {
        return nullptr;
    }
    for (const nlohmann::json& group : details["groups"]) {
        if (!group.is_object() || !group.contains("fields")) {
            continue;
        }
        for (const nlohmann::json& field : group["fields"]) {
            if (field.is_object() && field.value("name", std::string()) == name) {
                return &field;
            }
        }
    }
    return nullptr;
}

bool hasChoice(const nlohmann::json& field, const std::string& value)
{
    if (!field.is_object() || !field.contains("choices")) {
        return false;
    }
    for (const nlohmann::json& choice : field["choices"]) {
        if (choice.value("value", std::string()) == value) {
            return true;
        }
    }
    return false;
}

const gs::bp::External* externalOf(const gs::bp::Context& context, std::string_view name)
{
    for (const gs::bp::External& item : context.external) {
        if (item.file == std::string(gs::bp::kCodeLibrary) && item.name == std::string(name)) {
            return &item;
        }
    }
    return nullptr;
}

}

TEST_CASE("R10: library.ts enums keep the values TypeScript gives them")
{
    CodeFixture fixture;
    REQUIRE(fixture.context().codeEnums.size() == 2);
    const gs::bp::EnumDef& mode = fixture.context().codeEnums[0];
    CHECK(mode.id == "code:Mode");
    CHECK(mode.name == "Mode");
    CHECK(mode.options == std::vector<std::string>{"Easy", "Hard"});
    CHECK(mode.extra["values"] == nlohmann::json::array({0, 1}));
    const gs::bp::EnumDef& weapon = fixture.context().codeEnums[1];
    CHECK(weapon.id == "code:Weapon");
    CHECK(weapon.options == std::vector<std::string>{"Rifle", "Bow"});
    CHECK(weapon.extra["values"] == nlohmann::json::array({"rifle", "bow"}));
}

TEST_CASE("R10: library.ts data shapes become structures with blueprints types")
{
    CodeFixture fixture;
    REQUIRE(fixture.context().codeStructs.size() == 2);
    const gs::bp::StructDef& loot = fixture.context().codeStructs[0];
    CHECK(loot.id == "code:Loot");
    CHECK(loot.name == "Loot");
    REQUIRE(loot.fields.size() == 3);
    CHECK(loot.fields[0].name == "name");
    CHECK(loot.fields[0].type == "text");
    CHECK(loot.fields[1].name == "count");
    CHECK(loot.fields[1].type == "float");
    CHECK(loot.fields[2].name == "rare");
    CHECK(loot.fields[2].type == "bool");
    const gs::bp::StructDef& spot = fixture.context().codeStructs[1];
    CHECK(spot.id == "code:Spot");
    REQUIRE(spot.fields.size() == 2);
    CHECK(spot.fields[0].type == "float");
}

TEST_CASE("R10: an enum with values continues from the number before it")
{
    CodeFixture fixture("export enum Rank { Low = 5, High, Zero = 0, One }\n");
    REQUIRE(fixture.context().codeEnums.size() == 1);
    CHECK(fixture.context().codeEnums[0].extra["values"] == nlohmann::json::array({5, 6, 0, 1}));
}

TEST_CASE("R10: shapes with methods, generics, unions or unknown fields are left out")
{
    CodeFixture fixture("export interface WithMethod { go(): void; }\n"
                        "export interface Generic<T> { value: T }\n"
                        "export interface Sub extends Loot { extra: number }\n"
                        "export interface UnionField { a: number | null }\n"
                        "export type Mixed = { a: number } | { b: string };\n"
                        "export type Callback = () => void;\n"
                        "export const notAType = 1;\n"
                        "export function noTypes(value) { return value; }\n");
    CHECK(fixture.context().codeStructs.empty());
    CHECK(fixture.context().codeEnums.empty());
    const gs::bp::External* plain = externalOf(fixture.context(), "noTypes");
    REQUIRE(plain != nullptr);
    CHECK(plain->signature.inputs.front().type == "any");
    CHECK(plain->signature.outputs.front().type == "any");
}

TEST_CASE("R10: a code type in a library function's parameters and result types its pins")
{
    CodeFixture fixture;
    const gs::bp::External* pick = externalOf(fixture.context(), "pick");
    REQUIRE(pick != nullptr);
    REQUIRE(pick->signature.inputs.size() == 2);
    CHECK(pick->signature.inputs[0].type == "enum:code:Mode");
    CHECK(pick->signature.inputs[1].type == "struct:code:Loot");
    REQUIRE(pick->signature.outputs.size() == 1);
    CHECK(pick->signature.outputs.front().type == "struct:code:Spot");
}

TEST_CASE("R10: make and break use the fields of a code structure")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset =
        assetOf({nodeOf("n1", "struct.make", {{"struct", "code:Loot"}}),
                 nodeOf("n2", "struct.break", {{"struct", "code:Loot"}})});
    const gs::bp::Graph& graph = asset.graphs.front();
    const gs::bp::NodeSpec make = gs::bp::specOf(asset, graph, graph.nodes[0], fixture.context());
    CHECK(make.title == "Make Loot");
    CHECK(typeOfPin(make.inputs, "name") == "text");
    CHECK(typeOfPin(make.inputs, "count") == "float");
    CHECK(typeOfPin(make.inputs, "rare") == "bool");
    CHECK(typeOfPin(make.outputs, "value") == "struct:code:Loot");
    const gs::bp::NodeSpec split = gs::bp::specOf(asset, graph, graph.nodes[1], fixture.context());
    CHECK(split.title == "Break Loot");
    CHECK(typeOfPin(split.inputs, "value") == "struct:code:Loot");
    CHECK(typeOfPin(split.outputs, "name") == "text");
    CHECK(typeOfPin(split.outputs, "count") == "float");
    CHECK(typeOfPin(split.outputs, "rare") == "bool");
}

TEST_CASE("R10: an enum block offers its options and the switch offers one exit for each")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset = assetOf({nodeOf("n1", "enum.value", {{"enum", "code:Mode"}, {"option", "Hard"}}),
                                         nodeOf("n2", "flow.switch", {{"on", "enum:code:Mode"}})});
    const gs::bp::Graph& graph = asset.graphs.front();
    const gs::bp::NodeSpec literal = gs::bp::specOf(asset, graph, graph.nodes[0], fixture.context());
    CHECK(literal.title == "Mode");
    CHECK(literal.subtitle == "Hard");
    CHECK(typeOfPin(literal.outputs, "value") == "enum:code:Mode");
    const gs::bp::NodeSpec branch = gs::bp::specOf(asset, graph, graph.nodes[1], fixture.context());
    REQUIRE(branch.outputs.size() == 3);
    CHECK(branch.outputs[0].id == "c0");
    CHECK(branch.outputs[0].label == "Easy");
    CHECK(branch.outputs[1].id == "c1");
    CHECK(branch.outputs[1].label == "Hard");
    CHECK(branch.outputs[2].id == "default");
}

TEST_CASE("R10: a variable of a code type has a default, and the picker lists make, break and switch")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset = assetOf();
    const gs::bp::Graph& graph = asset.graphs.front();
    CHECK(gs::bp::defaultValue(asset, "enum:code:Mode", &fixture.context()) == "Easy");
    CHECK(gs::bp::defaultValue(asset, "struct:code:Loot", &fixture.context())
          == nlohmann::json{{"name", ""}, {"count", 0.0}, {"rare", false}});
    const std::vector<gs::bp::CatalogEntry> entries =
        gs::bp::catalog(asset, graph, fixture.context(), "", "", "");
    CHECK(hasEntry(entries, "struct.make:code:Loot"));
    CHECK(hasEntry(entries, "struct.break:code:Loot"));
    CHECK(hasEntry(entries, "enum.value:code:Mode"));
    CHECK(hasEntry(entries, "flow.switch:code:Mode"));
    CHECK(hasEntry(entries, "compare.select:enum:code:Mode"));
    CHECK(hasEntry(entries, "struct.setMembers:code:Loot"));
}

TEST_CASE("R10: a value of a code structure made by Make connects to Break")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset =
        assetOf({nodeOf("n1", "struct.make", {{"struct", "code:Loot"}}),
                 nodeOf("n2", "struct.break", {{"struct", "code:Loot"}})});
    const gs::bp::Graph& graph = asset.graphs.front();
    const gs::bp::Connection checked =
        gs::bp::checkConnection(asset, graph, fixture.context(), {"n1", "value"}, {"n2", "value"});
    CHECK(checked.join != gs::bp::Join::Refused);
    CHECK(checked.fromType == "struct:code:Loot");
    CHECK(checked.toType == "struct:code:Loot");

    const gs::bp::Blueprint bp(std::make_shared<const gs::bp::Asset>(asset), fixture.shared());
    CHECK(bp.check("n1", "value", "n2", "value").empty());
    const gs::bp::Outcome joined = bp.connect("n1", "value", "n2", "value");
    REQUIRE(joined.ok());
    const gs::bp::Graph* after = gs::bp::findGraph(*joined.asset, "g1");
    REQUIRE(after != nullptr);
    REQUIRE(after->wires.size() == 1);
    CHECK(after->wires.front().from.node == "n1");
    CHECK(after->wires.front().to.node == "n2");
}

TEST_CASE("R10: the picker lists Break right after Make for a code structure")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset = assetOf({nodeOf("n1", "struct.make", {{"struct", "code:Loot"}})});
    const gs::bp::Graph& graph = asset.graphs.front();
    const std::vector<gs::bp::CatalogEntry> whole =
        gs::bp::catalog(asset, graph, fixture.context(), "", "", "");
    const auto find = [&whole](std::string_view id) -> const gs::bp::CatalogEntry* {
        for (const gs::bp::CatalogEntry& entry : whole) {
            if (entry.id == id) {
                return &entry;
            }
        }
        return nullptr;
    };
    const gs::bp::CatalogEntry* made = find("struct.make:code:Loot");
    const gs::bp::CatalogEntry* split = find("struct.break:code:Loot");
    REQUIRE(made != nullptr);
    REQUIRE(split != nullptr);
    CHECK(split == made + 1);
    CHECK(split->title == "Break Loot");
    CHECK(split->group == "types");

    const std::vector<gs::bp::CatalogEntry> fromValue =
        gs::bp::catalog(asset, graph, fixture.context(), "n1", "value", "");
    CHECK(hasEntry(fromValue, "struct.break:code:Loot"));
    const std::vector<gs::bp::CatalogEntry> searched =
        gs::bp::catalog(asset, graph, fixture.context(), "", "", "break split struct code");
    CHECK(hasEntry(searched, "struct.break:code:Loot"));
}

TEST_CASE("R10: the type editor shows a code type read-only with its fields and options")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset = assetOf();
    const gs::bp::Blueprint bp(std::make_shared<const gs::bp::Asset>(asset), fixture.shared());
    const nlohmann::json loot = bp.typeInfo("code:Loot");
    CHECK(loot["kind"] == "struct");
    CHECK(loot["readOnly"] == true);
    REQUIRE(loot["fields"].size() == 3);
    CHECK(loot["fields"][0]["name"] == "name");
    const nlohmann::json mode = bp.typeInfo("code:Mode");
    CHECK(mode["kind"] == "enum");
    CHECK(mode["readOnly"] == true);
    CHECK(mode["options"] == nlohmann::json::array({"Easy", "Hard"}));
    const nlohmann::json own = bp.typeInfo("Loot");
    CHECK(own["readOnly"] == true);
    const gs::bp::Outcome renamed = bp.editType("code:Loot", "name", "Other");
    CHECK_FALSE(renamed.ok());
    CHECK(renamed.asset == nullptr);
    const gs::bp::Outcome removed = bp.editType("code:Mode", "delete");
    CHECK_FALSE(removed.ok());
    CHECK(removed.asset == nullptr);
    CHECK(bp.typeInfo("code:Loot")["name"] == "Loot");
}

TEST_CASE("R10: the details panel lets an enum block pick one of its options")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset = assetOf({nodeOf("n1", "enum.value", {{"enum", "code:Mode"}, {"option", "Easy"}})});
    const gs::bp::Blueprint bp(std::make_shared<const gs::bp::Asset>(asset), fixture.shared());
    const nlohmann::json details = bp.details("g1", "n1");
    const nlohmann::json* option = detailFieldOf(details, "option");
    REQUIRE(option != nullptr);
    CHECK((*option)["value"] == "Easy");
    CHECK(hasChoice(*option, "Easy"));
    CHECK(hasChoice(*option, "Hard"));
    const gs::bp::Outcome changed = bp.editDetail("g1", "n1", "option", "Hard");
    REQUIRE(changed.ok());
    REQUIRE(changed.asset != nullptr);
    CHECK(gs::bp::findNode(*changed.asset, "n1")->data["option"] == "Hard");
    const gs::bp::Outcome refused = bp.editDetail("g1", "n1", "option", "Round");
    CHECK_FALSE(refused.ok());
}

TEST_CASE("R10: a code enum compiles to the value TypeScript gives it")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset =
        assetOf({nodeOf("n0", "event.load"),
                 nodeOf("n1", "enum.value", {{"enum", "code:Mode"}, {"option", "Hard"}}),
                 nodeOf("n2", "flow.switch", {{"on", "enum:code:Mode"}}),
                 nodeOf("n3", "enum.value", {{"enum", "code:Weapon"}, {"option", "Bow"}}),
                 nodeOf("n4", "convert", {{"from", "enum:code:Mode"}, {"to", "int"}}),
                 nodeOf("n5", "convert", {{"from", "enum:code:Weapon"}, {"to", "text"}})},
                {wireOf("n0", "then", "n2", "exec"), wireOf("n1", "value", "n2", "value"),
                 wireOf("n1", "value", "n4", "value"), wireOf("n3", "value", "n5", "value")});
    const gs::bp::CompileResult result =
        gs::bp::compile(asset, fixture.context(), gs::bp::CompileOptions{.module = "logic.gsbp"});
    const std::string problems = problemsOf(result);
    CAPTURE(problems);
    REQUIRE(result.ok);
    CHECK(result.javascript.find("return { value: 1 };") != std::string::npos);
    CHECK(result.javascript.find("return { value: \"bow\" };") != std::string::npos);
    CHECK(result.javascript.find("if (__v === 0)") != std::string::npos);
    CHECK(result.javascript.find("if (__v === 1)") != std::string::npos);
    CHECK(result.javascript.find("\"enum:code:Mode\", \"int\"") != std::string::npos);
    CHECK(result.javascript.find("[[\"Easy\", 0], [\"Hard\", 1], ]") != std::string::npos);
    CHECK(result.javascript.find("\"enum:code:Weapon\", \"text\"") != std::string::npos);
    CHECK(result.javascript.find("[[\"Rifle\", \"rifle\"], [\"Bow\", \"bow\"], ]") != std::string::npos);
}

TEST_CASE("R10: a structure of a code type compiles to a plain object")
{
    const CodeFixture fixture;
    const gs::bp::Asset asset =
        assetOf({nodeOf("n1", "struct.make", {{"struct", "code:Loot"}},
                        {{"name", "sword"}, {"count", 3}, {"rare", true}}),
                 nodeOf("n2", "struct.break", {{"struct", "code:Loot"}})},
                {wireOf("n1", "value", "n2", "value")});
    const gs::bp::CompileResult result =
        gs::bp::compile(asset, fixture.context(), gs::bp::CompileOptions{.module = "logic.gsbp"});
    const std::string problems = problemsOf(result);
    CAPTURE(problems);
    REQUIRE(result.ok);
    CHECK(result.javascript.find("{ \"name\": \"sword\", \"count\": 3, \"rare\": true, }") != std::string::npos);
    CHECK(result.javascript.find("__s[\"count\"] === undefined ? 0 : __s[\"count\"]") != std::string::npos);
    CHECK(result.javascript.find("__s[\"rare\"] === undefined ? false : __s[\"rare\"]") != std::string::npos);
}
