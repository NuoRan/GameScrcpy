#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Json = nlohmann::json;

Json nodeJson(std::string id, std::string type, Json data = Json::object(), Json values = Json::object())
{
    return {{"id", std::move(id)}, {"type", std::move(type)}, {"x", 0},   {"y", 0},
            {"data", std::move(data)}, {"values", std::move(values)}, {"comment", ""}};
}

Json wireJson(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

Json graphJson(std::string id, std::string kind, Json nodes, Json wires)
{
    return {{"id", std::move(id)}, {"kind", std::move(kind)}, {"name", "Main"}, {"nodes", std::move(nodes)},
            {"wires", std::move(wires)}, {"comments", Json::array()}};
}

Json enumsJson()
{
    Json made = Json::array();
    made.push_back({{"id", "t1"}, {"name", "Style"}, {"options", Json::array({"Idle", "Run"})}});
    made.push_back({{"id", "t2"}, {"name", "Mood"}, {"options", Json::array({"Calm", "Angry"})}});
    return made;
}

Json flowAsset(Json nodes, Json wires)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", Json::array()},
            {"structs", Json::array()},
            {"enums", enumsJson()},
            {"dispatchers", Json::array()},
            {"graphs", Json::array({graphJson("g1", "event", std::move(nodes), std::move(wires))})}};
}

std::string idsOf(const std::vector<gs::bp::PinSpec>& pins)
{
    std::string text;
    for (const gs::bp::PinSpec& pin : pins) {
        if (!text.empty()) {
            text += ',';
        }
        text += pin.id;
    }
    return text;
}

gs::bp::NodeSpec specOfId(const gs::bp::Asset& asset, const gs::bp::Graph& graph, const gs::bp::Context& context,
                          std::string_view id)
{
    const gs::bp::Node* node = gs::bp::findNode(graph, id);
    REQUIRE(node != nullptr);
    return node == nullptr ? gs::bp::NodeSpec{} : gs::bp::specOf(asset, graph, *node, context);
}

const Json* detailFieldOf(const Json& details, std::string_view name)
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

bool hasWire(const gs::bp::Graph& graph, std::string_view fromNode, std::string_view fromPin, std::string_view toNode,
             std::string_view toPin)
{
    for (const gs::bp::Wire& wire : graph.wires) {
        if (wire.from.node == fromNode && wire.from.pin == fromPin && wire.to.node == toNode
            && wire.to.pin == toPin) {
            return true;
        }
    }
    return false;
}

bool hasCode(const std::vector<gs::bp::Diagnostic>& diagnostics, std::string_view code)
{
    for (const gs::bp::Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.code == code) {
            return true;
        }
    }
    return false;
}

const gs::bp::CatalogEntry* entryOf(const std::vector<gs::bp::CatalogEntry>& entries, std::string_view id)
{
    for (const gs::bp::CatalogEntry& entry : entries) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

}

