#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Json = nlohmann::ordered_json;

const char* kAsset = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "profile",
  "variables": [ { "id": "v1", "name": "line", "type": "text", "default": "" } ],
  "structs": [],
  "enums": [],
  "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Events",
      "nodes": [
        { "id": "n1", "type": "event.load", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "text.append", "x": 0, "y": 0,
          "data": { "count": 2 }, "values": { "s0": "总", "s1": "分" }, "comment": "" },
        { "id": "n3", "type": "text.contains", "x": 0, "y": 0,
          "data": { "ignoreCase": false }, "values": {}, "comment": "" },
        { "id": "n4", "type": "text.print", "x": 0, "y": 0,
          "data": {}, "values": {}, "comment": "" },
        { "id": "n5", "type": "var.get", "x": 0, "y": 0,
          "data": { "variable": "v1" }, "values": {}, "comment": "" }
      ],
      "wires": [], "comments": [] }
  ]
})json";

const bp_test::KeyLabels& labelsOf()
{
    static const bp_test::KeyLabels labels = [] {
        bp_test::KeyLabels made;
        made.texts["node:textAppend"] = "Append";
        made.texts["node:textLeft"] = "Left Part";
        made.texts["node:textRight"] = "Right Part";
        made.texts["node:textMid"] = "Middle Part";
        made.texts["node:textStartsWith"] = "Starts With";
        made.texts["node:textEndsWith"] = "Ends With";
        made.texts["node:textContains"] = "Contains";
        made.texts["node:textToInt"] = "To Integer";
        made.texts["node:textToFloat"] = "To Decimal";
        made.texts["node:textDigits"] = "Digits Only";
        made.texts["node:textPadLeft"] = "Pad Left";
        made.texts["node:textRepeat"] = "Repeat";
        made.texts["node:printString"] = "Print Text";
        made.texts["pin:result"] = "Result";
        made.texts["pin:value"] = "Value";
        made.texts["pin:text"] = "Text";
        made.texts["pin:part"] = "Looking For";
        made.texts["pin:count"] = "Count";
        made.texts["pin:start"] = "Start";
        made.texts["pin:times"] = "Times";
        made.texts["pin:width"] = "Width";
        made.texts["pin:fill"] = "Fill";
        made.texts["pin:valid"] = "Valid";
        made.texts["pin:toScreen"] = "To Screen";
        made.texts["pin:toLog"] = "To Log";
        made.texts["pin:duration"] = "Duration";
        made.texts["param:count"] = "Count";
        made.texts["detail:ignoreCase"] = "Ignore Case";
        made.texts["badge:ignoreCase"] = "Ignore Case";
        made.texts["reason:textCount"] = "The count must be a whole number from %1 to %2";
        made.texts["reason:textFlag"] = "This setting must be on or off";
        made.texts["diag:printSilent"] = "This print shows nothing; turn on the screen or the log";
        made.texts["diag:countRange"] = "The count must be from %1 to %2";
        return made;
    }();
    return labels;
}

gs::bp::Context contextOf()
{
    gs::bp::Context context = *bp_test::context();
    context.labels = &labelsOf();
    return context;
}

gs::bp::Context englishContextOf()
{
    static const bp_test::KeyLabels english = [] {
        bp_test::KeyLabels made;
        made.missingIsEmpty = true;
        return made;
    }();
    gs::bp::Context context = *bp_test::context();
    context.labels = &english;
    return context;
}

struct Fixture {
    std::shared_ptr<gs::bp::Context> context = std::make_shared<gs::bp::Context>(contextOf());
    std::shared_ptr<const gs::bp::Asset> asset;
    std::unique_ptr<gs::bp::Blueprint> blueprint;

