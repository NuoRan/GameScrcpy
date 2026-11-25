#include "Fixture.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

class CollectionLabels final : public gs::bp::Labels
{
public:
    std::map<std::string, std::string, std::less<>> texts = {
        {"node:makeArray", "Make Array"},   {"node:arrayGet", "Get Copy"},
        {"node:arrayAdd", "Add"},           {"node:makeMap", "Make Map"},
        {"node:makeSet", "Make Set"},       {"param:count", "Count"},
        {"pin:list", "List"},               {"pin:result", "Result"},
        {"pin:index", "Index"},             {"pin:item", "Item"},
        {"pin:value", "Value"},             {"pin:valid", "Valid"},
        {"pin:length", "Length"},           {"pin:key", "Key"},
        {"pin:map", "Map"},                 {"pin:set", "Set"},
        {"pin:source", "Source"},           {"pin:keys", "Keys"},
        {"pin:values", "Values"},           {"pin:items", "Items"},
        {"pin:removed", "Removed"},         {"pin:found", "Found"},
        {"pin:start", "Start"},             {"pin:count", "Count"},
        {"group:list", "List"},             {"group:dict", "Map"},
        {"group:set", "Set"},
        {"diag:countRange", "The count must be from %1 to %2"},
    };

    [[nodiscard]] std::string text(std::string_view key) const override
    {
        const auto found = texts.find(key);
        return found == texts.end() ? std::string(key) : found->second;
    }

