#include "ScriptFixture.h"

#include "Api.h"

#include "gs/script/LogicHost.h"
#include "gs/script/Permissions.h"
#include "gs/script/Resources.h"
#include "gs/script/Services.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using gs::script::ControlInfo;
using gs::script::kBlueprintNotCompiled;
using gs::script::DeviceInfo;
using gs::script::LogicHost;
using gs::script::Point;
using gs::script::Report;
using gs::script::ReportKind;
using gs::script::ScriptFiles;
using gs::script::ScriptHost;
using gs::script::ScriptId;
using gs::script::ScriptSource;
using gs::script::ServiceAnswer;
using gs::script::StateInfo;
using gs::script::TaskId;
using gs::script::VarValue;
using gs::script::test::kindIs;
using gs::script::test::loadScript;
using gs::script::test::logged;
using gs::script::test::Recorder;
using gs::script::test::ScriptFolder;
using gs::script::test::taskEnded;

namespace {

class ChannelServices : public gs::script::ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }

    void tap(std::uint64_t, Point at, double durationMs) override
    {
        record(std::format("tap {} {} {}", at.x, at.y, durationMs));
    }

    void swipe(std::uint64_t, Point from, Point to, double durationMs) override
    {
        record(std::format("swipe {} {} {} {} {}", from.x, from.y, to.x, to.y, durationMs));
    }

    void key(std::string_view name, bool down) override { record(std::format("key {} {}", name, down ? "down" : "up")); }
    std::vector<ControlInfo> controls() override { return {}; }
    bool pressControl(std::string_view, bool) override { return false; }
    bool enableControl(std::string_view, bool) override { return false; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}

    bool offersService(std::string_view name) override { return name.starts_with("mcp."); }

    ServiceAnswer callService(std::string_view name, std::string_view json) override
    {
        record(std::format("service {} {}", name, json));
        if (json.find("\"refused\"") != std::string_view::npos) {
            return {"null", "GS-API-074", "only the app script of an extension offers tools"};
        }
        return {"true", {}, {}};
    }

    void requestService(std::uint64_t id, std::string_view name, std::string_view json) override
    {
        record(std::format("request {} {} {}", id, name, json));
    }

    void dropService(std::uint64_t id) override { record(std::format("drop {}", id)); }

    [[nodiscard]] std::vector<std::string> events() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_events;
    }

    [[nodiscard]] bool waitFor(std::string_view text, std::chrono::milliseconds timeout = std::chrono::seconds(30))
    {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, timeout, [&] { return std::ranges::find(m_events, text) != m_events.end(); });
    }

private:
    void record(std::string event)
    {
        {
            const std::scoped_lock lock(m_mutex);
            m_events.push_back(std::move(event));
        }
        m_changed.notify_all();
    }

    mutable std::mutex m_mutex;
    std::condition_variable m_changed;
    std::vector<std::string> m_events;
};

std::filesystem::path nowhere()
{
    return std::filesystem::temp_directory_path() /
           ("gs_nowhere_" + std::to_string(std::random_device{}()) + std::to_string(std::random_device{}()));
}

class ThrowingServices final : public ChannelServices
{
public:
    enum class Throw : std::uint8_t { Runtime, Unknown, Memory };

    Throw mode = Throw::Runtime;

    void tap(std::uint64_t, Point, double) override
    {
        switch (mode) {
        case Throw::Runtime:
            throw std::runtime_error("boom");
        case Throw::Unknown:
            throw 42;
        case Throw::Memory:
            throw std::bad_alloc();
        }
    }
};

constexpr std::string_view kCodeOf = R"js(
const codeOf = (action) => {
    try {
        action();
        return "none";
    } catch (error) {
        return error.message.split(" ")[0];
    }
};
)js";

}

