#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>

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

    void load(std::string_view entry, const gs::script::ScriptFiles& modules,
              std::vector<std::string> parts = {})
    {
        gs::script::ScriptSource source;
        source.folder = m_folder.path();
        source.entry = std::string(entry);
        source.modules = std::move(parts);
        source.compiled = std::make_shared<const gs::script::ScriptFiles>(modules);
        m_engine.load(1, source);
    }

    void write(std::string_view name, std::string_view text) const { m_folder.write(name, text); }

    void start(std::string_view handler)
    {
        m_engine.start(m_ids.fetch_add(1, std::memory_order_relaxed) + 1, 1, std::string(handler));
    }

    void startTask()
    {
        m_engine.start(m_ids.fetch_add(1, std::memory_order_relaxed) + 1, 1, "default");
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
                            {"name", "Events"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        graph[it.key()] = it.value();
    }
    return graph;
}

nlohmann::json bpfile(nlohmann::json graphs, std::string kind = "profile")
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

nlohmann::json toastNode(std::string id, std::string text)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}}, {{"message", std::move(text)}});
}

nlohmann::json toastNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}});
}

nlohmann::json dispatcherNode(std::string id, std::string type)
{
    return bpn(id, type, {{"file", "library.ts"}, {"name", "bossFound"}});
}

nlohmann::json publicDispatcher(std::string name, nlohmann::json params)
{
    return {{"id", "d1"}, {"name", std::move(name)}, {"params", std::move(params)}, {"public", true}};
}

std::shared_ptr<gs::bp::Context> codeContext(std::string_view module, std::string_view library)
{
    auto context = std::make_shared<gs::bp::Context>(*bp_test::context(std::string(module)));
    for (gs::bp::External& external : gs::bp::codeDispatchers(library)) {
        context->external.push_back(std::move(external));
    }
    return context;
}

std::string compiled(const nlohmann::json& file, std::string_view module, const gs::bp::Context& context)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), context,
                        gs::bp::CompileOptions{.module = std::string(module), .debug = false});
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

nlohmann::json watcherFile(std::string own)
{
    return bpfile(nlohmann::json::array(
        {bpg("g1", "event",
             nlohmann::json::array({dispatcherNode("n1", "event.codeDispatcher"), toastNode("n2", std::move(own)),
                                    toastNode("n3"), toastNode("n4")}),
             nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                                    bpw("n3", "then", "n4", "exec"), bpw("n1", "name", "n3", "message"),
                                    bpw("n1", "level", "n4", "message")}))}));
}

}

TEST_CASE("R10: code emits and the On blocks of two blueprints both run with the arguments")
{
    const std::string library = "export const bossFound = createDispatcher<[name: string, level: number]>();\n";
    const std::shared_ptr<gs::bp::Context> first = codeContext("a.gsbp", library);
    const std::shared_ptr<gs::bp::Context> second = codeContext("b.gsbp", library);
    gs::script::ScriptFiles modules;
    modules["a.gsbp"] = compiled(watcherFile("a"), "a.gsbp", *first);
    modules["b.gsbp"] = compiled(watcherFile("b"), "b.gsbp", *second);

    Harness harness;
    harness.write("library.ts", library);
    harness.write("logic.ts", R"ts(import { bossFound } from "./library.ts";

export async function fire(): Promise<void> {
    await bossFound.emit("dragon", 3);
}
)ts");
    harness.load("logic.ts", modules, {"a.gsbp", "b.gsbp"});
    harness.start("fire");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> toasts = harness.toasts();
    CHECK(timesSaid(toasts, "a") == 1);
    CHECK(timesSaid(toasts, "b") == 1);
    CHECK(timesSaid(toasts, "dragon") == 2);
    CHECK(timesSaid(toasts, "3") == 2);
    CHECK(toasts.size() == 6);
}

TEST_CASE("R10: a blueprint's Call block runs the handler code registered on the dispatcher")
{
    const std::string library = R"ts(export const bossFound = createDispatcher<[name: string, level: number]>();

bossFound.on((name, level) => {
    log.info("code", name, level);
});
)ts";
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event",
             nlohmann::json::array({bpn("n1", "event.load"), dispatcherNode("n2", "call.codeDispatcher")}),
             nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    file["graphs"][0]["nodes"][1]["values"] = {{"name", "dragon"}, {"level", 3}};
    const std::shared_ptr<gs::bp::Context> context = codeContext("logic.gsbp", library);
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *context);

    Harness harness;
    harness.write("library.ts", library);
    harness.load("logic.gsbp", modules);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "code dragon 3");
}

