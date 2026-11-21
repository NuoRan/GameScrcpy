#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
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
        m_folder.write("main.js", javascript);
        m_engine.load(1, m_folder.source("main.js"));
    }

    void addControl(std::string_view id, std::string_view props)
    {
        m_services->listed.push_back(
            ControlInfo{.id = std::string(id), .name = std::string(id), .type = "component", .enabled = true,
                        .props = std::string(props)});
    }

    void loadComponent(std::string_view ref, std::string_view text)
    {
        const std::string folder = std::string(ref);
        m_folder.write(folder + "/component.gsbp", text);
        const std::filesystem::path path = m_folder.path() / std::filesystem::path(folder);
        const gs::bp::ReadResult read = gs::bp::readAsset(bp_test::readFile(path / "component.gsbp"));
        REQUIRE(read.asset.has_value());
        const std::shared_ptr<const gs::bp::Context> context =
            gs::bp::readContext(path, "component.gsbp", bp_test::api(), &bp_test::labels());
        const gs::bp::CompileResult result =
            gs::bp::compile(*read.asset, *context, gs::bp::CompileOptions{.module = "component.gsbp", .debug = false});
        if (!result.ok && !result.diagnostics.empty()) {
            INFO(result.diagnostics.front().code << " " << result.diagnostics.front().text);
        }
        REQUIRE(result.ok);
        auto compiled = std::make_shared<gs::script::ScriptFiles>();
        compiled->emplace("@component/" + std::string(ref) + "/component.gsbp", result.javascript);
        m_folder.write("main.js", "export {};\n");
        gs::script::ScriptSource source = m_folder.source("main.js");
        source.components = {gs::script::ComponentModule{.ref = std::string(ref), .folder = path,
                                                         .entry = "component.gsbp"}};
        source.compiled = compiled;
        m_engine.load(1, source);
        m_engine.frame();
    }

    void runFor(Microseconds until)
    {
        for (int guard = 0; guard < 100000; ++guard) {
            const std::optional<Microseconds> next = m_engine.nextTimer();
            if (!next || *next > until) {
                break;
            }
            m_clock.set(*next);
            m_engine.fireTimers();
        }
        m_clock.set(until);
    }

    void pressKey(std::string_view name)
    {
        m_engine.event("key", std::string(name), "true");
        m_engine.event("key", std::string(name), "false");
    }

    [[nodiscard]] std::vector<std::string> toasts() const { return m_services->toasts(); }
    [[nodiscard]] Microseconds now() const noexcept { return m_clock.now(); }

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

nlohmann::json eventGraph(nlohmann::json nodes, nlohmann::json wires)
{
    return {{"id", "g1"},
            {"kind", "event"},
            {"name", "Events"},
            {"nodes", std::move(nodes)},
            {"wires", std::move(wires)},
            {"comments", nlohmann::json::array()}};
}

nlohmann::json bpfile(nlohmann::json graphs, nlohmann::json variables = nlohmann::json::array())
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

nlohmann::json customEvent(std::string id, std::string name)
{
    return bpn(std::move(id), "event.custom",
               {{"name", std::move(name)}, {"params", nlohmann::json::array()}, {"public", false}});
}

nlohmann::json timerSet(std::string id, nlohmann::json overrides = nlohmann::json::object())
{
    nlohmann::json values = {{"time", 1}};
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        values[it.key()] = it.value();
    }
    return bpn(std::move(id), "timer.set", nlohmann::json::object(), std::move(values));
}

nlohmann::json toastNode(std::string id, std::string text)
{
    return bpn(std::move(id), "call.api", {{"member", "ui.toast"}}, {{"message", std::move(text)}});
}

nlohmann::json toastFrom(std::string id)
{
    return bpn(std::move(id), "call.api", {{"member", "ui.toast"}});
}

nlohmann::json getVar(std::string id, std::string variable)
{
    return bpn(std::move(id), "var.get", {{"variable", std::move(variable)}}, nlohmann::json::object());
}

nlohmann::json setVar(std::string id, std::string variable)
{
    return bpn(std::move(id), "var.set", {{"variable", std::move(variable)}}, nlohmann::json::object());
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

std::size_t countOf(const std::vector<std::string>& toasts, std::string_view text)
{
    return static_cast<std::size_t>(std::count(toasts.begin(), toasts.end(), std::string(text)));
}

}

