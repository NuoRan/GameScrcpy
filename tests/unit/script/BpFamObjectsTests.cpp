#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <format>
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
using gs::script::ScriptServices;
using gs::script::StateInfo;
using gs::script::VarValue;

std::string placeText(Point at)
{
    return std::format("{:.3f} {:.3f}", at.x, at.y);
}

class ObjectServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point at, double) override { record("tap " + placeText(at)); }
    void swipe(std::uint64_t, Point, Point, double) override {}
    void key(std::string_view, bool) override {}

    std::vector<ControlInfo> controls() override { return listed; }

    bool pressControl(std::string_view id, bool) override
    {
        record("control " + std::string(id));
        return true;
    }

    bool enableControl(std::string_view id, bool enabled) override
    {
        record(std::format("enable {} {}", id, enabled ? "on" : "off"));
        return true;
    }

    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override { record("toast " + std::string(text)); }

    void hold(std::uint64_t, Point at) override { record("down " + placeText(at)); }
    void move(std::uint64_t, Point at, double ms) override
    {
        record(std::format("move {} {:g}", placeText(at), ms));
    }
    void lift(std::uint64_t) override { record("lift"); }
    void liftAll() override { record("lift all"); }

    std::vector<ControlInfo> listed;

    [[nodiscard]] std::string events() const
    {
        std::string text;
        for (const std::string& event : m_events) {
            if (!text.empty()) {
                text += '|';
            }
            text += event;
        }
        return text;
    }

private:
    void record(std::string event) { m_events.push_back(std::move(event)); }

    std::vector<std::string> m_events;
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
        , m_services(std::make_shared<ObjectServices>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{.services = m_services, .clock = &m_clock})
    {
    }

    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;

    void setControls(std::vector<ControlInfo> controls) { m_services->listed = std::move(controls); }

    void load(std::string_view javascript)
    {
        m_folder.write("logic.js", javascript);
        gs::script::ScriptSource source = m_folder.source("logic.js");
        m_engine.load(1, source);
    }

    void control(std::string_view id, bool down) { m_engine.controlEvent(std::string(id), down); }

    void unload() { m_engine.unload(1); }

    void writeFile(std::string_view name, std::string_view text) { m_folder.write(name, text); }

    void loadControl(std::string_view module, const std::string& javascript)
    {
        gs::script::ScriptFiles modules;
        modules[std::string(module)] = javascript;
        m_folder.write("logic.js", "export {};\n");
        gs::script::ScriptSource source = m_folder.source("logic.js");
        source.modules = {std::string(module)};
        source.compiled = std::make_shared<const gs::script::ScriptFiles>(modules);
        m_engine.load(1, source);
    }

    void loadComponent(std::string_view ref, std::string_view module)
    {
        const std::filesystem::path folder = m_folder.path();
        const gs::bp::ReadResult read = gs::bp::readAsset(bp_test::readFile(folder / std::string(module)));
        REQUIRE(read.asset.has_value());
        const std::shared_ptr<const gs::bp::Context> context =
            gs::bp::readContext(folder, module, bp_test::api(), &bp_test::labels());
        const gs::bp::CompileResult result = gs::bp::compile(
            *read.asset, *context, gs::bp::CompileOptions{.module = std::string(module), .debug = false});
        if (!result.ok) {
            std::string text;
            for (const gs::bp::Diagnostic& diagnostic : result.diagnostics) {
                text += diagnostic.code + " at " + diagnostic.graph + "/" + diagnostic.node + "/" + diagnostic.pin
                      + ": " + diagnostic.text + "; ";
            }
            FAIL("the component does not compile: " << text);
        }
        auto compiled = std::make_shared<gs::script::ScriptFiles>();
        compiled->emplace("@component/" + std::string(ref) + "/" + std::string(module), result.javascript);
        m_folder.write("main.js", "export {};\n");
        gs::script::ScriptSource source = m_folder.source("main.js");
        source.components = {gs::script::ComponentModule{.ref = std::string(ref),
                                                         .folder = folder,
                                                         .entry = std::string(module)}};
        source.compiled = compiled;
        m_engine.load(1, source);
    }

    void frame() { m_engine.frame(); }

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

    [[nodiscard]] std::string events() const { return m_services->events(); }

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
    gs::script::ScriptHost::Sink m_sink;
    std::shared_ptr<ObjectServices> m_services;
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
                            {"name", "graph"},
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
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(module),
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

