#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using gs::Microseconds;
using gs::script::ControlInfo;
using gs::script::DeviceInfo;
using gs::script::Point;
using gs::script::Report;
using gs::script::ReportKind;
using gs::script::ScriptHost;
using gs::script::ScriptServices;
using gs::script::StateInfo;
using gs::script::VarValue;

class FakeServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point, double) override {}
    void swipe(std::uint64_t, Point, Point, double) override {}
    void key(std::string_view, bool) override {}
    std::vector<ControlInfo> controls() override { return {}; }
    bool pressControl(std::string_view, bool) override { return false; }
    bool enableControl(std::string_view, bool) override { return true; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override { m_toasts.emplace_back(text); }

    [[nodiscard]] const std::vector<std::string>& toasts() const noexcept { return m_toasts; }

private:
    std::vector<std::string> m_toasts;
};

std::string joined(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines) {
        if (!text.empty()) {
            text += '|';
        }
        text += line;
    }
    return text;
}

class Harness
{
public:
    Harness()
        : m_sink([this](const Report& report) { m_reports.push_back(report); })
        , m_services(std::make_shared<FakeServices>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{.services = m_services, .clock = &m_clock})
    {
    }

    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;

    void loadModules(const gs::script::ScriptFiles& modules, std::string_view entry, std::vector<std::string> parts = {})
    {
        gs::script::ScriptSource source;
        source.folder = m_folder.path();
        source.entry = std::string(entry);
        source.modules = std::move(parts);
        source.compiled = std::make_shared<const gs::script::ScriptFiles>(modules);
        m_engine.load(1, source);
    }

    void write(std::string_view name, std::string_view text) const { m_folder.write(name, text); }

    void runTimers()
    {
        for (int guard = 0; guard < 10000; ++guard) {
            const std::optional<Microseconds> next = m_engine.nextTimer();
            if (!next) {
                return;
            }
            m_clock.set(*next);
            m_engine.fireTimers();
        }
    }

    [[nodiscard]] std::vector<std::string> toasts() const { return m_services->toasts(); }

    [[nodiscard]] bool failed() const
    {
        for (const Report& report : m_reports) {
            if (report.kind == ReportKind::TaskFailed || report.kind == ReportKind::ScriptFailed
                || report.kind == ReportKind::UnhandledRejection) {
                MESSAGE(report.message);
                return true;
            }
        }
        return false;
    }

private:
    gs::ManualClock m_clock;
    std::vector<Report> m_reports;
    std::atomic<bool> m_stop{false};
    std::atomic<gs::script::TaskId> m_ids{0};
    ScriptHost::Sink m_sink;
    std::shared_ptr<FakeServices> m_services;
    gs::script::test::ScriptFolder m_folder;
    gs::script::detail::Engine m_engine;
};

nlohmann::json bpn(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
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

nlohmann::json bpw(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json bpg(std::string id, std::string kind, nlohmann::json nodes, nlohmann::json wires,
                   nlohmann::json extra = nlohmann::json::object())
{
    nlohmann::json graph = {{"id", std::move(id)},
                            {"kind", std::move(kind)},
                            {"name", "Graph"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        graph[it.key()] = it.value();
    }
    return graph;
}

nlohmann::json bpfile(std::string kind, nlohmann::json graphs)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", std::move(kind)},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

nlohmann::json toastNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}});
}

std::string compiled(const nlohmann::json& file, std::string module, const gs::bp::Context& context)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), context,
                        gs::bp::CompileOptions{.module = std::move(module), .debug = false});
    if (!result.ok) {
        std::string text;
        for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
            text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + "/" + diagnostic.pin + ": "
                  + diagnostic.text + "; ";
        }
        FAIL("the blueprint does not compile: " << text);
    }
    return result.javascript;
}

std::shared_ptr<gs::bp::Context> codeContext(std::string_view source)
{
    auto context = std::make_shared<gs::bp::Context>(*bp_test::context("logic.gsbp"));
    context->external = gs::bp::codeLibraryFunctions(source);
    return context;
}

std::shared_ptr<gs::bp::Context> blueprintLibraryContext(const gs::bp::Asset& library)
{
    auto context = std::make_shared<gs::bp::Context>(*bp_test::context("logic.gsbp"));
    context->external = gs::bp::externalsOf(library, "library.gsbp");
    return context;
}

