#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

nlohmann::json bpNode(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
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

gs::bp::Context labelledContext()
{
    static bp_test::KeyLabels labels = [] {
        bp_test::KeyLabels made;
        made.texts["node:objectMake"] = "Make %1";
        made.texts["node:objectBreak"] = "Break %1";
        made.texts["node:makeJson"] = "Make JSON";
        made.texts["node:setMembers"] = "Set Members in %1";
        made.texts["detail:apiType"] = "Type";
        made.texts["detail:chooseType"] = "Choose a Type";
        made.texts["pin:value"] = "Value";
        made.texts["pin:result"] = "Result";
        made.missingIsEmpty = true;
        return made;
    }();
    gs::bp::Context context = *bp_test::context();
    context.labels = &labels;
    return context;
}

const char* kAsset = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [],
  "structs": [ { "id": "t1", "name": "Target", "fields": [
    { "id": "p1", "name": "spot", "type": "point" },
    { "id": "p2", "name": "speed", "type": "float", "default": 1.5 },
    { "id": "p3", "name": "label", "type": "text" } ] } ],
  "enums": [],
  "dispatchers": [],
  "graphs": [ { "id": "g1", "kind": "event", "name": "Events", "nodes": [], "wires": [], "comments": [] } ]
})json";

gs::bp::Asset assetOf()
{
    return bp_test::parse(kAsset);
}

gs::bp::Asset assetWith(std::vector<nlohmann::json> nodes)
{
    gs::bp::Asset asset = assetOf();
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    for (nlohmann::json& entry : nodes) {
        gs::bp::Node node;
        node.id = entry.value("id", std::string());
        node.type = entry.value("type", std::string());
        node.data = entry.value("data", nlohmann::json::object());
        node.values = entry.value("values", nlohmann::json::object());
        graph->nodes.push_back(std::move(node));
    }
    return asset;
}

gs::bp::NodeSpec specOf(const gs::bp::Context& context, std::string_view type, nlohmann::json data,
                        nlohmann::json values = nlohmann::json::object())
{
    gs::bp::Asset asset = assetWith({bpNode("n1", std::string(type), std::move(data), std::move(values))});
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

const gs::bp::PinSpec* pinOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    for (const gs::bp::PinSpec& pin : pins) {
        if (pin.id == id) {
            return &pin;
        }
    }
    return nullptr;
}

std::string joinIds(const std::vector<gs::bp::PinSpec>& pins)
{
    std::string text;
    for (const gs::bp::PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin.id;
    }
    return text;
}

std::string typeOf(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin == nullptr ? std::string() : pin->type;
}

bool optionalPin(const std::vector<gs::bp::PinSpec>& pins, std::string_view id)
{
    const gs::bp::PinSpec* pin = pinOf(pins, id);
    return pin != nullptr && pin->optional;
}

bool hasEntry(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    return std::any_of(entries.begin(), entries.end(), [id](const gs::bp::CatalogEntry& entry) {
        return entry.id == id;
    });
}

nlohmann::json nodeList(std::vector<nlohmann::json> nodes)
{
    nlohmann::json list = nlohmann::json::array();
    for (nlohmann::json& item : nodes) {
        list.push_back(std::move(item));
    }
    return list;
}

nlohmann::json eventGraph(nlohmann::json nodes, nlohmann::json wires)
{
    return {{"id", "g1"},
            {"kind", "event"},
            {"name", "Events"},
            {"nodes", std::move(nodes)},
            {"wires", std::move(wires)},
            {"comments", nlohmann::json::array()}};
}

nlohmann::json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json fileOf(nlohmann::json graph, nlohmann::json structs = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", std::move(structs)},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({std::move(graph)})}};
}

gs::bp::CompileResult compileOf(const nlohmann::json& file)
{
    return gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context("logic.gsbp"),
                           gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
}

}

