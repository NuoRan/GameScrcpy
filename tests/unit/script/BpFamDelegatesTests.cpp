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

    void loadModules(const gs::script::ScriptFiles& modules, std::string_view entry, std::vector<std::string> parts = {})
    {
        gs::script::ScriptSource source;
        source.folder = m_folder.path();
        source.entry = std::string(entry);
        source.modules = std::move(parts);
        source.compiled = std::make_shared<const gs::script::ScriptFiles>(modules);
        m_engine.load(1, source);
    }

    void write(std::string_view name, std::string_view text) const { m_folder.write(name, text); }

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
                            {"name", "Graph"},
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

nlohmann::json toastNode(std::string id, std::string text)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}}, {{"message", std::move(text)}});
}

nlohmann::json toastNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}});
}

std::string compiled(const nlohmann::json& file, std::string module = "logic.gsbp",
                     std::shared_ptr<gs::bp::Context> context = nullptr)
{
    if (context == nullptr) {
        context = std::make_shared<gs::bp::Context>(*bp_test::context(module));
    }
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *context,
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

nlohmann::json dispatcherFile(nlohmann::json params)
{
    return nlohmann::json::array(
        {{{"id", "d1"}, {"name", "changed"}, {"params", std::move(params)}, {"public", false}}});
}

}

TEST_CASE("R10: a delegate value is a function with start, and a waiting function's value arrives as a Promise")
{
    Harness harness;
    harness.load(R"js(
const plain = globalThis.__bp.delegates.of((n) => globalThis.__bp.delegates.value({ done: n * 2 }, "done"));
log.info(typeof plain + "," + String(plain(4)) + "," + typeof plain.start);
const slow = globalThis.__bp.delegates.of(async (n) => globalThis.__bp.delegates.value({ done: n * 3 }, "done"));
const result = slow(2);
log.info(typeof result.then);
result.then((made) => log.info(String(made)));
const made = globalThis.__bp.delegates.of((n) => n + 1).start([41]);
log.info(String(made));
)js");
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "function,8,function|function|42|6");
}

TEST_CASE("R10: the delegate of a custom event is callable and still binds and unbinds on a dispatcher")
{
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "dispatcher.bind", {{"dispatcher", "d1"}}),
                               bpn("n3", "dispatcher.call", {{"dispatcher", "d1"}}, {{"p3", 7}}),
                               toastNode("n5", "after"),
                               bpn("n6", "dispatcher.unbind", {{"dispatcher", "d1"}}),
                               bpn("n7", "dispatcher.call", {{"dispatcher", "d1"}}, {{"p3", 9}}),
                               toastNode("n8", "end"),
                               bpn("n4", "event.custom",
                                   {{"name", "fired"}, {"public", false},
                                    {"params", {{{"id", "p6"}, {"name", "n"}, {"type", "int"}}}}}),
                               toastNode("n9")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n5", "exec"), bpw("n5", "then", "n6", "exec"),
                               bpw("n6", "then", "n7", "exec"), bpw("n7", "then", "n8", "exec"),
                               bpw("n4", "delegate", "n2", "event"), bpw("n4", "delegate", "n6", "event"),
                               bpw("n4", "then", "n9", "exec"), bpw("n4", "p6", "n9", "message")}))}));
    file["dispatchers"] = dispatcherFile(nlohmann::json::array({nlohmann::json{{"id", "p3"}, {"name", "n"},
                                                                              {"type", "int"}}}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "7|after|end");
}