nlohmann::json libraryAsset()
{
    return bpfile(
        "library",
        nlohmann::json::array(
            {bpg("f1", "function",
                 nlohmann::json::array({bpn("e1", "function.entry"),
                                        bpn("n2", "math.expression", {{"expression", "a + b"}}),
                                        bpn("n3", "math.expression", {{"expression", "a * b"}}),
                                        bpn("r1", "function.return")}),
                 nlohmann::json::array({bpw("e1", "then", "r1", "exec"), bpw("e1", "p1", "n2", "a"),
                                        bpw("e1", "p2", "n2", "b"), bpw("e1", "p1", "n3", "a"),
                                        bpw("e1", "p2", "n3", "b"), bpw("n2", "result", "r1", "p3"),
                                        bpw("n3", "result", "r1", "p4")}),
                 {{"name", "mix"},
                  {"public", true},
                  {"inputs", {{{"id", "p1"}, {"name", "a"}, {"type", "int"}},
                              {{"id", "p2"}, {"name", "b"}, {"type", "int"}}}},
                  {"outputs", {{{"id", "p3"}, {"name", "sum"}, {"type", "float"}},
                               {{"id", "p4"}, {"name", "product"}, {"type", "float"}}}},
                  {"locals", nlohmann::json::array()}}),
             bpg("g1", "event",
                 nlohmann::json::array({bpn("n10", "event.custom",
                                            {{"name", "ready"},
                                             {"public", true},
                                             {"params", {{{"id", "p1"}, {"name", "value"}, {"type", "int"}}}}}),
                                        toastNode("n11")}),
                 nlohmann::json::array({bpw("n10", "then", "n11", "exec"), bpw("n10", "p1", "n11", "message")}),
                 {{"name", ""}})}));
}

}

TEST_CASE("R10: a call to library.ts passes its arguments and gives the returned value on its result output")
{
    const std::string source = "export function twice(x: number): number { return x * 2; }\n";
    const nlohmann::json logic = bpfile(
        "profile",
        nlohmann::json::array(
            {bpg("g1", "event",
                 nlohmann::json::array({bpn("n1", "event.load"),
                                        bpn("n2", "call.library", {{"file", "library.ts"}, {"name", "twice"}},
                                            {{"x", 21}}),
                                        toastNode("n3")}),
                 nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                                        bpw("n2", "result", "n3", "message")}),
                 {{"name", "Events"}})}));
    const std::string javascript = compiled(logic, "logic.gsbp", *codeContext(source));
    CHECK(javascript.find("__bpM0[\"twice\"](21)") != std::string::npos);
    CHECK(javascript.find("__f.out[\"n2\"] = { result: __v };") != std::string::npos);

    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = javascript;
    Harness harness;
    harness.write("library.ts", source);
    harness.loadModules(modules, "logic.gsbp");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "42");
}

TEST_CASE("R10: a @pure library.ts function is a pure block that runs when its value is used")
{
    const std::string source = "/**\n * Doubles a number.\n * @pure\n */\n"
                               "export function twice(x: number): number { return x * 2; }\n";
    const nlohmann::json logic = bpfile(
        "profile",
        nlohmann::json::array(
            {bpg("g1", "event",
                 nlohmann::json::array({bpn("n1", "event.load"),
                                        bpn("n2", "call.library", {{"file", "library.ts"}, {"name", "twice"}},
                                            {{"x", 21}}),
                                        toastNode("n3")}),
                 nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message")}),
                 {{"name", "Events"}})}));
    const std::string javascript = compiled(logic, "logic.gsbp", *codeContext(source));
    CHECK(javascript.find("__bp.pure(__f, __e, \"n2\", __bpPn2)[\"result\"]") != std::string::npos);
    CHECK(javascript.find("function __bpPn2(__f, __e) {") != std::string::npos);
    CHECK(javascript.find("__bpM0[\"twice\"](21)") != std::string::npos);

    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = javascript;
    Harness harness;
    harness.write("library.ts", source);
    harness.loadModules(modules, "logic.gsbp");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "42");
}