TEST_CASE("one table names the permission and whether a phone is needed for every service, app request and event")
{
    using namespace gs::script;
    CHECK(serviceRule("tap").permission == "device.input");
    CHECK(serviceRule("tap").phone);
    CHECK(serviceRule("type").permission == "device.input");
    CHECK(serviceRule("find").permission == "device.screen");
    CHECK(serviceRule("readText").permission == "device.screen");
    CHECK(serviceRule("readClipboard").permission == "device.clipboard");
    CHECK(serviceRule("controls").permission == "mapping");
    CHECK(serviceRule("setGlobal").permission == "mapping");
    CHECK(serviceRule("keyDown").permission == "input.read");
    CHECK(serviceRule("cursor").permission == "input.read");
    CHECK(serviceRule("saveCapture").permission == kNeverGranted);
    CHECK(serviceRule("device").permission.empty());
    CHECK(serviceRule("device").phone);
    CHECK(serviceRule("loadStore").permission.empty());
    CHECK_FALSE(serviceRule("loadStore").phone);
    CHECK(serviceRule("callService").permission.empty());
    CHECK_FALSE(serviceRule("requestService").phone);
    CHECK(serviceRule("somethingNew").permission == kNeverGranted);
    CHECK(appRule("launch").permission == "device.apps");
    CHECK(appRule("keymap").permission == "mapping");
    CHECK(appRule("notify").permission == "notify");
    CHECK_FALSE(appRule("notify").phone);
    CHECK(appRule("taskParams").permission.empty());
    CHECK_FALSE(appRule("taskParams").phone);
    CHECK(appRule("unknown").permission == kNeverGranted);
    CHECK(eventRule("control", "jump").permission == "mapping");
    CHECK(eventRule("global", "score").permission == "mapping");
    CHECK(eventRule("key", "KeyA").permission == "input.read");
    CHECK(eventRule("app", "foreground").permission == "device.apps");
    CHECK(eventRule("app", "inputBox").permission == "device.input");
    CHECK(eventRule("app", "rotation").permission.empty());
    CHECK(eventRule("mcp", "7").permission.empty());
    CHECK(permits({}, ""));
    CHECK_FALSE(permits({"device.input"}, kNeverGranted));
    CHECK(permits({"device.input"}, "device.input"));
    CHECK_FALSE(permits({"device.input"}, "mapping"));
    CHECK(permissionProblem("mapping").starts_with("GS-API-072"));
    CHECK(permissionProblem("mapping").find("\"mapping\"") != std::string::npos);
    CHECK(permissionProblem(kNeverGranted).starts_with("GS-API-072"));
    CHECK(phoneProblem().starts_with("GS-API-073"));
}

TEST_CASE("R10: an event kind, an app event or a channel service that the table does not name is refused")
{
    using namespace gs::script;
    CHECK(eventRule("mcp2", "7").permission == kNeverGranted);
    CHECK(eventRule("anything", "").permission == kNeverGranted);
    CHECK(eventRule("app", "rotation2").permission == kNeverGranted);
    CHECK(eventRule("app", "").permission == kNeverGranted);
    CHECK(channelRule("ui.nothing").permission == kNeverGranted);
    CHECK(channelRule("files.unknown").permission == kNeverGranted);
    CHECK(channelRule("").permission == kNeverGranted);
    CHECK_FALSE(eventRule("mcp2", "7").phone);
    CHECK_FALSE(channelRule("ui.nothing").phone);

    CHECK(eventRule("extEvent", "weather").permission.empty());
    CHECK(eventRule("mcp", "7").permission.empty());
    CHECK(eventRule("app", "focus").permission.empty());
    CHECK(channelRule("ui.render").permission.empty());
    CHECK(channelRule("net.fetch").permission.empty());
    CHECK(channelRule("files.pick").permission.empty());
    CHECK(channelRule("hardware.open").permission.empty());
    CHECK(channelRule("speech.say").permission.empty());
    CHECK(channelRule("panel.show").permission.empty());
    CHECK(channelRule("ext.call").permission.empty());
    CHECK(channelRule("native.jobStart").permission.empty());
    CHECK(channelRule("media.close").permission.empty());
    CHECK(channelRule("vision.engines").permission.empty());
}

TEST_CASE("R12: an event the services of GameScrcpy send reaches the logic with the permission of the service it came from")
{
    using namespace gs::script;
    CHECK(eventRule("ui", "notes").permission.empty());
    CHECK(eventRule("hardware", "serial:board").permission == "hardware");
    CHECK(eventRule("job", "7").permission.empty());
    CHECK(eventRule("net", "listen:8080").permission == "network.listen");
    CHECK(eventRule("netSocket", "1").permission == "network");
    CHECK(eventRule("speech", "1").permission == "speech.listen");
    CHECK(eventRule("media", "1").permission == "media.read");
    CHECK(eventRule("extService", "3").permission.empty());
    CHECK_FALSE(eventRule("ui", "notes").phone);
}