TEST_CASE("R10: a finger from touch.down moves and lifts through object.call")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array(
            {bpn("n1", "event.load"),
             bpn("n2", "var.set", {{"variable", "v1"}}),
             bpn("n3", "object.call", {{"owner", "Finger"}, {"member", "move"}},
                 {{"x", nlohmann::json{{"x", 0.6}, {"y", 0.7}}}}),
             bpn("n4", "object.call", {{"owner", "Finger"}, {"member", "up"}}),
             logNode("n5", "lifted"),
             bpn("n6", "var.get", {{"variable", "v1"}}),
             bpn("n7", "call.api", {{"member", "touch.down"}}, {{"x", nlohmann::json{{"x", 0.2}, {"y", 0.3}}}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n7", "result", "n2", "value"), bpw("n3", "then", "n4", "exec"),
                               bpw("n6", "value", "n3", "target"), bpw("n6", "value", "n4", "target"),
                               bpw("n4", "then", "n5", "exec")}))}));
    file["variables"] =
        nlohmann::json::array({nlohmann::json{{"id", "v1"}, {"name", "finger"}, {"type", "object:Finger"}}});
    const std::string text = compiled(file);
    CHECK(text.find("__bp.objects.invoke(__ot, \"move\"") != std::string::npos);
    CHECK(text.find("__bp.objects.invoke(__ot, \"up\"") != std::string::npos);
    Harness harness;
    harness.load(text);
    harness.frame();
    harness.runTimers();
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == "down 0.200 0.300|move 0.600 0.700 0|lift");
    CHECK(joined(harness.logs()) == "lifted");
}

TEST_CASE("R10: a component value reads and writes the members of Component")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "mapping.get"}}, {{"id", "holdF"}}),
                               bpn("n3", "object.get", {{"owner", "Component"}, {"member", "name"}}),
                               bpn("n4", "call.api", {{"member", "ui.toast"}}),
                               bpn("n5", "object.set", {{"owner", "Component"}, {"member", "enabled"}},
                                   {{"value", true}}),
                               bpn("n7", "object.call", {{"owner", "Component"}, {"member", "press"}}),
                               logNode("n6", "done")}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n5", "then", "n7", "exec"),
                               bpw("n7", "then", "n4", "exec"), bpw("n4", "then", "n6", "exec"),
                               bpw("n2", "result", "n3", "target"), bpw("n3", "result", "n4", "message"),
                               bpw("n2", "result", "n5", "target"), bpw("n2", "result", "n7", "target")}))}));
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"}});
    harness.load(compiled(file));
    harness.frame();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == "enable holdF on|control holdF|toast Fire");
    CHECK(joined(harness.logs()) == "done");
}