TEST_CASE("R10: a delegate of a function waits for the function before the dispatcher goes on")
{
    nlohmann::json function = bpg("f1", "function",
                                  nlohmann::json::array({bpn("e1", "function.entry"),
                                                         toastNode("l0"),
                                                         bpn("w1", "flow.waitUntil", nlohmann::json::object(),
                                                             {{"condition", true}}),
                                                         toastNode("l1", "late"),
                                                         bpn("r1", "function.return",
                                                             nlohmann::json::object(), {{"p2", true}})}),
                                  nlohmann::json::array({bpw("e1", "then", "l0", "exec"),
                                                         bpw("l0", "then", "w1", "exec"),
                                                         bpw("w1", "then", "l1", "exec"),
                                                         bpw("l1", "then", "r1", "exec"),
                                                         bpw("e1", "p1", "l0", "message")}),
                                  {{"name", "slow"},
                                   {"inputs", {{{"id", "p1"}, {"name", "n"}, {"type", "int"}}}},
                                   {"outputs", {{{"id", "p2"}, {"name", "done"}, {"type", "bool"}}}},
                                   {"locals", nlohmann::json::array()}});
    nlohmann::json file = bpfile(nlohmann::json::array(
        {eventGraph(nlohmann::json::array({bpn("n1", "event.load"),
                                           bpn("n2", "delegate.create", {{"target", "function:f1"}}),
                                           bpn("n3", "dispatcher.bind", {{"dispatcher", "d1"}}),
                                           bpn("n4", "dispatcher.call", {{"dispatcher", "d1"}}, {{"p3", 5}}),
                                           toastNode("n5", "after")}),
                    nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                                           bpw("n4", "then", "n5", "exec"),
                                           bpw("n2", "delegate", "n3", "event")})),
         function}));
    file["dispatchers"] = dispatcherFile(nlohmann::json::array({nlohmann::json{{"id", "p3"}, {"name", "n"},
                                                                              {"type", "int"}}}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "5|late|after");
}

TEST_CASE("R10: a delegate of a library function imports the library and runs it with the arguments")
{
    nlohmann::json function = bpg("lf", "function",
                                  nlohmann::json::array({bpn("e1", "function.entry"),
                                                         bpn("l1", "call.api", {{"member", "ui.toast"}}),
                                                         bpn("r1", "function.return",
                                                             nlohmann::json::object(), {{"p2", true}})}),
                                  nlohmann::json::array({bpw("e1", "then", "l1", "exec"),
                                                         bpw("l1", "then", "r1", "exec"),
                                                         bpw("e1", "p1", "l1", "message")}),
                                  {{"name", "shout"},
                                   {"public", true},
                                   {"inputs", {{{"id", "p1"}, {"name", "word"}, {"type", "text"}}}},
                                   {"outputs", {{{"id", "p2"}, {"name", "done"}, {"type", "bool"}}}},
                                   {"locals", nlohmann::json::array()}});
    nlohmann::json library = bpfile(nlohmann::json::array({function}));
    library["kind"] = "library";
    nlohmann::json file = bpfile(nlohmann::json::array({eventGraph(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "delegate.create", {{"target", "library:library.gsbp:shout"}}),
                               bpn("n3", "dispatcher.bind", {{"dispatcher", "d1"}}),
                               bpn("n4", "dispatcher.call", {{"dispatcher", "d1"}}, {{"p3", "hi"}}),
                               toastNode("n5", "after")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                               bpw("n4", "then", "n5", "exec"),
                               bpw("n2", "delegate", "n3", "event")}))}));
    file["dispatchers"] = dispatcherFile(nlohmann::json::array({nlohmann::json{{"id", "p3"}, {"name", "word"},
                                                                              {"type", "text"}}}));
    auto context = std::make_shared<gs::bp::Context>(*bp_test::context("logic.gsbp"));
    gs::bp::External external;
    external.file = "library.gsbp";
    external.name = "shout";
    external.kind = gs::bp::ExternalKind::Function;
    external.signature.inputs = {gs::bp::Param{.id = "p1", .name = "word", .type = "text"}};
    external.signature.outputs = {gs::bp::Param{.id = "p2", .name = "done", .type = "bool"}};
    context->external.push_back(std::move(external));

    gs::script::ScriptFiles modules;
    modules["library.gsbp"] = compiled(library, "library.gsbp");
    modules["logic.gsbp"] = compiled(file, "logic.gsbp", context);
    Harness harness;
    harness.write("library.gsbp", modules["library.gsbp"]);
    harness.loadModules(modules, "logic.gsbp", {"library.gsbp"});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "hi|after");
}