TEST_CASE("R10: every method the script library gates on a permission has an entry in the table")
{
    using namespace gs::script;
    std::vector<std::string_view> seen;
    for (const std::string_view method : detail::api::gateMethods()) {
        INFO(method);
        CHECK(!method.empty());
        CHECK(serviceKnown(method));
        CHECK(std::ranges::find(seen, method) == seen.end());
        seen.push_back(method);
    }
    CHECK(!seen.empty());
    CHECK(serviceKnown("saveCapture"));
    CHECK_FALSE(serviceKnown("somethingNew"));
}

TEST_CASE("R12: every channel service the permission table names is declared once, and its rule comes from the one declaration")
{
    using namespace gs::script;
    std::vector<std::string_view> seen;
    for (const std::span<const ChannelService> table : channels::kAll) {
        for (const ChannelService& entry : table) {
            INFO(entry.name);
            REQUIRE_FALSE(entry.name.empty());
            CHECK(declaredChannel(entry.name) == &entry);
            CHECK(std::ranges::find(seen, entry.name) == seen.end());
            seen.push_back(entry.name);
            CHECK(channelRule(entry.name).permission == entry.permission);
            CHECK(channelRule(entry.name).phone == entry.phone);
            CHECK(servicePermission(entry.name) == entry.limit);
            CHECK((entry.call || entry.request));
        }
    }
    CHECK(seen.size() >= 60);
    CHECK(channelRule("ai.ask").permission == "ai");
    CHECK(channelRule("media.frames").permission == "media.read");
    CHECK(channelRule("media.frames").phone);
    CHECK_FALSE(channelRule("ai.ask").phone);
    CHECK(channelRule("ui.render").permission.empty());
}

TEST_CASE("R10: a run whose instrumentation fails still runs and says that breakpoints will not stop")
{
    Recorder recorder;
    ScriptHost host(recorder.sink(), gs::script::Limits{}, std::make_shared<ChannelServices>());
    ScriptFolder folder;
    folder.write("main.ts", "log.info(\"still running\");\n");
    ScriptSource source = folder.source("main.ts");
    source.transform = [](const std::string&, const std::string&, std::string& problem) -> std::optional<std::string> {
        problem = "line 2: a block that cannot be stepped";
        return std::nullopt;
    };

    const auto entry = loadScript(host, recorder, source);
    REQUIRE(entry.has_value());
    CHECK(entry->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("still running")) == 1);

    const auto said = recorder.waitFor([](const Report& report) {
        return report.kind == ReportKind::DebugUnavailable;
    });
    REQUIRE(said.has_value());
    CHECK(said->report.level == gs::log::Level::Warning);
    CHECK(said->report.location.module == "main.ts");
    CHECK(said->report.message == "line 2: a block that cannot be stepped");
    CHECK(gs::script::describe(said->report).find("main.ts") != std::string::npos);
}

TEST_CASE("R10: a native function names the C++ exception it met, and only a bad allocation says out of memory")
{
    Recorder recorder;
    const auto services = std::make_shared<ThrowingServices>();
    ScriptHost host(recorder.sink(), gs::script::Limits{}, services);
    ScriptFolder folder;
    folder.write("main.js", R"js(
const said = (action) => {
    try {
        action();
        return "none";
    } catch (error) {
        return error.message;
    }
};
log.info(said(() => touch.tap(0.5, 0.5)));
)js");

    const auto load = [&](ThrowingServices::Throw mode) {
        services->mode = mode;
        const std::size_t before = recorder.size();
        const auto entry = loadScript(host, recorder, folder.source());
        REQUIRE(entry.has_value());
        REQUIRE(entry->kind == ReportKind::ScriptLoaded);
        return before;
    };

    const std::size_t runtime = load(ThrowingServices::Throw::Runtime);
    CHECK(recorder.count(logged("internal error in tapNative: boom"), runtime) == 1);
    CHECK(recorder.count(logged("out of memory"), runtime) == 0);

    const std::size_t unknown = load(ThrowingServices::Throw::Unknown);
    CHECK(recorder.count(logged("internal error in tapNative"), unknown) == 1);

    const std::size_t memory = load(ThrowingServices::Throw::Memory);
    CHECK(recorder.count(logged("out of memory"), memory) == 1);
}

