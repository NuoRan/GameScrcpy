#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Starter.h>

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
    std::vector<ControlInfo> controls() override { return listed; }
    bool pressControl(std::string_view id, bool down) override
    {
        presses.emplace_back(std::string(id), down);
        return true;
    }
    bool enableControl(std::string_view, bool) override { return true; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override { m_toasts.emplace_back(text); }

    void find(std::uint64_t request, const gs::script::FindQuery&) override { m_finds.push_back(request); }

    bool claimKey(std::string_view name) override { return !name.empty(); }

    [[nodiscard]] std::optional<std::uint64_t> takeFind()
    {
        if (m_finds.empty()) {
            return std::nullopt;
        }
        const std::uint64_t first = m_finds.front();
        m_finds.erase(m_finds.begin());
        return first;
    }

    [[nodiscard]] const std::vector<std::string>& toasts() const noexcept { return m_toasts; }

    std::vector<ControlInfo> listed;
    std::vector<std::pair<std::string, bool>> presses;

private:
    std::vector<std::string> m_toasts;
    std::vector<std::uint64_t> m_finds;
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

    void load(std::string_view javascript)
    {
        m_folder.write("logic.js", javascript);
        gs::script::ScriptSource source = m_folder.source("logic.js");
        m_engine.load(1, source);
    }

    gs::script::TaskId startTask()
    {
        const gs::script::TaskId id = ++m_ids;
        m_engine.start(id, 1, "default");
        return id;
    }

    void stopTask(gs::script::TaskId id)
    {
        m_engine.cancel(id);
        m_engine.unload(1);
    }

    void keyEvent(std::string_view name, bool down)
    {
        m_engine.event("key", std::string(name), down ? "true" : "false");
        m_engine.frame();
    }

    void setControls(std::vector<ControlInfo> controls)
    {
        m_services->listed = std::move(controls);
    }

    void loadModules(const gs::script::ScriptFiles& modules, std::string_view entry,
                     std::vector<std::string> parts = {},
                     std::vector<gs::script::ComponentModule> components = {})
    {
        gs::script::ScriptSource source;
        source.folder = m_folder.path();
        source.entry = std::string(entry);
        source.modules = std::move(parts);
        source.components = std::move(components);
        source.compiled = std::make_shared<const gs::script::ScriptFiles>(modules);
        m_engine.load(1, source);
    }

    void runOneTimer()
    {
        const std::optional<Microseconds> next = m_engine.nextTimer();
        if (!next) {
            return;
        }
        m_clock.set(*next);
        m_engine.fireTimers();
    }

    void write(std::string_view name, std::string_view text) const { m_folder.write(name, text); }

    void frame() { m_engine.frame(); }

    void answer(std::uint64_t request, std::string_view json) { m_engine.answer(request, std::string(json)); }

    void press(std::string_view name, bool down)
    {
        m_engine.event("key", std::string(name), down ? "true" : "false");
    }

    void component(std::string_view id, bool down)
    {
        m_engine.event("control", std::string(id), down ? "true" : "false");
        m_engine.frame();
    }

    void touch(std::string_view id, bool down)
    {
        const char* frame = down ? R"({"touching":true,"stick":{"x":0,"y":0},"aiming":false,"walking":false,"cancelled":false,"cell":-1})"
                                 : R"({"touching":false,"stick":{"x":0,"y":0},"aiming":false,"walking":false,"cancelled":false,"cell":-1})";
        m_engine.event("status", std::string(id), frame);
        m_engine.frame();
    }

    void status(std::string_view id, std::string_view json)
    {
        m_engine.event("status", std::string(id), std::string(json));
        m_engine.frame();
    }

    [[nodiscard]] std::optional<std::uint64_t> takeFind() { return m_services->takeFind(); }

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

    [[nodiscard]] std::vector<std::pair<std::string, bool>> presses() const { return m_services->presses; }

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

    [[nodiscard]] bool stopped() const
    {
        for (const Report& report : m_reports) {
            if (report.kind == ReportKind::TaskFailed || report.kind == ReportKind::TaskInterrupted
                || report.kind == ReportKind::ScriptFailed) {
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
                            {"name", "图"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        graph[it.key()] = it.value();
    }
    return graph;
}

nlohmann::json bpfile(nlohmann::json graphs)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

nlohmann::json eventGraph(nlohmann::json nodes, nlohmann::json wires)
{
    return bpg("g1", "event", std::move(nodes), std::move(wires));
}

nlohmann::json logNode(std::string id, std::string text)
{
    return bpn(id, "call.api", {{"member", "log.info"}}, {{"values", {std::move(text)}}});
}

std::string compiled(const nlohmann::json& file, std::string module = "logic.gsbp")
{
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(module),
                                                         gs::bp::CompileOptions{.module = module,
                                                                                .debug = false});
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

}

TEST_CASE("R10: a sequence starts its next output when the one before it waits, and the delay finishes after it")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.sequence", {{"count", 2}}),
                               logNode("n3", "0 start"),
                               bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 100}}),
                               logNode("n5", "0 done"),
                               logNode("n6", "1 start")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n2", "o1", "n6", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "0 start|1 start|0 done");
}

TEST_CASE("R10: a loop built from wires runs its body until doN stops it")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.doN", nlohmann::json::object(), {{"n", 3}}),
                               logNode("n3", "tick")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n2", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "tick|tick|tick");
}

TEST_CASE("R10: two paths into one node both run it")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.sequence", {{"count", 2}}),
                               logNode("n3", "a"),
                               logNode("n4", "b"),
                               logNode("n5", "join")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "exec"),
                               bpw("n2", "o1", "n4", "exec"), bpw("n3", "then", "n5", "exec"),
                               bpw("n4", "then", "n5", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "a|join|b|join");
}

TEST_CASE("R10: a value that a path did not compute reads as its type's default")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "count"}, {"type", "int"}, {"default", 1}}});
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.sequence", {{"count", 2}}),
                               bpn("n3", "flow.delay", nlohmann::json::object(), {{"duration", 50}}),
                               bpn("n4", "var.set", {{"variable", "v1"}}, {{"value", 5}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n2", "o1", "n5", "exec"),
                               bpw("n4", "result", "n5", "message")}))}));
    file["variables"] = variables;
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0");
}

TEST_CASE("R10: a function with a latent node is awaited before the path goes on")
{
    nlohmann::json function = bpg("f1", "function",
                                  nlohmann::json::array({bpn("n4", "function.entry"),
                                                         bpn("n5", "call.api", {{"member", "ui.toast"}}),
                                                         bpn("n6", "flow.delay", nlohmann::json::object(),
                                                             {{"duration", 20}}),
                                                         bpn("n7", "function.return")}),
                                  nlohmann::json::array({bpw("n4", "then", "n5", "exec"),
                                                         bpw("n5", "then", "n6", "exec"),
                                                         bpw("n6", "then", "n7", "exec"),
                                                         bpw("n4", "p1", "n5", "message")}),
                                  {{"inputs", {{{"id", "p1"}, {"name", "message"}, {"type", "text"}}}},
                                   {"outputs", nlohmann::json::array()},
                                   {"locals", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"),
                                           bpn("n2", "call.function", {{"function", "f1"}}, {{"p1", "hi"}}),
                                           logNode("n3", "after")}),
                    nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")})),
         function}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "hi");
    CHECK(joined(harness.logs()) == "after");
}

TEST_CASE("R10: a pure function called twice gives each call its own value")
{
    nlohmann::json function = bpg("f1", "function",
                                  nlohmann::json::array({bpn("n6", "function.entry"),
                                                         bpn("n7", "math.expression", {{"expression", "x * 2"}}),
                                                         bpn("n8", "function.return")}),
                                  nlohmann::json::array({bpw("n6", "p1", "n7", "x"),
                                                         bpw("n7", "result", "n8", "p2")}),
                                  {{"pure", true},
                                   {"inputs", {{{"id", "p1"}, {"name", "x"}, {"type", "int"}}}},
                                   {"outputs", {{{"id", "p2"}, {"name", "twice"}, {"type", "float"}}}},
                                   {"locals", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"),
                                           bpn("n2", "call.function", {{"function", "f1"}}, {{"p1", 2}}),
                                           bpn("n3", "call.function", {{"function", "f1"}}, {{"p1", 3}}),
                                           bpn("n4", "call.api", {{"member", "ui.toast"}}),
                                           bpn("n5", "call.api", {{"member", "ui.toast"}})}),
                    nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n4", "then", "n5", "exec"),
                                           bpw("n2", "p2", "n4", "message"), bpw("n3", "p2", "n5", "message")})),
         function}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "4|6");
}

TEST_CASE("R10: a custom event starts from another event with its arguments")
{
    nlohmann::json custom = bpn("n4", "event.custom",
                                {{"name", "切换了"}, {"public", false},
                                 {"params", {{{"id", "p1"}, {"name", "开着"}, {"type", "bool"}}}}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n4"}}, {{"p1", true}}),
                               logNode("n3", "after call"),
                               custom,
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n4", "then", "n5", "exec"), bpw("n4", "p1", "n5", "message")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "true");
    CHECK(joined(harness.logs()) == "after call");
}

TEST_CASE("R10: flow stop ends the invocation before the nodes after it")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n4", "flow.sequence", {{"count", 2}}),
                               bpn("n2", "flow.stop"), logNode("n3", "never")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n4", "o0", "n2", "exec"),
                               bpw("n4", "o1", "n3", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.logs().empty());
}

TEST_CASE("R10: a wire loop without a wait stops with the endless loop error")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.branch", nlohmann::json::object(), {{"condition", true}}),
                               bpn("n3", "flow.branch", nlohmann::json::object(), {{"condition", true}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "true", "n3", "exec"),
                               bpw("n3", "true", "n2", "exec")}))}));
    const std::string javascript = compiled(file);
    CHECK(javascript.find("__bp.step(__r, \"n2\",") != std::string::npos);
    CHECK(javascript.find("Probably an endless loop") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    harness.runTimers();
    CHECK(harness.stopped());
}