TEST_CASE("R10: a blueprint binds a delegate to a code dispatcher and unbinds it again")
{
    const std::string library = "export const bossFound = createDispatcher<[word: string]>();\n";
    const nlohmann::json function = bpg("f1", "function",
                                        nlohmann::json::array({bpn("e1", "function.entry"), toastNode("l1"),
                                                               bpn("r1", "function.return")}),
                                        nlohmann::json::array({bpw("e1", "then", "l1", "exec"),
                                                               bpw("l1", "then", "r1", "exec"),
                                                               bpw("e1", "p1", "l1", "message")}),
                                        {{"name", "say"},
                                         {"public", false},
                                         {"inputs", {{{"id", "p1"}, {"name", "word"}, {"type", "text"}}}},
                                         {"outputs", nlohmann::json::array()},
                                         {"locals", nlohmann::json::array()}});
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event",
             nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "delegate.create", {{"target", "function:f1"}}),
                                    bpn("n7", "var.set", {{"variable", "v1"}}),
                                    bpn("n8", "var.get", {{"variable", "v1"}}),
                                    dispatcherNode("n3", "bind.codeDispatcher"),
                                    dispatcherNode("n4", "call.codeDispatcher"),
                                    dispatcherNode("n5", "unbind.codeDispatcher"),
                                    dispatcherNode("n6", "call.codeDispatcher")}),
             nlohmann::json::array({bpw("n1", "then", "n7", "exec"), bpw("n2", "delegate", "n7", "value"),
                                    bpw("n7", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                                    bpw("n4", "then", "n5", "exec"), bpw("n5", "then", "n6", "exec"),
                                    bpw("n8", "value", "n3", "event"), bpw("n8", "value", "n5", "event")})),
         function}));
    file["variables"] = nlohmann::json::array({{{"id", "v1"}, {"name", "handler"}, {"type", "object:Delegate"}}});
    nlohmann::json& nodes = file["graphs"][0]["nodes"];
    nodes[5]["values"] = {{"word", "one"}};
    nodes[7]["values"] = {{"word", "two"}};
    const std::shared_ptr<gs::bp::Context> context = codeContext("logic.gsbp", library);
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *context);

    Harness harness;
    harness.write("library.ts", library);
    harness.load("logic.gsbp", modules);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "one");
}

TEST_CASE("R10: a task's On block stops receiving once the task has ended")
{
    const std::string library = R"ts(export const bossFound = createDispatcher<[name: string]>();

after(50, async () => {
    await bossFound.emit("early");
});
after(200, async () => {
    await bossFound.emit("late");
});
)ts";
    const nlohmann::json file = bpfile(
        nlohmann::json::array(
            {bpg("g1", "event",
                 nlohmann::json::array({dispatcherNode("n1", "event.codeDispatcher"), toastNode("n2"),
                                        bpn("n3", "event.task"),
                                        bpn("n4", "flow.delay", nlohmann::json::object(), {{"duration", 100}})}),
                 nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n1", "name", "n2", "message"),
                                        bpw("n3", "then", "n4", "exec")}))}),
        "task");
    const std::shared_ptr<gs::bp::Context> context = codeContext("task.gsbp", library);
    gs::script::ScriptFiles modules;
    modules["task.gsbp"] = compiled(file, "task.gsbp", *context);

    Harness harness;
    harness.write("library.ts", library);
    harness.load("task.gsbp", modules);
    harness.startTask();
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "early");
}

TEST_CASE("R10: a public dispatcher runs a code handler for a blueprint's Call, for emit and for a direct call")
{
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event",
             nlohmann::json::array({bpn("n1", "event.load"),
                                    bpn("n2", "dispatcher.call", {{"dispatcher", "d1"}})}),
             nlohmann::json::array({bpw("n1", "then", "n2", "exec")}))}));
    file["dispatchers"] = nlohmann::json::array(
        {publicDispatcher("hit", {{{"id", "p1"}, {"name", "level"}, {"type", "int"}}})});
    file["graphs"][0]["nodes"][1]["values"] = {{"p1", 3}};
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *bp_test::context("logic.gsbp"));

    Harness harness;
    harness.write("logic.ts", R"ts(import { hit } from "./logic.gsbp";

hit.on((level) => log.info("code", level));

export async function fire(): Promise<void> {
    hit(7);
    await hit.emit(9);
}
)ts");
    harness.load("logic.ts", modules, {"logic.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "code 3");
    harness.start("fire");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "code 3|code 7|code 9");
}