TEST_CASE("logic loads from the files it is given, TypeScript and resources too, and never from its folder")
{
    Recorder recorder;
    ScriptHost host(recorder.sink(), gs::script::Limits{}, std::make_shared<ChannelServices>());
    ScriptFolder disk;
    disk.write("main.ts", "log.info(\"from disk\");\nexport function hello() {}\n");
    disk.write("lib/disk.ts", "export const where = \"disk\";\n");
    auto files = std::make_shared<ScriptFiles>();
    files->emplace("main.ts", R"ts(import { twice } from "./lib/util.ts";
const button = res.point("Button");
log.info("from memory", twice(21), button.x, button.y);
export function hello(): void {
    log.info("hello from memory");
}
)ts");
    files->emplace("lib/util.ts", "export function twice(value: number): number {\n    return value * 2;\n}\n");
    files->emplace("broken.ts", "import { where } from \"./lib/disk.ts\";\nlog.info(where);\n");
    gs::script::Resources resources;
    resources.points.push_back({"Button", {0.25, 0.75}});
    files->emplace(std::string(gs::script::kResourcesFile), gs::script::writeResources(resources));

    ScriptId script = 0;
    const auto loaded = loadScript(host, recorder, ScriptSource{.folder = disk.path(), .entry = "main.ts", .files = files},
                                   &script);
    REQUIRE(loaded.has_value());
    INFO(gs::script::describe(*loaded));
    CHECK(loaded->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("from memory 42 0.25 0.75")) == 1);
    CHECK(recorder.count(logged("from disk")) == 0);
    const TaskId task = host.start(script, "hello");
    const auto ended = recorder.waitFor(taskEnded(task));
    REQUIRE(ended.has_value());
    CHECK(ended->report.kind == ReportKind::TaskFinished);
    CHECK(recorder.count(logged("hello from memory")) == 1);

    const auto broken =
        loadScript(host, recorder, ScriptSource{.folder = disk.path(), .entry = "broken.ts", .files = files});
    REQUIRE(broken.has_value());
    CHECK(broken->kind == ReportKind::ScriptFailed);
    CHECK(broken->message.find("disk.ts") != std::string::npos);

    const auto lost = loadScript(host, recorder, ScriptSource{.folder = nowhere(), .entry = "gone.ts", .files = files});
    REQUIRE(lost.has_value());
    CHECK(lost->kind == ReportKind::ScriptFailed);
    CHECK(lost->message.find("gone.ts") != std::string::npos);
}

TEST_CASE("a compiled blueprint loads from the text the host prepared, imports another compiled blueprint and a "
          "TypeScript module, and reports the node of a thrown blueprint error")
{
    Recorder recorder;
    ScriptHost host(recorder.sink(), gs::script::Limits{}, std::make_shared<ChannelServices>());
    ScriptFolder disk;
    disk.write("logic.gsbp", "this is the blueprint file, not JavaScript");
    disk.write("lib/util.ts", "export function helper() { return \"ts\"; }\n");
    auto files = std::make_shared<ScriptFiles>();
    files->emplace("lib/util.ts", "export function helper() { return \"ts\"; }\n");
    auto compiled = std::make_shared<ScriptFiles>();
    compiled->emplace("logic.gsbp", R"js(import { twice } from "./library.gsbp";
import { helper } from "./lib/util.ts";
log.info("bp", twice(21), helper());
export function boom() {
    const error = new Error("bad node");
    error.gsNode = "n7";
    throw error;
}
)js");
    compiled->emplace("library.gsbp", "export function twice(value) { return value * 2; }\n");
    ScriptId script = 0;
    const auto loaded = loadScript(
        host, recorder,
        ScriptSource{.folder = disk.path(), .entry = "logic.gsbp", .files = files, .compiled = compiled}, &script);
    REQUIRE(loaded.has_value());
    INFO(gs::script::describe(*loaded));
    REQUIRE(loaded->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("bp 42 ts")) == 1);

    const TaskId boom = host.start(script, "boom");
    const auto failed = recorder.waitFor(taskEnded(boom));
    REQUIRE(failed.has_value());
    CHECK(failed->report.kind == ReportKind::TaskFailed);
    CHECK(failed->report.location.node == "n7");
    CHECK(gs::script::describe(failed->report).find("node n7") != std::string::npos);

    const auto fromDisk = loadScript(host, recorder,
                                     ScriptSource{.folder = disk.path(), .entry = "logic.gsbp", .compiled = compiled});
    REQUIRE(fromDisk.has_value());
    CHECK(fromDisk->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("bp 42 ts")) == 2);
}