TEST_CASE("R10: Make FindOptions has one pin per property, all optional")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec = specOf(context, "make.object", {{"type", "FindOptions"}});
    CHECK(spec.pure);
    CHECK(spec.known);
    CHECK(spec.title == "Make FindOptions");
    CHECK(joinIds(spec.inputs) == "region,threshold,match,max,timeoutMs");
    CHECK(joinIds(spec.outputs) == "value");
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs.front().type == "object:FindOptions");
    for (const gs::bp::PinSpec& pin : spec.inputs) {
        CHECK(pin.optional);
    }
    CHECK(spec.problem.empty());
}

TEST_CASE("R10: the pins of Make FindOptions take their types from the API")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec = specOf(context, "make.object", {{"type", "FindOptions"}});
    const gs::bp::PinSpec* region = pinOf(spec.inputs, "region");
    REQUIRE(region != nullptr);
    CHECK(region->type == "region");
    CHECK(region->label == "region");
    const gs::bp::PinSpec* threshold = pinOf(spec.inputs, "threshold");
    REQUIRE(threshold != nullptr);
    CHECK(threshold->type == "float");
    const gs::bp::PinSpec* match = pinOf(spec.inputs, "match");
    REQUIRE(match != nullptr);
    CHECK(match->type == "text");
    CHECK(match->editor == "choice");
    REQUIRE(match->choices.size() == 2);
    CHECK(match->choices.front().value == "color");
    CHECK(match->choices.back().value == "grey");
    const gs::bp::PinSpec* timeout = pinOf(spec.inputs, "timeoutMs");
    REQUIRE(timeout != nullptr);
    CHECK(timeout->type == "duration");
}

TEST_CASE("R10: Break FindOptions takes the object and gives one output per property")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec = specOf(context, "break.object", {{"type", "FindOptions"}});
    CHECK(spec.pure);
    CHECK(spec.title == "Break FindOptions");
    CHECK(joinIds(spec.inputs) == "value");
    REQUIRE(spec.inputs.size() == 1);
    CHECK(spec.inputs.front().type == "object:FindOptions");
    CHECK(joinIds(spec.outputs) == "region,threshold,match,max,timeoutMs");
    CHECK(typeOf(spec.outputs, "region") == "region");
    CHECK(typeOf(spec.outputs, "timeoutMs") == "duration");
}

TEST_CASE("R10: Make and Break read the type name and the pin names from the labels")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["node:objectMake"] = "Make %1";
    labels.texts["node:objectBreak"] = "Break %1";
    labels.texts["pin:value"] = "Value";
    labels.texts["type:FindOptions"] = "Find Options";
    labels.texts["param:FindOptions.region"] = "Area";
    labels.texts["param:threshold"] = "Similarity";
    gs::bp::Context context = *bp_test::context();
    context.labels = &labels;

    const gs::bp::NodeSpec make = specOf(context, "make.object", {{"type", "FindOptions"}});
    CHECK(make.title == "Make Find Options");
    const gs::bp::PinSpec* area = pinOf(make.inputs, "region");
    REQUIRE(area != nullptr);
    CHECK(area->label == "Area");
    const gs::bp::PinSpec* similarity = pinOf(make.inputs, "threshold");
    REQUIRE(similarity != nullptr);
    CHECK(similarity->label == "Similarity");
    const gs::bp::PinSpec* range = pinOf(make.inputs, "max");
    REQUIRE(range != nullptr);
    CHECK(range->label == "max");

    const gs::bp::NodeSpec broke = specOf(context, "break.object", {{"type", "FindOptions"}});
    CHECK(broke.title == "Break Find Options");
    REQUIRE(broke.inputs.size() == 1);
    CHECK(broke.inputs.front().label == "Find Options");
    const gs::bp::PinSpec* outArea = pinOf(broke.outputs, "region");
    REQUIRE(outArea != nullptr);
    CHECK(outArea->label == "Area");
}