TEST_CASE("R10: off and a Subscription remove code handlers from a public dispatcher")
{
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event", nlohmann::json::array({bpn("n1", "event.load")}), nlohmann::json::array())}));
    file["dispatchers"] = nlohmann::json::array(
        {publicDispatcher("hit", {{{"id", "p1"}, {"name", "level"}, {"type", "int"}}})});
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *bp_test::context("logic.gsbp"));

    Harness harness;
    harness.write("logic.ts", R"ts(import { hit } from "./logic.gsbp";

const first = (level) => log.info("first", level);
const second = (level) => log.info("second", level);
const subscription = hit.on(first);

hit.on(second);

export async function fire(): Promise<void> {
    await hit.emit(1);
    subscription.dispose();
    await hit.emit(2);
    hit.off(second);
    await hit.emit(3);
}
)ts");
    harness.load("logic.ts", modules, {"logic.gsbp"});
    harness.start("fire");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "first 1|second 1|second 2");
}

TEST_CASE("R10: a handler added twice to a public dispatcher runs once and one off removes it")
{
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event", nlohmann::json::array({bpn("n1", "event.load")}), nlohmann::json::array())}));
    file["dispatchers"] = nlohmann::json::array(
        {publicDispatcher("hit", {{{"id", "p1"}, {"name", "level"}, {"type", "int"}}})});
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *bp_test::context("logic.gsbp"));

    Harness harness;
    harness.write("logic.ts", R"ts(import { hit } from "./logic.gsbp";

const twice = (level) => log.info("twice", level);
hit.on(twice);
hit.on(twice);

export async function fire(): Promise<void> {
    await hit.emit(1);
    hit.off(twice);
    await hit.emit(2);
}
)ts");
    harness.load("logic.ts", modules, {"logic.gsbp"});
    harness.start("fire");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "twice 1");
}

TEST_CASE("R10: a blueprint's Unbind All takes the handlers code added to its public dispatcher")
{
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event",
             nlohmann::json::array({bpn("n1", "event.load"),
                                    bpn("n2", "dispatcher.call", {{"dispatcher", "d1"}}),
                                    bpn("n3", "dispatcher.unbindAll", {{"dispatcher", "d1"}})}),
             nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec")}))}));
    file["dispatchers"] = nlohmann::json::array(
        {publicDispatcher("hit", {{{"id", "p1"}, {"name", "level"}, {"type", "int"}}})});
    file["graphs"][0]["nodes"][1]["values"] = {{"p1", 1}};
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *bp_test::context("logic.gsbp"));

    Harness harness;
    harness.write("logic.ts", R"ts(import { hit } from "./logic.gsbp";

hit.on((level) => log.info("code", level));

export async function fire(): Promise<void> {
    await hit.emit(2);
}
)ts");
    harness.load("logic.ts", modules, {"logic.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    harness.start("fire");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "code 1");
}

TEST_CASE("R10: code and blueprint handlers of a public dispatcher run in the order they were added")
{
    const nlohmann::json function = bpg(
        "f1", "function",
        nlohmann::json::array({bpn("e1", "function.entry"),
                               bpn("l1", "call.api", {{"member", "log.info"}}, {{"values", {"blue"}}}),
                               bpn("r1", "function.return")}),
        nlohmann::json::array({bpw("e1", "then", "l1", "exec"), bpw("l1", "then", "r1", "exec")}),
        {{"name", "say"},
         {"public", false},
         {"inputs", nlohmann::json::array()},
         {"outputs", nlohmann::json::array()},
         {"locals", nlohmann::json::array()}});
    nlohmann::json file = bpfile(nlohmann::json::array(
        {bpg("g1", "event",
             nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "delegate.create", {{"target", "function:f1"}}),
                                    bpn("n3", "dispatcher.bind", {{"dispatcher", "d1"}}),
                                    bpn("n4", "dispatcher.call", {{"dispatcher", "d1"}})}),
             nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "delegate", "n3", "event"),
                                    bpw("n3", "then", "n4", "exec")})),
         function}));
    file["dispatchers"] = nlohmann::json::array(
        {publicDispatcher("hit", {{{"id", "p1"}, {"name", "word"}, {"type", "text"}}})});
    file["graphs"][0]["nodes"][3]["values"] = {{"p1", "x"}};
    gs::script::ScriptFiles modules;
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", *bp_test::context("logic.gsbp"));

    Harness harness;
    harness.write("logic.ts", R"ts(import { hit } from "./logic.gsbp";

hit.on((word) => log.info("code", word));
)ts");
    harness.load("logic.ts", modules, {"logic.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "code x|blue");
}