TEST_CASE("a blueprint module that the host did not compile fails to load with the text that says so")
{
    Recorder recorder;
    ScriptHost host(recorder.sink(), gs::script::Limits{}, std::make_shared<ChannelServices>());
    ScriptFolder disk;
    disk.write("logic.gsbp", R"({"format":"gamescrcpy.blueprint","version":1})");
    auto files = std::make_shared<ScriptFiles>();
    files->emplace("logic.gsbp", R"({"format":"gamescrcpy.blueprint","version":1})");

    const auto entry = loadScript(host, recorder, ScriptSource{.folder = disk.path(), .entry = "logic.gsbp", .files = files});
    REQUIRE(entry.has_value());
    CHECK(entry->kind == ReportKind::ScriptFailed);
    CHECK(entry->message == "The blueprint logic.gsbp could not be compiled");
    CHECK(std::string_view(entry->code) == kBlueprintNotCompiled);
    CHECK(entry->subject == "logic.gsbp");

    const auto onDisk = loadScript(host, recorder, ScriptSource{.folder = disk.path(), .entry = "logic.gsbp"});
    REQUIRE(onDisk.has_value());
    CHECK(onDisk->kind == ReportKind::ScriptFailed);
    CHECK(onDisk->message == "The blueprint logic.gsbp could not be compiled");
    CHECK(std::string_view(onDisk->code) == kBlueprintNotCompiled);

    auto importing = std::make_shared<ScriptFiles>();
    importing->emplace("main.ts", "import \"./logic.gsbp\";\n");
    importing->emplace("logic.gsbp", R"({"format":"gamescrcpy.blueprint","version":1})");
    const auto imported =
        loadScript(host, recorder, ScriptSource{.folder = disk.path(), .entry = "main.ts", .files = importing});
    REQUIRE(imported.has_value());
    CHECK(imported->kind == ReportKind::ScriptFailed);
    CHECK(imported->message.find("The blueprint logic.gsbp could not be compiled") != std::string::npos);
    CHECK(imported->location.module == "main.ts");
    CHECK(std::string_view(imported->code) == kBlueprintNotCompiled);
    CHECK(imported->subject == "logic.gsbp");
}

TEST_CASE("an extension's logic gets GS-API-072 for what it was not allowed and GS-API-073 without a phone, and "
          "nothing reaches the phone")
{
    Recorder recorder;
    const auto services = std::make_shared<ChannelServices>();
    ScriptHost host(recorder.sink(), gs::script::Limits{}, services);
    ScriptFolder folder;
    folder.write("main.js", std::string(kCodeOf) + R"js(
log.info("checked", codeOf(() => touch.tap(0.5, 0.5)), codeOf(() => device.info()), codeOf(() => store.set("k", 1)));
try {
    touch.tap(0.5, 0.5);
} catch (error) {
    log.info(error.message);
}
)js");

    ScriptSource denied = folder.source();
    denied.permissions = std::vector<std::string>{};
    const auto first = loadScript(host, recorder, denied);
    REQUIRE(first.has_value());
    CHECK(first->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("checked GS-API-072 none none")) == 1);
    CHECK(recorder.count(logged(gs::script::permissionProblem("device.input"))) == 1);
    CHECK(services->events().empty());

    ScriptSource allowed = folder.source();
    allowed.permissions = std::vector<std::string>{"device.input"};
    const std::size_t before = recorder.size();
    const auto second = loadScript(host, recorder, allowed);
    REQUIRE(second.has_value());
    CHECK(second->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("checked none none none"), before) == 1);
    CHECK(services->waitFor("tap 0.5 0.5 60"));

    ScriptSource phoneless = folder.source();
    phoneless.permissions = std::vector<std::string>{"device.input"};
    phoneless.phone = false;
    const std::size_t third = recorder.size();
    const auto lonely = loadScript(host, recorder, phoneless);
    REQUIRE(lonely.has_value());
    CHECK(lonely->kind == ReportKind::ScriptLoaded);
    CHECK(recorder.count(logged("checked GS-API-073 GS-API-073 none"), third) == 1);
    CHECK(recorder.count(logged(gs::script::phoneProblem()), third) == 1);
}

