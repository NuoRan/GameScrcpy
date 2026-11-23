#include "Fixture.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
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

nlohmann::json graphOf(std::string id, std::string kind, std::string name, nlohmann::json nodes,
                       nlohmann::json wires, nlohmann::json extra = nlohmann::json::object())
{
    nlohmann::json graph = {{"id", std::move(id)},
                            {"kind", std::move(kind)},
                            {"name", std::move(name)},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        graph[it.key()] = it.value();
    }
    return graph;
}

nlohmann::json functionOf(std::string id, std::string name, bool isPublic, nlohmann::json inputs,
                          nlohmann::json outputs, nlohmann::json nodes, nlohmann::json wires,
                          nlohmann::json extra = nlohmann::json::object())
{
    nlohmann::json graph = graphOf(std::move(id), "function", std::move(name), std::move(nodes), std::move(wires));
    graph["public"] = isPublic;
    graph["pure"] = false;
    graph["inputs"] = std::move(inputs);
    graph["outputs"] = std::move(outputs);
    graph["locals"] = nlohmann::json::array();
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        graph[it.key()] = it.value();
    }
    return graph;
}

nlohmann::json fileOf(nlohmann::json graphs, std::string kind = "profile",
                      nlohmann::json variables = nlohmann::json::array(),
                      nlohmann::json structs = nlohmann::json::array(),
                      nlohmann::json enums = nlohmann::json::array(),
                      nlohmann::json dispatchers = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", std::move(kind)},
            {"variables", std::move(variables)},
            {"structs", std::move(structs)},
            {"enums", std::move(enums)},
            {"dispatchers", std::move(dispatchers)},
            {"graphs", std::move(graphs)}};
}

std::string idOf(int base, int offset)
{
    return "n" + std::to_string(base + offset);
}

nlohmann::json body(int base = 1)
{
    return nlohmann::json::array(
        {node(idOf(base, 0), "function.entry"),
         node(idOf(base, 1), "call.api", {{"member", "log.info"}}, {{"values", {"x"}}}),
         node(idOf(base, 2), "function.return")});
}

nlohmann::json bodyWires(int base = 1)
{
    return nlohmann::json::array({wire(idOf(base, 0), "then", idOf(base, 1), "exec"),
                                  wire(idOf(base, 1), "then", idOf(base, 2), "exec")});
}

gs::bp::CompileResult compileOf(const nlohmann::json& file, std::string_view module = "logic.gsbp")
{
    return gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(std::string(module)),
                           gs::bp::CompileOptions{.module = std::string(module), .debug = false});
}

