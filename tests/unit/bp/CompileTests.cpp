#include "Fixture.h"

#include <gs/bp/Blueprint.h>
#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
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

nlohmann::json eventGraph(std::string id, nlohmann::json nodes, nlohmann::json wires)
{
    return {{"id", std::move(id)},
            {"kind", "event"},
            {"name", "事件图"},
            {"nodes", std::move(nodes)},
            {"wires", std::move(wires)},
            {"comments", nlohmann::json::array()}};
}

nlohmann::json fileOf(nlohmann::json graphs, std::string kind = "profile", nlohmann::json variables = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", std::move(kind)},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

nlohmann::json logNodes()
{
    return nlohmann::json::array(
        {node("n1", "event.load"),
         node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"hello"}}})});
}

nlohmann::json logWires()
{
    return nlohmann::json::array({wire("n1", "then", "n2", "exec")});
}

gs::bp::CompileResult compileOf(const nlohmann::json& file, std::string module = "logic.gsbp")
{
    const gs::bp::CompileOptions options{.module = module, .debug = false};
    return gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(module), options);
}

bool anyError(const std::vector<gs::bp::Diagnostic>& diagnostics)
{
    for (const gs::bp::Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.severity == gs::bp::Severity::Error) {
            return true;
        }
    }
    return false;
}

class TempFolder
{
public:
    TempFolder()
    {
        static int count = 0;
        m_root = std::filesystem::temp_directory_path() / ("gs_bp_compile_" + std::to_string(++count));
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

}

TEST_CASE("R10: one blueprint always compiles to the same text, with the module's shape")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph("g1", logNodes(), logWires())}));
    const gs::bp::CompileResult first = compileOf(file);
    INFO((first.diagnostics.empty() ? std::string() : first.diagnostics.front().text));
    REQUIRE(first.ok);
    const gs::bp::CompileResult second = compileOf(file);
    CHECK(first.javascript == second.javascript);
    CHECK(first.javascript.starts_with("const __bp = globalThis.__bp;\n"));
    CHECK(first.javascript.find("async function __bpGg1(__f, __r, __id, __pin, __x) {") != std::string::npos);
    CHECK(first.javascript.find("case \"n2\": {") != std::string::npos);
    CHECK(first.javascript.find("globalThis.log.info(...[\"hello\"])") != std::string::npos);
    CHECK(first.javascript.find("__bp.task(") != std::string::npos);
    CHECK(first.javascript.find("\n\n") == std::string::npos);
}

TEST_CASE("R10: a blueprint with errors gives no JavaScript and keeps the diagnostics")
{
    nlohmann::json nodes = logNodes();
    nodes.push_back(node("n3", "no.such.node"));
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph("g1", nodes, logWires())}));
    const gs::bp::CompileResult result = compileOf(file);
    CHECK_FALSE(result.ok);
    CHECK(result.javascript.empty());
    CHECK(anyError(result.diagnostics));
}

TEST_CASE("R10: declarations list the public functions, events and dispatchers")
{
    nlohmann::json function = {{"id", "f1"},
                               {"kind", "function"},
                               {"name", "连招"},
                               {"public", true},
                               {"pure", false},
                               {"inputs", {{{"id", "p1"}, {"name", "次数"}, {"type", "int"}}}},
                               {"outputs", {{{"id", "p2"}, {"name", "放完了"}, {"type", "bool"}}}},
                               {"locals", nlohmann::json::array()},
                               {"nodes", nlohmann::json::array()},
                               {"wires", nlohmann::json::array()},
                               {"comments", nlohmann::json::array()}};
    const nlohmann::json body = nlohmann::json::array({node("n1", "function.entry"),
                                                       node("n2", "function.return", nlohmann::json::object(),
                                                            {{"p2", true}})});
    function["nodes"] = body;
    function["wires"] = nlohmann::json::array({wire("n1", "then", "n2", "exec")});
    const nlohmann::json file = fileOf(nlohmann::json::array({function}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations.find("export declare function 连招(次数: number): { 放完了: boolean };")
          != std::string::npos);
    CHECK(result.javascript.find("const __bpEff1 = (...__a) => __bpFf1(__bp.child(__bp.frame(")
          != std::string::npos);
    CHECK(result.javascript.find("export { __bpEff1 as 连招 };") != std::string::npos);
    CHECK(result.javascript.find("function __bpFf1(__f, 次数) {") != std::string::npos);
}

TEST_CASE("R10: a public dispatcher compiles to a callable that also has emit, on and off")
{
    nlohmann::json file = fileOf(nlohmann::json::array({eventGraph("g1", logNodes(), logWires())}));
    file["dispatchers"] = nlohmann::json::array(
        {{{"id", "d1"},
          {"name", "changed"},
          {"public", true},
          {"params",
           {{{"id", "p1"}, {"name", "on"}, {"type", "bool"}}, {{"id", "p2"}, {"name", "by"}, {"type", "text"}}}}},
         {{"id", "d2"}, {"name", "pinged"}, {"public", true}, {"params", nlohmann::json::array()}},
         {{"id", "d3"}, {"name", "hidden"}, {"public", false}, {"params", nlohmann::json::array()}}});
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("const __bpPdd1 = __bp.publicDispatcher(__bpDd1);") != std::string::npos);
    CHECK(result.javascript.find("const __bpPdd2 = __bp.publicDispatcher(__bpDd2);") != std::string::npos);
    CHECK(result.javascript.find("__bpPdd3") == std::string::npos);
    CHECK(result.javascript.find("export { __bpPdd1 as changed };") != std::string::npos);
    CHECK(result.declarations.find("export declare const changed: ((on: boolean, by: string) => void) & "
                                   "Dispatcher<[on: boolean, by: string]>;")
          != std::string::npos);
    CHECK(result.declarations.find("export declare const pinged: (() => void) & Dispatcher<[]>;")
          != std::string::npos);
    CHECK(result.declarations.find("hidden") == std::string::npos);
}