    explicit Fixture(std::string_view json = kAsset)
        : asset(std::make_shared<const gs::bp::Asset>(bp_test::parse(json)))
        , blueprint(std::make_unique<gs::bp::Blueprint>(asset, context))
    {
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

const Json* detailField(const Json& details, std::string_view name)
{
    if (!details.contains("groups")) {
        return nullptr;
    }
    for (const Json& group : details["groups"]) {
        if (!group.contains("fields")) {
            continue;
        }
        for (const Json& field : group["fields"]) {
            if (field.value("name", std::string()) == name) {
                return &field;
            }
        }
    }
    return nullptr;
}

gs::bp::NodeSpec specOf(std::string_view type, nlohmann::json data = nullptr)
{
    gs::bp::Asset asset = bp_test::parse(kAsset);
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node node;
    node.id = "nx";
    node.type = std::string(type);
    node.values = nlohmann::json::object();
    if (!data.is_null()) {
        node.data = std::move(data);
    }
    graph->nodes.push_back(std::move(node));
    const gs::bp::Context context = contextOf();
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

gs::bp::NodeSpec englishSpecOf(std::string_view type)
{
    gs::bp::Asset asset = bp_test::parse(kAsset);
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    gs::bp::Node node;
    node.id = "nx";
    node.type = std::string(type);
    node.values = nlohmann::json::object();
    graph->nodes.push_back(std::move(node));
    const gs::bp::Context context = englishContextOf();
    return gs::bp::specOf(asset, *graph, graph->nodes.back(), context);
}

std::string ids(const std::vector<gs::bp::PinSpec>& pins)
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

std::string types(const std::vector<gs::bp::PinSpec>& pins)
{
    std::string text;
    for (const gs::bp::PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ",";
        }
        text += pin.type;
    }
    return text;
}

bool hasEntry(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    return std::any_of(entries.begin(), entries.end(),
                       [id](const gs::bp::CatalogEntry& entry) { return entry.id == id; });
}

std::string pinOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return entry.pin;
        }
    }
    return std::string();
}

nlohmann::json node(std::string id, std::string type, nlohmann::json data,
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

nlohmann::json fileOf(nlohmann::json nodes, nlohmann::json wires)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({{{"id", "g1"},
                                               {"kind", "event"},
                                               {"name", "Events"},
                                               {"nodes", std::move(nodes)},
                                               {"wires", std::move(wires)},
                                               {"comments", nlohmann::json::array()}}})}};
}

gs::bp::CompileResult compileOf(const nlohmann::json& file)
{
    const gs::bp::Context context = contextOf();
    gs::bp::CompileOptions options;
    options.module = "logic.gsbp";
    options.debug = false;
    return gs::bp::compile(bp_test::parse(file.dump()), context, options);
}

bool hasDiagnostic(const std::vector<gs::bp::Diagnostic>& diagnostics, std::string_view code)
{
    return std::any_of(diagnostics.begin(), diagnostics.end(),
                       [code](const gs::bp::Diagnostic& diagnostic) { return diagnostic.code == code; });
}

}

