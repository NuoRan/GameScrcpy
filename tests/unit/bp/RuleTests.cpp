#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>
#include <gs/bp/Rules.h>
#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Json = nlohmann::json;

Json node(std::string id, std::string type, Json data = Json::object(), Json values = Json::object())
{
    return Json{{"id", std::move(id)}, {"type", std::move(type)}, {"x", 0}, {"y", 0}, {"data", std::move(data)},
                {"values", std::move(values)}, {"comment", ""}};
}

Json apiNode(std::string id, std::string member, Json values = Json::object())
{
    return node(std::move(id), "call.api", Json{{"member", std::move(member)}, {"overload", 0}}, std::move(values));
}

Json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return Json{{"from", Json::array({std::move(from), std::move(fromPin)})},
                {"to", Json::array({std::move(to), std::move(toPin)})}};
}

Json graph(std::string id, std::string kind = "event", std::string name = "G")
{
    return Json{{"id", std::move(id)}, {"kind", std::move(kind)}, {"name", std::move(name)}, {"nodes", Json::array()},
                {"wires", Json::array()}, {"comments", Json::array()}};
}

Json functionGraph(std::string id, std::string name = "Do", bool pure = false)
{
    Json made = graph(std::move(id), "function", std::move(name));
    made["public"] = false;
    made["pure"] = pure;
    made["category"] = "";
    made["description"] = "";
    made["inputs"] = Json::array();
    made["outputs"] = Json::array();
    made["locals"] = Json::array();
    return made;
}

Json variable(std::string id, std::string name, std::string type, Json def = nullptr)
{
    return Json{{"id", std::move(id)}, {"name", std::move(name)}, {"type", std::move(type)},
                {"default", std::move(def)}, {"category", ""}, {"description", ""}, {"keep", false},
                {"editable", false}, {"public", false}};
}

Json document(std::vector<Json> graphs)
{
    Json made{{"format", "gamescrcpy.blueprint"}, {"version", 1}, {"kind", "profile"}, {"variables", Json::array()},
              {"structs", Json::array()}, {"enums", Json::array()}, {"dispatchers", Json::array()},
              {"graphs", Json::array()}};
    for (Json& item : graphs) {
        made["graphs"].push_back(std::move(item));
    }
    return made;
}

void addNode(Json& target, Json made)
{
    target["nodes"].push_back(std::move(made));
}

void addWire(Json& target, Json made)
{
    target["wires"].push_back(std::move(made));
}

gs::bp::Asset make(const Json& source)
{
    return bp_test::parse(source.dump());
}

gs::bp::Connection connect(const gs::bp::Asset& made, const gs::bp::Context& context, std::string_view fromNode,
                           std::string_view fromPin, std::string_view toNode, std::string_view toPin)
{
    return gs::bp::checkConnection(made, made.graphs.front(), context,
                                   gs::bp::PinRef{std::string(fromNode), std::string(fromPin)},
                                   gs::bp::PinRef{std::string(toNode), std::string(toPin)});
}

bool hasCode(const std::vector<gs::bp::Diagnostic>& list, std::string_view code, std::string_view nodeId = {})
{
    return std::any_of(list.begin(), list.end(), [code, nodeId](const gs::bp::Diagnostic& item) {
        return std::string_view(item.code) == code && (nodeId.empty() || std::string_view(item.node) == nodeId);
    });
}

const gs::bp::Diagnostic* findCode(const std::vector<gs::bp::Diagnostic>& list, std::string_view code)
{
    for (const gs::bp::Diagnostic& item : list) {
        if (std::string_view(item.code) == code) {
            return &item;
        }
    }
    return nullptr;
}

std::vector<gs::bp::Diagnostic> diagnose(const Json& source)
{
    const gs::bp::Asset made = make(source);
    auto context = bp_test::context();
    return gs::bp::validate(made, *context);
}

class TestLabels final : public gs::bp::Labels
{
public:
    std::map<std::string, std::string, std::less<>> texts;