std::vector<std::string> linesOf(const std::string& text)
{
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

std::string after(std::string_view text, std::string_view mark, std::string_view until)
{
    const std::size_t at = text.find(mark);
    if (at == std::string_view::npos) {
        return {};
    }
    const std::size_t start = at + mark.size();
    const std::size_t end = text.find(until, start);
    return std::string(text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
}

std::vector<std::string> exportedNames(const std::string& javascript)
{
    std::vector<std::string> names;
    for (const std::string& line : linesOf(javascript)) {
        if (!line.starts_with("export {")) {
            continue;
        }
        const std::string name = after(line, " as ", " }");
        if (!name.empty()) {
            names.push_back(name);
        }
    }
    std::ranges::sort(names);
    return names;
}

std::vector<std::string> declaredNames(const std::string& declarations)
{
    std::vector<std::string> names;
    for (const std::string& line : linesOf(declarations)) {
        if (line.starts_with("export declare function ")) {
            names.push_back(after(line, "export declare function ", "("));
        } else if (line.starts_with("export declare const ")) {
            names.push_back(after(line, "export declare const ", ":"));
        }
    }
    std::ranges::sort(names);
    return names;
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
        std::error_code error;
        m_root = std::filesystem::temp_directory_path(error) / ("gs_bp_types_" + std::to_string(++count));
        std::filesystem::remove_all(m_root, error);
        std::filesystem::create_directories(m_root, error);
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
        std::ofstream out(m_root / std::filesystem::path(std::string(name)), std::ios::binary);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return m_root; }

private:
    std::filesystem::path m_root;
};

std::optional<std::string> typescriptErrors(const std::filesystem::path& folder)
{
#ifdef _WIN32
    const std::filesystem::path compiler =
        std::filesystem::path(GS_SDK_DIR).parent_path() / "third_party" / "typescript" / "lib" / "tsc.exe";
    std::error_code error;
    if (!std::filesystem::is_regular_file(compiler, error)) {
        return std::nullopt;
    }
    const std::filesystem::path output = folder / "tsc.txt";
    const std::wstring line = L"\"\"" + compiler.wstring() + L"\" -p \"" + (folder / "tsconfig.json").wstring()
                              + L"\" --noEmit --pretty false > \"" + output.wstring() + L"\" 2>&1\"";
    const int status = ::_wsystem(line.c_str());
    const bool written = std::filesystem::is_regular_file(output, error);
    const std::string errors = written ? bp_test::readFile(output) : std::string();
    if (errors.empty() && status != 0) {
        return "the TypeScript compiler produced no result (exit code " + std::to_string(status) + ")";
    }
    return errors;
#else
    static_cast<void>(folder);
    return std::nullopt;
#endif
}

constexpr std::string_view kTypeCheckConfig = R"json({
  "compilerOptions": {
    "target": "es2023",
    "module": "esnext",
    "moduleDetection": "force",
    "moduleResolution": "bundler",
    "lib": ["es2023"],
    "strict": true,
    "noEmit": true,
    "erasableSyntaxOnly": true,
    "allowImportingTsExtensions": true,
    "allowArbitraryExtensions": true,
    "verbatimModuleSyntax": true
  },
  "files": ["gamescrcpy.d.ts", "task.d.gsbp.ts", "component.d.gsbp.ts", "main.ts"]
}
)json";

}

TEST_CASE("R10: the declarations name exactly what the compiled module exports")
{
    const nlohmann::json plain = functionOf("f1", "combo", true, nlohmann::json::array(),
                                            nlohmann::json::array(), body(), bodyWires());
    const nlohmann::json waiting = functionOf(
        "f2", "slowCombo", true, nlohmann::json::array(),
        {{{"id", "p3"}, {"name", "done"}, {"type", "bool"}}},
        nlohmann::json::array({node("n4", "function.entry"),
                               node("n5", "flow.delay", nlohmann::json::object(), {{"duration", 20}}),
                               node("n6", "function.return", nlohmann::json::object(), {{"p3", true}})}),
        nlohmann::json::array({wire("n4", "then", "n5", "exec"), wire("n5", "then", "n6", "exec")}));
    const nlohmann::json hidden = functionOf("f3", "helper", false, nlohmann::json::array(),
                                             nlohmann::json::array(), body(20), bodyWires(20));
    const nlohmann::json eventNode = node("n7", "event.custom",
                                          {{"name", "boom"}, {"public", true}, {"params", nlohmann::json::array()}});
    const nlohmann::json eventGraph =
        graphOf("g1", "event", "events",
                nlohmann::json::array({node("n8", "event.load"), eventNode,
                                       node("n9", "call.api", {{"member", "log.info"}}, {{"values", {"boom"}}})}),
                nlohmann::json::array({wire("n8", "then", "n9", "exec"), wire("n7", "then", "n9", "exec")}));
    const nlohmann::json dispatchers = nlohmann::json::array(
        {{{"id", "d1"}, {"name", "changed"}, {"params", {{{"id", "p9"}, {"name", "on"}, {"type", "bool"}}}},
          {"public", true}},
         {{"id", "d2"}, {"name", "hiddenChanged"}, {"params", nlohmann::json::array()}, {"public", false}}});
    const gs::bp::CompileResult result =
        compileOf(fileOf(nlohmann::json::array({eventGraph, plain, waiting, hidden}), "profile",
                         nlohmann::json::array(), nlohmann::json::array(), nlohmann::json::array(), dispatchers));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(exportedNames(result.javascript) == std::vector<std::string>{"boom", "changed", "combo", "slowCombo"});
    CHECK(declaredNames(result.declarations) == exportedNames(result.javascript));
}

