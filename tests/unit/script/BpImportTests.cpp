#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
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

    void load(std::string_view entry, std::string_view code, gs::script::ScriptFiles compiled)
    {
        m_folder.write(entry, code);
        m_compiled = std::make_shared<gs::script::ScriptFiles>(std::move(compiled));
        gs::script::ScriptSource source = m_folder.source(std::string(entry));
        source.compiled = m_compiled;
        m_engine.load(1, source);
    }

    void start(std::string_view handler)
    {
        m_engine.start(m_ids.fetch_add(1, std::memory_order_relaxed) + 1, 1, std::string(handler));
    }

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

    [[nodiscard]] std::vector<std::string> logs() const
    {
        std::vector<std::string> lines;
        for (const Report& report : m_reports) {
            if (report.kind == ReportKind::Log) {
                lines.push_back(report.message);
            }
        }
        return lines;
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

    [[nodiscard]] std::string failure() const
    {
        std::string text;
        for (const Report& report : m_reports) {
            if (report.kind == ReportKind::TaskFailed || report.kind == ReportKind::ScriptFailed
                || report.kind == ReportKind::UnhandledRejection) {
                text += report.message;
                text += ' ';
            }
        }
        return text;
    }

private:
    gs::ManualClock m_clock;
    std::vector<Report> m_reports;
    std::atomic<bool> m_stop{false};
    std::atomic<gs::script::TaskId> m_ids{0};
    ScriptHost::Sink m_sink;
    std::shared_ptr<FakeServices> m_services;
    gs::script::test::ScriptFolder m_folder;
    std::shared_ptr<gs::script::ScriptFiles> m_compiled;
    gs::script::detail::Engine m_engine;
};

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

nlohmann::json logNode(std::string id, std::string text)
{
    return node(id, "call.api", {{"member", "log.info"}}, {{"values", {std::move(text)}}});
}

nlohmann::json fileOf(std::string kind, nlohmann::json graphs)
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

nlohmann::json functionOf(std::string id, std::string name, bool isPublic, nlohmann::json nodes,
                          nlohmann::json wires, nlohmann::json inputs = nlohmann::json::array())
{
    return {{"id", std::move(id)},
            {"kind", "function"},
            {"name", std::move(name)},
            {"public", isPublic},
            {"pure", false},
            {"category", ""},
            {"description", ""},
            {"inputs", std::move(inputs)},
            {"outputs", nlohmann::json::array()},
            {"locals", nlohmann::json::array()},
            {"nodes", std::move(nodes)},
            {"wires", std::move(wires)},
            {"comments", nlohmann::json::array()}};
}

nlohmann::json libraryWith(std::string functionName, nlohmann::json nodes, nlohmann::json wires,
                           nlohmann::json inputs = nlohmann::json::array())
{
    return fileOf("library", nlohmann::json::array({functionOf("f1", std::move(functionName), true,
                                                               std::move(nodes), std::move(wires),
                                                               std::move(inputs))}));
}

std::string compiledModule(const nlohmann::json& file, std::string_view module)
{
    const gs::bp::CompileResult result = gs::bp::compile(
        bp_test::parse(file.dump()), *bp_test::context(std::string(module)),
        gs::bp::CompileOptions{.module = std::string(module), .debug = false});
    REQUIRE(result.ok);
    return result.javascript;
}

}

TEST_CASE("R10: code imports a public function from library.gsbp and calls it with an argument")
{
    const nlohmann::json library = libraryWith(
        "combo",
        nlohmann::json::array({node("n1", "function.entry"),
                               node("n2", "call.api", {{"member", "ui.toast"}}),
                               node("n3", "function.return")}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n3", "exec"),
                               wire("n1", "p1", "n2", "message")}),
        nlohmann::json::array({{{"id", "p1"}, {"name", "message"}, {"type", "text"}}}));
    gs::script::ScriptFiles compiled;
    compiled.emplace("library.gsbp", compiledModule(library, "library.gsbp"));
    Harness harness;
    harness.load("logic.ts", R"ts(import { combo } from "./library.gsbp";

export function start(): void {
    combo("combo ran");
}
)ts",
                 compiled);
    harness.start("start");
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "combo ran");
}