    [[nodiscard]] std::string english(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

const CollectionLabels& labels()
{
    static const CollectionLabels instance;
    return instance;
}

gs::bp::Context collectionContext()
{
    gs::bp::Context context = *bp_test::context();
    context.labels = &labels();
    return context;
}

gs::bp::Context englishContext()
{
    static const bp_test::KeyLabels english = [] {
        bp_test::KeyLabels made;
        made.missingIsEmpty = true;
        made.texts["group:list"] = "List";
        return made;
    }();
    gs::bp::Context context = *bp_test::context();
    context.labels = &english;
    return context;
}

nlohmann::json nodeOf(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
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

nlohmann::json wireOf(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json graphOf(nlohmann::json nodes, nlohmann::json wires = nlohmann::json::array())
{
    return {{"id", "g1"},
            {"kind", "event"},
            {"name", "Event"},
            {"nodes", std::move(nodes)},
            {"wires", std::move(wires)},
            {"comments", nlohmann::json::array()}};
}

nlohmann::json fileOf(nlohmann::json graphs, nlohmann::json variables = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

gs::bp::Asset assetOf(const nlohmann::json& file)
{
    return bp_test::parse(file.dump());
}

gs::bp::Blueprint document(const nlohmann::json& file, const gs::bp::Context& context)
{
    return gs::bp::Blueprint(std::make_shared<const gs::bp::Asset>(assetOf(file)),
                             std::make_shared<const gs::bp::Context>(context));
}

std::string joined(const std::vector<gs::bp::PinSpec>& pins)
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

gs::bp::NodeSpec specOfType(const gs::bp::Context& context, std::string_view type, nlohmann::json data,
                            nlohmann::json values = nlohmann::json::object())
{
    nlohmann::json file = fileOf(nlohmann::json::array({graphOf(nlohmann::json::array(
        {nodeOf("n1", std::string(type), std::move(data), std::move(values))}))}));
    gs::bp::Asset asset = assetOf(file);
    gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    CHECK(graph != nullptr);
    if (graph == nullptr || graph->nodes.size() != 1) {
        return gs::bp::NodeSpec{};
    }
    return gs::bp::specOf(asset, *graph, graph->nodes.front(), context);
}

nlohmann::json textVariable()
{
    return nlohmann::json::array(
        {{{"id", "v1"}, {"name", "words"}, {"type", "list<text>"}},
         {{"id", "v2"}, {"name", "label"}, {"type", "text"}},
         {{"id", "v3"}, {"name", "spot"}, {"type", "region"}},
         {{"id", "v4"}, {"name", "scores"}, {"type", "dict<text,float>"}}});
}

}

TEST_CASE("R10: collection blocks have the pins of their contract")
{
    const gs::bp::Context context = collectionContext();
    struct Case {
        std::string_view type;
        nlohmann::json data;
        std::string inputs;
        std::string outputs;
        bool pure = false;
    };
    const std::vector<Case> cases{
        {"array.make", {{"count", 2}}, "0,1", "result", true},
        {"array.get", nullptr, "list,index", "value,valid", true},
        {"array.set", nullptr, "exec,list,index,item", "then"},
        {"array.length", nullptr, "list", "length", true},
        {"array.lastIndex", nullptr, "list", "index", true},
        {"array.isValidIndex", nullptr, "list,index", "valid", true},
        {"array.contains", nullptr, "list,item", "result", true},
        {"array.find", nullptr, "list,item", "index", true},
        {"array.add", nullptr, "exec,list,item", "then"},
        {"array.addUnique", nullptr, "exec,list,item", "then"},
        {"array.insert", nullptr, "exec,list,index,item", "then"},
        {"array.removeAt", nullptr, "exec,list,index", "then"},
        {"array.removeItem", nullptr, "exec,list,item", "then,removed"},
        {"array.clear", nullptr, "exec,list", "then"},
        {"array.append", nullptr, "exec,list,source", "then"},
        {"array.reverse", nullptr, "exec,list", "then"},
        {"array.shuffle", nullptr, "exec,list", "then"},
        {"array.max", nullptr, "list", "value,index", true},
        {"array.min", nullptr, "list", "value,index", true},
        {"array.slice", nullptr, "list,start,count", "result", true},
        {"map.make", {{"count", 1}}, "k0,v0", "result", true},
        {"map.add", nullptr, "exec,map,key,value", "then"},
        {"map.remove", nullptr, "exec,map,key", "then,removed"},
        {"map.find", nullptr, "map,key", "value,found", true},
        {"map.contains", nullptr, "map,key", "result", true},
        {"map.keys", nullptr, "map", "keys", true},
        {"map.values", nullptr, "map", "values", true},
        {"map.length", nullptr, "map", "length", true},
        {"map.clear", nullptr, "exec,map", "then"},
        {"set.make", {{"count", 1}}, "0", "result", true},
        {"set.add", nullptr, "exec,set,item", "then"},
        {"set.remove", nullptr, "exec,set,item", "then,removed"},
        {"set.contains", nullptr, "set,item", "result", true},
        {"set.union", nullptr, "set,source", "result", true},
        {"set.intersection", nullptr, "set,source", "result", true},
        {"set.difference", nullptr, "set,source", "result", true},
        {"set.toArray", nullptr, "set", "items", true},
        {"set.length", nullptr, "set", "length", true},
    };
    for (const Case& one : cases) {
        CAPTURE(one.type);
        const gs::bp::NodeSpec spec =
            specOfType(context, one.type, one.data.is_null() ? nlohmann::json::object() : one.data);
        CHECK(spec.known);
        CHECK(spec.pure == one.pure);
        CHECK(joined(spec.inputs) == one.inputs);
        CHECK(joined(spec.outputs) == one.outputs);
        CHECK_FALSE(spec.title.empty());
    }
}

TEST_CASE("R10: the make blocks take their count and title from the details")
{
    const gs::bp::Context context = collectionContext();
    const gs::bp::NodeSpec make = specOfType(context, "array.make", {{"count", 3}});
    CHECK(make.title == "Make Array");
    CHECK(joined(make.inputs) == "0,1,2");
    CHECK(make.inputs.front().type == "any");
    CHECK(make.inputs.front().group == "item");
    CHECK(make.outputs.front().type == "list<any>");
    CHECK(make.outputs.front().label == "Result");
    const gs::bp::NodeSpec pairs = specOfType(context, "map.make", {{"count", 2}});
    CHECK(joined(pairs.inputs) == "k0,v0,k1,v1");
    CHECK(pairs.inputs[0].type == "text");
    CHECK(pairs.inputs[1].group == "value");
    CHECK(pairs.outputs.front().type == "dict<text,any>");
    const gs::bp::NodeSpec empty = specOfType(context, "set.make", nlohmann::json::object());
    CHECK(empty.inputs.empty());
    CHECK(empty.outputs.front().type == "set<any>");
}

TEST_CASE("R10: the collection blocks reach the picker and replace the old calls")
{
    const gs::bp::Context context = collectionContext();
    const gs::bp::Blueprint bp = document(
        fileOf(nlohmann::json::array({graphOf(nlohmann::json::array({nodeOf("n1", "event.load")}))})), context);
    const nlohmann::ordered_json entries = bp.catalog("g1", "", "", "");
    std::map<std::string, std::string, std::less<>> groups;
    std::map<std::string, std::string, std::less<>> titles;
    for (const nlohmann::ordered_json& entry : entries) {
        const std::string id = entry["id"].get<std::string>();
        groups[id] = entry["group"].get<std::string>();
        titles[id] = entry["title"].get<std::string>();
    }
    CHECK(groups["array.make"] == "List");
    CHECK(groups["array.slice"] == "List");
    CHECK(groups["map.find"] == "Map");
    CHECK(groups["set.union"] == "Set");
    CHECK(titles["array.make"] == "Make Array");
    CHECK(titles["array.get"] == "Get Copy");
    CHECK(titles["array.add"] == "Add");
    CHECK(titles["map.make"] == "Make Map");
    CHECK(titles["set.make"] == "Make Set");
    CHECK_FALSE(groups.contains("call.api:list.add"));
    CHECK_FALSE(groups.contains("call.api:list.at"));
    CHECK_FALSE(groups.contains("call.api:dict.get"));
    CHECK_FALSE(groups.contains("call.api:set.make"));
    CHECK(groups.contains("call.api:list.sort"));
    CHECK(groups.contains("call.api:text.join"));
}

TEST_CASE("R10: the count of a make block is a detail and pruning follows it")
{
    const gs::bp::Context context = collectionContext();
    const nlohmann::json file = fileOf(
        nlohmann::json::array({graphOf(
            nlohmann::json::array({nodeOf("n1", "event.load"), nodeOf("n2", "array.make", {{"count", 2}}),
                                   nodeOf("n3", "call.api", {{"member", "log.info"}}),
                                   nodeOf("n4", "var.get", {{"variable", "v2"}})}),
            nlohmann::json::array({wireOf("n4", "value", "n2", "1")}))}),
        textVariable());
    const gs::bp::Blueprint bp = document(file, context);
    const nlohmann::ordered_json details = bp.details("g1", "n2");
    bool seen = false;
    for (const nlohmann::ordered_json& group : details["groups"]) {
        for (const nlohmann::ordered_json& field : group["fields"]) {
            if (field["name"] != "count") {
                continue;
            }
            seen = true;
            CHECK(field["kind"] == "number");
            CHECK(field["label"] == "Count");
            CHECK(field["value"] == 2);
            CHECK(field["min"] == 1);
            CHECK(field["max"] == 16);
        }
    }
    CHECK(seen);
    CHECK_FALSE(bp.editDetail("g1", "n2", "count", 17).ok());
    CHECK_FALSE(bp.editDetail("g1", "n2", "count", "many").ok());
    const gs::bp::Outcome one = bp.editDetail("g1", "n2", "count", 1);
    REQUIRE(one.ok());
    const gs::bp::Graph* graph = gs::bp::findGraph(*one.asset, "g1");
    REQUIRE(graph != nullptr);
    CHECK(graph->wires.empty());
    const gs::bp::Node* make = gs::bp::findNode(*graph, "n2");
    REQUIRE(make != nullptr);
    CHECK(make->data["count"] == 1);
    const gs::bp::NodeSpec spec = gs::bp::specOf(*one.asset, *graph, *make, context);
    CHECK(joined(spec.inputs) == "0");
}

TEST_CASE("R10: a wired list types the collection blocks that read it")
{
    const gs::bp::Context context = collectionContext();
    const nlohmann::json file = fileOf(
        nlohmann::json::array({graphOf(
            nlohmann::json::array({nodeOf("n1", "event.load"), nodeOf("n2", "var.get", {{"variable", "v1"}}),
                                   nodeOf("n3", "array.get"), nodeOf("n4", "array.make", {{"count", 2}}),
                                   nodeOf("n5", "var.get", {{"variable", "v2"}}),
                                   nodeOf("n6", "var.get", {{"variable", "v3"}}),
                                   nodeOf("n7", "var.get", {{"variable", "v4"}}), nodeOf("n8", "map.find")}),
            nlohmann::json::array({wireOf("n2", "value", "n3", "list"), wireOf("n5", "value", "n4", "0"),
                                   wireOf("n7", "value", "n8", "map")}))}),
        textVariable());
    gs::bp::Asset asset = assetOf(file);
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* get = gs::bp::findNode(*graph, "n3");
    const gs::bp::Node* make = gs::bp::findNode(*graph, "n4");
    const gs::bp::Node* find = gs::bp::findNode(*graph, "n8");
    REQUIRE(get != nullptr);
    REQUIRE(make != nullptr);
    REQUIRE(find != nullptr);
    CHECK(gs::bp::resolvedType(asset, *graph, *get, "list", context) == "list<text>");
    CHECK(gs::bp::resolvedType(asset, *graph, *get, "value", context) == "text");
    CHECK(gs::bp::resolvedType(asset, *graph, *make, "1", context) == "text");
    CHECK(gs::bp::resolvedType(asset, *graph, *find, "value", context) == "float");
    const gs::bp::Blueprint bp(std::make_shared<const gs::bp::Asset>(asset),
                               std::make_shared<const gs::bp::Context>(context));
    CHECK_FALSE(bp.check("n6", "value", "n4", "1").empty());
    CHECK(bp.check("n5", "value", "n4", "1").empty());
    CHECK_FALSE(bp.check("n2", "value", "n3", "index").empty());
    CHECK(bp.check("n5", "value", "n3", "index").empty());
    CHECK_FALSE(bp.check("n6", "value", "n3", "index").empty());
}

TEST_CASE("R10: a negative index literal is a problem")
{
    const gs::bp::Context context = collectionContext();
    const nlohmann::json file = fileOf(nlohmann::json::array({graphOf(nlohmann::json::array(
        {nodeOf("n1", "event.load"), nodeOf("n2", "array.get", nlohmann::json::object(), {{"index", -1}})}))}));
    const gs::bp::Blueprint bp = document(file, context);
    bool found = false;
    for (const gs::bp::Diagnostic& diagnostic : bp.diagnostics()) {
        if (diagnostic.code != "bp.collectionIndex") {
            continue;
        }
        found = true;
        CHECK(diagnostic.node == "n2");
        CHECK(diagnostic.pin == "index");
        CHECK(diagnostic.severity == gs::bp::Severity::Error);
        CHECK_FALSE(diagnostic.text.empty());
    }
    CHECK(found);
    const nlohmann::json fine = fileOf(nlohmann::json::array({graphOf(nlohmann::json::array(
        {nodeOf("n1", "event.load"), nodeOf("n2", "array.get", nlohmann::json::object(), {{"index", 0}})}))}));
    const gs::bp::Blueprint good = document(fine, context);
    for (const gs::bp::Diagnostic& diagnostic : good.diagnostics()) {
        CHECK(diagnostic.code != "bp.collectionIndex");
    }
}

TEST_CASE("R10: the collection blocks compile to their runtime calls")
{
    const gs::bp::Context context = collectionContext();
    const nlohmann::json file = fileOf(
        nlohmann::json::array({graphOf(
            nlohmann::json::array({nodeOf("n1", "event.load"), nodeOf("n2", "array.add"),
                                   nodeOf("n3", "array.make", {{"count", 2}}, {{"0", "a"}, {"1", "b"}}),
                                   nodeOf("n4", "array.get", nlohmann::json::object(), {{"index", 0}}),
                                   nodeOf("n5", "call.api", {{"member", "ui.toast"}}), nodeOf("n6", "map.make",
                                   {{"count", 1}}, {{"k0", "key"}, {"v0", "value"}}),
                                   nodeOf("n7", "map.find"), nodeOf("n8", "set.make", {{"count", 2}},
                                   {{"0", "a"}, {"1", "b"}}),
                                   nodeOf("n9", "set.union"), nodeOf("n10", "set.toArray"),
                                   nodeOf("n11", "array.slice", nlohmann::json::object(), {{"start", 0}, {"count", 1}})}),
            nlohmann::json::array({wireOf("n1", "then", "n2", "exec"), wireOf("n3", "result", "n2", "list"),
                                   wireOf("n2", "then", "n5", "exec"), wireOf("n4", "value", "n5", "message"),
                                   wireOf("n3", "result", "n4", "list"), wireOf("n6", "result", "n7", "map"),
                                   wireOf("n8", "result", "n9", "set"), wireOf("n8", "result", "n9", "source"),
                                   wireOf("n9", "result", "n10", "set"), wireOf("n3", "result", "n11", "list")}))}),
        textVariable());
    const gs::bp::CompileResult result =
        gs::bp::compile(assetOf(file), context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        MESSAGE(diagnostic.code << " " << diagnostic.graph << "/" << diagnostic.node << ": " << diagnostic.text);
    }
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.collections.listAdd(") != std::string::npos);
    CHECK(result.javascript.find("return { result: [\"a\", \"b\"] };") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listAt(") != std::string::npos);
    CHECK(result.javascript.find("new Map([[") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.mapFind(") != std::string::npos);
    CHECK(result.javascript.find("new Set([") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.setUnion(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.setToArray(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listSlice(") != std::string::npos);
}

TEST_CASE("R10: the list blocks have their pins")
{
    const gs::bp::Context context = collectionContext();
    struct Case {
        std::string_view type;
        std::string inputs;
        std::string outputs;
        bool pure = false;
    };
    const std::vector<Case> cases{
        {"list.random", "list", "value,index", true},
        {"list.first", "list", "value", true},
        {"list.last", "list", "value", true},
        {"list.isEmpty", "list", "result", true},
        {"list.sum", "list", "result", true},
        {"list.average", "list", "result", true},
        {"list.swap", "exec,list,a,b", "then", false},
        {"list.resize", "exec,list,size", "then", false},
    };
    for (const Case& one : cases) {
        CAPTURE(one.type);
        const gs::bp::NodeSpec spec = specOfType(context, one.type, nlohmann::json::object());
        CHECK(spec.known);
        CHECK(spec.pure == one.pure);
        CHECK(joined(spec.inputs) == one.inputs);
        CHECK(joined(spec.outputs) == one.outputs);
        CHECK_FALSE(spec.title.empty());
    }
    const gs::bp::NodeSpec random = specOfType(context, "list.random", nlohmann::json::object());
    CHECK(random.inputs[0].type == "list<any>");
    CHECK(random.outputs[0].type == "any");
    CHECK(random.outputs[1].type == "int");
    const gs::bp::NodeSpec sum = specOfType(context, "list.sum", nlohmann::json::object());
    CHECK(sum.outputs[0].type == "float");
    const gs::bp::NodeSpec swap = specOfType(context, "list.swap", nlohmann::json::object());
    CHECK(swap.tone == gs::bp::Tone::Action);
    CHECK(swap.inputs[1].type == "list<any>");
    CHECK(swap.inputs[2].type == "int");
}

TEST_CASE("R10: list elements follow the list that is wired")
{
    const gs::bp::Context context = collectionContext();
    const nlohmann::json file = fileOf(
        nlohmann::json::array({graphOf(
            nlohmann::json::array({nodeOf("n1", "event.load"), nodeOf("n2", "var.get", {{"variable", "v1"}}),
                                   nodeOf("n3", "list.first"), nodeOf("n4", "list.random"),
                                   nodeOf("n5", "list.resize")}),
            nlohmann::json::array({wireOf("n2", "value", "n3", "list"),
                                   wireOf("n2", "value", "n4", "list"),
                                   wireOf("n2", "value", "n5", "list")}))}),
        textVariable());
    gs::bp::Asset asset = assetOf(file);
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* first = gs::bp::findNode(*graph, "n3");
    const gs::bp::Node* random = gs::bp::findNode(*graph, "n4");
    REQUIRE(first != nullptr);
    REQUIRE(random != nullptr);
    CHECK(gs::bp::resolvedType(asset, *graph, *first, "list", context) == "list<text>");
    CHECK(gs::bp::resolvedType(asset, *graph, *first, "value", context) == "text");
    CHECK(gs::bp::resolvedType(asset, *graph, *random, "value", context) == "text");
}

TEST_CASE("R10: the list blocks compile to their runtime calls")
{
    const gs::bp::Context context = collectionContext();
    nlohmann::json file = fileOf(
        nlohmann::json::array({graphOf(
            nlohmann::json::array({nodeOf("n1", "event.load"), nodeOf("n2", "array.make", {{"count", 3}}),
                                   nodeOf("n3", "list.first"), nodeOf("n4", "list.last"),
                                   nodeOf("n5", "list.isEmpty"), nodeOf("n6", "list.sum"),
                                   nodeOf("n7", "list.average"), nodeOf("n8", "list.random"),
                                   nodeOf("n9", "list.swap"), nodeOf("n10", "list.resize"),
                                   nodeOf("n11", "call.api", {{"member", "ui.toast"}})}),
            nlohmann::json::array({wireOf("n1", "then", "n9", "exec"), wireOf("n9", "then", "n10", "exec"),
                                   wireOf("n10", "then", "n11", "exec"), wireOf("n2", "result", "n3", "list"),
                                   wireOf("n2", "result", "n4", "list"), wireOf("n2", "result", "n5", "list"),
                                   wireOf("n2", "result", "n6", "list"), wireOf("n2", "result", "n7", "list"),
                                   wireOf("n2", "result", "n8", "list"), wireOf("n2", "result", "n9", "list"),
                                   wireOf("n2", "result", "n10", "list")}))}),
        textVariable());
    file["graphs"][0]["nodes"][1]["values"] = {{"0", "a"}, {"1", "b"}, {"2", "c"}};
    file["graphs"][0]["nodes"][9]["values"] = {{"size", 0}};
    file["graphs"][0]["nodes"][10]["values"] = {{"message", "done"}};
    const gs::bp::CompileResult result =
        gs::bp::compile(assetOf(file), context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        MESSAGE(diagnostic.code << " " << diagnostic.graph << "/" << diagnostic.node << ": " << diagnostic.text);
    }
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.collections.listFirst(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listLast(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listIsEmpty(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listSum(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listAverage(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listRandom(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listSwap(") != std::string::npos);
    CHECK(result.javascript.find("__bp.collections.listResize(") != std::string::npos);
}

TEST_CASE("R10: the picker offers the list blocks in the list group")
{
    const gs::bp::Context context = englishContext();
    const gs::bp::Blueprint bp = document(
        fileOf(nlohmann::json::array({graphOf(nlohmann::json::array({nodeOf("n1", "event.load")}))})), context);
    const nlohmann::ordered_json entries = bp.catalog("g1", "", "", "");
    std::map<std::string, std::string, std::less<>> groups;
    std::map<std::string, std::string, std::less<>> titles;
    for (const nlohmann::ordered_json& entry : entries) {
        const std::string id = entry["id"].get<std::string>();
        groups[id] = entry["group"].get<std::string>();
        titles[id] = entry["title"].get<std::string>();
    }
    for (const char* id : {"list.random", "list.first", "list.last", "list.isEmpty", "list.sum", "list.average",
                           "list.swap", "list.resize"}) {
        CHECK_MESSAGE(groups[id] == "List", id);
    }
    CHECK(titles["list.random"] == "Random Item");
    CHECK(titles["list.first"] == "First");
    CHECK(titles["list.last"] == "Last");
    CHECK(titles["list.swap"] == "Swap");
    CHECK(titles["list.resize"] == "Resize");
}

TEST_CASE("R12: a count of a make block outside its range is refused with bp.countRange instead of clamped")
{
    const gs::bp::Context context = collectionContext();
    const gs::bp::NodeSpec tooFew = specOfType(context, "array.make", {{"count", 0}});
    CHECK(joined(tooFew.inputs) == "0");
    CHECK(tooFew.problem == "The count must be from 1 to 16");
    const gs::bp::NodeSpec tooMany = specOfType(context, "array.make", {{"count", 17}});
    CHECK(joined(tooMany.inputs) == "0");
    CHECK(tooMany.problem == "The count must be from 1 to 16");
    const gs::bp::NodeSpec pairs = specOfType(context, "map.make", {{"count", 9}});
    CHECK(pairs.inputs.empty());
    CHECK(pairs.problem == "The count must be from 0 to 8");
    const gs::bp::NodeSpec items = specOfType(context, "set.make", {{"count", -1}});
    CHECK(items.inputs.empty());
    CHECK(items.problem == "The count must be from 0 to 8");

    const nlohmann::json file = fileOf(
        nlohmann::json::array({graphOf(nlohmann::json::array({nodeOf("n1", "event.load"),
                                                             nodeOf("n2", "array.make", {{"count", 17}}),
                                                             nodeOf("n3", "map.make", {{"count", 99}})}))}));
    bool counted = false;
    bool bounded = false;
    for (const gs::bp::Diagnostic& each : gs::bp::validate(assetOf(file), context)) {
        if (each.code != "bp.countRange") {
            continue;
        }
        counted = counted || each.node == "n2";
        bounded = bounded || each.node == "n3";
    }
    CHECK(counted);
    CHECK(bounded);
}

