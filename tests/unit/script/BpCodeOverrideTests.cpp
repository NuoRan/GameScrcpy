#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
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

constexpr std::string_view kCode = R"ts(
export default class CodeParent extends Component {
    static props = { key: prop.key("F") };
    /** Runs when a combo lands. @blueprintEvent */
    onCombo(hits: number): void {
        ui.toast("code " + hits);
    }
    /** How strong the next hit is. @blueprintEvent */
    strength(hits: number): number {
        return hits * 2;
    }
    plain(): number {
        return 1;
    }
    setup() {
        this.props.key.onPress(() => {
            ui.toast("strength " + this.strength(3));
            this.onCombo(3);
        });
    }
}
)ts";

class Services final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point, double) override {}
    void swipe(std::uint64_t, Point, Point, double) override {}
    void key(std::string_view, bool) override {}
    std::vector<ControlInfo> controls() override
    {
        const std::scoped_lock lock(m_mutex);
        return m_controls;
    }
    bool pressControl(std::string_view, bool) override { return false; }
    bool enableControl(std::string_view, bool) override { return true; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override
    {
        const std::scoped_lock lock(m_mutex);
        m_events.push_back("toast " + std::string(text));
    }

    void addControl(ControlInfo info)
    {
        const std::scoped_lock lock(m_mutex);
        m_controls.push_back(std::move(info));
    }

    [[nodiscard]] std::vector<std::string> events() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_events;
    }

private:
    mutable std::mutex m_mutex;
    std::vector<ControlInfo> m_controls;
    std::vector<std::string> m_events;
};

class Harness
{
public:
    Harness()
        : m_sink([this](const Report& report) { m_reports.push_back(report); })
        , m_services(std::make_shared<Services>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{.services = m_services, .clock = &m_clock})
    {
    }

    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;

    void addControl(std::string_view id, std::string_view json)
    {
        m_services->addControl(ControlInfo{.id = std::string(id), .name = std::string(id), .type = "component",
                                           .enabled = true, .props = std::string(json)});
    }

    void write(std::string_view name, std::string_view text) { m_folder.write(name, text); }

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return m_folder.path(); }

    void load(std::string_view rootRef, std::string_view childRef, std::string_view childFolder)
    {
        auto compiled = std::make_shared<gs::script::ScriptFiles>();
        const std::filesystem::path folder = m_folder.path() / std::string(childFolder);
        const gs::bp::ReadResult read = gs::bp::readAsset(bp_test::readFile(folder / "component.gsbp"));
        REQUIRE(read.asset.has_value());
        const std::shared_ptr<const gs::bp::Context> context =
            gs::bp::readContext(folder, "component.gsbp", bp_test::api(), &bp_test::labels());
        REQUIRE(context != nullptr);
        CHECK(gs::bp::findCodeMethod(*context, "strength") != nullptr);
        CHECK(gs::bp::findCodeMethod(*context, "plain") == nullptr);
        const gs::bp::CompileResult result =
            gs::bp::compile(*read.asset, *context, gs::bp::CompileOptions{.module = "component.gsbp", .debug = false});
        INFO((result.diagnostics.empty() ? std::string() : result.diagnostics.front().text));
        REQUIRE(result.ok);
        compiled->emplace("@component/" + std::string(childRef) + "/component.gsbp", result.javascript);
        const std::vector<gs::script::ComponentModule> modules{
            {.ref = std::string(rootRef), .folder = m_folder.path() / "mine" / "parent", .entry = "component.ts",
             .placed = false},
            {.ref = std::string(childRef), .folder = folder, .entry = "component.gsbp", .placed = true}};
        m_folder.write("main.js", "export {};\n");
        gs::script::ScriptSource source = m_folder.source("main.js");
        source.components = modules;
        source.compiled = std::shared_ptr<const gs::script::ScriptFiles>(compiled);
        m_engine.load(1, source);
        m_engine.frame();
        runTimers();
    }

    void press(std::string_view key)
    {
        m_engine.event("key", std::string(key), "true");
        m_engine.frame();
        runTimers();
    }

    void release(std::string_view key)
    {
        m_engine.event("key", std::string(key), "false");
        m_engine.frame();
        runTimers();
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

    [[nodiscard]] std::vector<std::string> events() const { return m_services->events(); }

    [[nodiscard]] bool failed()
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
    std::shared_ptr<Services> m_services;
    gs::script::test::ScriptFolder m_folder;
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

nlohmann::json graph(std::string id, std::string kind, nlohmann::json nodes, nlohmann::json wires,
                     nlohmann::json more = nlohmann::json::object())
{
    nlohmann::json made = {{"id", id},
                           {"kind", std::move(kind)},
                           {"name", id},
                           {"nodes", std::move(nodes)},
                           {"wires", std::move(wires)},
                           {"comments", nlohmann::json::array()}};
    for (auto& [key, value] : more.items()) {
        made[key] = value;
    }
    return made;
}

nlohmann::json childFile(nlohmann::json graphs)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "component"},
            {"component", {{"name", "Child"}, {"description", ""}, {"icon", "pin"}, {"category", ""},
                           {"base", "component:mine/parent"}}},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