TEST_CASE("mcp.tool registers through host.call, runs each call as a task that answers with mcp.result, can be "
          "cancelled and leaves when disposed")
{
    Recorder recorder;
    const auto services = std::make_shared<ChannelServices>();
    ScriptHost host(recorder.sink(), gs::script::Limits{}, services);
    ScriptFolder folder;
    folder.write("main.js", std::string(kCodeOf) + R"js(
const greeting = mcp.tool("greet", { description: "Says hello",
    input: { type: "object", properties: { name: { type: "string" } } } }, async (input) => "Hello " + input.name);
mcp.tool("wait", { description: "Waits a long time" }, async () => {
    await sleep(60000);
    return "late";
});
mcp.tool("fail", { description: "Always fails" }, async () => {
    throw new Error("broken on purpose");
});
log.info("refused", codeOf(() => mcp.tool("refused", { description: "Not here" }, () => 1)),
         codeOf(() => mcp.tool("Bad", { description: "Bad name" }, () => 1)),
         codeOf(() => mcp.tool("nodesc", {}, () => 1)));
export function stop() {
    greeting.dispose();
    log.info("disposed");
}
)js");
    ScriptSource source = folder.source();
    source.permissions = std::vector<std::string>{};
    source.phone = false;
    ScriptId script = 0;
    const auto loaded = loadScript(host, recorder, source, &script);
    REQUIRE(loaded.has_value());
    INFO(gs::script::describe(*loaded));
    REQUIRE(loaded->kind == ReportKind::ScriptLoaded);
    CHECK(services->waitFor(
        R"(service mcp.register {"name":"greet","description":"Says hello","input":{"type":"object","properties":{"name":{"type":"string"}}}})"));
    CHECK(services->waitFor(R"(service mcp.register {"name":"wait","description":"Waits a long time","input":{"type":"object"}})"));
    CHECK(recorder.count(logged("refused GS-API-074 GS-API-074 GS-API-074")) == 1);

    host.event("mcp", "7", R"({"tool":"greet","arguments":{"name":"Ada"}})");
    CHECK(services->waitFor(R"(service mcp.result {"call":"7","ok":true,"value":"Hello Ada"})"));
    host.event("mcp", "9", R"({"tool":"fail","arguments":{}})");
    CHECK(services->waitFor(R"(service mcp.result {"call":"9","ok":false,"error":"broken on purpose"})"));
    host.event("mcp", "10", R"({"tool":"nope","arguments":{}})");
    CHECK(services->waitFor(
        R"(service mcp.result {"call":"10","ok":false,"error":"GS-API-074 the tool nope is not offered any more"})"));

    const std::size_t before = recorder.size();
    host.event("mcp", "8", R"({"tool":"wait","arguments":{}})");
    host.event("mcp", "8", R"({"cancel":true})");
    CHECK(recorder.waitFor(kindIs(ReportKind::TaskCancelled), before).has_value());
    host.event("mcp", "11", R"({"tool":"greet","arguments":{"name":"Bo"}})");
    CHECK(services->waitFor(R"(service mcp.result {"call":"11","ok":true,"value":"Hello Bo"})"));
    for (const std::string& event : services->events()) {
        CHECK(event.find("\"call\":\"8\"") == std::string::npos);
    }

    const TaskId task = host.start(script, "stop");
    const auto ended = recorder.waitFor(taskEnded(task));
    REQUIRE(ended.has_value());
    CHECK(ended->report.kind == ReportKind::TaskFinished);
    CHECK(services->waitFor(R"(service mcp.unregister {"name":"greet"})"));
}

TEST_CASE("logic runs through the LogicHost interface that the remote host shares")
{
    Recorder recorder;
    const auto services = std::make_shared<ChannelServices>();
    std::unique_ptr<LogicHost> host = std::make_unique<ScriptHost>(recorder.sink(), gs::script::Limits{}, services);
    CHECK(host->started());
    CHECK(host->problem().empty());
    ScriptFolder folder;
    folder.write("main.js", R"js(
export async function play() {
    await touch.swipe(0.1, 0.2, 0.3, 0.4, 40);
    log.info("swiped");
}
)js");
    const ScriptId script = host->load(folder.source());
    const auto loaded = recorder.waitFor(gs::script::test::loadedOrFailed(script));
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->report.kind == ReportKind::ScriptLoaded);
    host->setFrameRate(60.0);
    const TaskId task = host->start(script, "play");
    const auto ended = recorder.waitFor(taskEnded(task));
    REQUIRE(ended.has_value());
    CHECK(ended->report.kind == ReportKind::TaskFinished);
    CHECK(recorder.count(logged("swiped")) == 1);
    CHECK(services->events() == std::vector<std::string>{"swipe 0.1 0.2 0.3 0.4 40"});
    host->unload(script);
}