TEST_CASE("R10: the text blocks have the pins of the contract")
{
    const gs::bp::NodeSpec append = specOf("text.append");
    CHECK(append.pure);
    CHECK(append.title == "Append");
    CHECK(ids(append.inputs) == "s0,s1");
    CHECK(append.inputs[0].label == "A");
    CHECK(append.inputs[1].label == "B");
    CHECK(types(append.inputs) == "text,text");
    CHECK(ids(append.outputs) == "result");
    CHECK(append.outputs[0].type == "text");

    const gs::bp::NodeSpec left = specOf("text.left");
    CHECK(left.pure);
    CHECK(left.title == "Left Part");
    CHECK(ids(left.inputs) == "text,count");
    CHECK(types(left.inputs) == "text,int");
    CHECK(ids(left.outputs) == "result");

    const gs::bp::NodeSpec right = specOf("text.right");
    CHECK(right.title == "Right Part");
    CHECK(ids(right.inputs) == "text,count");

    const gs::bp::NodeSpec mid = specOf("text.mid");
    CHECK(mid.title == "Middle Part");
    CHECK(ids(mid.inputs) == "text,start,count");
    CHECK(ids(mid.outputs) == "result");

    const gs::bp::NodeSpec starts = specOf("text.startsWith");
    CHECK(starts.pure);
    CHECK(starts.title == "Starts With");
    CHECK(ids(starts.inputs) == "text,part");
    CHECK(starts.outputs[0].type == "bool");
    CHECK(specOf("text.endsWith").title == "Ends With");
    CHECK(specOf("text.contains").title == "Contains");

    const gs::bp::NodeSpec whole = specOf("text.toInt");
    CHECK(whole.pure);
    CHECK(whole.title == "To Integer");
    CHECK(ids(whole.outputs) == "result,valid");
    CHECK(types(whole.outputs) == "int,bool");
    const gs::bp::NodeSpec real = specOf("text.toFloat");
    CHECK(real.title == "To Decimal");
    CHECK(types(real.outputs) == "float,bool");

    const gs::bp::NodeSpec digits = specOf("text.digits");
    CHECK(digits.title == "Digits Only");
    CHECK(types(digits.outputs) == "text");

    const gs::bp::NodeSpec pad = specOf("text.padLeft");
    CHECK(pad.title == "Pad Left");
    CHECK(ids(pad.inputs) == "text,width,fill");
    CHECK(types(pad.inputs) == "text,int,text");

    const gs::bp::NodeSpec repeat = specOf("text.repeat");
    CHECK(repeat.title == "Repeat");
    CHECK(ids(repeat.inputs) == "text,times");
    CHECK(repeat.inputs[1].defaultValue == 2);
    CHECK(repeat.inputs[1].optional);
    CHECK_FALSE(repeat.inputs[0].optional);

    const gs::bp::NodeSpec print = specOf("text.print");
    CHECK_FALSE(print.pure);
    CHECK_FALSE(print.latent);
    CHECK(print.title == "Print Text");
    CHECK(ids(print.inputs) == "exec,text,toScreen,toLog,duration");
    CHECK(types(print.inputs) == "exec,text,bool,bool,duration");
    CHECK(print.inputs[2].defaultValue == true);
    CHECK(print.inputs[3].defaultValue == true);
    CHECK(print.inputs[4].defaultValue == 2000);
    CHECK(print.inputs[2].optional);
    CHECK(print.inputs[3].optional);
    CHECK(print.inputs[4].optional);
    CHECK_FALSE(print.inputs[1].optional);
    CHECK(ids(print.outputs) == "then");
    CHECK(print.outputs[0].exec);
}