TEST_CASE("R10: a latent public function is awaited by code")
{
    const nlohmann::json library = libraryWith(
        "slow",
        nlohmann::json::array({node("n1", "function.entry"),
                               node("n2", "flow.delay", nlohmann::json::object(), {{"duration", 50}}),
                               logNode("n3", "slow done"), node("n4", "function.return")}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n3", "exec"),
                               wire("n3", "then", "n4", "exec")}));
    gs::script::ScriptFiles compiled;
    compiled.emplace("library.gsbp", compiledModule(library, "library.gsbp"));
    Harness harness;
    harness.load("logic.ts", R"ts(import { slow } from "./library.gsbp";

export async function start(): Promise<void> {
    log.info("before");
    await slow();
    log.info("after");
}
)ts",
                 compiled);
    harness.start("start");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "before|slow done|after");
}

TEST_CASE("R10: code starts a public custom event and calls a public function of another blueprint")
{
    nlohmann::json blueprint = fileOf(
        "profile",
        nlohmann::json::array(
            {{{"id", "g1"},
             {"kind", "event"},
             {"name", "events"},
             {"nodes",
              nlohmann::json::array(
                  {node("n1", "event.custom",
                        {{"name", "boom"}, {"public", true}, {"params", nlohmann::json::array()}}),
                   logNode("n2", "event start"),
                   node("n3", "flow.delay", nlohmann::json::object(), {{"duration", 100}}),
                   logNode("n4", "event late")})},
             {"wires", nlohmann::json::array({wire("n1", "then", "n2", "exec"),
                                              wire("n2", "then", "n3", "exec"),
                                              wire("n3", "then", "n4", "exec")})},
             {"comments", nlohmann::json::array()}},
            functionOf("f1", "hello", true,
                       nlohmann::json::array({node("n5", "function.entry"), logNode("n6", "hello from the blueprint"),
                                              node("n7", "function.return")}),
                       nlohmann::json::array({wire("n5", "then", "n6", "exec"),
                                              wire("n6", "then", "n7", "exec")}))}));
    gs::script::ScriptFiles compiled;
    compiled.emplace("logic.gsbp", compiledModule(blueprint, "logic.gsbp"));
    Harness harness;
    harness.load("other.ts", R"ts(import { boom, hello } from "./logic.gsbp";

export async function start(): Promise<void> {
    log.info("calling");
    hello();
    await boom();
    log.info("called");
}
)ts",
                 compiled);
    harness.start("start");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "calling|hello from the blueprint|event start|called|event late");
}

TEST_CASE("R10: a private function of a blueprint is not exported to code")
{
    const nlohmann::json library = fileOf(
        "library",
        nlohmann::json::array(
            {functionOf("f1", "visible", true,
                        nlohmann::json::array({node("n1", "function.entry"), logNode("n2", "public"),
                                               node("n3", "function.return")}),
                        nlohmann::json::array({wire("n1", "then", "n2", "exec"),
                                               wire("n2", "then", "n3", "exec")})),
             functionOf("f2", "hidden", false,
                        nlohmann::json::array({node("n4", "function.entry"), logNode("n5", "private"),
                                               node("n6", "function.return")}),
                        nlohmann::json::array({wire("n4", "then", "n5", "exec"),
                                               wire("n5", "then", "n6", "exec")}))}));
    const gs::bp::CompileResult result = gs::bp::compile(
        bp_test::parse(library.dump()), *bp_test::context("library.gsbp"),
        gs::bp::CompileOptions{.module = "library.gsbp", .debug = false});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.declarations.find("export declare function visible(): void;") != std::string::npos);
    CHECK(result.declarations.find("hidden") == std::string::npos);
    CHECK(result.javascript.find("export { __bpEff1 as visible };") != std::string::npos);
    CHECK(result.javascript.find("as hidden") == std::string::npos);
}