    [[nodiscard]] std::string text(std::string_view key) const override
    {
        const auto found = texts.find(key);
        return found == texts.end() ? std::string(key) : found->second;
    }
    [[nodiscard]] std::string english(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

TEST_CASE("R10: a second execution wire replaces the old one")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n3", "flow.branch", Json::object(), Json{{"condition", true}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n1", "then", "n3", "exec");
    CHECK(result.reason.empty());
    CHECK(result.join == gs::bp::Join::Plain);
    REQUIRE(result.replaced.has_value());
    CHECK(result.replaced->to.node == "n2");
    CHECK(!result.notice.empty());
}

TEST_CASE("R10: a second data wire replaces the old one")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n3", "var.get", Json{{"variable", "v3"}}));
    addNode(sheet, node("n4", "var.get", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n3", "value", "n2", "condition"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n4", "value", "n2", "condition");
    CHECK(result.join == gs::bp::Join::Plain);
    REQUIRE(result.replaced.has_value());
    CHECK(result.replaced->from.node == "n3");
    CHECK(!result.notice.empty());
}

TEST_CASE("R10: an int converts to text")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "ui.toast"));
    addNode(sheet, node("n3", "var.get", Json{{"variable", "v1"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v1", "count", "int", 0));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n3", "value", "n2", "message");
    CHECK(result.join == gs::bp::Join::Convert);
    CHECK(result.fromType == "int");
    CHECK(result.toType == "text");
    CHECK(!result.notice.empty());
}

TEST_CASE("R10: a point cannot go into a bool")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n2", "var.get", Json{{"variable", "v2"}}));
    Json full = document({sheet});
    full["variables"].push_back(variable("v2", "at", "point", Json{{"x", 0.5}, {"y", 0.5}}));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n2", "value", "n1", "condition");
    CHECK(result.join == gs::bp::Join::Refused);
    CHECK(result.reason == "reason:typeMismatch");
}

TEST_CASE("R10: a value from another event connects")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "event.load"));
    addNode(sheet, apiNode("n3", "ui.confirm", Json{{"question", "ok"}}));
    addNode(sheet, node("n4", "var.set", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n3", "exec"));
    addWire(sheet, wire("n2", "then", "n4", "exec"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n3", "result", "n4", "value");
    CHECK(result.reason.empty());
    CHECK(result.join == gs::bp::Join::Plain);
}

TEST_CASE("R10: a getter connects to any event")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "var.set", Json{{"variable", "v3"}}));
    addNode(sheet, node("n3", "var.get", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n3", "value", "n2", "value");
    CHECK(result.join == gs::bp::Join::Plain);
    CHECK(result.reason.empty());
}

TEST_CASE("R10: the same wire twice is refused")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n1", "then", "n2", "exec");
    CHECK(result.join == gs::bp::Join::Refused);
    CHECK(result.reason == "reason:alreadyConnected");
}

TEST_CASE("R10: an event has no input to connect to")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n2", "true", "n1", "exec");
    CHECK(result.join == gs::bp::Join::Refused);
    CHECK(result.reason == "reason:noPin");
}

TEST_CASE("R10: a node cannot be connected to itself")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "flow.branch", Json::object(), Json{{"condition", true}}));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n1", "true", "n1", "exec");
    CHECK(result.join == gs::bp::Join::Refused);
    CHECK(result.reason == "reason:self");
}

TEST_CASE("R10: an execution wire cannot go into a data pin")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n1", "then", "n2", "condition");
    CHECK(result.join == gs::bp::Join::Refused);
    CHECK(result.reason == "reason:kind");
}