TEST_CASE("R10: Append takes two to eight parts and its count can be changed")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n2");
    const Json* count = detailField(details, "count");
    REQUIRE(count != nullptr);
    CHECK((*count)["kind"] == "number");
    CHECK((*count)["value"] == 2);
    CHECK((*count)["min"] == 2);
    CHECK((*count)["max"] == 8);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n2", "count", 4);
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    const gs::bp::Graph* graph = gs::bp::findGraph(*fixture.asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* made = gs::bp::findNode(*graph, "n2");
    REQUIRE(made != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(*fixture.asset, *graph, *made, *fixture.context);
    CHECK(ids(spec.inputs) == "s0,s1,s2,s3");
    CHECK(spec.inputs[3].label == "D");

    outcome = fixture.blueprint->editDetail("g1", "n2", "count", 1);
    CHECK_FALSE(outcome.ok());
    CHECK_FALSE(outcome.reason.empty());
    outcome = fixture.blueprint->editDetail("g1", "n2", "count", 9);
    CHECK_FALSE(outcome.ok());
    outcome = fixture.blueprint->editDetail("g1", "n2", "count", "many");
    CHECK_FALSE(outcome.ok());

    outcome = fixture.blueprint->setValue("n2", "s3", "尾部");
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    outcome = fixture.blueprint->connect("n5", "value", "n2", "s3");
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    outcome = fixture.blueprint->editDetail("g1", "n2", "count", 2);
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    const gs::bp::Graph* shrunk = gs::bp::findGraph(*fixture.asset, "g1");
    REQUIRE(shrunk != nullptr);
    CHECK(shrunk->wires.empty());
    const gs::bp::Node* tail = gs::bp::findNode(*shrunk, "n2");
    REQUIRE(tail != nullptr);
    CHECK_FALSE(tail->values.contains("s3"));
}

TEST_CASE("R10: Starts With, Ends With and Contains remember whether case matters")
{
    Fixture fixture;
    const Json details = fixture.blueprint->details("g1", "n3");
    const Json* toggle = detailField(details, "ignoreCase");
    REQUIRE(toggle != nullptr);
    CHECK((*toggle)["kind"] == "toggle");
    CHECK((*toggle)["value"] == false);

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n3", "ignoreCase", true);
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    const gs::bp::Graph* graph = gs::bp::findGraph(*fixture.asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* made = gs::bp::findNode(*graph, "n3");
    REQUIRE(made != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(*fixture.asset, *graph, *made, *fixture.context);
    CHECK_FALSE(spec.badge.empty());
    const Json shown = fixture.blueprint->details("g1", "n3");
    const Json* changed = detailField(shown, "ignoreCase");
    REQUIRE(changed != nullptr);
    CHECK((*changed)["value"] == true);

    outcome = fixture.blueprint->editDetail("g1", "n3", "ignoreCase", "yes");
    CHECK_FALSE(outcome.ok());
    CHECK_FALSE(outcome.reason.empty());
}

TEST_CASE("R10: the picker has the text blocks and hides the API call they replace")
{
    gs::bp::Asset asset = bp_test::parse(kAsset);
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Context context = contextOf();
    const std::vector<gs::bp::CatalogEntry> entries = gs::bp::catalog(asset, *graph, context, "", "", "");
    CHECK(hasEntry(entries, "text.append"));
    CHECK(hasEntry(entries, "text.left"));
    CHECK(hasEntry(entries, "text.right"));
    CHECK(hasEntry(entries, "text.mid"));
    CHECK(hasEntry(entries, "text.startsWith"));
    CHECK(hasEntry(entries, "text.endsWith"));
    CHECK(hasEntry(entries, "text.contains"));
    CHECK(hasEntry(entries, "text.toInt"));
    CHECK(hasEntry(entries, "text.toFloat"));
    CHECK(hasEntry(entries, "text.digits"));
    CHECK(hasEntry(entries, "text.padLeft"));
    CHECK(hasEntry(entries, "text.repeat"));
    CHECK(hasEntry(entries, "text.print"));
    CHECK_FALSE(hasEntry(entries, "call.api:text.has"));
    CHECK(hasEntry(entries, "call.api:text.find"));

    const std::optional<gs::bp::CatalogEntry> append = gs::bp::catalogEntry(asset, *graph, context, "text.append");
    REQUIRE(append.has_value());
    CHECK(append->group == "text");
    CHECK(append->node.type == "text.append");
    CHECK(append->node.data["count"] == 2);
    CHECK_FALSE(append->latent);
    const std::optional<gs::bp::CatalogEntry> print = gs::bp::catalogEntry(asset, *graph, context, "text.print");
    REQUIRE(print.has_value());
    CHECK(print->group == "log");
    CHECK_FALSE(print->latent);

    const std::vector<gs::bp::CatalogEntry> fromText = gs::bp::catalog(asset, *graph, context, "n5", "value", "");
    CHECK(pinOf(fromText, "text.append") == "s0");
    CHECK(pinOf(fromText, "text.left") == "text");
    CHECK(pinOf(fromText, "text.print") == "text");
    CHECK(pinOf(fromText, "text.startsWith") == "text");

    const std::vector<gs::bp::CatalogEntry> fromExec = gs::bp::catalog(asset, *graph, context, "n1", "then", "");
    CHECK(pinOf(fromExec, "text.print") == "exec");
    CHECK_FALSE(hasEntry(fromExec, "text.append"));

    const std::vector<gs::bp::CatalogEntry> search = gs::bp::catalog(asset, *graph, context, "", "", "print");
    CHECK(hasEntry(search, "text.print"));
    const std::vector<gs::bp::CatalogEntry> digits = gs::bp::catalog(asset, *graph, context, "", "", "digits");
    CHECK(hasEntry(digits, "text.digits"));
}

TEST_CASE("R10: a print with neither screen nor log is reported")
{
    Fixture fixture;
    std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(*fixture.asset, *fixture.context);
    CHECK_FALSE(hasDiagnostic(diagnostics, "bp.printSilent"));

    gs::bp::Outcome outcome = fixture.blueprint->editDetail("g1", "n4", "toScreen", false);
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    outcome = fixture.blueprint->editDetail("g1", "n4", "toLog", false);
    REQUIRE(outcome.ok());
    fixture.adopt(outcome);
    diagnostics = gs::bp::validate(*fixture.asset, *fixture.context);
    CHECK(hasDiagnostic(diagnostics, "bp.printSilent"));
}

TEST_CASE("R10: Print String and Repeat need only their text")
{
    const gs::bp::Asset asset = bp_test::parse(R"json({
      "format": "gamescrcpy.blueprint",
      "version": 1,
      "kind": "profile",
      "variables": [],
      "structs": [],
      "enums": [],
      "dispatchers": [],
      "graphs": [
        { "id": "g1", "kind": "event", "name": "Events",
          "nodes": [
            { "id": "n1", "type": "event.load", "x": 0, "y": 0, "data": {}, "values": {}, "comment": "" },
            { "id": "n2", "type": "text.print", "x": 0, "y": 0, "data": {}, "values": { "text": "分数 12" },
              "comment": "" },
            { "id": "n3", "type": "text.repeat", "x": 0, "y": 0, "data": {}, "values": { "text": "ab" },
              "comment": "" }
          ],
          "wires": [], "comments": [] }
      ]
    })json");
    const gs::bp::Context context = contextOf();
    bool required = false;
    for (const gs::bp::Diagnostic& diagnostic : gs::bp::validate(asset, context)) {
        if (diagnostic.code == "bp.requiredPin") {
            required = true;
            MESSAGE(diagnostic.node << "/" << diagnostic.pin);
        }
    }
    CHECK_FALSE(required);
}

TEST_CASE("R10: the text blocks compile to the runtime helpers")
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(node("n1", "event.load", nlohmann::json::object()));
    nodes.push_back(node("n2", "text.print", nlohmann::json::object(), {{"text", "分数"}}));
    nodes.push_back(node("n3", "text.append", {{"count", 3}}, {{"s0", "a"}, {"s1", ""}, {"s2", "c"}}));
    nodes.push_back(node("n4", "text.mid", nlohmann::json::object(), {{"text", "abcdef"}, {"start", 2}, {"count", 3}}));
    nodes.push_back(node("n5", "text.startsWith", {{"ignoreCase", true}}, {{"text", "Hello"}, {"part", "he"}}));
    nodes.push_back(node("n6", "text.toInt", nlohmann::json::object(), {{"text", "12abc"}}));
    nodes.push_back(node("n7", "text.toFloat", nlohmann::json::object(), {{"text", "1.5"}}));
    nodes.push_back(node("n8", "text.digits", nlohmann::json::object(), {{"text", "12ab.3"}}));
    nodes.push_back(node("n9", "text.padLeft", nlohmann::json::object(),
                         {{"text", "7"}, {"width", 3}, {"fill", "0"}}));
    nodes.push_back(node("n10", "text.repeat", nlohmann::json::object(), {{"text", "ab"}}));
    nodes.push_back(node("n11", "text.right", nlohmann::json::object(), {{"text", "abcdef"}, {"count", 2}}));
    nodes.push_back(node("n12", "text.endsWith", {{"ignoreCase", false}}, {{"text", "Hello"}, {"part", "lo"}}));
    nodes.push_back(node("n13", "text.contains", {{"ignoreCase", true}}, {{"text", "Hello"}, {"part", "ELL"}}));
    nodes.push_back(node("n14", "text.left", nlohmann::json::object(), {{"text", "abcdef"}, {"count", 2}}));
    nodes.push_back(node("n15", "text.print", nlohmann::json::object(), {{"text", "慢"}, {"duration", 500}}));
    const gs::bp::CompileResult result = compileOf(
        fileOf(std::move(nodes), nlohmann::json::array({wire("n1", "then", "n2", "exec")})));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.log.info(__pt);") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.print(__pt, 2000);") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.print(__pt, 500);") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.append([\"a\", \"\", \"c\"])") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.mid(\"abcdef\", 2, 3)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.starts(\"Hello\", \"he\", true)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.number(\"12abc\")") != std::string::npos);
    CHECK(result.javascript.find("result: Math.trunc(__pn.value), valid: __pn.valid") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.digits(\"12ab.3\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.padLeft(\"7\", 3, \"0\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.repeat(\"ab\", 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.right(\"abcdef\", 2)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.ends(\"Hello\", \"lo\", false)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.contains(\"Hello\", \"ELL\", true)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.left(\"abcdef\", 2)") != std::string::npos);
}