TEST_CASE("R10: a function without a latent node is not async and one with it is")
{
    nlohmann::json plain = {{"id", "f1"},
                            {"kind", "function"},
                            {"name", "plain"},
                            {"public", false},
                            {"pure", false},
                            {"inputs", nlohmann::json::array()},
                            {"outputs", nlohmann::json::array()},
                            {"locals", nlohmann::json::array()},
                            {"nodes", nlohmann::json::array({node("n1", "function.entry"),
                                                             node("n2", "call.api",
                                                                  {{"member", "log.info"}},
                                                                  {{"values", {"a"}}})})},
                            {"wires", nlohmann::json::array({wire("n1", "then", "n2", "exec")})},
                            {"comments", nlohmann::json::array()}};
    nlohmann::json waiting = plain;
    waiting["id"] = "f2";
    waiting["name"] = "waiting";
    waiting["nodes"] = nlohmann::json::array(
        {node("n3", "function.entry"),
         node("n4", "flow.delay", nlohmann::json::object(), {{"duration", 10}}),
         node("n5", "call.api", {{"member", "log.info"}}, {{"values", {"b"}}})});
    waiting["wires"] = nlohmann::json::array({wire("n3", "then", "n4", "exec"), wire("n4", "then", "n5", "exec")});
    const gs::bp::CompileResult result =
        compileOf(fileOf(nlohmann::json::array({plain, waiting})));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("function __bpFf1(__f) {") != std::string::npos);
    CHECK(result.javascript.find("async function __bpFf2(__f) {") != std::string::npos);
    CHECK(result.javascript.find("__bp.delay(__f, \"n4\", 10, false)") != std::string::npos);
}

TEST_CASE("R10: sequence, loops and break use the runtime helpers")
{
    nlohmann::json nodes = nlohmann::json::array(
        {node("n1", "event.load"),
         node("n2", "flow.sequence", {{"count", 2}}),
         node("n3", "call.api", {{"member", "log.info"}}, {{"values", {"a"}}}),
         node("n4", "call.api", {{"member", "log.info"}}, {{"values", {"b"}}}),
         node("n6", "flow.forEach", nlohmann::json::object(), {{"list", {"x", "y"}}}),
         node("n7", "flow.while", nlohmann::json::object(), {{"condition", true}}),
         node("n8", "flow.break")});
    nlohmann::json wires = nlohmann::json::array({wire("n1", "then", "n2", "exec"),
                                                 wire("n2", "o0", "n3", "exec"),
                                                 wire("n2", "o1", "n4", "exec"),
                                                 wire("n4", "then", "n6", "exec"),
                                                 wire("n6", "body", "n7", "exec"),
                                                 wire("n7", "body", "n8", "exec")});
    const gs::bp::CompileResult result =
        compileOf(fileOf(nlohmann::json::array({eventGraph("g1", nodes, wires)})));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("await __bp.sequence(__r, [") != std::string::npos);
    CHECK(result.javascript.find("__l[Symbol.iterator]") != std::string::npos);
    CHECK(result.javascript.find("await __bp.turn(__r, (__q) => ") != std::string::npos);
    CHECK(result.javascript.find("__bp.break(__r);") != std::string::npos);
    CHECK(result.javascript.find("if (__bp.stopped(__r)) return;") != std::string::npos);
}

TEST_CASE("R10: the debug variant starts with __gsFor and probes node ids")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph("g1", logNodes(), logWires())}));
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(),
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = true});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("const __gs = __gsFor(\"logic.gsbp\");") != std::string::npos);
    CHECK(result.javascript.find("__gs.enter(\"g1\")") != std::string::npos);
    CHECK(result.javascript.find("__gs.probe(\"n2\", {") != std::string::npos);
    CHECK(result.javascript.find("__gs.exit(__gsf);") != std::string::npos);
}

TEST_CASE("R10: in the debug variant an input from a node that has not run is probed as it is")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "count"}, {"type", "int"}, {"default", 1}}});
    nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1", nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "var.set", {{"variable", "v1"}}, {{"value", 5}}),
                               node("n3", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n3", "exec"),
                               wire("n2", "result", "n3", "message")}))}), "profile", variables);
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(),
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = true});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__gs.probe(\"n3\", { \"message\": __bp.raw(__f, \"n2\", \"result\"), })")
          != std::string::npos);
}