TEST_CASE("R10: the pins may come in either order")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "ui.toast"));
    addNode(sheet, node("n3", "var.get", Json{{"variable", "v1"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v1", "count", "int", 0));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Connection result = connect(made, *context, "n2", "message", "n3", "value");
    CHECK(result.join == gs::bp::Join::Convert);
    CHECK(result.from.node == "n3");
    CHECK(result.to.node == "n2");
}

TEST_CASE("R10: a value from a branch that skipped the producer gets no warning")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, apiNode("n3", "ui.confirm", Json{{"question", "ok"}}));
    addNode(sheet, node("n4", "var.set", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n2", "false", "n3", "exec"));
    addWire(sheet, wire("n2", "true", "n4", "exec"));
    addWire(sheet, wire("n3", "result", "n4", "value"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Analysis analysis = gs::bp::analyse(made, made.graphs.front(), *context);
    CHECK(analysis.maybeUncomputed.empty());
    CHECK(analysis.reachable.count("n3") == std::size_t{1});
    const std::vector<gs::bp::Diagnostic> list = diagnose(full);
    CHECK(findCode(list, "bp.maybeUncomputed") == nullptr);
}

TEST_CASE("R10: a join of two events still lists both events and gives no warning")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "ui.confirm", Json{{"question", "ok"}}));
    addNode(sheet, node("n3", "event.load"));
    addNode(sheet, node("n4", "var.set", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n2", "then", "n4", "exec"));
    addWire(sheet, wire("n3", "then", "n4", "exec"));
    addWire(sheet, wire("n2", "result", "n4", "value"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Analysis analysis = gs::bp::analyse(made, made.graphs.front(), *context);
    CHECK(analysis.eventsOf.at("n2").size() == std::size_t{1});
    CHECK(analysis.eventsOf.at("n4").size() == std::size_t{2});
    CHECK(analysis.maybeUncomputed.empty());
    CHECK(findCode(diagnose(full), "bp.maybeUncomputed") == nullptr);
}

TEST_CASE("R10: a loop built from wires terminates")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n3", "flow.doOnce"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n2", "true", "n3", "exec"));
    addWire(sheet, wire("n3", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    const gs::bp::Analysis analysis = gs::bp::analyse(made, made.graphs.front(), *context);
    CHECK(analysis.reachable.count("n1") == std::size_t{1});
    CHECK(analysis.reachable.count("n2") == std::size_t{1});
    CHECK(analysis.reachable.count("n3") == std::size_t{1});
    CHECK(analysis.eventsOf.at("n3").count("n1") == std::size_t{1});
    CHECK(analysis.maybeUncomputed.empty());
}

TEST_CASE("R10: a pure node takes the events of the impure nodes around it")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "var.set", Json{{"variable", "v3"}}));
    addNode(sheet, node("n3", "var.get", Json{{"variable", "v3"}}));
    addNode(sheet, node("n4", "var.get", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n3", "value", "n2", "value"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const gs::bp::Asset made = make(full);
    auto context = bp_test::context();
    const gs::bp::Analysis analysis = gs::bp::analyse(made, made.graphs.front(), *context);
    CHECK(analysis.eventsOf.at("n2").count("n1") == std::size_t{1});
    CHECK(analysis.eventsOf.at("n3").count("n1") == std::size_t{1});
    CHECK(analysis.eventsOf.at("n4").empty());
}

TEST_CASE("R10: a required pin without a value is an error only when its type has no default")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "vision.find"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet}));
    const gs::bp::Diagnostic* found = findCode(list, "bp.requiredPin");
    REQUIRE(found != nullptr);
    CHECK(found->severity == gs::bp::Severity::Error);
    CHECK(found->graph == "g1");
    CHECK(found->node == "n2");
    CHECK(found->pin == "image");
    CHECK(!found->text.empty());
}