TEST_CASE("R10: the added text blocks have the pins of the contract")
{
    const gs::bp::NodeSpec reverse = englishSpecOf("text.reverse");
    CHECK(reverse.pure);
    CHECK(reverse.title == "Reverse");
    CHECK(ids(reverse.inputs) == "text");
    CHECK(types(reverse.inputs) == "text");
    CHECK(ids(reverse.outputs) == "result");
    CHECK(types(reverse.outputs) == "text");

    const gs::bp::NodeSpec empty = englishSpecOf("text.isEmpty");
    CHECK(empty.pure);
    CHECK(empty.title == "Is Empty");
    CHECK(ids(empty.inputs) == "text");
    CHECK(types(empty.outputs) == "bool");

    const gs::bp::NodeSpec equal = englishSpecOf("text.equalsIgnoreCase");
    CHECK(equal.pure);
    CHECK(equal.title == "Equals Ignoring Case");
    CHECK(ids(equal.inputs) == "a,b");
    CHECK(types(equal.inputs) == "text,text");
    CHECK(types(equal.outputs) == "bool");

    const gs::bp::NodeSpec letter = englishSpecOf("text.charAt");
    CHECK(letter.title == "Get Character");
    CHECK(ids(letter.inputs) == "text,index");
    CHECK(types(letter.inputs) == "text,int");
    CHECK(types(letter.outputs) == "text");

    const gs::bp::NodeSpec last = englishSpecOf("text.findLast");
    CHECK(last.title == "Find Last");
    CHECK(ids(last.inputs) == "text,part");
    CHECK(ids(last.outputs) == "index");
    CHECK(types(last.outputs) == "int");

    const gs::bp::NodeSpec pad = englishSpecOf("text.padRight");
    CHECK(pad.title == "Pad Right");
    CHECK(ids(pad.inputs) == "text,width,fill");
    CHECK(types(pad.inputs) == "text,int,text");
    CHECK(types(pad.outputs) == "text");

    const gs::bp::NodeSpec number = englishSpecOf("text.fromNumber");
    CHECK(number.title == "Number to Text");
    CHECK(ids(number.inputs) == "value,decimals,grouping");
    CHECK(types(number.inputs) == "float,int,bool");
    CHECK(types(number.outputs) == "text");
    CHECK(number.inputs[1].optional);
    CHECK(number.inputs[2].optional);
    CHECK(number.inputs[1].defaultValue == 2);
    CHECK(number.inputs[2].defaultValue == false);
    REQUIRE(number.inputs[1].min.has_value());
    CHECK(*number.inputs[1].min == 0.0);
    REQUIRE(number.inputs[1].max.has_value());
    CHECK(*number.inputs[1].max == 20.0);
}