TEST_CASE("R10: a looping timer fires once per period and a one shot timer fires once")
{
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(bpn("n1", "event.load"));
    nodes.push_back(customEvent("n2", "tick"));
    nodes.push_back(timerSet("n3", {{"time", 0.1}, {"looping", true}}));
    nodes.push_back(toastNode("n4", "t"));
    nodes.push_back(customEvent("n5", "once"));
    nodes.push_back(timerSet("n6", {{"time", 0.25}}));
    nodes.push_back(toastNode("n7", "once"));
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        std::move(nodes),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "delegate", "n3", "event"),
                               bpw("n3", "then", "n6", "exec"), bpw("n5", "delegate", "n6", "event"),
                               bpw("n2", "then", "n4", "exec"), bpw("n5", "then", "n7", "exec")}))}));
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    harness.runFor(Microseconds{1'000'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "t") == 10u);
    CHECK(countOf(harness.toasts(), "once") == 1u);
    harness.runFor(Microseconds{2'000'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "t") == 20u);
    CHECK(countOf(harness.toasts(), "once") == 1u);
}

TEST_CASE("R10: clearing a looping timer from another timer stops it")
{
    const nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "handle"}, {"type", "object:Timer"}, {"default", nullptr}}});
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(bpn("n1", "event.load"));
    nodes.push_back(customEvent("n2", "tick"));
    nodes.push_back(timerSet("n3", {{"time", 0.1}, {"looping", true}}));
    nodes.push_back(setVar("n4", "v1"));
    nodes.push_back(customEvent("n5", "stop"));
    nodes.push_back(timerSet("n6", {{"time", 0.25}}));
    nodes.push_back(bpn("n7", "timer.clear"));
    nodes.push_back(getVar("n8", "v1"));
    nodes.push_back(toastNode("n9", "t"));
    const nlohmann::json file = bpfile(
        nlohmann::json::array({eventGraph(
            std::move(nodes),
            nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                                   bpw("n3", "handle", "n4", "value"), bpw("n2", "delegate", "n3", "event"),
                                   bpw("n4", "then", "n6", "exec"), bpw("n5", "delegate", "n6", "event"),
                                   bpw("n5", "then", "n7", "exec"), bpw("n8", "value", "n7", "handle"),
                                   bpw("n2", "then", "n9", "exec")}))}),
        variables);
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    harness.runFor(Microseconds{1'000'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "t") == 2u);
}

TEST_CASE("R10: pausing keeps the remaining time and unpausing goes on from it")
{
    const nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "handle"}, {"type", "object:Timer"}, {"default", nullptr}}});
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(bpn("n1", "event.load"));
    nodes.push_back(customEvent("n2", "fireA"));
    nodes.push_back(timerSet("n3", {{"time", 1}}));
    nodes.push_back(setVar("n4", "v1"));
    nodes.push_back(customEvent("n5", "pauseA"));
    nodes.push_back(timerSet("n6", {{"time", 0.25}}));
    nodes.push_back(customEvent("n7", "resumeA"));
    nodes.push_back(timerSet("n8", {{"time", 0.5}}));
    nodes.push_back(getVar("n9", "v1"));
    nodes.push_back(bpn("n10", "timer.pause"));
    nodes.push_back(bpn("n11", "timer.remaining"));
    nodes.push_back(toastFrom("n12"));
    nodes.push_back(bpn("n13", "timer.isActive"));
    nodes.push_back(toastFrom("n14"));
    nodes.push_back(bpn("n15", "timer.isPaused"));
    nodes.push_back(toastFrom("n16"));
    nodes.push_back(bpn("n17", "timer.unpause"));
    nodes.push_back(bpn("n18", "timer.remaining"));
    nodes.push_back(toastFrom("n19"));
    nodes.push_back(toastNode("n20", "a"));
    const nlohmann::json file = bpfile(
        nlohmann::json::array({eventGraph(
            std::move(nodes),
            nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "delegate", "n3", "event"),
                                   bpw("n3", "then", "n4", "exec"), bpw("n3", "handle", "n4", "value"),
                                   bpw("n4", "then", "n6", "exec"), bpw("n5", "delegate", "n6", "event"),
                                   bpw("n6", "then", "n8", "exec"), bpw("n7", "delegate", "n8", "event"),
                                   bpw("n5", "then", "n10", "exec"), bpw("n9", "value", "n10", "handle"),
                                   bpw("n10", "then", "n12", "exec"), bpw("n9", "value", "n11", "handle"),
                                   bpw("n11", "remaining", "n12", "message"), bpw("n12", "then", "n14", "exec"),
                                   bpw("n9", "value", "n13", "handle"), bpw("n13", "result", "n14", "message"),
                                   bpw("n14", "then", "n16", "exec"), bpw("n9", "value", "n15", "handle"),
                                   bpw("n15", "result", "n16", "message"), bpw("n7", "then", "n17", "exec"),
                                   bpw("n9", "value", "n17", "handle"), bpw("n17", "then", "n19", "exec"),
                                   bpw("n9", "value", "n18", "handle"), bpw("n18", "remaining", "n19", "message"),
                                   bpw("n2", "then", "n20", "exec")}))}),
        variables);
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    harness.runFor(Microseconds{2'000'000});
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0.75|false|true|0.75|a");
}