TEST_CASE("R10: a component compiles to a class with props, setup and overrides")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "开镜中"}, {"type", "bool"}, {"default", false}, {"editable", true}},
         {{"id", "v2"}, {"name", "count"}, {"type", "int"}, {"default", 2}}});
    nlohmann::json nodes = nlohmann::json::array({node("n1", "event.ready"),
                                                  node("n2", "var.get", {{"variable", "v1"}}),
                                                  node("n3", "call.api", {{"member", "log.info"}},
                                                       {{"values", {true}}})});
    nlohmann::json overrideNodes = nlohmann::json::array({node("n4", "event.override", {{"event", "onPress"}}),
                                                          node("n5", "call.api", {{"member", "log.info"}},
                                                               {{"values", {"pressed"}}})});
    nlohmann::json graphs = nlohmann::json::array(
        {eventGraph("g1", nodes, nlohmann::json::array({wire("n1", "then", "n3", "exec")})),
         eventGraph("g2", overrideNodes, nlohmann::json::array({wire("n4", "then", "n5", "exec")}))});
    nlohmann::json file = fileOf(graphs, "component", variables);
    file["component"] = {{"name", "按住切换"}, {"description", ""}, {"icon", "hold"}, {"category", ""},
                         {"base", "builtin:Hold"}};
    const gs::bp::CompileResult result = compileOf(file, "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("export default class ") != std::string::npos);
    CHECK(result.javascript.find("extends globalThis.Hold {") != std::string::npos);
    CHECK(result.javascript.find("static props = {") != std::string::npos);
    CHECK(result.javascript.find("开镜中: { kind: \"toggle\", value: false, label: \"开镜中\" },") != std::string::npos);
    CHECK(result.javascript.find("__bpvv1 = this.props[\"开镜中\"];") != std::string::npos);
    CHECK(result.javascript.find("setup() {") != std::string::npos);
    CHECK(result.javascript.find("onPress(__first, __options) {") != std::string::npos);
    CHECK(result.javascript.find("return super.onPress(__first, __options);") != std::string::npos);
}

TEST_CASE("R10: a task compiles to a Task subclass whose run starts the task events")
{
    nlohmann::json nodes = nlohmann::json::array(
        {node("n1", "event.task"), node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"tick"}}})});
    const gs::bp::CompileResult result = compileOf(
        fileOf(nlohmann::json::array({eventGraph("g1", nodes, nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}),
                "task"),
        "task.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("export default class __bpTask extends globalThis.Task {") != std::string::npos);
    CHECK(result.javascript.find("async run(__ctx) {") != std::string::npos);
    CHECK(result.javascript.find("__bpGg1(__f0, __bp.path(__f0), \"n1\", \"\", __ctx);") != std::string::npos);
}

TEST_CASE("R10: compileFolder lists the folder's blueprints and reports the unreadable ones")
{
    TempFolder folder;
    const nlohmann::json good = fileOf(nlohmann::json::array({eventGraph("g1", logNodes(), logWires())}));
    folder.write("logic.gsbp", good.dump());
    folder.write("controls/holdF.gsbp", good.dump());
    folder.write("notes.txt", "not a blueprint");
    folder.write("broken.gsbp", "{ this is not json");
    const std::vector<std::string> modules = gs::bp::blueprintModules(folder.path());
    REQUIRE(modules.size() == 3);
    CHECK(modules[0] == "broken.gsbp");
    CHECK(modules[1] == "controls/holdF.gsbp");
    CHECK(modules[2] == "logic.gsbp");
    const gs::bp::FolderResult result = gs::bp::compileFolder(
        folder.path(),
        [](const std::string& module) { return bp_test::context(module); }, false);
    CHECK(result.modules.contains("logic.gsbp"));
    CHECK(result.modules.contains("controls/holdF.gsbp"));
    CHECK_FALSE(result.modules.contains("broken.gsbp"));
    CHECK(result.unreadable.contains("broken.gsbp"));
    CHECK(result.results.contains("logic.gsbp"));
    CHECK(result.results.at("logic.gsbp").ok);
}

TEST_CASE("R10: a folder of blueprints that cannot be listed is reported instead of skipped")
{
    TempFolder folder;
    folder.write("logic.gsbp", fileOf(nlohmann::json::array({eventGraph("g1", logNodes(), logWires())})).dump());
    folder.write("controls", "not a folder");
    std::string problem;
    const std::vector<std::string> modules = gs::bp::blueprintModules(folder.path(), &problem);
    CHECK(modules == std::vector<std::string>{"logic.gsbp"});
    CHECK(problem.starts_with("the folder cannot be read: "));
    CHECK(problem.find("controls") != std::string::npos);

    const gs::bp::FolderResult result = gs::bp::compileFolder(
        folder.path(), [](const std::string& module) { return bp_test::context(module); }, false);
    CHECK(result.unreadable.contains(std::string()));
    CHECK(result.modules.contains("logic.gsbp"));

    problem.clear();
    CHECK(gs::bp::blueprintModules(folder.path() / "nowhere", &problem).empty());
    CHECK(problem.empty());
}

TEST_CASE("R10: block outputs live on one store per blueprint and one per component instance")
{
    const gs::bp::CompileResult profile =
        compileOf(fileOf(nlohmann::json::array({eventGraph("g1", logNodes(), logWires())})));
    INFO((profile.diagnostics.empty() ? std::string() : profile.diagnostics.front().text));
    REQUIRE(profile.ok);
    CHECK(profile.javascript.find("const __bpInst = __bp.inst();") != std::string::npos);
    CHECK(profile.javascript.find(", __bpInst);") != std::string::npos);
    CHECK(profile.javascript.find("this.__bpInst") == std::string::npos);

    nlohmann::json component = fileOf(nlohmann::json::array(
        {eventGraph("g1", nlohmann::json::array({node("n1", "event.ready")}), nlohmann::json::array())}),
        "component");
    component["component"] = {{"name", "Inst"}, {"description", ""}, {"icon", "hold"}, {"category", ""},
                              {"base", "builtin:none"}};
    const gs::bp::CompileResult made = compileOf(component, "component.gsbp");
    INFO((made.diagnostics.empty() ? std::string() : made.diagnostics.front().text));
    REQUIRE(made.ok);
    CHECK(made.javascript.find("__bpInst = __bp.inst();") != std::string::npos);
    CHECK(made.javascript.find("const __bpInst") == std::string::npos);
    CHECK(made.javascript.find(", this.__bpInst);") != std::string::npos);
}

TEST_CASE("R10: a component's timeline and key paths and a task start keep the instance store")
{
    nlohmann::json tracks = nlohmann::json::array();
    tracks.push_back(nlohmann::json{{"id", "k1"}, {"name", "value"}, {"kind", "float"},
                                    {"keys", nlohmann::json::array(
                                        {nlohmann::json{{"t", 0.0}, {"v", 0.0}, {"interp", "linear"}},
                                         nlohmann::json{{"t", 1.0}, {"v", 1.0}, {"interp", "linear"}}})}});
    nlohmann::json timeline = node("n2", "flow.timeline",
                                   {{"name", "T"}, {"length", 1.0}, {"loop", false}, {"autoPlay", false},
                                    {"tracks", tracks}});
    nlohmann::json component = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.ready"),
                               timeline,
                               node("n3", "call.api", {{"member", "log.info"}}, {{"values", {"tick"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "play"), wire("n2", "update", "n3", "exec")}))}),
        "component");
    component["component"] = {{"name", "Inst"}, {"description", ""}, {"icon", "hold"}, {"category", ""},
                              {"base", "builtin:none"}};
    const gs::bp::CompileResult withTimeline = compileOf(component, "component.gsbp");
    INFO((withTimeline.diagnostics.empty() ? std::string() : withTimeline.diagnostics.front().text));
    REQUIRE(withTimeline.ok);
    CHECK(withTimeline.javascript.find("__tl0 = __bp.timeline(") != std::string::npos);
    CHECK(withTimeline.javascript.find("const __tf = __bp.frame(") != std::string::npos);
    CHECK(withTimeline.javascript.find(", this.__bpInst);") != std::string::npos);

    nlohmann::json keys = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.key", {{"key", "F"}, {"trigger", "onPress"}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"pressed"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}),
        "component");
    keys["component"] = {{"name", "Keys"}, {"description", ""}, {"icon", "keyboard"}, {"category", ""},
                         {"base", "builtin:none"}};
    const gs::bp::CompileResult withKeys = compileOf(keys, "component.gsbp");
    INFO((withKeys.diagnostics.empty() ? std::string() : withKeys.diagnostics.front().text));
    REQUIRE(withKeys.ok);
    CHECK(withKeys.javascript.find("globalThis.keys[\"F\"].onPress(") != std::string::npos);
    CHECK(withKeys.javascript.find(", this.__bpInst);") != std::string::npos);

    const gs::bp::CompileResult task = compileOf(fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.task"),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"go"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}),
        "task"));
    INFO((task.diagnostics.empty() ? std::string() : task.diagnostics.front().text));
    REQUIRE(task.ok);
    CHECK(task.javascript.find("const __f0 = __bp.frame(") != std::string::npos);
    CHECK(task.javascript.find(", __bpInst);") != std::string::npos);
}