TEST_CASE("R10: an error in a node fails the invocation")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "touch.tap"}, {"overload", 0}}, {{"x", 2}, {"y", 0.5}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK(harness.failed());
    CHECK(harness.failure().find("GS-API-002") != std::string::npos);
}

TEST_CASE("R10: do once and flip flop keep their state between invocations of a custom event")
{
    nlohmann::json custom = bpn("n5", "event.custom",
                                {{"name", "tick"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n5"}}),
                               bpn("n3", "call.event", {{"event", "n5"}}),
                               bpn("n4", "call.event", {{"event", "n5"}}),
                               custom,
                               bpn("n6", "flow.doOnce"),
                               logNode("n7", "once"),
                               bpn("n8", "flow.flipFlop"),
                               logNode("n9", "A"),
                               logNode("n10", "B"),
                               bpn("n11", "flow.sequence", {{"count", 2}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n5", "then", "n11", "exec"),
                               bpw("n11", "o0", "n6", "exec"), bpw("n6", "then", "n7", "exec"),
                               bpw("n11", "o1", "n8", "exec"),
                               bpw("n8", "a", "n9", "exec"), bpw("n8", "b", "n10", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "once|A|B|A");
}

TEST_CASE("R10: select gives the chosen input and only that one is evaluated")
{
    nlohmann::json first = bpn("n2", "select", nlohmann::json::object(),
                               {{"condition", true}, {"whenTrue", "yes"}, {"whenFalse", "no"}});
    nlohmann::json second = bpn("n4", "select", nlohmann::json::object(),
                                {{"condition", false}, {"whenTrue", "yes"}, {"whenFalse", "no"}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), first,
                               bpn("n3", "call.api", {{"member", "ui.toast"}}), second,
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n5", "exec"),
                               bpw("n2", "result", "n3", "message"), bpw("n4", "result", "n5", "message")}))}));
    const std::string javascript = compiled(file);
    CHECK(javascript.find(" ? ") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "yes|no");
}

TEST_CASE("R10: a closed gate drops the pulse and an open one passes it")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.sequence", {{"count", 3}}),
                               bpn("n3", "flow.gate", {{"startClosed", true}}),
                               logNode("n4", "passed")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "enter"),
                               bpw("n3", "exit", "n4", "exec"), bpw("n2", "o1", "n3", "toggle"),
                               bpw("n2", "o2", "n3", "enter")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "passed");
}

TEST_CASE("R10: a multi gate drops pulses once every output was used without loop")
{
    nlohmann::json custom = bpn("n5", "event.custom",
                                {{"name", "tick"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n5"}}),
                               bpn("n3", "call.event", {{"event", "n5"}}),
                               bpn("n4", "call.event", {{"event", "n5"}}),
                               custom,
                               bpn("n6", "flow.multiGate", {{"count", 2}, {"loop", false}, {"random", false},
                                                            {"startIndex", 0}}),
                               logNode("n7", "a"),
                               logNode("n8", "b")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n5", "then", "n6", "exec"),
                               bpw("n6", "o0", "n7", "exec"), bpw("n6", "o1", "n8", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "a|b");
}

TEST_CASE("R10: a state machine runs its states in order and takes the transition")
{
    nlohmann::json start = bpg("s1", "state",
                               nlohmann::json::array({bpn("n5", "state.entry"),
                                                      logNode("n6", "大厅"),
                                                      bpn("n7", "state.goto", {{"state", "s2"}},
                                                          {{"reason", "点了开始"}})}),
                               nlohmann::json::array({bpw("n5", "then", "n6", "exec"),
                                                      bpw("n6", "then", "n7", "exec")}),
                               {{"name", "澶у巺"}, {"machine", "m1"}});
    nlohmann::json second = bpg("s2", "state",
                                nlohmann::json::array({bpn("n8", "state.entry"),
                                                       logNode("n9", "战斗"),
                                                       bpn("n10", "state.finish")}),
                                nlohmann::json::array({bpw("n8", "then", "n9", "exec"),
                                                       bpw("n9", "then", "n10", "exec")}),
                                {{"name", "鎴樻枟"}, {"machine", "m1"}});
    nlohmann::json machine = bpg("m1", "machine",
                                 nlohmann::json::array({bpn("n3", "machine.state", {{"state", "s1"}, {"start", true}}),
                                                        bpn("n4", "machine.state", {{"state", "s2"}})}),
                                 nlohmann::json::array(), {{"name", "挂机"}});
    const nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"),
                                           bpn("n2", "flow.machine", {{"machine", "m1"}})}),
                    nlohmann::json::array({bpw("n1", "then", "n2", "exec")})),
         machine, start, second}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "大厅|战斗");
}

TEST_CASE("R10: calling a custom event goes on when the event reaches its first latent node")
{
    nlohmann::json custom = bpn("n4", "event.custom",
                                {{"name", "late"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "call.event", {{"event", "n4"}}),
                               logNode("n3", "after"), custom, logNode("n5", "in"),
                               bpn("n6", "flow.delay", nlohmann::json::object(), {{"duration", 50}}),
                               logNode("n7", "late")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n4", "then", "n5", "exec"), bpw("n5", "then", "n6", "exec"),
                               bpw("n6", "then", "n7", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "in|after|late");
}

TEST_CASE("R10: a sequence starts its next output when the one before it waits in an API call")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "flow.sequence", {{"count", 2}}),
                               bpn("n3", "call.api", {{"member", "touch.tap"}, {"overload", 0}},
                                   {{"x", 0.5}, {"y", 0.5}, {"durationMs", 200}}),
                               logNode("n4", "tapped"), logNode("n5", "second")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n2", "o1", "n5", "exec")}))}));
    const std::string javascript = compiled(file);
    CHECK(javascript.find("__bp.wait(__r);") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "second|tapped");
}

TEST_CASE("R10: one macro used twice keeps a separate do once per use across its invocations")
{
    nlohmann::json macro = bpg("x1", "macro",
        nlohmann::json::array({bpn("m1", "macro.entry"), bpn("m2", "flow.doOnce"), logNode("m3", "pass"),
                               bpn("m4", "macro.exit")}),
        nlohmann::json::array({bpw("m1", "p1", "m2", "exec"), bpw("m2", "then", "m3", "exec"),
                               bpw("m3", "then", "m4", "p2")}),
        {{"name", "Once"},
         {"inputs", {{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}}}});
    nlohmann::json custom = bpn("n10", "event.custom",
                                {{"name", "tick"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n10"}}),
                               bpn("n3", "call.event", {{"event", "n10"}}),
                               bpn("n4", "call.event", {{"event", "n10"}}),
                               custom,
                               bpn("n5", "call.macro", {{"macro", "x1"}}),
                               bpn("n6", "call.macro", {{"macro", "x1"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n10", "then", "n5", "p1"),
                               bpw("n5", "p2", "n6", "p1")})),
         macro}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "pass|pass");
}

TEST_CASE("R10: a macro with a delay waits on every use")
{
    nlohmann::json macro = bpg("x1", "macro",
        nlohmann::json::array({bpn("m1", "macro.entry"),
                               bpn("m2", "flow.delay", nlohmann::json::object(), {{"duration", 50}}),
                               logNode("m3", "after"), bpn("m4", "macro.exit")}),
        nlohmann::json::array({bpw("m1", "p1", "m2", "exec"), bpw("m2", "then", "m3", "exec"),
                               bpw("m3", "then", "m4", "p2")}),
        {{"name", "Wait"},
         {"inputs", {{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}}}});
    const nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"),
                                           bpn("n2", "flow.sequence", {{"count", 2}}),
                                           bpn("n3", "call.macro", {{"macro", "x1"}}),
                                           bpn("n4", "call.macro", {{"macro", "x1"}})}),
                    nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "p1"),
                                           bpw("n2", "o1", "n4", "p1")})),
         macro}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "after|after");
}

TEST_CASE("R10: the two execution outputs of a macro reach their own nodes")
{
    nlohmann::json macro = bpg("x1", "macro",
        nlohmann::json::array({bpn("m1", "macro.entry"),
                               bpn("m2", "flow.branch", nlohmann::json::object(), {{"condition", true}}),
                               logNode("m3", "yes"), logNode("m4", "no"), bpn("m5", "macro.exit")}),
        nlohmann::json::array({bpw("m1", "p1", "m2", "exec"), bpw("m2", "true", "m3", "exec"),
                               bpw("m2", "false", "m4", "exec"), bpw("m3", "then", "m5", "p2"),
                               bpw("m4", "then", "m5", "p3")}),
        {{"name", "Branch"},
         {"inputs", {{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p2"}, {"name", "Yes"}, {"type", "exec"}},
                      {{"id", "p3"}, {"name", "No"}, {"type", "exec"}}}}});
    const nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "call.macro", {{"macro", "x1"}}),
                                           logNode("n3", "after yes"), logNode("n4", "after no")}),
                    nlohmann::json::array({bpw("n1", "then", "n2", "p1"), bpw("n2", "p2", "n3", "exec"),
                                           bpw("n2", "p3", "n4", "exec")})),
         macro}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "yes|after yes");
}