TEST_CASE("R10: an input whose type has a default needs no wire and no value")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "ui.toast"));
    addNode(sheet, node("n3", "flow.branch"));
    addNode(sheet, node("n4", "math.add", Json{{"count", 2}}));
    addNode(sheet, apiNode("n5", "vision.findColor"));
    addNode(sheet, node("n6", "struct.break", Json{{"struct", "s1"}}));
    addNode(sheet, node("n7", "struct.make", Json{{"struct", "s1"}}));
    addNode(sheet, node("n8", "flow.switch", Json{{"on", "enum:e1"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    Json full = document({sheet});
    const Json fields = Json::array(
        {Json{{"id", "name"}, {"name", "name"}, {"type", "text"}, {"default", ""}},
         Json{{"id", "points"}, {"name", "points"}, {"type", "float"}, {"default", 0.0}}});
    full["structs"].push_back(Json{{"id", "s1"}, {"name", "Score"}, {"fields", fields}});
    full["enums"].push_back(Json{{"id", "e1"}, {"name", "Mode"}, {"options", Json::array({"Easy", "Hard"})}});
    const std::vector<gs::bp::Diagnostic> list = diagnose(full);
    for (const gs::bp::Diagnostic& diagnostic : list) {
        INFO(diagnostic.code << " " << diagnostic.node << "/" << diagnostic.pin);
        CHECK(diagnostic.code != "bp.requiredPin");
    }
    for (const gs::bp::Diagnostic& diagnostic : list) {
        INFO(diagnostic.code << " " << diagnostic.text);
        CHECK(diagnostic.severity != gs::bp::Severity::Error);
    }
}

TEST_CASE("R10: an input whose type has no default still needs a value")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "vision.onChange"));
    addNode(sheet, node("n3", "struct.break", Json{{"struct", "s1"}}));
    Json full = document({sheet});
    full["structs"].push_back(
        Json{{"id", "s1"},
             {"name", "Loose"},
             {"fields", Json::array({Json{{"id", "picture"}, {"name", "picture"}, {"type", "image"}}})}});
    const std::vector<gs::bp::Diagnostic> list = diagnose(full);
    CHECK(hasCode(list, "bp.requiredPin", "n2"));
    CHECK(hasCode(list, "bp.requiredPin", "n3"));
}

TEST_CASE("R10: a missing component is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.control", Json{{"control", "ghost"}, {"event", "onPressed"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingControl", "n1"));
}

TEST_CASE("R10: a missing variable is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "var.get", Json{{"variable", "nope"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingVariable", "n1"));
}

TEST_CASE("R12: a block with nothing chosen says to choose, and a missing one names what is gone")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "var.get"));
    addNode(sheet, node("n2", "var.get", Json{{"variable", "nope"}}));
    addNode(sheet, node("n3", "event.control", Json{{"event", "onPressed"}}));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet}));
    CHECK(hasCode(list, "bp.noChoice", "n1"));
    const gs::bp::Diagnostic* gone = findCode(list, "bp.missingVariable");
    REQUIRE(gone != nullptr);
    CHECK(gone->node == "n2");
    REQUIRE(gone->args.size() == std::size_t{1});
    CHECK(gone->args.front() == "nope");
    CHECK(gone->text == "The variable “nope” does not exist");
    CHECK(hasCode(list, "bp.noControl", "n3"));

    Json made = graph("g1");
    addNode(made, node("n1", "flow.machine", Json{{"machine", "m9"}}));
    const std::vector<gs::bp::Diagnostic> machines = diagnose(document({made}));
    const gs::bp::Diagnostic* machine = findCode(machines, "bp.missingMachine");
    REQUIRE(machine != nullptr);
    CHECK(machine->text == "The state machine “m9” does not exist");
}

TEST_CASE("R10: a missing function is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "call.function", Json{{"function", "f9"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingFunction", "n1"));
}

TEST_CASE("R10: a missing custom event is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "call.event", Json{{"event", "n9"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingEvent", "n1"));
}

TEST_CASE("R10: a missing dispatcher is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "dispatcher.call", Json{{"dispatcher", "d9"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingDispatcher", "n1"));
}

TEST_CASE("R10: a missing struct is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "struct.make", Json{{"struct", "t9"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingType", "n1"));
}

TEST_CASE("R10: a missing library member is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "call.library", Json{{"file", "library.gsbp"}, {"name", "nope"}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingExternal", "n1"));
}