TEST_CASE("R10: a property read block puts the value on its value pin")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "get.control", {{"control", "holdF"}, {"member", "enabled"}}),
                               node("n3", "flow.branch")}),
        nlohmann::json::array({wire("n1", "then", "n3", "exec"), wire("n2", "value", "n3", "condition")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("return { \"value\": __v };") != std::string::npos);
    CHECK(result.javascript.find("__v[\"value\"]") == std::string::npos);
}

TEST_CASE("R10: an API result's properties are read from the object it returned")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "call.api", {{"member", "vision.find"}}, {{"image", "pickup"}}),
                               node("n3", "call.api", {{"member", "device.info"}}),
                               node("n4", "call.api", {{"member", "log.info"}}, {{"values", {"found"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n4", "exec")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__f.out[\"n2\"] = { result: __v") != std::string::npos);
    CHECK(result.javascript.find("__v[\"score\"]") != std::string::npos);
    CHECK(result.javascript.find("__v[\"width\"]") != std::string::npos);
    CHECK(result.javascript.find("return { \"result\": __v") != std::string::npos);
    CHECK(result.javascript.find("__v[\"model\"]") != std::string::npos);
}

TEST_CASE("R10: a named point goes straight into a tap")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "call.api", {{"member", "res.point"}}, {{"name", "door"}}),
                               node("n3", "call.api", {{"member", "touch.tap"}})}),
        nlohmann::json::array({wire("n1", "then", "n3", "exec"), wire("n2", "result", "n3", "x")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.res.point(\"door\")") != std::string::npos);
    CHECK(result.javascript.find("globalThis.touch.tap(__bp.pure(__f, __e, \"n2\", __bpPn2)[\"result\"])")
          != std::string::npos);
}