TEST_CASE("R10: a collapsed graph runs exactly like its expanded nodes and probes the inner ids")
{
    nlohmann::json nested = bpg("y1", "collapsed",
        nlohmann::json::array({bpn("t1", "tunnel.entry"),
                               bpn("t2", "flow.delay", nlohmann::json::object(), {{"duration", 30}}),
                               logNode("t3", "inner"), bpn("t4", "tunnel.exit")}),
        nlohmann::json::array({bpw("t1", "p1", "t2", "exec"), bpw("t2", "then", "t3", "exec"),
                               bpw("t3", "then", "t4", "p2")}),
        {{"name", "Steps"}, {"owner", "n2"},
         {"inputs", {{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}}}});
    const nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "graph.collapsed", {{"graph", "y1"}}),
                                           logNode("n3", "after")}),
                    nlohmann::json::array({bpw("n1", "then", "n2", "p1"), bpw("n2", "p2", "n3", "exec")})),
         nested}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "inner|after");

    const gs::bp::CompileResult debugged =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(),
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = true});
    REQUIRE(debugged.ok);
    CHECK(debugged.javascript.find("case \"n2.t3\"") != std::string::npos);
    CHECK(debugged.javascript.find("__gs.probe(\"t3\"") != std::string::npos);
}

TEST_CASE("R10: a macro that expands another macro works and a recursive one does not compile")
{
    nlohmann::json inner = bpg("x2", "macro",
        nlohmann::json::array({bpn("q1", "macro.entry"), logNode("q2", "inner macro"), bpn("q3", "macro.exit")}),
        nlohmann::json::array({bpw("q1", "p5", "q2", "exec"), bpw("q2", "then", "q3", "p6")}),
        {{"name", "Inner"},
         {"inputs", {{{"id", "p5"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p6"}, {"name", "Completed"}, {"type", "exec"}}}}});
    nlohmann::json outer = bpg("x1", "macro",
        nlohmann::json::array({bpn("m1", "macro.entry"), bpn("m2", "call.macro", {{"macro", "x2"}}),
                               bpn("m3", "macro.exit")}),
        nlohmann::json::array({bpw("m1", "p1", "m2", "p5"), bpw("m2", "p6", "m3", "p2")}),
        {{"name", "Outer"},
         {"inputs", {{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}}}});
    nlohmann::json callGraph = eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "call.macro", {{"macro", "x1"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "p1")}));
    const nlohmann::json file = bpfile(nlohmann::json::array({callGraph, outer, inner}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "inner macro");
    CHECK(compiled(file).find("case \"n2.m2.q2\"") != std::string::npos);

    nlohmann::json loop = bpg("x3", "macro",
        nlohmann::json::array({bpn("r1", "macro.entry"), bpn("r2", "call.macro", {{"macro", "x3"}}),
                               bpn("r3", "macro.exit")}),
        nlohmann::json::array({bpw("r1", "p1", "r2", "p1"), bpw("r2", "p2", "r3", "p2")}),
        {{"name", "Loop"},
         {"inputs", {{{"id", "p1"}, {"name", "Exec"}, {"type", "exec"}}}},
         {"outputs", {{{"id", "p2"}, {"name", "Completed"}, {"type", "exec"}}}}});
    const nlohmann::json bad = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("e1", "event.load"), bpn("e2", "call.macro", {{"macro", "x3"}})}),
                    nlohmann::json::array({bpw("e1", "then", "e2", "p1")})),
         loop}));
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(bad.dump()), *bp_test::context(),
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    CHECK_FALSE(result.ok);
    CHECK(result.javascript.empty());
    bool recursion = false;
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.code == "bp.macroRecursion") {
            recursion = true;
        }
    }
    CHECK(recursion);
}

TEST_CASE("R10: a macro of library.gsbp is expanded in another blueprint")
{
    const gs::bp::Asset library = bp_test::parse(R"({
        "format": "gamescrcpy.blueprint", "version": 1, "kind": "library",
        "graphs": [
            { "id": "x1", "kind": "macro", "name": "Shout",
              "inputs": [ { "id": "p1", "name": "Exec", "type": "exec" } ],
              "outputs": [ { "id": "p2", "name": "Completed", "type": "exec" } ],
              "nodes": [
                { "id": "m1", "type": "macro.entry", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
                { "id": "m2", "type": "call.api", "x": 300, "y": 60, "data": { "member": "ui.toast" },
                  "values": { "message": "from the library" }, "comment": "" },
                { "id": "m3", "type": "macro.exit", "x": 560, "y": 60, "data": {}, "values": {}, "comment": "" }
              ],
              "wires": [ { "from": [ "m1", "p1" ], "to": [ "m2", "exec" ] },
                         { "from": [ "m2", "then" ], "to": [ "m3", "p2" ] } ] }
        ]
    })");
    const gs::bp::Graph* macro = gs::bp::findGraph(library, "x1");
    REQUIRE(macro != nullptr);
    auto context = std::make_shared<gs::bp::Context>(*bp_test::context());
    context->macros.push_back(gs::bp::Macro{.file = "library.gsbp", .graph = *macro});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.macro", {{"macro", "x1"}, {"file", "library.gsbp"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "p1")}))}));
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *context,
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    if (!result.ok) {
        std::string text;
        for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
            text += diagnostic.code + " " + diagnostic.text + "; ";
        }
        FAIL("the blueprint does not compile: " << text);
    }
    Harness harness;
    harness.load(result.javascript);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "from the library");
}

namespace {

gs::bp::Param ifaceParam(std::string id, std::string name, std::string type)
{
    gs::bp::Param made;
    made.id = std::move(id);
    made.name = std::move(name);
    made.type = std::move(type);
    return made;
}

std::shared_ptr<gs::bp::Context> interfaceContext(std::string fileName)
{
    auto made = std::make_shared<gs::bp::Context>(*bp_test::context(fileName));
    gs::bp::InterfaceInfo info;
    info.name = "Damageable";
    info.file = "interfaces/Damageable.gsbp";
    gs::bp::InterfaceFunction function;
    function.name = "takeDamage";
    function.inputs.push_back(ifaceParam("p1", "amount", "float"));
    function.outputs.push_back(ifaceParam("p2", "left", "float"));
    info.functions.push_back(std::move(function));
    made->interfaces.push_back(std::move(info));
    return made;
}

std::string compiledModule(const nlohmann::json& file, const gs::bp::Context& context, std::string module)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), context,
                        gs::bp::CompileOptions{.module = std::move(module), .debug = false});
    if (!result.ok) {
        std::string text;
        for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
            text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + ": " + diagnostic.text
                  + "; ";
        }
        FAIL("the blueprint does not compile: " << text);
    }
    return result.javascript;
}

nlohmann::json damageFile()
{
    nlohmann::json graph = bpg("f1", "function",
                               nlohmann::json::array({bpn("n1", "function.entry"),
                                                      bpn("n2", "math.expression", {{"expression", "amount * 2"}}),
                                                      bpn("n3", "function.return")}),
                               nlohmann::json::array({bpw("n1", "then", "n3", "exec"),
                                                      bpw("n1", "p1", "n2", "amount"),
                                                      bpw("n2", "result", "n3", "p2")}),
                               {{"interface", "Damageable"},
                                {"name", "takeDamage"},
                                {"inputs", {{{"id", "p1"}, {"name", "amount"}, {"type", "float"}}}},
                                {"outputs", {{{"id", "p2"}, {"name", "left"}, {"type", "float"}}}}});
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "control"},
            {"control", "holdF"},
            {"implements", nlohmann::json::array({"Damageable"})},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({graph})}};
}

nlohmann::json callGraph(nlohmann::json nodes, nlohmann::json wires)
{
    return eventGraph(std::move(nodes), std::move(wires));
}

}