TEST_CASE("R10: the flow blocks carry the pins of the contract")
{
    const Json nodes = Json::array({nodeJson("n1", "flow.waitUntil"),
                                    nodeJson("n2", "flow.nextFrame"),
                                    nodeJson("n3", "flow.fail"),
                                    nodeJson("n4", "flow.forEachReverse"),
                                    nodeJson("n5", "flow.forEachMap"),
                                    nodeJson("n6", "flow.forEachEnum", {{"enum", "t1"}}),
                                    nodeJson("n7", "flow.delay", Json::object(), {{"duration", 10}}),
                                    nodeJson("n8", "flow.forEachReverse")});
    const Json file = flowAsset(nodes, Json::array({wireJson("n4", "body", "n7", "exec")}));
    gs::bp::Asset asset = bp_test::parse(file.dump());
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    if (graph == nullptr) {
        return;
    }

    const gs::bp::NodeSpec wait = specOfId(asset, *graph, *context, "n1");
    CHECK(wait.known);
    CHECK(wait.tone == gs::bp::Tone::Wait);
    CHECK(wait.latent);
    CHECK(wait.title != "flow.waitUntil");
    CHECK(idsOf(wait.inputs) == "exec,condition,interval,timeout");
    CHECK(idsOf(wait.outputs) == "then,timedOut");
    REQUIRE(wait.inputs.size() == 4);
    CHECK(wait.inputs[1].type == "bool");
    CHECK_FALSE(wait.inputs[1].optional);
    CHECK(wait.inputs[2].type == "duration");
    CHECK(wait.inputs[2].defaultValue == 100);
    CHECK(wait.inputs[2].optional);
    CHECK(wait.inputs[3].type == "duration");
    CHECK(wait.inputs[3].optional);
    CHECK(wait.outputs[1].type == "bool");

    const gs::bp::NodeSpec frame = specOfId(asset, *graph, *context, "n2");
    CHECK(frame.latent);
    CHECK(idsOf(frame.inputs) == "exec");
    CHECK(idsOf(frame.outputs) == "then");

    const gs::bp::NodeSpec fail = specOfId(asset, *graph, *context, "n3");
    CHECK_FALSE(fail.latent);
    CHECK(idsOf(fail.inputs) == "exec,message");
    CHECK(fail.outputs.empty());
    REQUIRE(fail.inputs.size() == 2);
    CHECK(fail.inputs[1].type == "text");
    CHECK(fail.inputs[1].optional);

    const gs::bp::NodeSpec reverse = specOfId(asset, *graph, *context, "n4");
    CHECK(reverse.latent);
    CHECK(idsOf(reverse.inputs) == "exec,list");
    CHECK(idsOf(reverse.outputs) == "body,item,index,done");
    REQUIRE(reverse.inputs.size() == 2);
    CHECK(reverse.inputs[1].optional);
    REQUIRE(reverse.outputs.size() == 4);
    CHECK(reverse.outputs[1].type == "any");
    CHECK(reverse.outputs[2].type == "int");

    const gs::bp::NodeSpec plain = specOfId(asset, *graph, *context, "n8");
    CHECK_FALSE(plain.latent);

    const gs::bp::NodeSpec map = specOfId(asset, *graph, *context, "n5");
    CHECK_FALSE(map.latent);
    CHECK(idsOf(map.inputs) == "exec,map");
    CHECK(idsOf(map.outputs) == "body,key,value,completed");
    REQUIRE(map.inputs.size() == 2);
    CHECK(map.inputs[1].type == "dict<text,any>");
    CHECK(map.inputs[1].optional);
    REQUIRE(map.outputs.size() == 4);
    CHECK(map.outputs[1].type == "text");
    CHECK(map.outputs[2].type == "any");

    const gs::bp::NodeSpec eachEnum = specOfId(asset, *graph, *context, "n6");
    CHECK(idsOf(eachEnum.outputs) == "body,value,index,completed");
    CHECK(eachEnum.subtitle == "Style");
    REQUIRE(eachEnum.outputs.size() == 4);
    CHECK(eachEnum.outputs[1].type == "enum:t1");
    CHECK(eachEnum.outputs[2].type == "int");
    CHECK(eachEnum.problem.empty());
}