TEST_CASE("R10: a latent function and a public event are declared as promises")
{
    const nlohmann::json waiting = functionOf(
        "f1", "slowCombo", true, {{{"id", "p1"}, {"name", "times"}, {"type", "int"}}},
        {{{"id", "p2"}, {"name", "done"}, {"type", "bool"}}},
        nlohmann::json::array({node("n1", "function.entry"),
                               node("n2", "flow.delay", nlohmann::json::object(), {{"duration", 20}}),
                               node("n3", "function.return", nlohmann::json::object(), {{"p2", true}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n3", "exec")}));
    const nlohmann::json plain = functionOf("f2", "combo", true, nlohmann::json::array(),
                                            nlohmann::json::array(), body(10), bodyWires(10));
    const nlohmann::json eventNode = node("n7", "event.custom",
                                          {{"name", "boom"},
                                           {"public", true},
                                           {"params", {{{"id", "p4"}, {"name", "loud"}, {"type", "bool"}}}}});
    const nlohmann::json eventGraph = graphOf(
        "g1", "event", "events",
        nlohmann::json::array({node("n8", "event.load"), eventNode,
                               node("n9", "call.api", {{"member", "log.info"}}, {{"values", {"boom"}}})}),
        nlohmann::json::array({wire("n8", "then", "n9", "exec"), wire("n7", "then", "n9", "exec")}));
    const gs::bp::CompileResult result =
        compileOf(fileOf(nlohmann::json::array({eventGraph, waiting, plain})));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations.find("export declare function slowCombo(times: number): Promise<{ done: boolean }>;")
          != std::string::npos);
    CHECK(result.declarations.find("export declare function combo(): void;") != std::string::npos);
    CHECK(result.declarations.find("export declare function boom(loud: boolean): Promise<void>;") != std::string::npos);
    CHECK(result.javascript.find("const __bpPen7 = (...__a) => __bpEn7.start(__a);") != std::string::npos);
}

TEST_CASE("R10: declaration types come from the blueprint's own types")
{
    const nlohmann::json structs = nlohmann::json::array(
        {{{"id", "t1"}, {"name", "Target"},
          {"fields", {{{"id", "p5"}, {"name", "at"}, {"type", "point"}}}}}});
    const nlohmann::json enums = nlohmann::json::array(
        {{{"id", "t2"}, {"name", "Mode"}, {"options", {"idle", "fight"}}}});
    const nlohmann::json inputs = nlohmann::json::array(
        {{{"id", "p1"}, {"name", "target"}, {"type", "struct:t1"}},
         {{"id", "p2"}, {"name", "mode"}, {"type", "enum:t2"}},
         {{"id", "p3"}, {"name", "spots"}, {"type", "list<point>"}},
         {{"id", "p4"}, {"name", "which"}, {"type", "component"}},
         {{"id", "p6"}, {"name", "anything"}, {"type", "any"}},
         {{"id", "p7"}, {"name", "picture"}, {"type", "image"}}});
    const nlohmann::json outputs = nlohmann::json::array(
        {{{"id", "p8"}, {"name", "area"}, {"type", "region"}},
         {{"id", "p10"}, {"name", "picked"}, {"type", "color"}}});
    const nlohmann::json nodes = nlohmann::json::array(
        {node("n1", "function.entry"),
         node("n2", "call.api", {{"member", "log.info"}}, {{"values", {"x"}}}),
         node("n3", "function.return", nlohmann::json::object(),
              {{"p8", {{"x", 0}, {"y", 0}, {"width", 1}, {"height", 1}}}, {"p10", "#000000"}})});
    const nlohmann::json wires = nlohmann::json::array(
        {wire("n1", "then", "n2", "exec"), wire("n2", "then", "n3", "exec")});
    const nlohmann::json function = functionOf("f1", "aimAt", true, inputs, outputs, nodes, wires);
    const gs::bp::CompileResult result =
        compileOf(fileOf(nlohmann::json::array({function}), "profile", nlohmann::json::array(), structs, enums));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations.find("export declare function aimAt(target: { at: PicturePoint; }, mode: \"idle\" | "
                                   "\"fight\", spots: PicturePoint[], which: Component, anything: unknown, "
                                   "picture: TemplateName): { area: Region; picked: HexColor };")
          != std::string::npos);
}

TEST_CASE("R10: a dispatcher is declared as a callable Dispatcher with its parameters")
{
    const nlohmann::json dispatchers = nlohmann::json::array(
        {{{"id", "d1"},
          {"name", "changed"},
          {"params", {{{"id", "p1"}, {"name", "on"}, {"type", "bool"}}, {{"id", "p2"}, {"name", "label"}, {"type", "text"}}}},
          {"public", true}}});
    const gs::bp::CompileResult result = compileOf(
        fileOf(nlohmann::json::array({graphOf("g1", "event", "events",
                                              nlohmann::json::array({node("n1", "event.load")}),
                                              nlohmann::json::array())}),
               "profile", nlohmann::json::array(), nlohmann::json::array(), nlohmann::json::array(), dispatchers));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations.find("export declare const changed: ((on: boolean, label: string) => void) & "
                                   "Dispatcher<[on: boolean, label: string]>;")
          != std::string::npos);
}

TEST_CASE("R10: a component declares only its class and a task declares its class and public functions")
{
    nlohmann::json component = fileOf(nlohmann::json::array({functionOf(
        "f1", "combo", true, nlohmann::json::array(), nlohmann::json::array(), body(), bodyWires())}), "component");
    component["component"] = {{"name", "HoldSwitch"}, {"base", "builtin:Hold"}};
    const gs::bp::CompileResult componentResult = compileOf(component, "component.gsbp");
    INFO((componentResult.diagnostics.empty() ? std::string() : componentResult.diagnostics.front().text));
    REQUIRE(componentResult.ok);
    CHECK(componentResult.declarations
          == "export default class HoldSwitch extends Hold {\n    static props: Record<string, unknown>;\n}\n");

    const gs::bp::CompileResult taskResult = compileOf(
        fileOf(nlohmann::json::array({functionOf("f1", "combo", true, nlohmann::json::array(),
                                                 nlohmann::json::array(), body(), bodyWires()),
                                      graphOf("g1", "event", "start",
                                              nlohmann::json::array({node("n9", "event.task")}),
                                              nlohmann::json::array())}),
               "task"),
        "task.gsbp");
    INFO((taskResult.diagnostics.empty() ? std::string() : taskResult.diagnostics.front().text));
    REQUIRE(taskResult.ok);
    CHECK(taskResult.declarations.find("export default class BlueprintTask extends Task {") != std::string::npos);
    CHECK(taskResult.declarations.find("    run(context: TaskContext): Promise<void>;\n") != std::string::npos);
    CHECK(taskResult.declarations.find("async") == std::string::npos);
    CHECK(taskResult.declarations.find("export declare function combo(): void;") != std::string::npos);
    CHECK(taskResult.declarations.find("export {};") == std::string::npos);
}

TEST_CASE("R10: a component declaration names the code methods a blueprint component overrides")
{
    nlohmann::json component =
        fileOf(nlohmann::json::array({graphOf("g1", "event", "events",
                                              nlohmann::json::array({node("n1", "event.ready")}),
                                              nlohmann::json::array())}),
               "component");
    component["component"] = {{"name", "Combo BP"}, {"base", "component:mine/combo"}};
    auto context = bp_test::context("component.gsbp");
    context->baseRef = "mine/combo";
    context->codeMethods = gs::bp::codeOverrideMethods(
        "export default class Combo extends Tap {\n"
        "    /** Runs when a combo lands. @blueprintEvent */\n"
        "    onCombo(hits: number): void {}\n"
        "    /** How strong the next hit is. @blueprintEvent */\n"
        "    strength(level: number): number { return level * 2; }\n"
        "    /** Waits and then lands. @blueprintEvent */\n"
        "    async landLater(ms: number, depth?: number): Promise<void> { await sleep(ms); }\n"
        "}\n");
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(component.dump()), *context,
                        gs::bp::CompileOptions{.module = "component.gsbp", .debug = false});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations == "export default class BlueprintComponent extends Component {\n"
                                 "    static props: Record<string, unknown>;\n"
                                 "    onCombo(hits: number): void;\n"
                                 "    strength(level: number): number;\n"
                                 "    landLater(ms: number, depth?: number): Promise<void>;\n"
                                 "}\n");
}