TEST_CASE("R10: a deprecated code function warns where it is used and an ignored @pure reports it")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "call.library", Json{{"file", "library.ts"}, {"name", "old"}}));
    addNode(sheet, node("n2", "call.library", Json{{"file", "library.ts"}, {"name", "older"}}));
    addNode(sheet, node("n3", "call.library", Json{{"file", "library.ts"}, {"name", "waitThen"}}));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    gs::bp::External old;
    old.file = "library.ts";
    old.name = "old";
    old.signature.deprecated = true;
    old.signature.deprecatedNote = "use fresh instead";
    gs::bp::External older;
    older.file = "library.ts";
    older.name = "older";
    older.signature.deprecated = true;
    gs::bp::External waitThen;
    waitThen.file = "library.ts";
    waitThen.name = "waitThen";
    waitThen.signature.latent = true;
    waitThen.signature.pureIgnored = true;
    context->external = {old, older, waitThen};

    const std::vector<gs::bp::Diagnostic> list = gs::bp::validate(made, *context);
    const gs::bp::Diagnostic* note = findCode(list, "bp.deprecated");
    REQUIRE(note != nullptr);
    CHECK(note->severity == gs::bp::Severity::Warning);
    CHECK(note->node == "n1");
    CHECK(note->text == "“old” is deprecated: use fresh instead");
    bool bare = false;
    for (const gs::bp::Diagnostic& item : list) {
        if (item.code == "bp.deprecatedNoNote" && item.node == "n2") {
            bare = item.text == "“older” is deprecated";
        }
    }
    CHECK(bare);
    const gs::bp::Diagnostic* waits = findCode(list, "bp.pureLatent");
    REQUIRE(waits != nullptr);
    CHECK(waits->severity == gs::bp::Severity::Warning);
    CHECK(waits->node == "n3");
    CHECK(waits->text == "“waitThen” waits, so it cannot be pure");
}

TEST_CASE("R10: a one-line @deprecated note reaches the warning of the block that uses it")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "call.library", Json{{"file", "library.ts"}, {"name", "oldAdd"}}));
    addNode(sheet, node("n2", "call.library", Json{{"file", "library.ts"}, {"name", "addTwo"}}));
    auto context = bp_test::context();
    context->external = gs::bp::codeLibraryFunctions(
        "/** Adds the old way. @deprecated Use Add Two. */\n"
        "export function oldAdd(): number { return 1; }\n"
        "\n"
        "/** Adds. */\n"
        "export function addTwo(): number { return 2; }\n");

    const std::vector<gs::bp::Diagnostic> list = gs::bp::validate(make(document({sheet})), *context);
    REQUIRE_FALSE(hasCode(list, "bp.missingExternal"));
    const gs::bp::Diagnostic* note = findCode(list, "bp.deprecated");
    REQUIRE(note != nullptr);
    CHECK(note->severity == gs::bp::Severity::Warning);
    CHECK(note->node == "n1");
    CHECK(note->text == "“oldAdd” is deprecated: Use Add Two.");
    for (const gs::bp::Diagnostic& item : list) {
        CHECK(item.node != "n2");
    }
}


TEST_CASE("R10: an unknown node type is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "zeta.nope"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet}));
    const gs::bp::Diagnostic* found = findCode(list, "bp.unknownNode");
    REQUIRE(found != nullptr);
    CHECK(found->node == "n1");
}

TEST_CASE("R11: an unknown node is one problem whose sentence names its type")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "no.such.node"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    context->labels = nullptr;

    const std::vector<gs::bp::Diagnostic> rules = gs::bp::validate(made, *context);
    REQUIRE(rules.size() == std::size_t{1});
    CHECK(rules[0].code == "bp.unknownNode");
    CHECK(rules[0].node == "n2");
    CHECK(rules[0].text == "This version does not know the node “no.such.node”");

    const gs::bp::CompileResult compiled =
        gs::bp::compile(made, *context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    CHECK_FALSE(compiled.ok);
    CHECK(compiled.javascript.empty());
    std::size_t unknown = 0;
    for (const gs::bp::Diagnostic& item : compiled.diagnostics) {
        if (item.code == "bp.unknownNode") {
            ++unknown;
        }
    }
    CHECK(unknown == std::size_t{1});
}