TEST_CASE("R10: remaining and elapsed count the time a timer has been running")
{
    const nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "handle"}, {"type", "object:Timer"}, {"default", nullptr}}});
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(bpn("n1", "event.load"));
    nodes.push_back(customEvent("n2", "fireA"));
    nodes.push_back(timerSet("n3", {{"time", 1}}));
    nodes.push_back(setVar("n4", "v1"));
    nodes.push_back(customEvent("n5", "probe"));
    nodes.push_back(timerSet("n6", {{"time", 0.4}}));
    nodes.push_back(customEvent("n7", "after"));
    nodes.push_back(timerSet("n8", {{"time", 1.5}}));
    nodes.push_back(getVar("n9", "v1"));
    nodes.push_back(bpn("n10", "timer.remaining"));
    nodes.push_back(toastFrom("n11"));
    nodes.push_back(bpn("n12", "timer.elapsed"));
    nodes.push_back(toastFrom("n13"));
    nodes.push_back(bpn("n14", "timer.exists"));
    nodes.push_back(toastFrom("n15"));
    nodes.push_back(bpn("n16", "timer.remaining"));
    nodes.push_back(toastFrom("n17"));
    nodes.push_back(bpn("n18", "timer.elapsed"));
    nodes.push_back(toastFrom("n19"));
    nodes.push_back(toastNode("n20", "a"));
    const nlohmann::json file = bpfile(
        nlohmann::json::array({eventGraph(
            std::move(nodes),
            nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "delegate", "n3", "event"),
                                   bpw("n3", "then", "n4", "exec"), bpw("n3", "handle", "n4", "value"),
                                   bpw("n4", "then", "n6", "exec"), bpw("n5", "delegate", "n6", "event"),
                                   bpw("n6", "then", "n8", "exec"), bpw("n7", "delegate", "n8", "event"),
                                   bpw("n5", "then", "n11", "exec"), bpw("n9", "value", "n10", "handle"),
                                   bpw("n10", "remaining", "n11", "message"), bpw("n11", "then", "n13", "exec"),
                                   bpw("n9", "value", "n12", "handle"), bpw("n12", "elapsed", "n13", "message"),
                                   bpw("n7", "then", "n15", "exec"), bpw("n9", "value", "n14", "handle"),
                                   bpw("n14", "result", "n15", "message"), bpw("n15", "then", "n17", "exec"),
                                   bpw("n9", "value", "n16", "handle"), bpw("n16", "remaining", "n17", "message"),
                                   bpw("n17", "then", "n19", "exec"), bpw("n9", "value", "n18", "handle"),
                                   bpw("n18", "elapsed", "n19", "message"), bpw("n2", "then", "n20", "exec")}))}),
        variables);
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    harness.runFor(Microseconds{2'000'000});
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0.6|0.4|a|false|-1|-1");
}