TEST_CASE("R10: a blueprint interface call runs the implementation of the target and reads its outputs")
{
    gs::script::ScriptFiles modules;
    modules["controls/holdF.gsbp"] = compiledModule(damageFile(), *interfaceContext("controls/holdF.gsbp"),
                                                    "controls/holdF.gsbp");
    const nlohmann::json logic = bpfile(nlohmann::json::array({callGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.interface", {{"interface", "Damageable"}, {"function", "takeDamage"}},
                                   {{"target", "holdF"}, {"p1", 5}}),
                               bpn("n3", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n2", "p2", "n3", "message")}))}));
    modules["logic.gsbp"] = compiledModule(logic, *interfaceContext("logic.gsbp"), "logic.gsbp");
    INFO("control module: " << modules["controls/holdF.gsbp"]);
    INFO("logic module: " << modules["logic.gsbp"]);
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"},
                         {.id = "tapG", .name = "Pick", .type = "Tap", .enabled = true, .props = "{}"}});
    harness.loadModules(modules, "logic.gsbp", {"controls/holdF.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "10");
}

TEST_CASE("R10: a target without an implementation gives the default outputs and the path goes on")
{
    gs::script::ScriptFiles modules;
    modules["controls/holdF.gsbp"] = compiledModule(damageFile(), *interfaceContext("controls/holdF.gsbp"),
                                                    "controls/holdF.gsbp");
    const nlohmann::json logic = bpfile(nlohmann::json::array({callGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.interface", {{"interface", "Damageable"}, {"function", "takeDamage"}},
                                   {{"target", "tapG"}, {"p1", 5}}),
                               bpn("n3", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n2", "p2", "n3", "message")}))}));
    modules["logic.gsbp"] = compiledModule(logic, *interfaceContext("logic.gsbp"), "logic.gsbp");
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"},
                         {.id = "tapG", .name = "Pick", .type = "Tap", .enabled = true, .props = "{}"}});
    harness.loadModules(modules, "logic.gsbp", {"controls/holdF.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0");
}

TEST_CASE("R10: a waiting implementation is awaited before the path goes on")
{
    nlohmann::json graph = bpg("f1", "function",
                               nlohmann::json::array({bpn("n4", "function.entry"),
                                                      bpn("n5", "flow.delay", nlohmann::json::object(),
                                                          {{"duration", 50}}),
                                                      logNode("n6", "inside"),
                                                      bpn("n3", "function.return")}),
                               nlohmann::json::array({bpw("n4", "then", "n5", "exec"),
                                                      bpw("n5", "then", "n6", "exec"),
                                                      bpw("n6", "then", "n3", "exec"),
                                                      bpw("n4", "p1", "n3", "p2")}),
                               {{"interface", "Damageable"},
                                {"name", "takeDamage"},
                                {"inputs", {{{"id", "p1"}, {"name", "amount"}, {"type", "float"}}}},
                                {"outputs", {{{"id", "p2"}, {"name", "left"}, {"type", "float"}}}}});
    nlohmann::json control = damageFile();
    control["graphs"] = nlohmann::json::array({graph});
    gs::script::ScriptFiles modules;
    modules["controls/holdF.gsbp"] = compiledModule(control, *interfaceContext("controls/holdF.gsbp"),
                                                    "controls/holdF.gsbp");
    const nlohmann::json logic = bpfile(nlohmann::json::array({callGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.interface", {{"interface", "Damageable"}, {"function", "takeDamage"}},
                                   {{"target", "holdF"}, {"p1", 5}}),
                               logNode("n7", "after")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n7", "exec")}))}));
    modules["logic.gsbp"] = compiledModule(logic, *interfaceContext("logic.gsbp"), "logic.gsbp");
    INFO("control module: " << modules["controls/holdF.gsbp"]);
    INFO("logic module: " << modules["logic.gsbp"]);
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"}});
    harness.loadModules(modules, "logic.gsbp", {"controls/holdF.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "inside|after");
}

TEST_CASE("R10: the implements check is true only for a target that implements the interface")
{
    gs::script::ScriptFiles modules;
    modules["controls/holdF.gsbp"] = compiledModule(damageFile(), *interfaceContext("controls/holdF.gsbp"),
                                                    "controls/holdF.gsbp");
    const nlohmann::json logic = bpfile(nlohmann::json::array({callGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "interface.implements", {{"interface", "Damageable"}},
                                   {{"target", "holdF"}}),
                               bpn("n3", "call.api", {{"member", "ui.toast"}}),
                               bpn("n4", "interface.implements", {{"interface", "Damageable"}},
                                   {{"target", "tapG"}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n5", "exec"),
                               bpw("n2", "result", "n3", "message"), bpw("n4", "result", "n5", "message")}))}));
    modules["logic.gsbp"] = compiledModule(logic, *interfaceContext("logic.gsbp"), "logic.gsbp");
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"},
                         {.id = "tapG", .name = "Pick", .type = "Tap", .enabled = true, .props = "{}"}});
    harness.loadModules(modules, "logic.gsbp", {"controls/holdF.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "true|false");
}

TEST_CASE("R10: two controls of one blueprint component keep their own implementations")
{
    nlohmann::json component = {
        {"format", "gamescrcpy.blueprint"},
        {"version", 1},
        {"kind", "component"},
        {"component", {{"name", "MyComp"}, {"description", ""}, {"icon", "hold"}, {"category", ""}, {"base", ""}}},
        {"implements", nlohmann::json::array({"Damageable"})},
        {"variables", nlohmann::json::array({{{"id", "v1"}, {"name", "factor"}, {"type", "float"},
                                              {"default", 2.0}, {"editable", true}}})},
        {"structs", nlohmann::json::array()},
        {"enums", nlohmann::json::array()},
        {"dispatchers", nlohmann::json::array()},
        {"graphs", nlohmann::json::array({bpg(
             "f1", "function",
             nlohmann::json::array({bpn("n1", "function.entry"),
                                    bpn("n2", "var.get", {{"variable", "v1"}}),
                                    bpn("n3", "math.expression", {{"expression", "amount * factor"}}),
                                    bpn("n4", "function.return")}),
             nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n1", "p1", "n3", "amount"),
                                    bpw("n2", "value", "n3", "factor"), bpw("n3", "result", "n4", "p2")}),
             {{"interface", "Damageable"},
              {"name", "takeDamage"},
              {"inputs", {{{"id", "p1"}, {"name", "amount"}, {"type", "float"}}}},
              {"outputs", {{{"id", "p2"}, {"name", "left"}, {"type", "float"}}}}})})}};
    gs::script::ScriptFiles modules;
    modules["@component/mine/myComp/component.gsbp"] =
        compiledModule(component, *interfaceContext("@component/mine/myComp/component.gsbp"),
                       "@component/mine/myComp/component.gsbp");
    const nlohmann::json logic = bpfile(nlohmann::json::array({callGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.interface", {{"interface", "Damageable"}, {"function", "takeDamage"}},
                                   {{"target", "a"}, {"p1", 5}}),
                               bpn("n3", "call.api", {{"member", "ui.toast"}}),
                               bpn("n4", "call.interface", {{"interface", "Damageable"}, {"function", "takeDamage"}},
                                   {{"target", "b"}, {"p1", 5}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n2", "p2", "n3", "message"), bpw("n4", "p2", "n5", "message")}))}));
    modules["logic.gsbp"] = compiledModule(logic, *interfaceContext("logic.gsbp"), "logic.gsbp");
    INFO("component module: " << modules["@component/mine/myComp/component.gsbp"]);
    INFO("logic module: " << modules["logic.gsbp"]);
    Harness harness;
    harness.setControls({{.id = "a", .name = "A", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/myComp\",\"props\":{\"factor\":3}}"},
                         {.id = "b", .name = "B", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/myComp\",\"props\":{\"factor\":2}}"}});
    harness.loadModules(modules, "logic.gsbp", {},
                        {gs::script::ComponentModule{.ref = "mine/myComp", .folder = {}, .entry = "component.gsbp",
                                                     .placed = true, .children = {}}});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "15|10");
}

TEST_CASE("R10: a loop starts the next turn without waiting for a delay in its body")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.forEach", nlohmann::json::object(), {{"list", {"A", "B", "C"}}}),
                               logNode("n3", ""),
                               bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 10}}),
                               logNode("n5", "done")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "body", "n3", "exec"),
                               bpw("n2", "item", "n3", "values"), bpw("n3", "then", "n4", "exec"),
                               bpw("n4", "then", "n5", "exec")}))}));
    const std::string javascript = compiled(file);
    CHECK(javascript.find("await __bp.turn(__r,") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "A|B|C|done");
}

TEST_CASE("R10: what follows the last turn of a loop runs once the last turn has started")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.forLoop", nlohmann::json::object(), {{"first", 0}, {"last", 2}}),
                               logNode("n3", "body"),
                               bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 30}}),
                               logNode("n5", "late"),
                               logNode("n6", "done")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "body", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n2", "done", "n6", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "body|body|body|done|late");
}

TEST_CASE("R10: a second event reads the value the first event's block left on the blueprint")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "count"}, {"type", "int"}, {"default", 0}}});
    const nlohmann::json write = bpn("n4", "event.custom",
                                     {{"name", "write"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json read = bpn("n6", "event.custom",
                                    {{"name", "read"}, {"public", false}, {"params", nlohmann::json::array()}});
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n4"}}),
                               bpn("n3", "call.event", {{"event", "n6"}}),
                               write,
                               bpn("n5", "var.set", {{"variable", "v1"}}, {{"value", 5}}),
                               read,
                               bpn("n7", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n4", "then", "n5", "exec"), bpw("n6", "then", "n7", "exec"),
                               bpw("n5", "result", "n7", "message")}))}));
    file["variables"] = variables;
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "5");
}