TEST_CASE("R10: a call to a library.ts function that waits finishes before the path goes on")
{
    const std::string source = "export async function later(x: number): Promise<number> { await sleep(20); return x + 1; }\n";
    const nlohmann::json logic = bpfile(
        "profile",
        nlohmann::json::array(
            {bpg("g1", "event",
                 nlohmann::json::array({bpn("n1", "event.load"),
                                        bpn("n2", "call.library", {{"file", "library.ts"}, {"name", "later"}},
                                            {{"x", 5}}),
                                        toastNode("n3"), bpn("n4", "call.api", {{"member", "ui.toast"}},
                                                             {{"message", "after"}})}),
                 nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                                        bpw("n3", "then", "n4", "exec"), bpw("n2", "result", "n3", "message")}),
                 {{"name", "Events"}})}));
    const std::string javascript = compiled(logic, "logic.gsbp", *codeContext(source));
    CHECK(javascript.find("__bpM0[\"later\"](5)") != std::string::npos);

    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = javascript;
    Harness harness;
    harness.write("library.ts", source);
    harness.loadModules(modules, "logic.gsbp");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "6|after");
}

TEST_CASE("R10: a call to a blueprint library passes both arguments and reads both outputs")
{
    const nlohmann::json library = libraryAsset();
    const gs::bp::Asset parsed = bp_test::parse(library.dump());
    const std::string libraryModule = compiled(library, "library.gsbp", *bp_test::context("library.gsbp"));
    const nlohmann::json logic = bpfile(
        "profile",
        nlohmann::json::array(
            {bpg("g1", "event",
                 nlohmann::json::array({bpn("n1", "event.load"),
                                        bpn("n2", "call.blueprint", {{"file", "library.gsbp"}, {"name", "mix"}},
                                            {{"p1", 3}, {"p2", 4}}),
                                        toastNode("n3"), toastNode("n4")}),
                 nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                                        bpw("n3", "then", "n4", "exec"), bpw("n2", "p3", "n3", "message"),
                                        bpw("n2", "p4", "n4", "message")}),
                 {{"name", "Events"}})}));
    const std::string logicModule = compiled(logic, "logic.gsbp", *blueprintLibraryContext(parsed));
    CHECK(logicModule.find("__bpM0[\"mix\"](3, 4)") != std::string::npos);
    CHECK(logicModule.find("__v[\"p3\"]") != std::string::npos);
    CHECK(logicModule.find("__v[\"p4\"]") != std::string::npos);
    CHECK(logicModule.find("{ result: __v") == std::string::npos);

    gs::script::ScriptFiles modules;
    modules["library.gsbp"] = libraryModule;
    modules["logic.gsbp"] = logicModule;
    Harness harness;
    harness.write("library.gsbp", libraryModule);
    harness.loadModules(modules, "logic.gsbp", {"library.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "7|12");
}

TEST_CASE("R10: a call to a public custom event of another blueprint passes the argument to the event")
{
    const nlohmann::json library = libraryAsset();
    const gs::bp::Asset parsed = bp_test::parse(library.dump());
    const std::string libraryModule = compiled(library, "library.gsbp", *bp_test::context("library.gsbp"));
    const nlohmann::json logic = bpfile(
        "profile",
        nlohmann::json::array(
            {bpg("g1", "event",
                 nlohmann::json::array({bpn("n1", "event.load"),
                                        bpn("n2", "call.blueprint", {{"file", "library.gsbp"}, {"name", "ready"}},
                                            {{"p1", 9}}),
                                        bpn("n3", "call.api", {{"member", "ui.toast"}}, {{"message", "done"}})}),
                 nlohmann::json::array(
                     {bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}),
                 {{"name", "Events"}})}));
    const std::string logicModule = compiled(logic, "logic.gsbp", *blueprintLibraryContext(parsed));
    CHECK(logicModule.find("__bpM0[\"ready\"](9)") != std::string::npos);

    gs::script::ScriptFiles modules;
    modules["library.gsbp"] = libraryModule;
    modules["logic.gsbp"] = logicModule;
    Harness harness;
    harness.write("library.gsbp", libraryModule);
    harness.loadModules(modules, "logic.gsbp", {"library.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "9|done");
}