TEST_CASE("R10: object.bind listens to a component press and the subscription stops it")
{
    const nlohmann::json bound = bpg(
        "g1", "event",
        nlohmann::json::array({bpn("n1", "event.custom",
                                   {{"name", "pressed"}, {"params", nlohmann::json::array()}, {"public", true}}),
                               logNode("n2", "pressed"),
                               bpn("n3", "event.load"),
                               bpn("n4", "call.api", {{"member", "mapping.get"}}, {{"id", "holdF"}}),
                               bpn("n5", "object.bind", {{"owner", "Component"}, {"event", "onPress"}}),
                               bpn("n6", "var.set", {{"variable", "v1"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n3", "then", "n5", "exec"),
                               bpw("n4", "result", "n5", "target"), bpw("n1", "delegate", "n5", "delegate"),
                               bpw("n5", "then", "n6", "exec"), bpw("n5", "subscription", "n6", "value")}));
    const nlohmann::json stop = bpg(
        "g2", "event",
        nlohmann::json::array({bpn("m1", "event.control", {{"control", "tapG"}, {"event", "onPress"}}),
                               bpn("m2", "var.get", {{"variable", "v1"}}),
                               bpn("m3", "object.call", {{"owner", "Subscription"}, {"member", "dispose"}}),
                               logNode("m4", "stopped")}),
        nlohmann::json::array({bpw("m1", "then", "m3", "exec"), bpw("m2", "value", "m3", "target"),
                               bpw("m3", "then", "m4", "exec")}));
    nlohmann::json file = bpfile(nlohmann::json::array({bound, stop}));
    file["variables"] =
        nlohmann::json::array({nlohmann::json{{"id", "v1"}, {"name", "sub"}, {"type", "object:Subscription"}}});
    const std::string text = compiled(file);
    CHECK(text.find("__bp.objects.callable(") != std::string::npos);
    CHECK(text.find("__bp.objects.bind(__ot, \"onPress\"") != std::string::npos);
    CHECK(text.find("__bp.objects.invoke(__ot, \"dispose\"") != std::string::npos);
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"},
                         {.id = "tapG", .name = "Pick", .type = "Tap", .enabled = true, .props = "{}"}});
    harness.load(text);
    harness.frame();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    harness.control("holdF", true);
    harness.control("holdF", false);
    harness.frame();
    CHECK(joined(harness.logs()) == "pressed");
    harness.control("tapG", true);
    harness.control("tapG", false);
    harness.frame();
    CHECK(joined(harness.logs()) == "pressed|stopped");
    harness.control("holdF", true);
    harness.control("holdF", false);
    harness.frame();
    CHECK(joined(harness.logs()) == "pressed|stopped");
    CHECK_FALSE(harness.failed());
}

TEST_CASE("R10: a null target gives the default value and the path goes on")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.sequence", {{"count", 2}}),
                               bpn("n3", "object.call", {{"owner", "Finger"}, {"member", "move"}},
                                   {{"x", nlohmann::json{{"x", 0.6}, {"y", 0.7}}}}),
                               bpn("n4", "var.get", {{"variable", "v1"}}),
                               bpn("n5", "object.get", {{"owner", "Finger"}, {"member", "down"}}),
                               bpn("n6", "flow.branch"),
                               logNode("n7", "after"),
                               logNode("n8", "down"),
                               logNode("n9", "not down")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "o0", "n3", "exec"),
                               bpw("n4", "value", "n3", "target"), bpw("n3", "then", "n7", "exec"),
                               bpw("n2", "o1", "n6", "exec"), bpw("n5", "result", "n6", "condition"),
                               bpw("n4", "value", "n5", "target"), bpw("n6", "true", "n8", "exec"),
                               bpw("n6", "false", "n9", "exec")}))}));
    file["variables"] =
        nlohmann::json::array({nlohmann::json{{"id", "v1"}, {"name", "maybe"}, {"type", "object:Finger"}}});
    Harness harness;
    harness.load(compiled(file));
    harness.frame();
    harness.runTimers();
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events().empty());
    bool down = false;
    bool notDown = false;
    bool after = false;
    for (const std::string& line : harness.logs()) {
        down = down || line == "down";
        notDown = notDown || line == "not down";
        after = after || line == "after";
    }
    CHECK(notDown);
    CHECK_FALSE(down);
    CHECK(after);
    CHECK(harness.logs().size() == 2);
}