TEST_CASE("R10: the added text blocks compile to the runtime helpers")
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(node("n1", "event.load", nlohmann::json::object()));
    nodes.push_back(node("n2", "text.reverse", nlohmann::json::object(), {{"text", "abc"}}));
    nodes.push_back(node("n3", "text.isEmpty", nlohmann::json::object(), {{"text", ""}}));
    nodes.push_back(node("n4", "text.equalsIgnoreCase", nlohmann::json::object(), {{"a", "A"}, {"b", "a"}}));
    nodes.push_back(node("n5", "text.charAt", nlohmann::json::object(), {{"text", "一二三"}, {"index", 1}}));
    nodes.push_back(node("n6", "text.findLast", nlohmann::json::object(), {{"text", "abab"}, {"part", "ab"}}));
    nodes.push_back(node("n7", "text.padRight", nlohmann::json::object(),
                         {{"text", "7"}, {"width", 3}, {"fill", "0"}}));
    nodes.push_back(node("n8", "text.fromNumber", nlohmann::json::object(),
                         {{"value", 1234.5}, {"decimals", 2}, {"grouping", true}}));
    nodes.push_back(node("n9", "text.fromNumber", nlohmann::json::object(), {{"value", 1.5}}));
    const gs::bp::CompileResult result = compileOf(fileOf(std::move(nodes), nlohmann::json::array()));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.text.reverse(\"abc\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.isEmpty(\"\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.equals(\"A\", \"a\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.charAt(\"一二三\", 1)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.findLast(\"abab\", \"ab\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.padRight(\"7\", 3, \"0\")") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.fromNumber(1234.5, 2, true)") != std::string::npos);
    CHECK(result.javascript.find("__bp.text.fromNumber(1.5, 2, false)") != std::string::npos);
}