TEST_CASE("R10: reading a block that never ran gives the type's default, also from another event")
{
    const nlohmann::json write = bpn("n4", "event.custom",
                                     {{"name", "write"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json read = bpn("n6", "event.custom",
                                    {{"name", "read"}, {"public", false}, {"params", nlohmann::json::array()}});
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n6"}}),
                               write,
                               bpn("n5", "var.set", {{"variable", "v1"}}, {{"value", 5}}),
                               read,
                               bpn("n7", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n6", "then", "n7", "exec"), bpw("n5", "result", "n7", "message")}))}));
    file["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "count"}, {"type", "int"}, {"default", 0}}});
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0");
}

TEST_CASE("R10: two controls of one component blueprint keep separate block outputs")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "tag"}, {"type", "text"}, {"default", ""}, {"editable", true}},
         {{"id", "v2"}, {"name", "out"}, {"type", "text"}, {"default", ""}}});
    nlohmann::json component = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.ready"),
                               bpn("n2", "var.set", {{"variable", "v2"}}),
                               bpn("n6", "var.get", {{"variable", "v1"}}),
                               bpn("n3", "event.ready"),
                               bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 20}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n6", "value", "n2", "value"),
                               bpw("n3", "then", "n4", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n2", "result", "n5", "message")}))}));
    component["kind"] = "component";
    component["component"] = {{"name", "Inst"}, {"description", ""}, {"icon", "hold"}, {"category", ""},
                              {"base", "builtin:none"}};
    component["variables"] = variables;
    gs::script::ScriptFiles modules;
    modules["@component/mine/inst/component.gsbp"] = compiled(component, "component.gsbp");
    modules["logic.gsbp"] = "export {};\n";
    Harness harness;
    harness.setControls({{.id = "a", .name = "A", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/inst\",\"props\":{\"tag\":\"A\"}}"},
                         {.id = "b", .name = "B", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/inst\",\"props\":{\"tag\":\"B\"}}"}});
    harness.loadModules(modules, "logic.gsbp", {},
                        {gs::script::ComponentModule{.ref = "mine/inst", .folder = {}, .entry = "component.gsbp",
                                                     .placed = true, .children = {}}});
    harness.frame();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "A|B");
}

TEST_CASE("R10: every call of a custom event starts a run, also while the last one waits")
{
    const nlohmann::json custom = bpn("n4", "event.custom",
                                      {{"name", "go"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.event", {{"event", "n4"}}),
                               bpn("n3", "call.event", {{"event", "n4"}}),
                               custom,
                               logNode("n5", "go")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n4", "then", "n5", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "go|go");
}

TEST_CASE("R10: a Delay ignores a second arrival while it counts down, so what follows runs once")
{
    const nlohmann::json custom = bpn("n20", "event.custom",
                                      {{"name", "go"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n6", "call.event", {{"event", "n20"}}),
                               bpn("n7", "call.event", {{"event", "n20"}}),
                               custom,
                               logNode("n3", "before"),
                               bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 50}}),
                               logNode("n5", "after")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n6", "then", "n7", "exec"),
                               bpw("n20", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                               bpw("n4", "then", "n5", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "before|before|after");
}

TEST_CASE("R10: a Retriggerable Delay starts its countdown again on a second arrival")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n6", "call.event", {{"event", "n4"}}),
                               bpn("n7", "flow.delay", nlohmann::json::object(), {{"duration", 30}}),
                               bpn("n8", "call.event", {{"event", "n4"}}),
                               bpn("n9", "flow.delay", nlohmann::json::object(), {{"duration", 30}}),
                               logNode("n10", "60"),
                               bpn("n4", "event.custom",
                                   {{"name", "go"}, {"public", false}, {"params", nlohmann::json::array()}}),
                               logNode("n3", "before"),
                               bpn("n11", "flow.retriggerableDelay", nlohmann::json::object(), {{"duration", 50}}),
                               logNode("n5", "after")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n6", "then", "n7", "exec"),
                               bpw("n7", "then", "n8", "exec"), bpw("n8", "then", "n9", "exec"),
                               bpw("n9", "then", "n10", "exec"), bpw("n4", "then", "n3", "exec"),
                               bpw("n3", "then", "n11", "exec"), bpw("n11", "then", "n5", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "before|before|60|after");
}

TEST_CASE("R10: an interface implementation keeps its frame and its delay on the blueprint instance")
{
    nlohmann::json file = damageFile();
    nlohmann::json& graph = file["graphs"][0];
    graph["nodes"].push_back(bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 20}}));
    graph["wires"] = nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n4", "then", "n3", "exec"),
                                           bpw("n1", "p1", "n2", "amount"), bpw("n2", "result", "n3", "p2")});
    const std::string module = compiledModule(file, *interfaceContext("controls/holdF.gsbp"),
                                              "controls/holdF.gsbp");
    CHECK(module.find("__bp.registerInterface(globalThis.controls[\"holdF\"], \"Damageable\", {")
          != std::string::npos);
    CHECK(module.find("const __f = __bp.frame(") != std::string::npos);
    CHECK(module.find(", __bpInst);") != std::string::npos);
    CHECK(module.find("__bp.delay(__f, \"n4\", 20, false)") != std::string::npos);
}

TEST_CASE("R10: the runtime store keeps two blueprint instances apart and gives the default when nothing ran")
{
    Harness harness;
    harness.load(R"js(
const first = __bp.inst();
const second = __bp.inst();
const frameA = __bp.frame("", first);
const frameB = __bp.frame("", second);
frameA.out.n1 = { result: "A" };
frameB.out.n1 = { result: "B" };
const fresh = __bp.frame("", __bp.inst());
log.info(__bp.out(frameA, "n1", "result", "?") + "," + __bp.out(frameB, "n1", "result", "?")
    + "," + __bp.out(fresh, "n1", "result", "?"));
)js");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "A,B,?");
}

TEST_CASE("R10: the runtime conversion truncates, gives 0 for text that is not a number and reads enums")
{
    Harness harness;
    harness.load(R"js(
const options = ["idle", "fight"];
log.info([
    __bp.convert("text", "int", "12.9"),
    __bp.convert("text", "int", "abc"),
    __bp.convert("text", "int", " 7 "),
    __bp.convert("text", "float", "2.5"),
    __bp.convert("text", "float", "no"),
    __bp.convert("float", "int", -2.9),
    __bp.convert("int", "float", 3),
    __bp.convert("enum:t2", "int", "fight", options),
    __bp.convert("enum:t2", "int", "gone", options),
    __bp.convert("text", "enum:t2", "fight", options),
    __bp.convert("text", "enum:t2", "gone", options),
    __bp.convert("enum:t2", "text", "idle", options),
    __bp.convert("bool", "text", true),
    __bp.convert("int", "text", 3),
].join(","));
)js");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "12,0,7,2.5,0,-2,3,1,0,fight,idle,idle,true,3");
}

TEST_CASE("R10: text going into an int target converts, truncating and giving 0 for text that is not a number")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "var.get", {{"variable", "v1"}}),
                               bpn("n3", "var.set", {{"variable", "v3"}}),
                               bpn("n4", "var.get", {{"variable", "v2"}}),
                               bpn("n5", "var.set", {{"variable", "v4"}}),
                               bpn("n6", "var.get", {{"variable", "v5"}}),
                               bpn("n7", "var.set", {{"variable", "v6"}}),
                               bpn("n8", "var.get", {{"variable", "v3"}}),
                               bpn("n9", "call.api", {{"member", "ui.toast"}}),
                               bpn("n10", "var.get", {{"variable", "v4"}}),
                               bpn("n11", "call.api", {{"member", "ui.toast"}}),
                               bpn("n12", "var.get", {{"variable", "v6"}}),
                               bpn("n13", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "value", "n3", "value"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "value", "n5", "value"),
                               bpw("n5", "then", "n7", "exec"), bpw("n6", "value", "n7", "value"),
                               bpw("n7", "then", "n9", "exec"), bpw("n8", "value", "n9", "message"),
                               bpw("n9", "then", "n11", "exec"), bpw("n10", "value", "n11", "message"),
                               bpw("n11", "then", "n13", "exec"), bpw("n12", "value", "n13", "message")}))}));
    file["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "first"}, {"type", "text"}, {"default", "12.9"}},
         {{"id", "v2"}, {"name", "second"}, {"type", "text"}, {"default", "abc"}},
         {{"id", "v5"}, {"name", "third"}, {"type", "text"}, {"default", " -7.8 "}},
         {{"id", "v3"}, {"name", "a"}, {"type", "int"}, {"default", 0}},
         {{"id", "v4"}, {"name", "b"}, {"type", "int"}, {"default", 0}},
         {{"id", "v6"}, {"name", "c"}, {"type", "int"}, {"default", 0}}});
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "12|0|-7");
}

TEST_CASE("R10: an enum becomes its option index and text becomes an enum by the option's name")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "enum.value", {{"enum", "t2"}, {"option", "fight"}}),
                               bpn("n3", "var.set", {{"variable", "v3"}}),
                               bpn("n4", "var.get", {{"variable", "v4"}}),
                               bpn("n5", "var.set", {{"variable", "v5"}}),
                               bpn("n8", "var.get", {{"variable", "v1"}}),
                               bpn("n9", "var.set", {{"variable", "v6"}}),
                               bpn("n12", "var.get", {{"variable", "v3"}}),
                               bpn("n7", "call.api", {{"member", "ui.toast"}}),
                               bpn("n6", "var.get", {{"variable", "v5"}}),
                               bpn("n11", "call.api", {{"member", "ui.toast"}}),
                               bpn("n10", "var.get", {{"variable", "v6"}}),
                               bpn("n13", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "value", "n3", "value"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "value", "n5", "value"),
                               bpw("n5", "then", "n9", "exec"), bpw("n8", "value", "n9", "value"),
                               bpw("n9", "then", "n7", "exec"), bpw("n12", "value", "n7", "message"),
                               bpw("n7", "then", "n11", "exec"), bpw("n6", "value", "n11", "message"),
                               bpw("n11", "then", "n13", "exec"), bpw("n10", "value", "n13", "message")}))}));
    file["enums"] = nlohmann::json::array({{{"id", "t2"}, {"name", "Mode"}, {"options", {"idle", "fight"}}}});
    file["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "typed"}, {"type", "text"}, {"default", "zzz"}},
         {{"id", "v4"}, {"name", "label"}, {"type", "text"}, {"default", "fight"}},
         {{"id", "v5"}, {"name", "one"}, {"type", "enum:t2"}, {"default", "idle"}},
         {{"id", "v6"}, {"name", "two"}, {"type", "enum:t2"}, {"default", "idle"}},
         {{"id", "v3"}, {"name", "index"}, {"type", "int"}, {"default", 0}}});
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "1|fight|idle");
}

