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

    void load(std::string_view javascript)
    {
        m_folder.write("logic.js", javascript);
        gs::script::ScriptSource source = m_folder.source("logic.js");
        m_engine.load(1, source);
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

nlohmann::json bpfile(nlohmann::json nodes, nlohmann::json wires, nlohmann::json variables = nlohmann::json::array(),
                      nlohmann::json enums = nlohmann::json::array())
{
    nlohmann::json graph = {{"id", "g1"},
                            {"kind", "event"},
                            {"name", "Events"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", std::move(enums)},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({std::move(graph)})}};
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

TEST_CASE("R10: equal compares text with and without ignore case")
{
    const nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "greeting"}, {"type", "text"}, {"default", "Hello World"}}});
    const auto toastsOf = [&variables](bool ignoreCase) {
        nlohmann::json nodes = nlohmann::json::array(
            {bpn("n1", "event.load"),
             bpn("n2", "compare.equal", {{"ignoreCase", ignoreCase}}, {{"b", "hello world"}}),
             bpn("n3", "var.get", {{"variable", "v1"}}),
             bpn("n4", "flow.branch"),
             bpn("n5", "call.api", {{"member", "ui.toast"}}, {{"message", "different"}}),
             bpn("n6", "call.api", {{"member", "ui.toast"}}, {{"message", "same"}})});
        nlohmann::json wires = nlohmann::json::array(
            {bpw("n1", "then", "n4", "exec"), bpw("n3", "value", "n2", "a"),
             bpw("n2", "result", "n4", "condition"), bpw("n4", "false", "n5", "exec"),
             bpw("n4", "true", "n6", "exec")});
        Harness harness;
        harness.load(compiled(bpfile(nodes, wires, variables)));
        harness.runTimers();
        CHECK_FALSE(harness.failed());
        return joined(harness.toasts());
    };
    CHECK(toastsOf(false) == "different");
    CHECK(toastsOf(true) == "same");
}

TEST_CASE("R10: equal sees the same Chinese text twice")
{
    nlohmann::json nodes = nlohmann::json::array(
        {bpn("n1", "event.load"),
         bpn("n2", "compare.equal", {{"ignoreCase", true}}, {{"a", "已完成"}, {"b", "已完成"}}),
         bpn("n4", "flow.branch"),
         bpn("n5", "call.api", {{"member", "ui.toast"}}, {{"message", "different"}}),
         bpn("n6", "call.api", {{"member", "ui.toast"}}, {{"message", "same"}})});
    nlohmann::json wires = nlohmann::json::array(
        {bpw("n1", "then", "n4", "exec"), bpw("n2", "result", "n4", "condition"),
         bpw("n4", "false", "n5", "exec"), bpw("n4", "true", "n6", "exec")});
    Harness harness;
    harness.load(compiled(bpfile(nodes, wires)));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "same");
}

TEST_CASE("R10: xor and nearly equal decide in a run")
{
    nlohmann::json nodes = nlohmann::json::array(
        {bpn("n1", "event.load"),
         bpn("n9", "flow.sequence", {{"count", 3}}),
         bpn("n2", "bool.xor", nlohmann::json::object(), {{"a", true}, {"b", false}}),
         bpn("n3", "flow.branch"),
         bpn("n4", "call.api", {{"member", "ui.toast"}}, {{"message", "one"}}),
         bpn("n5", "call.api", {{"member", "ui.toast"}}, {{"message", "two"}}),
         bpn("n6", "compare.nearlyEqual", nlohmann::json::object(),
             {{"a", 0.31}, {"b", 0.3}, {"tolerance", 0.02}}),
         bpn("n7", "call.api", {{"member", "ui.toast"}}, {{"message", "close"}}),
         bpn("n8", "compare.nearlyEqual", nlohmann::json::object(), {{"a", 0.4}, {"b", 0.3}}),
         bpn("n10", "call.api", {{"member", "ui.toast"}}, {{"message", "far"}}),
         bpn("n11", "flow.branch"),
         bpn("n12", "flow.branch")});
    nlohmann::json wires = nlohmann::json::array(
        {bpw("n1", "then", "n9", "exec"), bpw("n9", "o0", "n3", "exec"), bpw("n9", "o1", "n12", "exec"),
         bpw("n9", "o2", "n11", "exec"),
         bpw("n2", "result", "n3", "condition"), bpw("n3", "true", "n4", "exec"),
         bpw("n3", "false", "n5", "exec"), bpw("n6", "result", "n12", "condition"),
         bpw("n12", "true", "n7", "exec"), bpw("n8", "result", "n11", "condition"),
         bpw("n11", "false", "n10", "exec")});
    Harness harness;
    harness.load(compiled(bpfile(nodes, wires)));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "one|close|far");
}