TEST_CASE("R10: the picker offers the flow blocks and not the plain sleep")
{
    const Json file = flowAsset(Json::array({nodeJson("n1", "event.load")}), Json::array());
    gs::bp::Asset asset = bp_test::parse(file.dump());
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    if (graph == nullptr) {
        return;
    }
    const std::vector<gs::bp::CatalogEntry> all = gs::bp::catalog(asset, *graph, *context, "", "", "");
    const gs::bp::CatalogEntry* wait = entryOf(all, "flow.waitUntil");
    REQUIRE(wait != nullptr);
    if (wait == nullptr) {
        return;
    }
    CHECK(wait->group == "wait");
    CHECK(wait->node.type == "flow.waitUntil");
    CHECK(wait->node.values["interval"] == 100);
    CHECK_FALSE(wait->title.empty());

    const gs::bp::CatalogEntry* frame = entryOf(all, "flow.nextFrame");
    REQUIRE(frame != nullptr);
    if (frame != nullptr) {
        CHECK(frame->group == "wait");
    }
    const gs::bp::CatalogEntry* fail = entryOf(all, "flow.fail");
    REQUIRE(fail != nullptr);
    if (fail != nullptr) {
        CHECK(fail->group == "flow");
    }
    const gs::bp::CatalogEntry* reverse = entryOf(all, "flow.forEachReverse");
    REQUIRE(reverse != nullptr);
    const gs::bp::CatalogEntry* map = entryOf(all, "flow.forEachMap");
    REQUIRE(map != nullptr);
    const gs::bp::CatalogEntry* eachEnum = entryOf(all, "flow.forEachEnum");
    REQUIRE(eachEnum != nullptr);
    if (eachEnum != nullptr) {
        CHECK(eachEnum->node.data["enum"] == "t1");
    }

    CHECK(entryOf(all, "call.api:sleep") == nullptr);
    CHECK(entryOf(all, "call.api:nextFrame") != nullptr);
    for (const gs::bp::CatalogEntry& entry : all) {
        CHECK(entry.api != "sleep");
    }
    CHECK(entryOf(gs::bp::catalog(asset, *graph, *context, "", "", "wait until"), "flow.waitUntil") != nullptr);
    CHECK(entryOf(gs::bp::catalog(asset, *graph, *context, "", "", "backward"), "flow.forEachReverse") != nullptr);
}

TEST_CASE("R10: for each enum shows its enum and changing it drops the value wires")
{
    const Json nodes = Json::array({nodeJson("n1", "flow.forEachEnum", {{"enum", "t1"}}),
                                    nodeJson("n2", "call.api", {{"member", "log.info"}})});
    const Json file = flowAsset(nodes, Json::array({wireJson("n1", "value", "n2", "values")}));
    const std::shared_ptr<const gs::bp::Asset> asset =
        std::make_shared<const gs::bp::Asset>(bp_test::parse(file.dump()));
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    gs::bp::Blueprint blueprint(asset, context);

    const Json details = blueprint.details("g1", "n1");
    const Json* field = detailFieldOf(details, "enum");
    REQUIRE(field != nullptr);
    if (field == nullptr) {
        return;
    }
    CHECK((*field)["kind"] == "choice");
    CHECK((*field)["value"] == "t1");
    REQUIRE((*field)["choices"].size() == 2);
    CHECK((*field)["choices"][0]["value"] == "t1");
    CHECK((*field)["choices"][1]["value"] == "t2");

    const gs::bp::Outcome same = blueprint.editDetail("g1", "n1", "enum", "t1");
    REQUIRE(same.ok());
    if (!same.ok()) {
        return;
    }
    const gs::bp::Graph* kept = gs::bp::findGraph(*same.asset, "g1");
    REQUIRE(kept != nullptr);
    if (kept != nullptr) {
        CHECK(hasWire(*kept, "n1", "value", "n2", "values"));
    }

    CHECK_FALSE(blueprint.editDetail("g1", "n1", "enum", "t9").ok());
    CHECK_FALSE(blueprint.editDetail("g1", "n1", "enum", 3).ok());

    const gs::bp::Outcome changed = blueprint.editDetail("g1", "n1", "enum", "t2");
    REQUIRE(changed.ok());
    if (!changed.ok()) {
        return;
    }
    const gs::bp::Graph* graph = gs::bp::findGraph(*changed.asset, "g1");
    REQUIRE(graph != nullptr);
    if (graph == nullptr) {
        return;
    }
    const gs::bp::Node* node = gs::bp::findNode(*graph, "n1");
    REQUIRE(node != nullptr);
    if (node != nullptr) {
        CHECK(node->data["enum"] == "t2");
    }
    CHECK_FALSE(hasWire(*graph, "n1", "value", "n2", "values"));
}