TEST_CASE("R10: a delegate parameter is wrapped with callable")
{
    const nlohmann::json custom = node("n2", "event.custom",
                                       {{"name", "work"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               custom,
                               node("n3", "call.api", {{"member", "retry"}}, {{"times", 0}}),
                               node("n4", "call.api", {{"member", "log.info"}}, {{"values", {"after"}}})}),
        nlohmann::json::array({wire("n1", "then", "n3", "exec"), wire("n3", "then", "n4", "exec"),
                               wire("n2", "delegate", "n3", "action")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.retry(0, __bp.callable(__bpEn2))") != std::string::npos);
}

TEST_CASE("R10: a handler that was not wired is reported as a missing input")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "call.api", {{"member", "waitUntil"}}),
                               node("n3", "call.api", {{"member", "log.info"}}, {{"values", {"after"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n3", "exec")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    CHECK_FALSE(result.ok);
    bool required = false;
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        required = required || (diagnostic.code == "bp.requiredPin" && diagnostic.pin == "condition");
    }
    CHECK(required);
}

TEST_CASE("R10: a call that gives a subscription keeps it as its result")
{
    const nlohmann::json custom = node("n2", "event.custom",
                                       {{"name", "tick"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               custom,
                               node("n3", "call.api", {{"member", "every"}}, {{"intervalMs", 100}})}),
        nlohmann::json::array({wire("n2", "delegate", "n3", "handler")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.every(100, __bp.callable(__bpEn2))") != std::string::npos);
    CHECK(result.javascript.find("return { \"result\": __v };") != std::string::npos);
}

TEST_CASE("R10: a tap placed from the picker compiles to the point form")
{
    const nlohmann::json fixture = fileOf(nlohmann::json::array(
        {eventGraph("g1", nlohmann::json::array({node("n0", "event.load")}), nlohmann::json::array())}));
    const gs::bp::Asset asset = bp_test::parse(fixture.dump());
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("logic.gsbp");
    const std::optional<gs::bp::CatalogEntry> tap =
        gs::bp::catalogEntry(asset, *graph, *context, "call.api:touch.tap");
    REQUIRE(tap.has_value());

    nlohmann::json placed = node("n2", "call.api");
    placed["data"] = tap->node.data;
    placed["values"] = nlohmann::json::object({{"x", nlohmann::json::object({{"point", "door"}})}});
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1", nlohmann::json::array({node("n1", "event.load"), placed}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.touch.tap(globalThis.res.point(\"door\"))") != std::string::npos);
}

namespace {

nlohmann::json componentWith(nlohmann::json graphs, nlohmann::json variables = nlohmann::json::array())
{
    nlohmann::json file = fileOf(std::move(graphs), "component", std::move(variables));
    file["component"] = {{"name", "Part"}, {"description", ""}, {"icon", "pin"}, {"category", ""},
                         {"base", "builtin:none"}};
    return file;
}

}

TEST_CASE("R10: a component's public custom event is a field the code can listen to")
{
    nlohmann::json custom = node("n4", "event.custom",
                                 {{"name", "pressed"}, {"public", true}, {"params", nlohmann::json::array()}});
    const gs::bp::CompileResult result = compileOf(
        componentWith(nlohmann::json::array({eventGraph(
            "g1",
            nlohmann::json::array({node("n1", "event.key", {{"key", "F"}, {"trigger", "onPress"}}), custom,
                                   node("n5", "call.api", {{"member", "log.info"}}, {{"values", {"inside"}}})}),
            nlohmann::json::array({wire("n4", "then", "n5", "exec")}))})),
        "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("this.__bpEn4 = __bp.event(") != std::string::npos);
    CHECK(result.javascript.find("this.__bpEn4 = __bp.publicEvent(this.__bpEn4, \"pressed\");")
          != std::string::npos);
    CHECK(result.javascript.find("this[\"pressed\"] = this.__bpEn4;") != std::string::npos);
}

TEST_CASE("R10: a component's private custom event stays out of the code")
{
    nlohmann::json custom = node("n4", "event.custom",
                                 {{"name", "quiet"}, {"public", false}, {"params", nlohmann::json::array()}});
    const gs::bp::CompileResult result = compileOf(
        componentWith(nlohmann::json::array(
            {eventGraph("g1", nlohmann::json::array({custom}), nlohmann::json::array())})),
        "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("this.__bpEn4 = __bp.event(") != std::string::npos);
    CHECK(result.javascript.find("__bp.publicEvent") == std::string::npos);
    CHECK(result.javascript.find("this[\"quiet\"]") == std::string::npos);
}

TEST_CASE("R10: a component runs what follows On Logic Loaded inside its setup")
{
    const gs::bp::CompileResult result = compileOf(
        componentWith(nlohmann::json::array({eventGraph(
            "g1",
            nlohmann::json::array({node("n1", "event.load"),
                                   node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"hello"}}})}),
            nlohmann::json::array({wire("n1", "then", "n2", "exec")}))})),
        "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    const std::size_t setup = result.javascript.find("setup() {");
    const std::size_t load = result.javascript.find("__bp.task(");
    REQUIRE(setup != std::string::npos);
    REQUIRE(load != std::string::npos);
    CHECK(load > setup);
    CHECK(result.javascript.find("__bp.task(") > setup);
}

TEST_CASE("R10: a component's settings carry their labels and their limits")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "gapMs"}, {"type", "float"}, {"default", 80}, {"editable", true},
          {"label", "Gap"}, {"min", 20}, {"max", 1000}},
         {{"id", "v2"}, {"name", "hint"}, {"type", "text"}, {"default", "now"}, {"editable", true}}});
    const gs::bp::CompileResult result = compileOf(
        componentWith(nlohmann::json::array({eventGraph("g1", nlohmann::json::array({node("n1", "event.ready")}),
                                                        nlohmann::json::array())}),
                      variables),
        "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("gapMs: { kind: \"number\", value: 80, label: \"Gap\", min: 20, max: 1000 },")
          != std::string::npos);
    CHECK(result.javascript.find("hint: { kind: \"text\", value: \"now\", label: \"hint\" },") != std::string::npos);
}

TEST_CASE("R10: a component blueprint reads its own setting through its prop")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "gapMs"}, {"type", "float"}, {"default", 80}, {"editable", true},
          {"label", "Gap"}}});
    nlohmann::json prop = node("n2", "get.control", {{"prop", "gapMs"}});
    const nlohmann::json file = componentWith(
        nlohmann::json::array({eventGraph(
            "g1",
            nlohmann::json::array({node("n1", "event.ready"), prop,
                                   node("n3", "call.api", {{"member", "ui.toast"}})}),
            nlohmann::json::array({wire("n1", "then", "n3", "exec"), wire("n2", "value", "n3", "message")}))}),
        variables);
    const gs::bp::Asset asset = bp_test::parse(file.dump());
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("component.gsbp");
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* found = gs::bp::findNode(*graph, "n2");
    REQUIRE(found != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *graph, *found, *context);
    CHECK(spec.known);
    CHECK(spec.pure);
    CHECK(spec.problem.empty());
    CHECK(spec.title == "Get Part · Gap");
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs[0].id == "value");
    CHECK(spec.outputs[0].type == "float");
    const gs::bp::CompileResult result = compileOf(file, "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__f.self.props[\"gapMs\"]") != std::string::npos);
    CHECK(result.javascript.find("globalThis.controls[") == std::string::npos);
}