TEST_CASE("R10: the generated task and component declarations type-check with no errors")
{
    const nlohmann::json inputs = nlohmann::json::array(
        {{{"id", "p1"}, {"name", "a"}, {"type", "float"}}, {{"id", "p2"}, {"name", "b"}, {"type", "float"}}});
    const nlohmann::json outputs = nlohmann::json::array({{{"id", "p3"}, {"name", "result"}, {"type", "float"}}});
    const nlohmann::json task = fileOf(
        nlohmann::json::array({functionOf("f1", "Add2", true, inputs, outputs, body(), bodyWires()),
                               graphOf("g1", "event", "start", nlohmann::json::array({node("n9", "event.task")}),
                                       nlohmann::json::array())}),
        "task");
    const gs::bp::CompileResult taskResult = compileOf(task, "task.gsbp");
    INFO((taskResult.diagnostics.empty() ? std::string() : taskResult.diagnostics.front().text));
    REQUIRE(taskResult.ok);

    nlohmann::json component =
        fileOf(nlohmann::json::array({graphOf("g1", "event", "events",
                                              nlohmann::json::array({node("n1", "event.ready")}),
                                              nlohmann::json::array())}),
               "component");
    component["component"] = {{"name", "Combo BP"}, {"base", "component:mine/combo"}};
    auto context = bp_test::context("component.gsbp");
    context->baseRef = "mine/combo";
    context->codeMethods = gs::bp::codeOverrideMethods(
        "export default class Combo extends Tap {\n"
        "    /** Runs when a combo lands. @blueprintEvent */\n"
        "    onCombo(hits: number): void {}\n"
        "    /** How strong the next hit is. @blueprintEvent */\n"
        "    strength(level: number): number { return level * 2; }\n"
        "}\n");
    const gs::bp::CompileResult componentResult =
        gs::bp::compile(bp_test::parse(component.dump()), *context,
                        gs::bp::CompileOptions{.module = "component.gsbp", .debug = false});
    INFO((componentResult.diagnostics.empty() ? std::string() : componentResult.diagnostics.front().text));
    REQUIRE(componentResult.ok);

    TempFolder folder;
    folder.write("gamescrcpy.d.ts",
                 bp_test::readFile(std::filesystem::path(GS_SDK_DIR) / "types" / "gamescrcpy.d.ts"));
    folder.write("task.d.gsbp.ts", taskResult.declarations);
    folder.write("component.d.gsbp.ts", componentResult.declarations);
    folder.write("main.ts", R"ts(import BlueprintTask, { Add2 } from "./task.gsbp";
import BlueprintComponent from "./component.gsbp";

const task = new BlueprintTask();
void task.run({} as TaskContext);
const sum: { result: number } = Add2(1, 2);
const component = new BlueprintComponent();
component.onCombo(3);
const strength: number = component.strength(4);
log.info(sum.result, strength);
)ts");
    folder.write("tsconfig.json", kTypeCheckConfig);
    const std::optional<std::string> errors = typescriptErrors(folder.root());
    if (!errors) {
        MESSAGE("the TypeScript compiler is not available, so the declarations were not type-checked");
        return;
    }
    CHECK_MESSAGE(errors->empty(), *errors);
}

TEST_CASE("R10: a blueprint with nothing public still declares a module")
{
    const gs::bp::CompileResult result = compileOf(
        fileOf(nlohmann::json::array({graphOf("g1", "event", "events",
                                              nlohmann::json::array({node("n1", "event.load")}),
                                              nlohmann::json::array())})));
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations == "export {};\n");
    CHECK_FALSE(anyError(result.diagnostics));
}