TEST_CASE("R10: text becomes a float and a Convert block turns a float into an int by truncating")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "var.get", {{"variable", "v1"}}),
                               bpn("n3", "var.set", {{"variable", "v2"}}),
                               bpn("n4", "var.get", {{"variable", "v3"}}),
                               bpn("n5", "var.set", {{"variable", "v4"}}),
                               bpn("n6", "var.get", {{"variable", "v5"}}),
                               bpn("n7", "convert", {{"from", "float"}, {"to", "int"}}),
                               bpn("n8", "var.set", {{"variable", "v6"}}),
                               bpn("n9", "var.get", {{"variable", "v8"}}),
                               bpn("n10", "convert", {{"from", "float"}, {"to", "int"}}),
                               bpn("n11", "var.set", {{"variable", "v7"}}),
                               bpn("n12", "var.get", {{"variable", "v2"}}),
                               bpn("n13", "call.api", {{"member", "ui.toast"}}),
                               bpn("n14", "var.get", {{"variable", "v4"}}),
                               bpn("n15", "call.api", {{"member", "ui.toast"}}),
                               bpn("n16", "var.get", {{"variable", "v6"}}),
                               bpn("n17", "call.api", {{"member", "ui.toast"}}),
                               bpn("n18", "var.get", {{"variable", "v7"}}),
                               bpn("n19", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "value", "n3", "value"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "value", "n5", "value"),
                               bpw("n5", "then", "n8", "exec"), bpw("n6", "value", "n7", "value"),
                               bpw("n7", "result", "n8", "value"), bpw("n8", "then", "n11", "exec"),
                               bpw("n9", "value", "n10", "value"), bpw("n10", "result", "n11", "value"),
                               bpw("n11", "then", "n13", "exec"), bpw("n12", "value", "n13", "message"),
                               bpw("n13", "then", "n15", "exec"), bpw("n14", "value", "n15", "message"),
                               bpw("n15", "then", "n17", "exec"), bpw("n16", "value", "n17", "message"),
                               bpw("n17", "then", "n19", "exec"), bpw("n18", "value", "n19", "message")}))}));
    file["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "good"}, {"type", "text"}, {"default", "2.5"}},
         {{"id", "v3"}, {"name", "bad"}, {"type", "text"}, {"default", "abc"}},
         {{"id", "v5"}, {"name", "raw"}, {"type", "float"}, {"default", 2.9}},
         {{"id", "v8"}, {"name", "below"}, {"type", "float"}, {"default", -2.9}},
         {{"id", "v2"}, {"name", "parsed"}, {"type", "float"}, {"default", 0}},
         {{"id", "v4"}, {"name", "missing"}, {"type", "float"}, {"default", 1}},
         {{"id", "v6"}, {"name", "high"}, {"type", "int"}, {"default", 0}},
         {{"id", "v7"}, {"name", "low"}, {"type", "int"}, {"default", 0}}});
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "2.5|0|2|-2");
}

TEST_CASE("R10: a property read block gives the value the component has")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "get.control", {{"control", "holdF"}, {"member", "enabled"}}),
                               bpn("n3", "flow.branch"),
                               logNode("n4", "on"),
                               logNode("n5", "off")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "value", "n3", "condition"),
                               bpw("n3", "true", "n4", "exec"), bpw("n3", "false", "n5", "exec")}))}));
    Harness harness;
    harness.setControls({{"holdF", "Fire", "Hold", true, "{}"}});
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "on");
}

TEST_CASE("R10: a result object gives its properties to the graph")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "device.info"}}),
                               bpn("n3", "convert", {{"from", "float"}, {"to", "text"}}),
                               bpn("n4", "call.api", {{"member", "ui.toast"}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n2", "model", "n4", "message"), bpw("n2", "width", "n3", "value"),
                               bpw("n3", "result", "n5", "message")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "Pixel|1080");
}

TEST_CASE("R10: a custom event used as a handler of an API call runs where the API calls it")
{
    const nlohmann::json custom = bpn("n2", "event.custom",
                                      {{"name", "work"}, {"public", false}, {"params", nlohmann::json::array()}});
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               custom,
                               bpn("n3", "call.api", {{"member", "retry"}}, {{"times", 0}}),
                               logNode("n4", "after"),
                               logNode("n5", "work")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                               bpw("n2", "delegate", "n3", "action"), bpw("n2", "then", "n5", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "work|after");
}

namespace {

bool said(const std::vector<std::string>& lines, std::string_view text)
{
    for (const std::string& line : lines) {
        if (line == text) {
            return true;
        }
    }
    return false;
}

nlohmann::json taskFileOf(nlohmann::json nodes, nlohmann::json wires)
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(std::move(nodes), std::move(wires))}));
    file["kind"] = "task";
    return file;
}

std::size_t timesSaid(const std::vector<std::string>& lines, std::string_view text)
{
    std::size_t total = 0;
    for (const std::string& line : lines) {
        if (line == text) {
            ++total;
        }
    }
    return total;
}

}

TEST_CASE("R10: a task registers its key and timer events and its load path inside its run")
{
    const nlohmann::json file = taskFileOf(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "event.key", {{"key", "F"}, {"trigger", "onPress"}}),
                               bpn("n3", "event.api", {{"member", "every"}}, {{"intervalMs", 100}}),
                               bpn("n4", "event.task"),
                               logNode("n5", "loaded"),
                               logNode("n6", "pressed"),
                               logNode("n7", "tick"),
                               logNode("n8", "task")}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n2", "then", "n6", "exec"),
                               bpw("n3", "then", "n7", "exec"), bpw("n4", "then", "n8", "exec")}));
    const std::string javascript = compiled(file, "task.gsbp");
    const std::size_t run = javascript.find("async run(__ctx) {");
    REQUIRE(run != std::string::npos);
    const std::size_t keys = javascript.find("globalThis.keys[\"F\"].onPress(");
    const std::size_t every = javascript.find("globalThis.every(");
    const std::size_t load = javascript.find("__bp.task(");
    const std::size_t task = javascript.find("__bpGg1(__f0, __bp.path(__f0), \"n4\", \"\", __ctx);");
    REQUIRE(keys != std::string::npos);
    REQUIRE(every != std::string::npos);
    REQUIRE(load != std::string::npos);
    REQUIRE(task != std::string::npos);
    CHECK(keys > run);
    CHECK(every > run);
    CHECK(load > run);
    CHECK(task > load);
}

TEST_CASE("R10: a task's key event and its one-shot timer fire while the task runs")
{
    const nlohmann::json file = taskFileOf(
        nlohmann::json::array({bpn("n2", "event.key", {{"key", "F"}, {"trigger", "onPress"}}),
                               bpn("n3", "event.api", {{"member", "after"}}, {{"delayMs", 50}}),
                               bpn("n4", "event.task"),
                               bpn("n5", "flow.delay", nlohmann::json::object(), {{"duration", 300}}),
                               logNode("n6", "pressed"),
                               logNode("n7", "later"),
                               logNode("n8", "task")}),
        nlohmann::json::array({bpw("n2", "then", "n6", "exec"), bpw("n3", "then", "n7", "exec"),
                               bpw("n4", "then", "n5", "exec"), bpw("n5", "then", "n8", "exec")}));
    Harness harness;
    harness.load(compiled(file, "task.gsbp"));
    harness.startTask();
    harness.keyEvent("KeyF", true);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(timesSaid(harness.logs(), "pressed") == 1);
    CHECK(said(harness.logs(), "later"));
    CHECK(said(harness.logs(), "task"));
    harness.keyEvent("KeyF", true);
    harness.runTimers();
    CHECK(timesSaid(harness.logs(), "pressed") == 1);
}

TEST_CASE("R10: a task runs what follows On Logic Loaded once")
{
    const nlohmann::json file = taskFileOf(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n4", "event.task"), logNode("n5", "loaded"),
                               logNode("n8", "task")}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n4", "then", "n8", "exec")}));
    Harness harness;
    harness.load(compiled(file, "task.gsbp"));
    harness.startTask();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(said(harness.logs(), "loaded"));
    CHECK(said(harness.logs(), "task"));
}