TEST_CASE("R10: another blueprint reads a component's setting through its prop")
{
    nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"), node("n2", "get.control", {{"control", "part"}, {"prop", "speed"}}),
                               node("n3", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({wire("n1", "then", "n3", "exec"), wire("n2", "value", "n3", "message")}))}));
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("logic.gsbp");
    context->controls.push_back({.id = "part",
                                 .name = "Part",
                                 .type = "Component",
                                 .key = {},
                                 .component = "mine/part",
                                 .settings = {{.name = "speed", .kind = "number", .label = "Speed"},
                                              {.name = "loud", .kind = "toggle", .label = "Loud"},
                                              {.name = "fire", .kind = "key", .label = "Fire"}}});
    const gs::bp::Asset asset = bp_test::parse(file.dump());
    const gs::bp::Graph* graph = gs::bp::findGraph(asset, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* found = gs::bp::findNode(*graph, "n2");
    REQUIRE(found != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(asset, *graph, *found, *context);
    CHECK(spec.known);
    CHECK(spec.problem.empty());
    CHECK(spec.title == "Get Part · Speed");
    CHECK(spec.subtitle == "controls.part.props.speed");
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs[0].type == "float");
    const gs::bp::CompileResult result =
        gs::bp::compile(asset, *context, gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.controls[\"part\"].props[\"speed\"]") != std::string::npos);

    nlohmann::json unknown = file;
    unknown["graphs"][0]["nodes"][1]["data"]["prop"] = "gone";
    const std::vector<gs::bp::Diagnostic> problems =
        gs::bp::validate(bp_test::parse(unknown.dump()), *context);
    const auto refused = std::find_if(problems.begin(), problems.end(),
                                      [](const gs::bp::Diagnostic& each) { return each.code == "bp.missingMember"; });
    CHECK(refused != problems.end());
    CHECK(refused->node == "n2");
    const gs::bp::CompileResult missing =
        gs::bp::compile(bp_test::parse(unknown.dump()), *context,
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    CHECK_FALSE(missing.ok);
}

TEST_CASE("R10: a json value typed into a pin compiles to the literal it describes")
{
    const nlohmann::json find = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "call.api", {{"member", "vision.find"}},
                                    {{"image", "pickup"}, {"options", {{"threshold", 0.8}, {"max", 2}}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult found = compileOf(find);
    INFO((found.diagnostics.empty() ? std::string() : found.diagnostics.front().text));
    REQUIRE(found.ok);
    CHECK(found.javascript.find("{\"max\":2,\"threshold\":0.8}") != std::string::npos);

    nlohmann::json function = {{"id", "f1"},
                               {"kind", "function"},
                               {"name", "Spread"},
                               {"public", false},
                               {"pure", false},
                               {"category", ""},
                               {"description", ""},
                               {"inputs", {{{"id", "p1"}, {"name", "spots"}, {"type", "list<point>"}}}},
                               {"outputs", nlohmann::json::array()},
                               {"locals", nlohmann::json::array()},
                               {"nodes", nlohmann::json::array({node("n3", "function.entry"),
                                                                node("n4", "function.return")})},
                               {"wires", nlohmann::json::array({wire("n3", "then", "n4", "exec")})},
                               {"comments", nlohmann::json::array()}};
    const nlohmann::json spread = fileOf(nlohmann::json::array(
        {eventGraph("g1",
                    nlohmann::json::array({node("n1", "event.load"),
                                           node("n2", "call.function", {{"function", "f1"}},
                                                {{"p1", nlohmann::json::array({nlohmann::json{{"x", 0.1}, {"y", 0.2}},
                                                                               nlohmann::json{{"x", 0.3},
                                                                                              {"y", 0.4}}})}})}),
                    nlohmann::json::array({wire("n1", "then", "n2", "exec")})),
         function}));
    const gs::bp::CompileResult spreadCompiled = compileOf(spread);
    INFO((spreadCompiled.diagnostics.empty() ? std::string() : spreadCompiled.diagnostics.front().text));
    REQUIRE(spreadCompiled.ok);
    CHECK(spreadCompiled.javascript.find("[{ x: 0.1, y: 0.2 }, { x: 0.3, y: 0.4 }]") != std::string::npos);
}

TEST_CASE("R10: an API event puts its handler where the member declares it")
{
    const nlohmann::json watch = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.api", {{"member", "vision.watch"}},
                                    {{"image", "res/chest.png"}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"seen"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult result = compileOf(watch);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.subscribe(__bpInst, \"n1\", () => globalThis.vision.watch(")
          != std::string::npos);
    CHECK(result.javascript.find("globalThis.vision.watch(\"res/chest.png\",") != std::string::npos);
    CHECK(result.javascript.find(", undefined, { again: \"parallel\" }));") != std::string::npos);

    const nlohmann::json every = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.api", {{"member", "every"}}, {{"intervalMs", 100}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"tick"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult ticks = compileOf(every);
    INFO((ticks.diagnostics.empty() ? std::string() : ticks.diagnostics.front().text));
    REQUIRE(ticks.ok);
    CHECK(ticks.javascript.find("globalThis.every(100,") != std::string::npos);
    CHECK(ticks.javascript.find("async (__x) => {") != std::string::npos);
    CHECK(ticks.javascript.find(", { again: \"parallel\" }));") != std::string::npos);
    CHECK(ticks.javascript.find("undefined, { again") == std::string::npos);

    const nlohmann::json change = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.api", {{"member", "globals.afk.onChange"}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"afk"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult named = compileOf(change);
    INFO((named.diagnostics.empty() ? std::string() : named.diagnostics.front().text));
    REQUIRE(named.ok);
    CHECK(named.javascript.find("globalThis.globals.onChange(\"afk\",") != std::string::npos);
}

TEST_CASE("R11: the starter of a camera control registers its own turn events, not placeholders")
{
    const std::shared_ptr<gs::bp::Context> camera = bp_test::context("controls/camera.gsbp");
    const gs::bp::Asset starter = gs::bp::Blueprint::starter(gs::bp::AssetKind::Control, *camera);
    const gs::bp::CompileOptions options{.module = "controls/camera.gsbp", .debug = false};
    const gs::bp::CompileResult quiet = gs::bp::compile(starter, *camera, options);
    INFO((quiet.diagnostics.empty() ? std::string() : quiet.diagnostics.front().text));
    REQUIRE(quiet.ok);
    CHECK(quiet.javascript.find("globalThis.controls[\"camera\"].onTurnStart(") != std::string::npos);
    CHECK(quiet.javascript.find("globalThis.controls[\"camera\"].onTurnEnd(") != std::string::npos);
    CHECK(quiet.javascript.find(", { again: \"parallel\", consume: false }") != std::string::npos);

    gs::bp::Blueprint blueprint(std::make_shared<const gs::bp::Asset>(starter), camera);
    const auto action = std::ranges::find(starter.graphs.front().nodes, std::string("default.action"),
                                          &gs::bp::Node::type);
    REQUIRE(action != starter.graphs.front().nodes.end());
    const gs::bp::Outcome wired = blueprint.add("g1", "call.api:ui.toast", 640, 60, action->id, "then");
    REQUIRE_MESSAGE(wired.ok(), wired.reason);
    REQUIRE(wired.asset != nullptr);
    const gs::bp::Blueprint toasted(wired.asset, camera);
    const gs::bp::Outcome filled = toasted.setValue(wired.key, "message", "seen");
    REQUIRE_MESSAGE(filled.ok(), filled.reason);
    REQUIRE(filled.asset != nullptr);
    const gs::bp::CompileResult loud = gs::bp::compile(*filled.asset, *camera, options);
    std::string said;
    for (const gs::bp::Diagnostic& each : loud.diagnostics) {
        said += each.code + " " + each.node + ": " + each.text + "; ";
    }
    INFO(said);
    REQUIRE(loud.ok);
    CHECK(loud.javascript.find("globalThis.controls[\"camera\"].onTurnStart(") != std::string::npos);
    CHECK(loud.javascript.find("\"seen\"") != std::string::npos);
}

TEST_CASE("R10: a ghost event block compiles to nothing until a wire reaches it")
{
    const std::shared_ptr<gs::bp::Context> camera = bp_test::context("controls/camera.gsbp");
    const gs::bp::Asset ghosted = bp_test::parse(R"({"format":"gamescrcpy.blueprint","version":2,"kind":"control",
        "control":"camera","graphs":[{"id":"g1","kind":"event","nodes":[
        {"id":"n1","type":"event.control","x":40,"y":60,"data":{"event":"onEnabled","ghost":true},"values":{},
         "comment":""}],"wires":[],"comments":[]}]})");
    REQUIRE(gs::bp::isGhost(ghosted.graphs.front().nodes.front()));
    const gs::bp::CompileOptions options{.module = "controls/camera.gsbp", .debug = false};
    const gs::bp::CompileResult quiet = gs::bp::compile(ghosted, *camera, options);
    INFO((quiet.diagnostics.empty() ? std::string() : quiet.diagnostics.front().text));
    REQUIRE(quiet.ok);
    CHECK(quiet.javascript.find("globalThis.controls[\"camera\"].") == std::string::npos);

    gs::bp::Blueprint blueprint(std::make_shared<const gs::bp::Asset>(ghosted), camera);
    const gs::bp::Outcome wired = blueprint.add("g1", "call.api:ui.toast", 400, 60, "n1", "then");
    REQUIRE_MESSAGE(wired.ok(), wired.reason);
    REQUIRE(wired.asset != nullptr);
    const gs::bp::Blueprint toasted(wired.asset, camera);
    const gs::bp::Outcome filled = toasted.setValue(wired.key, "message", "seen");
    REQUIRE_MESSAGE(filled.ok(), filled.reason);
    REQUIRE(filled.asset != nullptr);
    const gs::bp::CompileResult loud = gs::bp::compile(*filled.asset, *camera, options);
    std::string said;
    for (const gs::bp::Diagnostic& each : loud.diagnostics) {
        said += each.code + " " + each.node + ": " + each.text + "; ";
    }
    INFO(said);
    REQUIRE(loud.ok);
    CHECK(loud.javascript.find("globalThis.controls[\"camera\"].onEnabled(") != std::string::npos);
}

TEST_CASE("R10: a member that registers a handler and returns a promise compiles as an event")
{
    const nlohmann::json file = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.api", {{"member", "speech.listen"}},
                                    {{"phrases", nlohmann::json::array({"open", "close"})}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"heard"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("__bp.subscribe(__bpInst, \"n1\", () => globalThis.speech.listen([\"open\", \"close\"],")
          != std::string::npos);
    CHECK(result.javascript.find(", { again: \"parallel\" }));") != std::string::npos);
}

TEST_CASE("R10: the menu event and the global change event compile")
{
    const nlohmann::json menu = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.api", {{"member", "ui.menu.on"}}, {{"type", "select"}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"picked"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult picked = compileOf(menu);
    INFO((picked.diagnostics.empty() ? std::string() : picked.diagnostics.front().text));
    REQUIRE(picked.ok);
    CHECK(picked.javascript.find("globalThis.ui.menu.on(\"select\",") != std::string::npos);

    const nlohmann::json change = fileOf(nlohmann::json::array({eventGraph(
        "g1",
        nlohmann::json::array({node("n1", "event.api", {{"member", "globals.onChange"}}, {{"name", "afk"}}),
                               node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"changed"}}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const gs::bp::CompileResult globals = compileOf(change);
    INFO((globals.diagnostics.empty() ? std::string() : globals.diagnostics.front().text));
    REQUIRE(globals.ok);
    CHECK(globals.javascript.find("globalThis.globals.onChange(\"afk\",") != std::string::npos);
    CHECK(globals.javascript.find(", { again: \"parallel\" }));") != std::string::npos);
}

TEST_CASE("R10: an input pin with a type default compiles to that default")
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(node("n1", "event.load"));
    nodes.push_back(node("n2", "call.api", {{"member", "ui.toast"}}));
    nodes.push_back(node("n3", "flow.branch"));
    nodes.push_back(node("n4", "math.add", {{"count", 2}}));
    nodes.push_back(node("n5", "flow.switch", {{"on", "enum:e1"}}));
    nodes.push_back(node("n6", "struct.break", {{"struct", "s1"}}));
    nlohmann::json file = fileOf(nlohmann::json::array(
        {eventGraph("g1", nodes, nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}));
    const nlohmann::json fields = nlohmann::json::array(
        {{{"id", "name"}, {"name", "name"}, {"type", "text"}, {"default", ""}},
         {{"id", "points"}, {"name", "points"}, {"type", "float"}, {"default", 0.0}}});
    file["structs"] = nlohmann::json::array({{{"id", "s1"}, {"name", "Score"}, {"fields", fields}}});
    file["enums"] = nlohmann::json::array({{{"id", "e1"}, {"name", "Mode"}, {"options", {"Easy", "Hard"}}}});
    const gs::bp::CompileResult result = compileOf(file);
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.ui.toast(\"\")") != std::string::npos);
    CHECK(result.javascript.find("if (false) {") != std::string::npos);
    CHECK(result.javascript.find("__bp.math.add(0, 0)") != std::string::npos);
    CHECK(result.javascript.find("const __v = \"Easy\";") != std::string::npos);
    CHECK(result.javascript.find("\"name\": \"\", \"points\": 0") != std::string::npos);
}

TEST_CASE("R10: a component key event reads its key variable from the instance")
{
    nlohmann::json file = fileOf(
        nlohmann::json::array({eventGraph(
            "g1",
            nlohmann::json::array({node("n1", "event.key", {{"key", ""}, {"keyVariable", "v1"},
                                                           {"trigger", "onPress"}}),
                                   node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"pressed"}}})}),
            nlohmann::json::array({wire("n1", "then", "n2", "exec")}))}),
        "component", nlohmann::json::array({{{"id", "v1"}, {"name", "fireKey"}, {"type", "key"}, {"default", "F"}}}));
    file["component"] = {{"name", "Keys"}, {"description", ""}, {"icon", "keyboard"}, {"category", ""},
                         {"base", "builtin:none"}};
    const gs::bp::CompileResult result = compileOf(file, "component.gsbp");
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("if (this.__bpvv1 !== \"\"") != std::string::npos);
    CHECK(result.javascript.find("globalThis.keys[this.__bpvv1].onPress(") != std::string::npos);
}