TEST_CASE("R10: the picker offers the added text blocks")
{
    gs::bp::Asset asset = bp_test::parse(kAsset);
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Context context = englishContextOf();
    const std::vector<gs::bp::CatalogEntry> entries = gs::bp::catalog(asset, *graph, context, "", "", "");
    for (const char* id : {"text.reverse", "text.isEmpty", "text.equalsIgnoreCase", "text.charAt", "text.findLast",
                           "text.padRight", "text.fromNumber"}) {
        CHECK_MESSAGE(hasEntry(entries, id), id);
    }
    const std::optional<gs::bp::CatalogEntry> number =
        gs::bp::catalogEntry(asset, *graph, context, "text.fromNumber");
    REQUIRE(number.has_value());
    CHECK(number->group == "text");
    CHECK(number->title == "Number to Text");
    CHECK(number->node.type == "text.fromNumber");
}

TEST_CASE("R12: a count of Append outside 2 to 8 is refused with bp.countRange instead of clamped")
{
    const gs::bp::NodeSpec tooFew = specOf("text.append", {{"count", 1}});
    CHECK(ids(tooFew.inputs) == "s0,s1");
    CHECK(tooFew.problem == "The count must be from 2 to 8");
    const gs::bp::NodeSpec tooMany = specOf("text.append", {{"count", 9}});
    CHECK(ids(tooMany.inputs) == "s0,s1");
    CHECK(tooMany.problem == "The count must be from 2 to 8");
    CHECK(specOf("text.append", {{"count", 4}}).problem.empty());

    nlohmann::json file = fileOf(nlohmann::json::array(
                                     {node("n1", "event.load", nlohmann::json::object()),
                                      node("n2", "text.append", {{"count", 9}}, nlohmann::json::object())}),
                                 nlohmann::json::array());
    const gs::bp::CompileResult result = compileOf(file);
    CHECK_FALSE(result.ok);
    CHECK(hasDiagnostic(result.diagnostics, "bp.countRange"));
}