TEST_CASE("R10: fields and types the user defines keep their own names")
{
    bp_test::KeyLabels labels;
    labels.missingIsEmpty = true;
    labels.texts["param:spot"] = "Spot";
    labels.texts["param:Target.spot"] = "Target Spot";
    labels.texts["type:Target"] = "Goal";
    gs::bp::Context context = *bp_test::context();
    context.labels = &labels;

    const gs::bp::NodeSpec make = specOf(context, "struct.make", {{"struct", "t1"}});
    CHECK(make.title == "Make Target");
    const gs::bp::PinSpec* spot = pinOf(make.inputs, "p1");
    REQUIRE(spot != nullptr);
    CHECK(spot->label == "spot");
    const gs::bp::PinSpec* speed = pinOf(make.inputs, "p2");
    REQUIRE(speed != nullptr);
    CHECK(speed->label == "speed");

    const gs::bp::NodeSpec broke = specOf(context, "struct.break", {{"struct", "t1"}});
    const gs::bp::PinSpec* outSpot = pinOf(broke.outputs, "p1");
    REQUIRE(outSpot != nullptr);
    CHECK(outSpot->label == "spot");
}

TEST_CASE("R10: Make WaitOptions adds the properties of the intersection")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec = specOf(context, "make.object", {{"type", "WaitOptions"}});
    CHECK(spec.title == "Make WaitOptions");
    CHECK(joinIds(spec.inputs) == "region,threshold,match,max,timeoutMs,intervalMs");
    CHECK(typeOf(spec.inputs, "intervalMs") == "duration");
}

TEST_CASE("R10: Make UiButton pins keep the shape's own properties and its literal")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec = specOf(context, "make.object", {{"type", "UiButton"}});
    CHECK(spec.title == "Make UiButton");
    CHECK(joinIds(spec.inputs) == "type,id,title,icon,style,enabled");
    const gs::bp::PinSpec* kind = pinOf(spec.inputs, "type");
    REQUIRE(kind != nullptr);
    CHECK(kind->type == "text");
    CHECK_FALSE(kind->optional);
    CHECK(kind->defaultValue.is_string());
    CHECK(kind->defaultValue.get<std::string>() == "button");
    CHECK(pinOf(spec.inputs, "id") != nullptr);
    CHECK_FALSE(optionalPin(spec.inputs, "id"));
    CHECK(optionalPin(spec.inputs, "icon"));
    const gs::bp::PinSpec* style = pinOf(spec.inputs, "style");
    REQUIRE(style != nullptr);
    CHECK(style->choices.size() == 3);
}

TEST_CASE("R10: Set Members in Target exposes picked fields as inputs")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec =
        specOf(context, "struct.setMembers", {{"struct", "t1"}, {"expose", {"p2"}}});
    CHECK(spec.pure);
    CHECK(spec.title == "Set Members in Target");
    CHECK(joinIds(spec.inputs) == "value,p2");
    CHECK(spec.inputs.front().type == "struct:t1");
    CHECK(optionalPin(spec.inputs, "p2"));
    CHECK_FALSE(optionalPin(spec.inputs, "value"));
    CHECK(joinIds(spec.outputs) == "result");
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs.front().type == "struct:t1");
    const gs::bp::NodeSpec bare = specOf(context, "struct.setMembers", {{"struct", "t1"}});
    CHECK(joinIds(bare.inputs) == "value");
}

TEST_CASE("R10: Make JSON takes any value and gives any result")
{
    const gs::bp::Context context = labelledContext();
    const gs::bp::NodeSpec spec = specOf(context, "make.json", nlohmann::json::object());
    CHECK(spec.pure);
    CHECK(spec.title == "Make JSON");
    CHECK(joinIds(spec.inputs) == "value");
    REQUIRE(spec.inputs.size() == 1);
    CHECK(spec.inputs.front().type == "any");
    CHECK(joinIds(spec.outputs) == "result");
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs.front().type == "any");
}