TEST_CASE("R10: for each enum without a real enum is reported")
{
    {
        const Json file = flowAsset(Json::array({nodeJson("n1", "flow.forEachEnum")}), Json::array());
        gs::bp::Asset asset = bp_test::parse(file.dump());
        std::shared_ptr<gs::bp::Context> context = bp_test::context();
        const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, *context);
        CHECK(hasCode(diagnostics, "bp.noEnumChosen"));
        const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
        REQUIRE(graph != nullptr);
        if (graph != nullptr) {
            CHECK_FALSE(specOfId(asset, *graph, *context, "n1").problem.empty());
        }
    }
    {
        const Json file =
            flowAsset(Json::array({nodeJson("n1", "flow.forEachEnum", {{"enum", "t9"}})}), Json::array());
        gs::bp::Asset asset = bp_test::parse(file.dump());
        std::shared_ptr<gs::bp::Context> context = bp_test::context();
        const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, *context);
        CHECK(hasCode(diagnostics, "bp.missingEnum"));
    }
    {
        const Json file =
            flowAsset(Json::array({nodeJson("n1", "flow.forEachEnum", {{"enum", "t1"}})}), Json::array());
        gs::bp::Asset asset = bp_test::parse(file.dump());
        std::shared_ptr<gs::bp::Context> context = bp_test::context();
        const std::vector<gs::bp::Diagnostic> diagnostics = gs::bp::validate(asset, *context);
        CHECK_FALSE(hasCode(diagnostics, "bp.noEnumChosen"));
        CHECK_FALSE(hasCode(diagnostics, "bp.missingEnum"));
    }
}

TEST_CASE("R10: the flow blocks compile into their runtime calls")
{
    const Json nodes = Json::array({nodeJson("n1", "event.load"),
                                    nodeJson("n2", "flow.waitUntil", Json::object(),
                                             {{"condition", false}, {"interval", 50}, {"timeout", 500}}),
                                    nodeJson("n3", "flow.nextFrame"),
                                    nodeJson("n4", "flow.forEachReverse"),
                                    nodeJson("n5", "flow.forEachMap"),
                                    nodeJson("n6", "flow.forEachEnum", {{"enum", "t1"}}),
                                    nodeJson("n7", "flow.fail", Json::object(), {{"message", "boom"}}),
                                    nodeJson("n8", "call.api", {{"member", "log.info"}}),
                                    nodeJson("n9", "call.api", {{"member", "log.info"}}),
                                    nodeJson("n10", "call.api", {{"member", "log.info"}})});
    const Json file = flowAsset(
        nodes, Json::array({wireJson("n1", "then", "n2", "exec"), wireJson("n2", "then", "n3", "exec"),
                            wireJson("n3", "then", "n4", "exec"), wireJson("n4", "body", "n8", "exec"),
                            wireJson("n4", "done", "n5", "exec"), wireJson("n5", "body", "n9", "exec"),
                            wireJson("n5", "completed", "n6", "exec"), wireJson("n6", "body", "n10", "exec"),
                            wireJson("n6", "completed", "n7", "exec")}));
    gs::bp::Asset asset = bp_test::parse(file.dump());
    std::shared_ptr<gs::bp::Context> context = bp_test::context();
    const gs::bp::CompileResult result =
        gs::bp::compile(asset, *context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        MESSAGE(diagnostic.code << " at " << diagnostic.graph << "/" << diagnostic.node << ": " << diagnostic.text);
    }
    REQUIRE(result.ok);
    if (!result.ok) {
        return;
    }
    const std::string& code = result.javascript;
    CHECK(code.find("const __until = __bp.flow.waitUntil(__r, () => {") != std::string::npos);
    CHECK(code.find("return Boolean(false);") != std::string::npos);
    CHECK(code.find("}, 50, 500);") != std::string::npos);
    CHECK(code.find("__f.out[\"n2\"] = { timedOut: __timedOut };") != std::string::npos);
    CHECK(code.find("const __frame = __bp.flow.nextFrame(__r);") != std::string::npos);
    CHECK(code.find("__items.length - 1") != std::string::npos);
    CHECK(code.find("__m instanceof Map") != std::string::npos);
    CHECK(code.find("const __options = [\"Idle\", \"Run\", ];") != std::string::npos);
    CHECK(code.find("__bp.flow.fail(\"boom\");") != std::string::npos);
}