TEST_CASE("R10: a bad wire type is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n2", "var.get", Json{{"variable", "v2"}}));
    addWire(sheet, wire("n2", "value", "n1", "condition"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v2", "at", "point", Json{{"x", 0.5}, {"y", 0.5}}));
    const std::vector<gs::bp::Diagnostic> list = diagnose(full);
    const gs::bp::Diagnostic* found = findCode(list, "bp.typeMismatch");
    REQUIRE(found != nullptr);
    CHECK(found->node == "n1");
    CHECK(found->pin == "condition");
}

TEST_CASE("R10: an impure node in a pure function is an error")
{
    Json sheet = functionGraph("f1", "Do", true);
    addNode(sheet, node("n1", "function.entry"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.impureInPure", "n2"));
}

TEST_CASE("R10: a break outside a loop is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.break"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    CHECK(hasCode(diagnose(document({sheet})), "bp.breakOutsideLoop", "n2"));
}

TEST_CASE("R10: a break inside a loop body is fine")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.forEach", Json::object(), Json{{"list", Json::array()}}));
    addNode(sheet, node("n3", "flow.break"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n2", "body", "n3", "exec"));
    CHECK(!hasCode(diagnose(document({sheet})), "bp.breakOutsideLoop"));
}

TEST_CASE("R10: a default action that is not first is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.control", Json{{"control", "holdF"}, {"event", "onPressed"}}));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n3", "default.action"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n2", "true", "n3", "exec"));
    CHECK(hasCode(diagnose(document({sheet})), "bp.defaultActionNotFirst", "n3"));
}

TEST_CASE("R10: a name that is not an identifier is an error")
{
    Json full = document(std::vector<Json>{});
    full["variables"].push_back(variable("v1", "1bad", "int", 0));
    CHECK(hasCode(diagnose(full), "bp.badName"));
}

TEST_CASE("R10: a duplicated name is an error")
{
    Json full = document(std::vector<Json>{});
    full["variables"].push_back(variable("v1", "dup", "int", 0));
    full["variables"].push_back(variable("v2", "dup", "int", 0));
    CHECK(hasCode(diagnose(full), "bp.duplicateName"));
}

TEST_CASE("R10: a function without exactly one entry is an error")
{
    Json sheet = functionGraph("f1", "Do", false);
    addNode(sheet, node("n1", "flow.branch", Json::object(), Json{{"condition", true}}));
    CHECK(hasCode(diagnose(document({sheet})), "bp.entryCount"));
}

TEST_CASE("R10: a value that some path did not compute is not a warning")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, node("n2", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, apiNode("n3", "ui.confirm", Json{{"question", "ok"}}));
    addNode(sheet, node("n4", "var.set", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    addWire(sheet, wire("n2", "false", "n3", "exec"));
    addWire(sheet, wire("n2", "true", "n4", "exec"));
    addWire(sheet, wire("n3", "result", "n4", "value"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    const std::vector<gs::bp::Diagnostic> list = diagnose(full);
    CHECK(findCode(list, "bp.maybeUncomputed") == nullptr);
    CHECK(std::ranges::none_of(list, [](const gs::bp::Diagnostic& item) {
        return item.pin == "value" && item.severity == gs::bp::Severity::Warning;
    }));
}

TEST_CASE("R10: a node that no path reaches is not a problem")
{
    Json sheet = graph("g1");
    addNode(sheet, apiNode("n1", "ui.toast", Json{{"message", "hi"}}));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet}));
    CHECK_FALSE(hasCode(list, "bp.unreachable"));
    CHECK(list.empty());
}

TEST_CASE("R10: an event with nothing after it is not a problem")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet}));
    CHECK_FALSE(hasCode(list, "bp.emptyEvent"));
    CHECK(list.empty());
}

TEST_CASE("R10: a ghost event is not checked")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.control", Json{{"control", "gone"}, {"event", "onNothing"}, {"ghost", true}}));
    addNode(sheet, node("n2", "zeta.nope", Json{{"ghost", true}}));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet}));
    CHECK(list.empty());

    Json real = graph("g1");
    addNode(real, node("n1", "event.control", Json{{"control", "gone"}, {"event", "onNothing"}}));
    addNode(real, node("n2", "zeta.nope"));
    const std::vector<gs::bp::Diagnostic> problems = diagnose(document({real}));
    CHECK(hasCode(problems, "bp.missingControl", "n1"));
    CHECK(hasCode(problems, "bp.unknownNode", "n2"));
}