namespace {

const nlohmann::ordered_json* detailFieldOf(const nlohmann::ordered_json& details, std::string_view name)
{
    if (!details.contains("groups")) {
        return nullptr;
    }
    for (const nlohmann::ordered_json& group : details["groups"]) {
        if (!group.contains("fields")) {
            continue;
        }
        for (const nlohmann::ordered_json& field : group["fields"]) {
            if (field.value("name", std::string()) == name) {
                return &field;
            }
        }
    }
    return nullptr;
}

bool anyChoice(const nlohmann::ordered_json& field, std::string_view value)
{
    if (!field.contains("choices")) {
        return false;
    }
    for (const nlohmann::ordered_json& choice : field["choices"]) {
        if (choice.value("value", std::string()) == value) {
            return true;
        }
    }
    return false;
}

std::size_t countCode(const std::vector<gs::bp::Diagnostic>& diagnostics, std::string_view code)
{
    return static_cast<std::size_t>(std::count_if(diagnostics.begin(), diagnostics.end(),
                                                  [code](const gs::bp::Diagnostic& diagnostic) {
                                                      return diagnostic.code == code;
                                                  }));
}

nlohmann::json structTarget()
{
    return nlohmann::json{{"id", "t1"},
                          {"name", "Target"},
                          {"fields", nlohmann::json::array({
                                         nlohmann::json{{"id", "p1"}, {"name", "spot"}, {"type", "point"}},
                                         nlohmann::json{{"id", "p2"}, {"name", "speed"}, {"type", "float"}},
                                         nlohmann::json{{"id", "p3"}, {"name", "label"}, {"type", "text"}}})}};
}

struct Fixture {
    std::shared_ptr<gs::bp::Context> context;
    std::shared_ptr<const gs::bp::Asset> asset;
    std::unique_ptr<gs::bp::Blueprint> blueprint;

    explicit Fixture(std::vector<nlohmann::json> nodes,
                     nlohmann::json structs = nlohmann::json::array())
        : context(std::make_shared<gs::bp::Context>(labelledContext())),
          asset(std::make_shared<const gs::bp::Asset>(bp_test::parse(
              fileOf(eventGraph(nodeList(std::move(nodes)), nlohmann::json::array()),
                     std::move(structs))
                  .dump()))),
          blueprint(std::make_unique<gs::bp::Blueprint>(asset, context))
    {
        REQUIRE(gs::bp::findGraph(*asset, "g1") != nullptr);
    }

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    void adopt(const gs::bp::Outcome& outcome)
    {
        REQUIRE(outcome.asset != nullptr);
        asset = outcome.asset;
        blueprint = std::make_unique<gs::bp::Blueprint>(asset, context);
    }
};

}

TEST_CASE("R10: the picker lists Make, Break, Set Members and Make JSON under the types group")
{
    const gs::bp::Context context = labelledContext();
    gs::bp::Asset asset = assetWith({bpNode("n1", "make.object", {{"type", "FindOptions"}}),
                                     bpNode("n2", "break.object", {{"type", "FindOptions"}})});
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, context, "", "", "");
    CHECK(hasEntry(all, "make.object:FindOptions"));
    CHECK(hasEntry(all, "break.object:FindOptions"));
    CHECK(hasEntry(all, "struct.setMembers:t1"));
    CHECK(hasEntry(all, "make.json"));
    const std::vector<gs::bp::CatalogEntry> fromOutput = gs::bp::catalog(asset, *graph, context, "n1", "value", "");
    CHECK(hasEntry(fromOutput, "break.object:FindOptions"));
    const std::vector<gs::bp::CatalogEntry> fromInput = gs::bp::catalog(asset, *graph, context, "n2", "value", "");
    CHECK(hasEntry(fromInput, "make.object:FindOptions"));
    CHECK_FALSE(hasEntry(fromInput, "break.object:FindOptions"));
}