TEST_CASE("R10: what a task starts in On Logic Loaded lives until the task ends")
{
    const nlohmann::json file = taskFileOf(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "timer.set", nlohmann::json::object(), {{"time", 0.1}, {"looping", true}}),
                               bpn("n7", "event.custom", {{"name", "tick"}, {"public", false}, {"params", nlohmann::json::array()}}),
                               logNode("n3", "tick"),
                               bpn("n4", "event.task"),
                               bpn("n5", "flow.delay", nlohmann::json::object(), {{"duration", 1000}}),
                               logNode("n6", "done")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n7", "delegate", "n2", "event"),
                               bpw("n7", "then", "n3", "exec"), bpw("n4", "then", "n5", "exec"),
                               bpw("n5", "then", "n6", "exec")}));
    Harness harness;
    harness.load(compiled(file, "task.gsbp"));
    const gs::script::TaskId task = harness.startTask();
    harness.runOneTimer();
    harness.runOneTimer();
    CHECK_FALSE(harness.failed());
    CHECK(timesSaid(harness.logs(), "tick") == 2);
    harness.stopTask(task);
    harness.runOneTimer();
    harness.runOneTimer();
    CHECK(timesSaid(harness.logs(), "tick") == 2);
    CHECK_FALSE(said(harness.logs(), "done"));
}

namespace {

nlohmann::json componentFile(nlohmann::json graphs)
{
    nlohmann::json file = bpfile(std::move(graphs));
    file["kind"] = "component";
    file["component"] = {{"name", "Part"}, {"description", ""}, {"icon", "pin"}, {"category", ""},
                         {"base", "builtin:none"}};
    return file;
}

}

TEST_CASE("R10: code hears a component blueprint's public event")
{
    nlohmann::json component = componentFile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.key", {{"key", "F"}, {"trigger", "onPress"}}),
                               bpn("n2", "call.event", {{"event", "n4"}}),
                               bpn("n4", "event.custom",
                                   {{"name", "pressed"}, {"public", true}, {"params", nlohmann::json::array()}}),
                               logNode("n5", "inside")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n4", "then", "n5", "exec")}))}));
    gs::script::ScriptFiles modules;
    modules["@component/mine/part/component.gsbp"] = compiled(component, "component.gsbp");
    modules["logic.gsbp"] = "controls.a.pressed.on(() => log.info(\"heard\"));\nexport {};\n";
    Harness harness;
    harness.setControls({{.id = "a", .name = "A", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/part\"}"}});
    harness.loadModules(modules, "logic.gsbp", {},
                        {gs::script::ComponentModule{.ref = "mine/part", .folder = {}, .entry = "component.gsbp",
                                                     .placed = true, .children = {}}});
    harness.frame();
    harness.runTimers();
    harness.keyEvent("KeyF", true);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(said(harness.logs(), "inside"));
    CHECK(said(harness.logs(), "heard"));
}

TEST_CASE("R10: a component blueprint runs what follows On Logic Loaded once per instance")
{
    nlohmann::json component = componentFile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), logNode("n2", "loaded")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    gs::script::ScriptFiles modules;
    modules["@component/mine/part/component.gsbp"] = compiled(component, "component.gsbp");
    modules["logic.gsbp"] = "export {};\n";
    Harness harness;
    harness.setControls({{.id = "a", .name = "A", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/part\"}"},
                         {.id = "b", .name = "B", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/part\"}"}});
    harness.loadModules(modules, "logic.gsbp", {},
                        {gs::script::ComponentModule{.ref = "mine/part", .folder = {}, .entry = "component.gsbp",
                                                     .placed = true, .children = {}}});
    harness.frame();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(timesSaid(harness.logs(), "loaded") == 2);
}

TEST_CASE("R10: a blueprint reads a placed component's setting and gets its value")
{
    nlohmann::json component = componentFile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.ready")}), nlohmann::json::array())}));
    component["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "speed"}, {"type", "float"}, {"default", 7}, {"editable", true}}});
    gs::script::ScriptFiles modules;
    modules["@component/mine/part/component.gsbp"] = compiled(component, "component.gsbp");
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "get.control", {{"control", "a"}, {"prop", "speed"}}),
                               bpn("n3", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "value", "n3", "message")}))}));
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("logic.gsbp");
    context->controls.push_back({.id = "a",
                                 .name = "A",
                                 .type = "Component",
                                 .key = {},
                                 .component = "mine/part",
                                 .settings = {{.name = "speed", .kind = "number", .label = "Speed"}}});
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *context,
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    modules["logic.gsbp"] = result.javascript;
    Harness harness;
    harness.setControls({{.id = "a", .name = "A", .type = "component", .enabled = true,
                          .props = "{\"component\":\"mine/part\"}"}});
    harness.loadModules(modules, "logic.gsbp", {},
                        {gs::script::ComponentModule{.ref = "mine/part", .folder = {}, .entry = "component.gsbp",
                                                     .placed = true, .children = {}}});
    harness.frame();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "7");
}

TEST_CASE("R10: a vision.watch event loads and fires with its appear handler")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.api", {{"member", "vision.watch"}},
                                   {{"image", "res/chest.png"}}),
                               bpn("n2", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n1", "score", "n2", "message")}))}));
    const std::string javascript = compiled(file);
    CHECK(javascript.find("__bp.subscribe(__bpInst, \"n1\", () => globalThis.vision.watch(") != std::string::npos);
    CHECK(javascript.find("globalThis.vision.watch(\"res/chest.png\",") != std::string::npos);
    CHECK(javascript.find(", undefined, { again: \"parallel\" }));") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    CHECK_FALSE(harness.failed());
    const std::optional<std::uint64_t> look = harness.takeFind();
    REQUIRE(look.has_value());
    harness.answer(*look, R"({"x":0.25,"y":0.25,"width":0.3,"height":0.1,"score":0.95})");
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0.95");
}

TEST_CASE("R10: a vision.watch event with no onGone handler stays quiet while the picture is absent")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.api", {{"member", "vision.watch"}},
                                   {{"image", "res/chest.png"}}),
                               bpn("n2", "call.api", {{"member", "log.info"}}, {{"values", {"appeared"}}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    const std::optional<std::uint64_t> first = harness.takeFind();
    REQUIRE(first.has_value());
    harness.answer(*first, "null");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.logs().empty());
}

TEST_CASE("R10: a registration keeps its handle on the blueprint, and a promise handle when it settles")
{
    Harness harness;
    harness.load(R"js(
const first = __bp.inst();
const frame = __bp.frame("", first);
const handle = { dispose() {} };
__bp.subscribe(first, "n1", () => handle);
__bp.subscribe(first, "n2", () => Promise.resolve(handle));
log.info(String(__bp.out(frame, "n1", "subscription", null) === handle));
log.info(String(__bp.out(frame, "n2", "subscription", null) === null));
Promise.resolve().then(() => log.info(String(__bp.out(frame, "n2", "subscription", null) === handle)));
)js");
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "true|true|true");
}

TEST_CASE("R10: a key event whose key is empty registers nothing and does not throw")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.key", {{"key", ""}, {"trigger", "onPress"}}),
                               logNode("n2", "pressed")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    const std::string javascript = compiled(file);
    CHECK(javascript.find("if (\"\" !== \"\"") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    CHECK_FALSE(harness.failed());
    harness.press("F", true);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.logs().empty());
}

TEST_CASE("R10: a key event takes its key from a key variable")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.key", {{"key", ""}, {"keyVariable", "v1"}, {"trigger", "onPress"}}),
                               logNode("n2", "pressed")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    file["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "fireKey"}, {"type", "key"}, {"default", "F"}}});
    const std::string javascript = compiled(file);
    CHECK(javascript.find("if (fireKey !== \"\"") != std::string::npos);
    CHECK(javascript.find("globalThis.keys[fireKey].onPress(") != std::string::npos);
    Harness harness;
    harness.load(javascript);
    CHECK_FALSE(harness.failed());
    harness.press("KeyF", true);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "pressed");
    harness.press("KeyG", true);
    harness.runTimers();
    CHECK(joined(harness.logs()) == "pressed");
}

TEST_CASE("R10: a key variable that is empty registers nothing")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.key", {{"key", ""}, {"keyVariable", "v1"}, {"trigger", "onPress"}}),
                               logNode("n2", "pressed")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    file["variables"] = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "fireKey"}, {"type", "key"}, {"default", ""}}});
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    harness.press("F", true);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.logs().empty());
}

TEST_CASE("R10: the interface registry calls a registered implementation and gives null for a function it does not have")
{
    Harness harness;
    harness.load(R"js(
const control = Object.freeze({ id: "holdF" });
globalThis.controls = Object.freeze({ holdF: control });
__bp.registerInterface(control, "Damageable", {
    takeDamage: (...__a) => Promise.resolve([(__a[0] ?? 0) * 2]),
});
(async () => {
    const found = await __bp.interfaceCall(control, "Damageable", "takeDamage", [5]);
    const missing = await __bp.interfaceCall(control, "Damageable", "burn", [5]);
    log.info([
        __bp.implementsInterface(control, "Damageable"),
        __bp.implementsInterface(control, "Burning"),
        found === null ? "null" : found[0],
        missing === null ? "null" : missing[0],
    ].join(","));
})();
)js");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "true,false,10,null");
}