TEST_CASE("R10: a new blueprint opens with no problems")
{
    for (const gs::bp::AssetKind kind : {gs::bp::AssetKind::Profile, gs::bp::AssetKind::Task,
                                        gs::bp::AssetKind::Component}) {
        auto context = bp_test::context();
        const gs::bp::Asset made = gs::bp::Blueprint::starter(kind, *context);
        const std::vector<gs::bp::Diagnostic> list = gs::bp::validate(made, *context);
        INFO(static_cast<int>(kind));
        CHECK(list.empty());
    }
    auto control = bp_test::context("controls/holdF.gsbp");
    const gs::bp::Asset starter = gs::bp::Blueprint::starter(gs::bp::AssetKind::Control, *control);
    CHECK(gs::bp::validate(starter, *control).empty());
    auto camera = bp_test::context("controls/camera.gsbp");
    const gs::bp::Asset looked = gs::bp::Blueprint::starter(gs::bp::AssetKind::Control, *camera);
    REQUIRE_FALSE(looked.graphs.empty());
    CHECK_FALSE(looked.graphs.front().nodes.empty());
    CHECK_FALSE(gs::bp::isGhost(looked.graphs.front().nodes.front()));
    CHECK(gs::bp::validate(looked, *camera).empty());
}

TEST_CASE("R10: a wire to a node that is gone is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addWire(sheet, wire("n1", "then", "n9", "exec"));
    CHECK(hasCode(diagnose(document({sheet})), "bp.missingPin"));
}

TEST_CASE("R10: a wire between two inputs is an error")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "flow.branch", Json::object(), Json{{"condition", true}}));
    addNode(sheet, node("n2", "var.set", Json{{"variable", "v3"}}));
    addWire(sheet, wire("n1", "condition", "n2", "value"));
    Json full = document({sheet});
    full["variables"].push_back(variable("v3", "flag", "bool", false));
    CHECK(hasCode(diagnose(full), "bp.badWire"));
}

TEST_CASE("R10: diagnostics keep graph and node order")
{
    Json first = graph("g1");
    addNode(first, apiNode("n1", "vision.find"));
    addNode(first, node("n2", "zeta.nope"));
    Json second = graph("g2");
    addNode(second, node("n3", "event.load"));
    addNode(second, node("n4", "zeta.nope"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({first, second}));
    REQUIRE(list.size() == std::size_t{3});
    CHECK(list[0].graph == "g1");
    CHECK(list[0].node == "n1");
    CHECK(list[0].code == "bp.requiredPin");
    CHECK(list[1].graph == "g1");
    CHECK(list[1].code == "bp.unknownNode");
    CHECK(list[1].node == "n2");
    CHECK(list[2].graph == "g2");
    CHECK(list[2].code == "bp.unknownNode");
    CHECK(list[2].node == "n4");
}

TEST_CASE("R12: a rule sentence comes from the template table, not from a label table")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "event.load"));
    addNode(sheet, apiNode("n2", "vision.find"));
    addWire(sheet, wire("n1", "then", "n2", "exec"));
    const gs::bp::Asset made = make(document({sheet}));
    auto context = bp_test::context();
    TestLabels labels;
    labels.texts["param:vision.find.image"] = "Image";
    labels.texts["diag:requiredPin"] = "MISSING";
    context->labels = &labels;
    const std::vector<gs::bp::Diagnostic> list = gs::bp::validate(made, *context);
    const gs::bp::Diagnostic* found = findCode(list, "bp.requiredPin");
    REQUIRE(found != nullptr);
    CHECK(found->text == "“Image” needs a value or a wire");
    REQUIRE(found->args.size() == std::size_t{1});
    CHECK(found->args.front() == "Image");
}

}

