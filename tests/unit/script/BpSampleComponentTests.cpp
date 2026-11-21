#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Context.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <format>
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

std::string placeText(Point at)
{
    return std::format("{:.3f} {:.3f}", at.x, at.y);
}

class SampleServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point at, double) override { record("tap " + placeText(at)); }
    void swipe(std::uint64_t, Point, Point, double) override {}
    void key(std::string_view, bool) override {}

    std::vector<ControlInfo> controls() override
    {
        const std::scoped_lock lock(m_mutex);
        return m_controls;
    }

    bool pressControl(std::string_view id, bool down) override
    {
        record(std::format("control {} {}", id, down ? "down" : "up"));
        return known(id);
    }

    bool enableControl(std::string_view id, bool enabled) override
    {
        const std::scoped_lock lock(m_mutex);
        const auto found = std::ranges::find(m_controls, id, &ControlInfo::id);
        if (found == m_controls.end()) {
            return false;
        }
        found->enabled = enabled;
        m_events.push_back(std::format("enable {} {}", id, enabled ? "on" : "off"));
        return true;
    }

    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override { record("toast " + std::string(text)); }

    std::string app(std::string_view request, std::string_view json) override
    {
        record(std::format("app {} {}", request, json));
        return "true";
    }

    void hold(std::uint64_t, Point at) override { record("finger down " + placeText(at)); }
    void lift(std::uint64_t) override { record("finger up"); }
    void liftAll() override { record("lift all"); }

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
    bool known(std::string_view id) const
    {
        const std::scoped_lock lock(m_mutex);
        return std::ranges::find(m_controls, id, &ControlInfo::id) != m_controls.end();
    }

    void record(std::string event)
    {
        const std::scoped_lock lock(m_mutex);
        m_events.push_back(std::move(event));
    }

    mutable std::mutex m_mutex;
    std::vector<ControlInfo> m_controls;
    std::vector<std::string> m_events;
};

class Harness
{
public:
    Harness()
        : m_sink([this](const Report& report) { m_reports.push_back(report); })
        , m_services(std::make_shared<SampleServices>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{.services = m_services, .clock = &m_clock})
    {
    }

    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;

    void addControl(std::string_view id, std::string_view props)
    {
        m_services->addControl(
            ControlInfo{.id = std::string(id), .name = std::string(id), .type = "component", .enabled = true,
                        .props = std::string(props)});
    }

    void write(std::string_view name, std::string_view text) { m_folder.write(name, text); }

    [[nodiscard]] const std::filesystem::path& root() const noexcept { return m_folder.path(); }

    void loadComponent(std::string_view ref, std::string_view folder, std::string_view script = {})
    {
        const std::filesystem::path path(folder);
        const gs::script::ComponentModule module{.ref = std::string(ref), .folder = path, .entry = "component.gsbp"};
        loadModules(script, {module});
    }

    void loadModules(std::string_view script, const std::vector<gs::script::ComponentModule>& modules)
    {
        auto compiled = std::make_shared<gs::script::ScriptFiles>();
        for (const gs::script::ComponentModule& module : modules) {
            if (!module.entry.ends_with(".gsbp")) {
                continue;
            }
            const gs::bp::ReadResult read =
                gs::bp::readAsset(bp_test::readFile(module.folder / module.entry));
            REQUIRE(read.asset.has_value());
            const std::shared_ptr<const gs::bp::Context> context =
                gs::bp::readContext(module.folder, module.entry, bp_test::api(), &bp_test::labels());
            const gs::bp::CompileResult result =
                gs::bp::compile(*read.asset, *context,
                                gs::bp::CompileOptions{.module = module.entry, .debug = false});
            if (!result.ok && !result.diagnostics.empty()) {
                INFO(result.diagnostics.front().code << " " << result.diagnostics.front().text);
            }
            REQUIRE(result.ok);
            compiled->emplace("@component/" + module.ref + "/" + module.entry, result.javascript);
        }
        m_folder.write("main.js", script.empty() ? std::string("export {};\n") : std::string(script));
        gs::script::ScriptSource source = m_folder.source("main.js");
        source.components = modules;
        source.compiled = compiled->empty() ? nullptr : std::shared_ptr<const gs::script::ScriptFiles>(compiled);
        m_engine.load(1, source);
        m_engine.frame();
        runTimers();
    }

    void frame() { m_engine.frame(); }

    void press(std::string_view key)
    {
        m_engine.event("key", std::string(key), "true");
        m_engine.frame();
    }

    void release(std::string_view key)
    {
        m_engine.event("key", std::string(key), "false");
        m_engine.frame();
    }