TEST_CASE("R10: the details of Make choose the type and keep the pins of the new one")
{
    Fixture fixture({bpNode("n1", "make.object", {{"type", "FindOptions"}})});
    const nlohmann::ordered_json details = fixture.blueprint->details("g1", "n1");
    const nlohmann::ordered_json* type = detailFieldOf(details, "apiType");
    REQUIRE(type != nullptr);
    CHECK((*type)["kind"] == "choice");
    CHECK((*type)["value"] == "FindOptions");
    CHECK(anyChoice(*type, "WaitOptions"));
    CHECK(anyChoice(*type, "UiButton"));
    CHECK(detailFieldOf(details, "threshold") != nullptr);
    CHECK(detailFieldOf(details, "timeoutMs") != nullptr);
    CHECK(detailFieldOf(details, "intervalMs") == nullptr);
    const gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n1", "apiType", "WaitOptions");
    CHECK(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    const gs::bp::Node* edited = gs::bp::findNode(*outcome.asset, "n1");
    REQUIRE(edited != nullptr);
    CHECK(edited->data.value("type", std::string()) == "WaitOptions");
    fixture.adopt(outcome);
    CHECK(detailFieldOf(fixture.blueprint->details("g1", "n1"), "intervalMs") != nullptr);
    CHECK(!fixture.blueprint->editDetail("g1", "n1", "apiType", "NoSuchShape").ok());
}

TEST_CASE("R10: Set Members toggles each field and keeps the rest of the structure")
{
    Fixture fixture({bpNode("n3", "struct.setMembers", {{"struct", "t1"}, {"expose", {"p2"}}})},
                    nlohmann::json::array({structTarget()}));
    const nlohmann::ordered_json details = fixture.blueprint->details("g1", "n3");
    const nlohmann::ordered_json* type = detailFieldOf(details, "setStruct");
    REQUIRE(type != nullptr);
    CHECK((*type)["kind"] == "readonly");
    CHECK((*type)["value"] == "Target");
    const nlohmann::ordered_json* speed = detailFieldOf(details, "expose.p2");
    REQUIRE(speed != nullptr);
    CHECK((*speed)["kind"] == "toggle");
    CHECK((*speed)["value"] == true);
    const nlohmann::ordered_json* spot = detailFieldOf(details, "expose.p1");
    REQUIRE(spot != nullptr);
    CHECK((*spot)["value"] == false);
    CHECK(detailFieldOf(details, "p2") != nullptr);
    CHECK(detailFieldOf(details, "p1") == nullptr);
    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n3", "expose.p1", true);
    CHECK(outcome.ok());
    REQUIRE(outcome.asset != nullptr);
    const gs::bp::Node* edited = gs::bp::findNode(*outcome.asset, "n3");
    REQUIRE(edited != nullptr);
    REQUIRE(edited->data.contains("expose"));
    CHECK(edited->data["expose"] == nlohmann::json::array({"p1", "p2"}));
    CHECK(detailFieldOf(fixture.blueprint->details("g1", "n3"), "p1") == nullptr);
    fixture.adopt(outcome);
    CHECK(detailFieldOf(fixture.blueprint->details("g1", "n3"), "p1") != nullptr);
    CHECK(!fixture.blueprint->editDetail("g1", "n3", "expose.p9", true).ok());
    outcome = fixture.blueprint->editDetail("g1", "n3", "expose.p1", false);
    CHECK(outcome.ok());
    const gs::bp::Node* again = gs::bp::findNode(*outcome.asset, "n3");
    REQUIRE(again != nullptr);
    CHECK(again->data["expose"] == nlohmann::json::array({"p2"}));
}

TEST_CASE("R10: a Make with no type or an unknown one is a problem")
{
    const gs::bp::Context context = labelledContext();
    gs::bp::Asset asset = assetWith({bpNode("n1", "make.object", {{"type", "NoSuchShape"}}),
                                     bpNode("n2", "make.object"),
                                     bpNode("n3", "struct.setMembers", {{"struct", "gone"}})});
    const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, context);
    CHECK(countCode(diagnostics, "bp.missingType") == 2);
    CHECK(countCode(diagnostics, "bp.noShape") == 1);
}