namespace {

const char* kComponent = R"json({
  "format": "gamescrcpy.blueprint",
  "version": 1,
  "kind": "component",
  "component": { "name": "Timer", "description": "", "icon": "timer", "category": "", "base": "builtin:Component" },
  "variables": [
    { "id": "v1", "name": "key", "type": "key", "default": "F", "category": "", "description": "",
      "keep": false, "editable": true, "public": false, "label": "Key" },
    { "id": "v2", "name": "tag", "type": "text", "default": "", "category": "", "description": "",
      "keep": false, "editable": true, "public": false, "label": "Tag" },
    { "id": "v3", "name": "handle", "type": "object:Timer", "default": null, "category": "", "description": "",
      "keep": false, "editable": false, "public": false, "label": "" }
  ],
  "structs": [],
  "enums": [],
  "dispatchers": [],
  "graphs": [
    { "id": "g1", "kind": "event", "name": "Events",
      "nodes": [
        { "id": "n1", "type": "event.ready", "x": 40, "y": 60, "data": {}, "values": {}, "comment": "" },
        { "id": "n2", "type": "timer.set", "x": 300, "y": 60, "data": {},
          "values": { "time": 0.1, "looping": true }, "comment": "" },
        { "id": "n3", "type": "event.custom", "x": 40, "y": 300,
          "data": { "name": "tick", "params": [], "public": false }, "values": {}, "comment": "" },
        { "id": "n4", "type": "var.set", "x": 560, "y": 60, "data": { "variable": "v3" }, "values": {},
          "comment": "" },
        { "id": "n5", "type": "event.control", "x": 40, "y": 500, "data": { "event": "onPress" }, "values": {},
          "comment": "" },
        { "id": "n6", "type": "timer.clear", "x": 300, "y": 500, "data": {}, "values": {}, "comment": "" },
        { "id": "n7", "type": "var.get", "x": 300, "y": 620, "data": { "variable": "v3" }, "values": {},
          "comment": "" },
        { "id": "n8", "type": "call.api", "x": 300, "y": 300, "data": { "member": "ui.toast" }, "values": {},
          "comment": "" },
        { "id": "n9", "type": "var.get", "x": 300, "y": 380, "data": { "variable": "v2" }, "values": {},
          "comment": "" }
      ],
      "wires": [
        { "from": [ "n1", "then" ], "to": [ "n2", "exec" ] },
        { "from": [ "n3", "delegate" ], "to": [ "n2", "event" ] },
        { "from": [ "n2", "then" ], "to": [ "n4", "exec" ] },
        { "from": [ "n2", "handle" ], "to": [ "n4", "value" ] },
        { "from": [ "n5", "then" ], "to": [ "n6", "exec" ] },
        { "from": [ "n7", "value" ], "to": [ "n6", "handle" ] },
        { "from": [ "n3", "then" ], "to": [ "n8", "exec" ] },
        { "from": [ "n9", "value" ], "to": [ "n8", "message" ] }
      ],
      "comments": [] }
  ]
})json";

}

TEST_CASE("R10: two instances of one component blueprint keep separate timers")
{
    Harness harness;
    harness.addControl("one", R"({"component":"timers/instance","inputs":{"key":"KeyF"},"props":{"tag":"A"},"at":[0.5,0.5]})");
    harness.addControl("two", R"({"component":"timers/instance","inputs":{"key":"KeyG"},"props":{"tag":"B"},"at":[0.5,0.5]})");
    harness.loadComponent("timers/instance", kComponent);
    CHECK_FALSE(harness.failed());
    harness.runFor(Microseconds{350'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "A") == 3u);
    CHECK(countOf(harness.toasts(), "B") == 3u);
    harness.pressKey("KeyF");
    harness.runFor(Microseconds{650'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "A") == 3u);
    CHECK(countOf(harness.toasts(), "B") == 6u);
}

TEST_CASE("R10: a timer started by one key is cleared by another key")
{
    const nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "handle"}, {"type", "object:Timer"}, {"default", nullptr}}});
    nlohmann::json nodes = nlohmann::json::array();
    nodes.push_back(bpn("n1", "event.key", {{"key", "F"}, {"trigger", "onPress"}}));
    nodes.push_back(timerSet("n2", {{"time", 0.1}, {"looping", true}}));
    nodes.push_back(setVar("n3", "v1"));
    nodes.push_back(customEvent("n4", "tick"));
    nodes.push_back(toastNode("n5", "t"));
    nodes.push_back(bpn("n6", "event.key", {{"key", "G"}, {"trigger", "onPress"}}));
    nodes.push_back(bpn("n7", "timer.clear"));
    nodes.push_back(getVar("n8", "v1"));
    const nlohmann::json file = bpfile(
        nlohmann::json::array({eventGraph(
            std::move(nodes),
            nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n4", "delegate", "n2", "event"),
                                   bpw("n2", "then", "n3", "exec"), bpw("n2", "handle", "n3", "value"),
                                   bpw("n4", "then", "n5", "exec"), bpw("n6", "then", "n7", "exec"),
                                   bpw("n8", "value", "n7", "handle")}))}),
        variables);
    Harness harness;
    harness.load(compiled(file));
    CHECK_FALSE(harness.failed());
    harness.pressKey("KeyF");
    harness.runFor(Microseconds{350'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "t") == 3u);
    harness.pressKey("KeyG");
    harness.runFor(Microseconds{1'000'000});
    CHECK_FALSE(harness.failed());
    CHECK(countOf(harness.toasts(), "t") == 3u);
}