    void start(std::string_view handler)
    {
        m_engine.start(1, 1, std::string(handler));
        m_engine.frame();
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

    [[nodiscard]] std::size_t count(ReportKind kind) const
    {
        std::size_t total = 0;
        for (const Report& report : m_reports) {
            if (report.kind == kind) {
                ++total;
            }
        }
        return total;
    }

private:
    gs::ManualClock m_clock;
    std::vector<Report> m_reports;
    std::atomic<bool> m_stop{false};
    std::atomic<gs::script::TaskId> m_ids{0};
    gs::script::ScriptHost::Sink m_sink;
    std::shared_ptr<SampleServices> m_services;
    gs::script::test::ScriptFolder m_folder;
    gs::script::detail::Engine m_engine;
};

std::string sampleFolder(std::string_view id)
{
    return (std::filesystem::path(GS_EXAMPLE_COMPONENTS_DIR) / std::string(id)).string();
}

}

TEST_CASE("R10: the double tap sample taps twice at the place of its control, a gap apart")
{
    Harness harness;
    harness.addControl("tap",
                       R"({"component":"examples/double-tap","inputs":{"key":"KeyF"},"at":[0.5,0.5]})");
    harness.loadComponent("examples/double-tap", sampleFolder("double-tap"));
    CHECK_FALSE(harness.failed());
    harness.press("KeyF");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> taps = harness.events();
    CHECK(taps == std::vector<std::string>{"tap 0.500 0.500", "tap 0.500 0.500"});
    CHECK(harness.now() == Microseconds{200'000});
}

TEST_CASE("R10: the burst sample taps as many times as its times setting says")
{
    Harness harness;
    harness.addControl("burst",
                       R"({"component":"examples/burst","inputs":{"key":"KeyF"},"props":{"times":2},"at":[0.25,0.75]})");
    harness.loadComponent("examples/burst", sampleFolder("burst"));
    CHECK_FALSE(harness.failed());
    harness.press("KeyF");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == std::vector<std::string>{"tap 0.250 0.750", "tap 0.250 0.750"});
    CHECK(harness.now() == Microseconds{140'000});
}

TEST_CASE("R10: the tap in turn sample taps its places in turn and starts again after the third")
{
    Harness harness;
    harness.addControl("turn",
                       R"({"component":"examples/in-turn","inputs":{"key":"KeyF"},"at":[0.1,0.2],)"
                       R"("points":{"second":[0.3,0.4],"third":[0.5,0.6]}})");
    harness.loadComponent("examples/in-turn", sampleFolder("in-turn"));
    CHECK_FALSE(harness.failed());
    std::vector<std::string> taps;
    for (int press = 0; press < 4; ++press) {
        harness.press("KeyF");
        harness.runTimers();
        CHECK_FALSE(harness.failed());
        const std::vector<std::string> events = harness.events();
        taps.assign(events.begin(), events.end());
        harness.release("KeyF");
    }
    CHECK(taps == std::vector<std::string>{"tap 0.100 0.200", "tap 0.300 0.400", "tap 0.500 0.600",
                                           "tap 0.100 0.200"});
}

TEST_CASE("R10: the toggle hold sample keeps a finger down and lifts it on the next press")
{
    Harness harness;
    harness.addControl("hold", R"({"component":"examples/toggle-hold","inputs":{"key":"KeyF"},"at":[0.5,0.5]})");
    harness.loadComponent("examples/toggle-hold", sampleFolder("toggle-hold"), R"js(
export function listen() {
    controls.hold.pressed.on(() => ui.toast("pressed"));
    controls.hold.released.on(() => ui.toast("released"));
}
)js");
    CHECK_FALSE(harness.failed());
    harness.start("listen");
    harness.press("KeyF");
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == std::vector<std::string>{"finger down 0.500 0.500", "toast pressed"});
    harness.release("KeyF");
    harness.press("KeyF");
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == std::vector<std::string>{"finger down 0.500 0.500", "toast pressed", "finger up",
                                                       "toast released"});
    harness.release("KeyF");
    harness.press("KeyF");
    harness.frame();
    CHECK_FALSE(harness.failed());
    CHECK(harness.events()
          == std::vector<std::string>{"finger down 0.500 0.500", "toast pressed", "finger up", "toast released",
                                      "finger down 0.500 0.500", "toast pressed"});
    harness.release("KeyF");
}

TEST_CASE("R10: the show all hints sample reveals every hint while its key is held and is quiet when off")
{
    Harness harness;
    harness.addControl("peek",
                       R"({"component":"examples/show-all-hints","inputs":{"key":"Tab"},"at":[0.9,0.1]})");
    harness.addControl("spare", R"({"component":"examples/show-all-hints"})");
    harness.loadComponent("examples/show-all-hints", sampleFolder("show-all-hints"), R"js(
export function off() {
    controls.peek.disable();
}
export function on() {
    controls.peek.enable();
}
)js");
    CHECK_FALSE(harness.failed());
    harness.press("Tab");
    CHECK(harness.events() == std::vector<std::string>{R"(app hints {"reveal":true})"});
    harness.release("Tab");
    CHECK(harness.events()
          == std::vector<std::string>{R"(app hints {"reveal":true})", R"(app hints {"reveal":false})"});
    harness.press("Tab");
    harness.start("off");
    CHECK_FALSE(harness.failed());
    CHECK(harness.events().back() == R"(app hints {"reveal":false})");
    harness.release("Tab");
    const std::size_t before = harness.events().size();
    harness.press("Tab");
    CHECK(harness.events().size() == before);
    harness.release("Tab");
    harness.start("on");
    harness.press("Tab");
    CHECK(harness.events().back() == R"(app hints {"reveal":true})");
    CHECK_FALSE(harness.failed());
    CHECK(harness.count(ReportKind::UnhandledRejection) == 0);
    CHECK(harness.count(ReportKind::ScriptFailed) == 0);
}

namespace {

constexpr std::string_view kKeyVariable =
    R"({"id":"v1","name":"key","type":"key","default":"F","category":"","description":"","keep":false,)"
    R"("editable":true,"public":false,"label":"Key"})";

std::string toastingComponent(std::string_view name, std::string_view base, std::string_view said)
{
    return std::format(
        R"({{"format":"gamescrcpy.blueprint","version":1,"kind":"component",)"
        R"("component":{{"name":"{}","description":"","icon":"pin","category":"","base":"{}"}},)"
        R"("variables":[{}],"structs":[],"enums":[],"dispatchers":[],)"
        R"("graphs":[{{"id":"g1","kind":"event","name":"Key pressed","nodes":[)"
        R"({{"id":"n1","type":"event.control","x":40,"y":60,"data":{{"event":"onPress"}},"values":{{}},"comment":""}},)"
        R"({{"id":"n2","type":"call.api","x":320,"y":60,"data":{{"member":"ui.toast"}},"values":{{"message":"{}"}},"comment":""}}],)"
        R"("wires":[{{"from":["n1","then"],"to":["n2","exec"]}}],"comments":[]}}]}})",
        name, base, kKeyVariable, said);
}

}

TEST_CASE("R10: a blueprint component based on a blueprint component runs both setups")
{
    Harness harness;
    harness.write("components/parent/component.gsbp", toastingComponent("Parent", "builtin:Component", "parent"));
    harness.write("components/child/component.gsbp", toastingComponent("Child", "component:mine/parent", "child"));
    harness.addControl("child", R"({"component":"mine/child","inputs":{"key":"KeyF"},"at":[0.5,0.5]})");
    harness.loadModules({}, {{.ref = "mine/parent", .folder = harness.root() / "components/parent", .entry = "component.gsbp",
                              .placed = false},
                             {.ref = "mine/child", .folder = harness.root() / "components/child", .entry = "component.gsbp",
                              .placed = true}});
    REQUIRE_FALSE(harness.failed());
    harness.press("KeyF");
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == std::vector<std::string>{"toast parent", "toast child"});
    CHECK(harness.count(ReportKind::UnhandledRejection) == 0);
    CHECK(harness.count(ReportKind::ScriptFailed) == 0);
}

TEST_CASE("R10: a blueprint component based on a code component runs the code setup")
{
    Harness harness;
    harness.write("components/parent/component.ts", R"ts(
export default class CodeParent extends Component {
    static props = { key: prop.key("F") };
    setup() {
        this.props.key.onPress(() => ui.toast("code parent"));
    }
}
)ts");
    harness.write("components/child/component.gsbp", toastingComponent("Child", "component:mine/parent", "child"));
    harness.addControl("child", R"({"component":"mine/child","inputs":{"key":"KeyF"},"at":[0.5,0.5]})");
    harness.loadModules({}, {{.ref = "mine/parent", .folder = harness.root() / "components/parent", .entry = "component.ts",
                              .placed = false},
                             {.ref = "mine/child", .folder = harness.root() / "components/child", .entry = "component.gsbp",
                              .placed = true}});
    REQUIRE_FALSE(harness.failed());
    harness.press("KeyF");
    CHECK_FALSE(harness.failed());
    CHECK(harness.events() == std::vector<std::string>{"toast code parent", "toast child"});
    CHECK(harness.count(ReportKind::UnhandledRejection) == 0);
    CHECK(harness.count(ReportKind::ScriptFailed) == 0);
}