TEST_CASE("R10: select reads the enum, the index and the text cases")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "mode"}, {"type", "enum:t2"}, {"default", "fight"}}});
    nlohmann::json enums = nlohmann::json::array(
        {{{"id", "t2"}, {"name", "Mode"}, {"options", {"idle", "fight", "run"}}}});
    nlohmann::json nodes = nlohmann::json::array(
        {bpn("n1", "event.load"),
         bpn("n9", "flow.sequence", {{"count", 3}}),
         bpn("n2", "compare.select", {{"on", "enum:t2"}}, {{"c0", "wait"}, {"c1", "attack"}, {"c2", "sprint"}}),
         bpn("n3", "var.get", {{"variable", "v1"}}),
         bpn("n4", "compare.select", {{"on", "int"}, {"count", 2}},
             {{"index", 7}, {"c0", "zero"}, {"c1", "one"}, {"default", "none"}}),
         bpn("n5", "compare.select", {{"on", "text"}, {"cases", {"easy", "hard"}}},
             {{"index", "hard"}, {"c0", "quick"}, {"c1", "slow"}}),
         bpn("n6", "call.api", {{"member", "ui.toast"}}),
         bpn("n7", "call.api", {{"member", "ui.toast"}}),
         bpn("n8", "call.api", {{"member", "ui.toast"}})});
    nlohmann::json wires = nlohmann::json::array(
        {bpw("n1", "then", "n9", "exec"), bpw("n9", "o0", "n6", "exec"), bpw("n9", "o1", "n7", "exec"),
         bpw("n9", "o2", "n8", "exec"), bpw("n3", "value", "n2", "index"), bpw("n2", "result", "n6", "message"),
         bpw("n4", "result", "n7", "message"), bpw("n5", "result", "n8", "message")});
    Harness harness;
    harness.load(compiled(bpfile(nodes, wires, variables, enums)));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "attack|none|slow");
}

TEST_CASE("R10: in range, text order and n-ary and or decide in a run")
{
    nlohmann::json nodes = nlohmann::json::array(
        {bpn("n1", "event.load"),
         bpn("n9", "flow.sequence", {{"count", 5}}),
         bpn("n2", "compare.inRange", {{"includeMax", false}}, {{"value", 3}, {"min", 1}, {"max", 3}}),
         bpn("n3", "flow.branch"),
         bpn("n4", "call.api", {{"member", "ui.toast"}}, {{"message", "open"}}),
         bpn("n5", "call.api", {{"member", "ui.toast"}}, {{"message", "closed"}}),
         bpn("n6", "compare.inRange", nlohmann::json::object(), {{"value", 3}, {"min", 1}, {"max", 3}}),
         bpn("n7", "flow.branch"),
         bpn("n8", "call.api", {{"member", "ui.toast"}}, {{"message", "inside"}}),
         bpn("n10", "compare.less", nlohmann::json::object(), {{"a", "apple"}, {"b", "banana"}}),
         bpn("n11", "flow.branch"),
         bpn("n12", "call.api", {{"member", "ui.toast"}}, {{"message", "sorted"}}),
         bpn("n13", "bool.and", {{"count", 3}}, {{"a", true}, {"b", true}, {"c", false}}),
         bpn("n14", "flow.branch"),
         bpn("n15", "call.api", {{"member", "ui.toast"}}, {{"message", "all"}}),
         bpn("n16", "call.api", {{"member", "ui.toast"}}, {{"message", "not-all"}}),
         bpn("n17", "bool.or", {{"count", 3}}, {{"a", false}, {"b", false}, {"c", true}}),
         bpn("n18", "flow.branch"),
         bpn("n19", "call.api", {{"member", "ui.toast"}}, {{"message", "any"}})});
    nlohmann::json wires = nlohmann::json::array(
        {bpw("n1", "then", "n9", "exec"), bpw("n9", "o0", "n3", "exec"), bpw("n9", "o1", "n7", "exec"),
         bpw("n9", "o2", "n11", "exec"), bpw("n9", "o3", "n14", "exec"), bpw("n9", "o4", "n18", "exec"),
         bpw("n2", "result", "n3", "condition"), bpw("n3", "true", "n4", "exec"),
         bpw("n3", "false", "n5", "exec"), bpw("n6", "result", "n7", "condition"),
         bpw("n7", "true", "n8", "exec"), bpw("n10", "result", "n11", "condition"),
         bpw("n11", "true", "n12", "exec"), bpw("n13", "result", "n14", "condition"),
         bpw("n14", "true", "n15", "exec"), bpw("n14", "false", "n16", "exec"),
         bpw("n17", "result", "n18", "condition"), bpw("n18", "true", "n19", "exec")});
    Harness harness;
    harness.load(compiled(bpfile(nodes, wires)));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "closed|inside|sorted|not-all|any");
}