TEST_CASE("R10: Make FindOptions compiles to a literal without the optionals nobody set")
{
    const nlohmann::json file = fileOf(eventGraph(
        nlohmann::json::array({bpNode("n1", "event.load"),
                               bpNode("n2", "make.object", {{"type", "FindOptions"}},
                                    {{"region", {{"x", 0.1}, {"y", 0.2}, {"width", 0.3}, {"height", 0.4}}},
                                     {"threshold", 0.7}})}),
        nlohmann::json::array()));
    const gs::bp::CompileResult result = compileOf(file);
    REQUIRE(result.ok);
    CHECK(result.javascript.find("\"region\": { x: 0.1, y: 0.2, width: 0.3, height: 0.4 }") != std::string::npos);
    CHECK(result.javascript.find("\"threshold\": 0.7") != std::string::npos);
    CHECK(result.javascript.find("\"timeoutMs\"") == std::string::npos);
    CHECK(result.javascript.find("\"max\"") == std::string::npos);
    CHECK(result.javascript.find("\"match\"") == std::string::npos);
}

TEST_CASE("R10: Break FindOptions reads each property and gives the default when it is missing")
{
    const nlohmann::json file = fileOf(eventGraph(
        nlohmann::json::array({bpNode("n1", "event.load"),
                               bpNode("n2", "make.object", {{"type", "FindOptions"}}, {{"threshold", 0.7}}),
                               bpNode("n3", "break.object", {{"type", "FindOptions"}})}),
        nlohmann::json::array({wire("n2", "value", "n3", "value")})));
    const gs::bp::CompileResult result = compileOf(file);
    REQUIRE(result.ok);
    CHECK(result.javascript.find("const __s = __bp.pure(") != std::string::npos);
    CHECK(result.javascript.find("\"threshold\": __s === null || __s === undefined || __s[\"threshold\"] "
                                 "=== undefined ? 0 : __s[\"threshold\"]")
          != std::string::npos);
    CHECK(result.javascript.find("\"max\": __s === null || __s === undefined || __s[\"max\"] === undefined ? 0 : "
                                 "__s[\"max\"]")
          != std::string::npos);
}

TEST_CASE("R10: Set Members compiles to a copy with the exposed fields replaced")
{
    const nlohmann::json file = fileOf(
        eventGraph(nlohmann::json::array({bpNode("n1", "event.load"),
                                          bpNode("n2", "struct.make", {{"struct", "t1"}},
                                               {{"p1", {{"x", 0.2}, {"y", 0.3}}}, {"p2", 1.5}, {"p3", "keep"}}),
                                          bpNode("n3", "struct.setMembers", {{"struct", "t1"}, {"expose", {"p2"}}},
                                               {{"p2", 2}})}),
                   nlohmann::json::array({wire("n2", "value", "n3", "value")})),
        nlohmann::json::array({structTarget()}));
    const gs::bp::CompileResult result = compileOf(file);
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.make.members(") != std::string::npos);
    CHECK(result.javascript.find("\"speed\": 2,") != std::string::npos);
    CHECK(result.javascript.find("\"spot\":") != std::string::npos);
    CHECK(result.javascript.find("\"label\":") != std::string::npos);
}

TEST_CASE("R10: Make JSON compiles to the runtime conversion of its value")
{
    const nlohmann::json file = fileOf(eventGraph(
        nlohmann::json::array({bpNode("n1", "event.load"),
                               bpNode("n2", "make.json", nlohmann::json::object(), {{"value", "hi"}})}),
        nlohmann::json::array()));
    const gs::bp::CompileResult result = compileOf(file);
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.make.json(\"hi\")") != std::string::npos);
}