TEST_CASE("R10: a member of an API value compiles to the value itself")
{
    const nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "object.call", {{"owner", "ext"}, {"member", "call"}},
                                   {{"service", "deck/hello"}}),
                               logNode("n3", "after")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    const std::string text = compiled(file);
    CHECK(text.find("const __ot = globalThis.ext;") != std::string::npos);
    CHECK(text.find("__bp.objects.invoke(__ot, \"call\"") != std::string::npos);
}

TEST_CASE("R10: a component blueprint reads and calls itself through Self and an empty target")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "object.get", {{"owner", "Component"}, {"member", "id"}}),
                               bpn("n3", "call.api", {{"member", "ui.toast"}}),
                               bpn("n7", "object.call", {{"owner", "Component"}, {"member", "toggle"}}),
                               bpn("n4", "self"),
                               bpn("n5", "object.get", {{"owner", "Component"}, {"member", "enabled"}}),
                               bpn("n6", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message"),
                               bpw("n3", "then", "n7", "exec"), bpw("n7", "then", "n6", "exec"),
                               bpw("n4", "self", "n5", "target"), bpw("n5", "result", "n6", "message")}))}));
    file["kind"] = "component";
    file["component"] = {
        {"name", "Mine"}, {"description", ""}, {"icon", "hold"}, {"category", ""}, {"base", "builtin:Component"}};
    Harness harness;
    harness.setControls(
        {{.id = "a", .name = "A", .type = "component", .enabled = true, .props = "{\"component\":\"mine/myComp\"}"}});
    harness.writeFile("component.gsbp", file.dump());
    harness.loadComponent("mine/myComp", "component.gsbp");
    harness.frame();
    harness.runTimers();
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == "toast a|toast false");
}

TEST_CASE("R10: a control blueprint calls its own members through an empty target and Self")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "object.call", {{"owner", "Component"}, {"member", "press"}}),
                               bpn("n3", "self"),
                               bpn("n4", "object.call", {{"owner", "Component"}, {"member", "press"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n4", "exec"),
                               bpw("n3", "self", "n4", "target")}))}));
    file["kind"] = "control";
    file["control"] = "holdF";
    const std::string text = compiled(file, "controls/holdF.gsbp");
    CHECK(text.find("const __ot = __f.self;") == std::string::npos);
    CHECK(text.find("const __ot = globalThis.controls[\"holdF\"];") != std::string::npos);
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = true, .props = "{}"}});
    harness.loadControl("controls/holdF.gsbp", text);
    harness.frame();
    harness.runTimers();
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == "control holdF|control holdF");
}

TEST_CASE("R11: a bind made while the logic loads outlives that task, so a press after the load still reaches it")
{
    const nlohmann::json bound = bpg(
        "g1", "event",
        nlohmann::json::array({bpn("n1", "event.custom",
                                   {{"name", "pressed"}, {"params", nlohmann::json::array()}, {"public", true}}),
                               logNode("n2", "pressed"),
                               bpn("n3", "event.load"),
                               bpn("n4", "call.api", {{"member", "mapping.get"}}, {{"id", "holdF"}}),
                               bpn("n5", "object.bind", {{"owner", "Component"}, {"event", "onPress"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n3", "then", "n5", "exec"),
                               bpw("n4", "result", "n5", "target"), bpw("n1", "delegate", "n5", "delegate")}));
    Harness harness;
    harness.setControls({{.id = "holdF", .name = "Fire", .type = "Hold", .enabled = false, .props = "{}"}});
    harness.load(compiled(bpfile(nlohmann::json::array({bound}))));
    harness.frame();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.logs().empty());
    harness.control("holdF", true);
    harness.control("holdF", false);
    harness.frame();
    CHECK(joined(harness.logs()) == "pressed");
    harness.control("holdF", true);
    harness.control("holdF", false);
    harness.frame();
    CHECK(joined(harness.logs()) == "pressed|pressed");
    harness.unload();
    harness.control("holdF", true);
    harness.control("holdF", false);
    harness.frame();
    CHECK(joined(harness.logs()) == "pressed|pressed");
}
