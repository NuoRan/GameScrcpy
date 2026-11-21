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
    std::vector<ControlInfo> controls() override { return listed; }
    bool pressControl(std::string_view, bool) override { return false; }
    bool enableControl(std::string_view, bool) override { return true; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override { m_toasts.emplace_back(text); }

    [[nodiscard]] const std::vector<std::string>& toasts() const noexcept { return m_toasts; }

    std::vector<ControlInfo> listed;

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

    void load(std::string_view javascript)
    {
        m_folder.write("logic.js", javascript);
        gs::script::ScriptSource source = m_folder.source("logic.js");
        m_engine.load(1, source);
    }

    gs::script::TaskId start(std::string_view handler = "default")
    {
        const gs::script::TaskId id = m_ids.fetch_add(1, std::memory_order_relaxed) + 1;
        m_engine.start(id, 1, std::string(handler));
        return id;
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

    [[nodiscard]] Microseconds now() const noexcept { return m_clock.now(); }

    [[nodiscard]] const std::vector<std::string>& toasts() const noexcept { return m_services->toasts(); }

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

    [[nodiscard]] bool failed() const
    {
        for (const Report& report : m_reports) {
            if (report.kind == ReportKind::TaskFailed || report.kind == ReportKind::ScriptFailed
                || report.kind == ReportKind::UnhandledRejection) {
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
    return {{"id", std::move(id)},   {"type", std::move(type)}, {"x", 0},
            {"y", 0},                {"data", std::move(data)}, {"values", std::move(values)},
            {"comment", ""}};
}

nlohmann::json bpw(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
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
    return {{"id", "g1"}, {"kind", "event"}, {"name", "Main"}, {"nodes", std::move(nodes)},
            {"wires", std::move(wires)}, {"comments", nlohmann::json::array()}};
}

nlohmann::json logNode(std::string id, std::string text)
{
    return bpn(id, "call.api", {{"member", "log.info"}}, {{"values", {std::move(text)}}});
}

nlohmann::json toastNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}});
}

std::string compiled(const nlohmann::json& file, std::string module = "logic.gsbp")
{
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(module),
                                                         gs::bp::CompileOptions{.module = module, .debug = false});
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

TEST_CASE("R10: wait until reads its condition every round and goes on once it turns true")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "ready"}, {"type", "bool"}, {"default", false}}});
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.sequence", {{"count", 2}}),
                               bpn("n3", "flow.waitUntil", nlohmann::json::object(),
                                   {{"interval", 100}, {"timeout", 2000}}),
                               bpn("n4", "flow.branch"),
                               logNode("n5", "timeout"),
                               logNode("n6", "ok"),
                               bpn("n7", "flow.delay", nlohmann::json::object(), {{"duration", 150}}),
                               bpn("n8", "var.set", {{"variable", "v1"}}, {{"value", true}}),
                               bpn("n9", "var.get", {{"variable", "v1"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec"), bpw("n3", "timedOut", "n4", "condition"),
                               bpw("n4", "true", "n5", "exec"),
                               bpw("n4", "false", "n6", "exec"), bpw("n2", "o1", "n7", "exec"),
                               bpw("n7", "then", "n8", "exec"), bpw("n9", "value", "n3", "condition")}))}));
    file["variables"] = variables;
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "ok");
    CHECK(harness.now() == Microseconds{200000});
}

TEST_CASE("R10: wait until gives up after its timeout")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.waitUntil", nlohmann::json::object(),
                                   {{"condition", false}, {"interval", 100}, {"timeout", 300}}),
                               bpn("n3", "flow.branch"),
                               logNode("n4", "timeout"),
                               logNode("n5", "ok")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "true", "n4", "exec"), bpw("n3", "false", "n5", "exec"),
                               bpw("n2", "timedOut", "n3", "condition")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "timeout");
    CHECK(harness.now() == Microseconds{300000});
}

TEST_CASE("R10: fail stops the run with its message")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), logNode("n2", "before"),
                               bpn("n3", "flow.fail", nlohmann::json::object(), {{"message", "the button is gone"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK(harness.failed());
    CHECK(harness.failure().find("the button is gone") != std::string::npos);
    CHECK(joined(harness.logs()) == "before");
}

TEST_CASE("R10: the next frame block waits one 16 ms frame")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"), logNode("n2", "a"), bpn("n3", "flow.nextFrame"),
                               logNode("n4", "b")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n4", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    CHECK(joined(harness.logs()) == "a");
    CHECK(harness.now() == Microseconds{0});
    harness.runOneTimer();
    CHECK(joined(harness.logs()) == "a|b");
    CHECK(harness.now() == Microseconds{16000});
}

TEST_CASE("R10: a task blueprint ends as failed with the message of the fail block")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.task"),
                               logNode("n2", "started"),
                               bpn("n3", "flow.fail", nlohmann::json::object(),
                                   {{"message", "the daily check did not find the button"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    file["kind"] = "task";
    Harness harness;
    harness.load(compiled(file, "task.gsbp"));
    harness.start();
    harness.runTimers();
    CHECK(harness.failed());
    CHECK(harness.failure().find("the daily check did not find the button") != std::string::npos);
    CHECK(joined(harness.logs()) == "started");
}

TEST_CASE("R10: for each reverse walks a list from the end with its real index")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.forEachReverse", nlohmann::json::object(),
                                   {{"list", {"A", "B", "C"}}}),
                               toastNode("n3"), toastNode("n4"), logNode("n5", "done")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "body", "n3", "exec"),
                               bpw("n2", "item", "n3", "message"), bpw("n3", "then", "n4", "exec"),
                               bpw("n2", "index", "n4", "message"),
                               bpw("n2", "done", "n5", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "C|2|B|1|A|0");
    CHECK(joined(harness.logs()) == "done");
}

TEST_CASE("R10: for each map walks a dictionary with its key and value")
{
    nlohmann::json lookup = nlohmann::json::object();
    lookup["first"] = "one";
    lookup["second"] = "two";
    nlohmann::json variables = nlohmann::json::array();
    variables.push_back({{"id", "v1"}, {"name", "lookup"}, {"type", "dict<text,text>"}, {"default", lookup}});
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.forEachMap"),
                               toastNode("n3"),
                               toastNode("n4"),
                               logNode("n5", "done"),
                               bpn("n6", "var.get", {{"variable", "v1"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "body", "n3", "exec"),
                               bpw("n2", "value", "n3", "message"), bpw("n3", "then", "n4", "exec"),
                               bpw("n2", "key", "n4", "message"),
                               bpw("n2", "completed", "n5", "exec"),
                               bpw("n6", "value", "n2", "map")}))}));
    file["variables"] = variables;
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "one|first|two|second");
    CHECK(joined(harness.logs()) == "done");
}

TEST_CASE("R10: for each enum walks the options of its enum")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.forEachEnum", {{"enum", "t1"}}),
                               toastNode("n3"),
                               logNode("n4", "done")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "body", "n3", "exec"),
                               bpw("n2", "value", "n3", "message"),
                               bpw("n2", "completed", "n4", "exec")}))}));
    file["enums"] = nlohmann::json::array({{{"id", "t1"}, {"name", "Style"}, {"options", {"Idle", "Run"}}}});
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "Idle|Run");
    CHECK(joined(harness.logs()) == "done");
}