nlohmann::json comboOverride()
{
    nlohmann::json nodes = nlohmann::json::array(
        {node("n1", "event.override", {{"event", "onCombo"}}),
         node("n2", "convert", {{"from", "float"}, {"to", "text"}}),
         node("n3", "call.api", {{"member", "ui.toast"}})});
    nlohmann::json wires = nlohmann::json::array(
        {wire("n1", "then", "n3", "exec"), wire("n1", "hits", "n2", "value"), wire("n2", "result", "n3", "message")});
    return graph("g1", "event", std::move(nodes), std::move(wires));
}

nlohmann::json strengthPage()
{
    nlohmann::json nodes = nlohmann::json::array(
        {node("s1", "function.entry"), node("s2", "call.super", {{"method", "strength"}}),
         node("s3", "math.expression", {{"expression", "base + 1"}}), node("s4", "function.return")});
    nlohmann::json wires = nlohmann::json::array(
        {wire("s1", "then", "s2", "exec"), wire("s1", "p1", "s2", "hits"), wire("s2", "then", "s4", "exec"),
         wire("s2", "result", "s3", "base"), wire("s3", "result", "s4", "p2")});
    nlohmann::json inputs = nlohmann::json::array();
    inputs.push_back({{"id", "p1"}, {"name", "hits"}, {"type", "float"}});
    nlohmann::json outputs = nlohmann::json::array();
    outputs.push_back({{"id", "p2"}, {"name", "result"}, {"type", "float"}});
    return graph("f1", "function", std::move(nodes), std::move(wires),
                 {{"name", "strength"}, {"inputs", std::move(inputs)}, {"outputs", std::move(outputs)},
                  {"override", "strength"}});
}

}

TEST_CASE("R10: a blueprint component overrides a code component's void method and its value method")
{
    Harness harness;
    harness.write("mine/parent/component.ts", kCode);
    harness.addControl("child", R"({"component":"mine/child","inputs":{"key":"KeyF"},"at":[0.5,0.5]})");
    harness.write("mine/child/component.gsbp",
                  childFile(nlohmann::json::array({comboOverride(), strengthPage()})).dump());
    harness.load("mine/parent", "mine/child", "mine/child");
    REQUIRE_FALSE(harness.failed());
    harness.press("KeyF");
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() >= 2);
    CHECK(events[0] == "toast strength 7");
    CHECK(events[1] == "toast 3");
    harness.release("KeyF");
}

TEST_CASE("R10: a blueprint component without an override keeps the code component's method")
{
    Harness harness;
    harness.write("mine/parent/component.ts", kCode);
    harness.addControl("child", R"({"component":"mine/child","inputs":{"key":"KeyF"},"at":[0.5,0.5]})");
    harness.write("mine/child/component.gsbp", childFile(nlohmann::json::array({comboOverride()})).dump());
    harness.load("mine/parent", "mine/child", "mine/child");
    REQUIRE_FALSE(harness.failed());
    harness.press("KeyF");
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() >= 2);
    CHECK(events[0] == "toast strength 6");
    CHECK(events[1] == "toast 3");
    harness.release("KeyF");
}