TEST_CASE("R10: a macro needs an execution input and an execution output")
{
    Json macro = graph("x1", "macro");
    macro["inputs"] = Json::array();
    macro["outputs"] = Json::array();
    addNode(macro, node("n1", "macro.entry"));
    addNode(macro, node("n2", "macro.exit"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({graph("g1"), macro}));
    CHECK(hasCode(list, "bp.macroShape", ""));
    CHECK_FALSE(hasCode(list, "bp.entryCount"));
}

TEST_CASE("R10: a macro that uses itself directly or through another is an error")
{
    Json first = graph("x1", "macro");
    first["inputs"] = Json{{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}};
    first["outputs"] = Json{{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}};
    addNode(first, node("n1", "macro.entry"));
    addNode(first, node("n2", "macro.exit"));
    addNode(first, node("n3", "call.macro", Json{{"macro", "x2"}}));
    addWire(first, wire("n1", "p1", "n3", "p1"));
    addWire(first, wire("n3", "p2", "n2", "p2"));
    Json second = graph("x2", "macro");
    second["inputs"] = Json{{{"id", "p3"}, {"name", "Exec"}, {"type", "exec"}}};
    second["outputs"] = Json{{{"id", "p4"}, {"name", "Completed"}, {"type", "exec"}}};
    addNode(second, node("n4", "macro.entry"));
    addNode(second, node("n5", "macro.exit"));
    addNode(second, node("n6", "call.macro", Json{{"macro", "x1"}}));
    addWire(second, wire("n4", "p3", "n6", "p1"));
    addWire(second, wire("n6", "p2", "n5", "p4"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({graph("g1"), first, second}));
    const gs::bp::Diagnostic* found = findCode(list, "bp.macroRecursion");
    REQUIRE(found != nullptr);
    CHECK(found->text.find("uses itself") != std::string::npos);
}

TEST_CASE("R10: a macro may not hold events and a call to a missing macro is reported")
{
    Json macro = graph("x1", "macro");
    macro["inputs"] = Json{{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}};
    macro["outputs"] = Json{{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}};
    addNode(macro, node("n1", "macro.entry"));
    addNode(macro, node("n2", "macro.exit"));
    addNode(macro, node("n3", "event.load"));
    addWire(macro, wire("n1", "p1", "n2", "p2"));
    Json sheet = graph("g1");
    addNode(sheet, node("n10", "call.macro", Json{{"macro", "x9"}}));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet, macro}));
    CHECK(hasCode(list, "bp.eventInNested", "n3"));
    CHECK(hasCode(list, "bp.missingMacro", "n10"));
}

TEST_CASE("R10: a collapsed graph needs its tunnel and no events, and its node must point at it")
{
    Json sheet = graph("g1");
    addNode(sheet, node("n1", "graph.collapsed", Json{{"graph", "y2"}}));
    Json nested = graph("y1", "collapsed");
    nested["owner"] = "n1";
    addNode(nested, node("n2", "tunnel.entry"));
    addNode(nested, node("n3", "event.load"));
    const std::vector<gs::bp::Diagnostic> list = diagnose(document({sheet, nested}));
    CHECK(hasCode(list, "bp.eventInNested", "n3"));
    CHECK(hasCode(list, "bp.missingCollapsed", "n1"));
    CHECK_FALSE(hasCode(list, "bp.entryCount"));
}

TEST_CASE("R10: a component's public custom event may not hide a member of its component")
{
    Json component = document({graph("g1")});
    component["kind"] = "component";
    component["component"] = Json{{"name", "Part"}, {"description", ""}, {"icon", "pin"}, {"category", ""},
                                  {"base", "builtin:none"}};
    addNode(component["graphs"][0],
            node("n1", "event.custom", Json{{"name", "props"}, {"public", true}, {"params", Json::array()}}));
    addNode(component["graphs"][0],
            node("n2", "event.custom", Json{{"name", "pressed"}, {"public", true}, {"params", Json::array()}}));
    addNode(component["graphs"][0],
            node("n3", "event.custom", Json{{"name", "quiet"}, {"public", false}, {"params", Json::array()}}));
    const gs::bp::Asset made = make(component);
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("component.gsbp");
    const std::vector<gs::bp::Diagnostic> list = gs::bp::validate(made, *context);
    CHECK(hasCode(list, "bp.duplicateName", "n1"));
    CHECK_FALSE(hasCode(list, "bp.duplicateName", "n2"));
    CHECK_FALSE(hasCode(list, "bp.duplicateName", "n3"));
}