TEST_CASE("R11: a key file reads and writes a variable that lives in the shared variables file")
{
    const std::shared_ptr<gs::bp::Context> writer = bp_test::context("按键/F 开火.gsbp");
    writer->blueprintVars = {{.file = "全局/共享变量.gsbp", .id = "v1", .name = "count", .type = "int"}};
    const nlohmann::json writerFile = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "var.set", {{"blueprintVar", "全局/共享变量.gsbp|v1"}}, {{"value", 7}}),
                               logNode("n3", "written")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    const gs::bp::CompileResult wrote = gs::bp::compile(bp_test::parse(writerFile.dump()), *writer,
                                                        gs::bp::CompileOptions{.module = "按键/F 开火.gsbp"});
    INFO((wrote.diagnostics.empty() ? std::string() : wrote.diagnostics.front().text));
    REQUIRE(wrote.ok);
    CHECK(wrote.javascript.find("../全局/共享变量.gsbp") != std::string::npos);

    gs::bp::Asset shared;
    shared.kind = gs::bp::AssetKind::Library;
    shared.scope = gs::bp::Scope::Global;
    gs::bp::Variable count;
    count.id = "v1";
    count.name = "count";
    count.type = "int";
    count.defaultValue = 0;
    count.isPublic = true;
    shared.variables.push_back(count);
    const gs::bp::CompileResult exported = gs::bp::compile(
        shared, *bp_test::context("全局/共享变量.gsbp"), gs::bp::CompileOptions{.module = "全局/共享变量.gsbp"});
    INFO((exported.diagnostics.empty() ? std::string() : exported.diagnostics.front().text));
    REQUIRE(exported.ok);
    CHECK(exported.javascript.find("export {") != std::string::npos);
    CHECK(exported.javascript.find("__bpVar_v1") != std::string::npos);
    CHECK(exported.javascript.find("set value(__v)") != std::string::npos);

    Harness harness;
    harness.loadModules(gs::script::ScriptFiles{{"全局/共享变量.gsbp", exported.javascript},
                                                {"按键/F 开火.gsbp", wrote.javascript}},
                        "按键/F 开火.gsbp", {"全局/共享变量.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "written");
}

TEST_CASE("R11: a variable that no shared file declares is refused with the file and the node")
{
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("按键/F 开火.gsbp");
    context->blueprintVars = {{.file = "全局/共享变量.gsbp", .id = "v1", .name = "count", .type = "int"}};
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "var.get", {{"blueprintVar", "全局/共享变量.gsbp|v9"}}),
                               logNode("n3", "x")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "value", "n3", "values")}))}));
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *context,
                                                         gs::bp::CompileOptions{.module = "按键/F 开火.gsbp"});
    CHECK_FALSE(result.ok);
    bool found = false;
    for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.code == "bp.missingBlueprintVariable") {
            found = true;
            CHECK(diagnostic.node == "n2");
            CHECK(diagnostic.graph == "g1");
        }
    }
    CHECK(found);
}

TEST_CASE("R11: a global file cannot listen for a key or a component")
{
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("全局/方案启动.gsbp");
    gs::bp::Asset global;
    global.kind = gs::bp::AssetKind::Profile;
    global.scope = gs::bp::Scope::Global;
    gs::bp::Graph canvas;
    canvas.id = "g1";
    canvas.kind = gs::bp::GraphKind::Event;
    gs::bp::Node load;
    load.id = "n1";
    load.type = "event.load";
    gs::bp::Node key;
    key.id = "n2";
    key.type = "event.key";
    key.data = nlohmann::json{{"key", "F"}, {"trigger", "onPress"}};
    canvas.nodes.push_back(load);
    canvas.nodes.push_back(key);
    global.graphs.push_back(canvas);
    const std::vector<gs::bp::Diagnostic> problems = gs::bp::validate(global, *context);
    bool found = false;
    for (const gs::bp::Diagnostic& diagnostic : problems) {
        if (diagnostic.code == "bp.globalKeyEvent") {
            found = true;
            CHECK(diagnostic.node == "n2");
            CHECK(diagnostic.graph == "g1");
        }
    }
    CHECK(found);
    const gs::bp::CompileResult result =
        gs::bp::compile(global, *context, gs::bp::CompileOptions{.module = "全局/方案启动.gsbp"});
    CHECK_FALSE(result.ok);

    gs::bp::Asset watching = global;
    watching.graphs.front().nodes.back().type = "event.api";
    watching.graphs.front().nodes.back().data = nlohmann::json{{"member", "globals.onChange"}};
    for (const gs::bp::Diagnostic& diagnostic : gs::bp::validate(watching, *context)) {
        CHECK(diagnostic.code != "bp.globalKeyEvent");
    }

    gs::bp::Asset local = global;
    local.scope = gs::bp::Scope::Local;
    const std::shared_ptr<gs::bp::Context> keyContext = bp_test::context("按键/F 开火.gsbp");
    for (const gs::bp::Diagnostic& diagnostic : gs::bp::validate(local, *keyContext)) {
        CHECK(diagnostic.code != "bp.globalKeyEvent");
    }
}

TEST_CASE("R11: a position left empty in a key file is the place of its component on the screen")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "touch.tap"}, {"overload", 0}},
                                   {{"x", nlohmann::json{{"fromControl", "holdF"}}}, {"y", nullptr}}),
                               logNode("n3", "tapped")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("按键/F 开火.gsbp");
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *context,
                                                         gs::bp::CompileOptions{.module = "按键/F 开火.gsbp"});
    INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
    REQUIRE(result.ok);
    CHECK(result.javascript.find("globalThis.controls[\"holdF\"].position") != std::string::npos);

    const nlohmann::json own = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "touch.tap"}, {"overload", 0}},
                                   {{"x", nlohmann::json{{"fromControl", ""}}}, {"y", nullptr}}),
                               logNode("n3", "tapped")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    const std::shared_ptr<gs::bp::Context> mine = bp_test::context("controls/holdF.gsbp");
    const gs::bp::CompileResult here = gs::bp::compile(bp_test::parse(own.dump()), *mine,
                                                       gs::bp::CompileOptions{.module = "controls/holdF.gsbp"});
    INFO((here.diagnostics.empty() ? std::string() : here.diagnostics.front().text));
    REQUIRE(here.ok);
    CHECK(here.javascript.find("globalThis.controls[\"holdF\"].position") != std::string::npos);
}

namespace {

std::string compileStarterOf(std::string_view module, std::string* problem)
{
    std::shared_ptr<gs::bp::Context> context = bp_test::context(std::string(module));
    const gs::bp::Asset starter = gs::bp::controlStarter(*context, context->ownControl);
    const gs::bp::CompileResult result =
        gs::bp::compile(starter, *context, gs::bp::CompileOptions{.module = std::string(module)});
    if (!result.ok) {
        for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
            *problem += diagnostic.code + ": " + diagnostic.text + "; ";
        }
    }
    return result.javascript;
}

}

TEST_CASE("R12: the default logic of a key file listens to its component and presses nothing itself")
{
    const std::pair<std::string_view, std::string_view> shapes[] = {
        {"controls/tapG.gsbp", "Tap"},
        {"controls/holdF.gsbp", "Hold"},
        {"controls/turboMouseLeft.gsbp", "Turbo"},
        {"controls/moveWASD.gsbp", "Wasd"},
        {"controls/camera.gsbp", "Camera"},
    };
    for (const auto& [module, shape] : shapes) {
        std::string problem;
        const std::string javascript = compileStarterOf(module, &problem);
        INFO((std::string(module) + " " + std::string(shape) + " " + problem));
        REQUIRE(problem.empty());
        CHECK(javascript.find("consume: false") != std::string::npos);
        CHECK(javascript.find("consume: true") == std::string::npos);
        CHECK(javascript.find(".press(") == std::string::npos);
        CHECK(javascript.find(".release(") == std::string::npos);
        CHECK(javascript.find(".trigger(") == std::string::npos);
        CHECK(javascript.find("touch.") == std::string::npos);
    }
}

TEST_CASE("R12: a default key file never presses its component, so the touch the engine makes stays the only one")
{
    std::string problem;
    const std::string javascript = compileStarterOf("controls/holdF.gsbp", &problem);
    REQUIRE(problem.empty());
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"}});
    harness.load(javascript);
    harness.runTimers();
    REQUIRE_FALSE(harness.failed());
    CHECK(harness.presses().empty());

    harness.component("holdF", true);
    harness.runTimers();
    harness.component("holdF", false);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.presses().empty());
}

TEST_CASE("R12: a default key file of a stick and a camera listens to the status the engine reports")
{
    std::string problem;
    const std::string stick = compileStarterOf("controls/moveWASD.gsbp", &problem);
    REQUIRE(problem.empty());
    Harness harness;
    harness.setControls({{.id = "moveWASD", .name = "Move", .type = "Wasd", .enabled = true, .props = "{}"}});
    harness.load(stick);
    harness.runTimers();
    REQUIRE_FALSE(harness.failed());
    harness.status("moveWASD", R"({"touching":true,"stick":{"x":1,"y":0},"aiming":false,"walking":false,
                                   "cancelled":false,"cell":-1})");
    harness.status("moveWASD", R"({"touching":false,"stick":{"x":0,"y":0},"aiming":false,"walking":false,
                                   "cancelled":false,"cell":-1})");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.presses().empty());

    std::string lookProblem;
    const std::string camera = compileStarterOf("controls/camera.gsbp", &lookProblem);
    REQUIRE(lookProblem.empty());
    Harness cam;
    cam.setControls({{.id = "camera", .name = "Look", .type = "Camera", .enabled = true, .props = "{}"}});
    cam.load(camera);
    cam.runTimers();
    cam.touch("camera", true);
    cam.touch("camera", false);
    cam.runTimers();
    CHECK_FALSE(cam.failed());
    CHECK(cam.presses().empty());
}
