#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/script/LogicHost.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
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

class TimelineServices final : public ScriptServices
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

std::string joinLines(const std::vector<std::string>& lines)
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
        , m_services(std::make_shared<TimelineServices>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{.services = m_services, .clock = &m_clock})
    {
    }

    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;

    void load(const std::map<std::string, std::string>& files, std::string_view entry = "logic.js",
              std::shared_ptr<const gs::script::ScriptFiles> compiled = {})
    {
        for (const auto& [name, text] : files) {
            m_folder.write(name, text);
        }
        gs::script::ScriptSource source = m_folder.source(std::string(entry));
        if (compiled != nullptr) {
            source.compiled = std::move(compiled);
        }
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
    gs::script::ScriptHost::Sink m_sink;
    std::shared_ptr<TimelineServices> m_services;
    gs::script::test::ScriptFolder m_folder;
    gs::script::detail::Engine m_engine;
};

nlohmann::json node(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                    nlohmann::json values = nlohmann::json::object())
{
    return {{"id", std::move(id)},   {"type", std::move(type)}, {"x", 0},   {"y", 0},
            {"data", std::move(data)}, {"values", std::move(values)}, {"comment", ""}};
}

nlohmann::json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json key(double at, nlohmann::json value)
{
    nlohmann::json made = {{"t", at}, {"interp", "linear"}};
    if (!value.is_null()) {
        made["v"] = std::move(value);
    }
    return made;
}

nlohmann::json track(std::string id, std::string name, std::string kind, nlohmann::json keys)
{
    return {{"id", std::move(id)}, {"name", std::move(name)}, {"kind", std::move(kind)}, {"keys", std::move(keys)}};
}

nlohmann::json timeline(std::string id, double length, bool loop, bool autoPlay, nlohmann::json tracks)
{
    return node(id, "flow.timeline", {{"name", "T"},
                                      {"length", length},
                                      {"loop", loop},
                                      {"autoPlay", autoPlay},
                                      {"tracks", std::move(tracks)}});
}

nlohmann::json logNode(std::string id, std::string text)
{
    return node(id, "call.api", {{"member", "log.info"}}, {{"values", {std::move(text)}}});
}

nlohmann::json toastNode(std::string id, std::string text)
{
    return node(id, "call.api", {{"member", "ui.toast"}}, {{"message", std::move(text)}});
}

nlohmann::json setNode(std::string id, std::string variable)
{
    return node(id, "var.set", {{"variable", std::move(variable)}});
}

nlohmann::json getNode(std::string id, std::string variable)
{
    return node(id, "var.get", {{"variable", std::move(variable)}});
}

nlohmann::json fileJson(nlohmann::json graphs, std::string kind = "profile", nlohmann::json variables = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", std::move(kind)},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

nlohmann::json eventGraph(nlohmann::json nodes, nlohmann::json wires)
{
    return {{"id", "g1"}, {"kind", "event"}, {"name", "Graph"}, {"nodes", std::move(nodes)},
            {"wires", std::move(wires)}, {"comments", nlohmann::json::array()}};
}

std::string compiled(const nlohmann::json& file, std::string_view module = "logic.gsbp",
                     std::string_view fileName = "logic.gsbp")
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(std::string(fileName)),
                        gs::bp::CompileOptions{.module = std::string(module), .debug = false});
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

std::vector<double> numbersOf(const std::string& text)
{
    std::vector<double> values;
    std::size_t at = 0;
    while (at < text.size()) {
        while (at < text.size() && (text[at] == ' ' || text[at] == '|')) {
            ++at;
        }
        const std::size_t start = at;
        while (at < text.size() && text[at] != '|') {
            ++at;
        }
        if (at > start) {
            values.push_back(std::strtod(text.substr(start, at - start).c_str(), nullptr));
        }
    }
    return values;
}

}

TEST_CASE("R10: a timeline plays forward, follows its linear keys and finishes once")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "at"}, {"type", "float"}, {"default", 0}}});
    nlohmann::json tracks = nlohmann::json::array();
    tracks.push_back(track("k1", "value", "float", nlohmann::json::array({key(0, 0), key(1, 1)})));
    tracks.push_back(track("k2", "boom", "event", nlohmann::json::array({key(0.25, nullptr)})));
    const nlohmann::json file = fileJson(
        nlohmann::json::array({eventGraph(
            nlohmann::json::array({node("n1", "event.load"),
                                   timeline("n2", 1, false, false, tracks),
                                   setNode("n3", "v1"),
                                   node("n4", "flow.branch"),
                                   node("n5", "math.expression", {{"expression", "v >= 0.56"}}),
                                   getNode("n6", "v1"),
                                   node("n7", "flow.doOnce"),
                                   toastNode("n8", "mid"),
                                   logNode("n9", "event"),
                                   logNode("n10", "finished")}),
            nlohmann::json::array({wire("n1", "then", "n2", "playFromStart"),
                                   wire("n2", "update", "n3", "exec"),
                                   wire("n2", "track.k1", "n3", "value"),
                                   wire("n3", "then", "n4", "exec"),
                                   wire("n4", "true", "n7", "exec"),
                                   wire("n7", "then", "n8", "exec"),
                                   wire("n5", "result", "n4", "condition"),
                                   wire("n6", "value", "n5", "v"),
                                   wire("n2", "track.k2", "n9", "exec"),
                                   wire("n2", "finished", "n10", "exec")}))}),
        "profile", variables);
    Harness harness;
    harness.load({{"logic.js", compiled(file)}});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joinLines(harness.logs()) == "event|finished");
    CHECK(joinLines(harness.toasts()) == "mid");
}

TEST_CASE("R10: a timeline plays backward from the end and reports its direction")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "at"}, {"type", "float"}, {"default", 0}}});
    nlohmann::json tracks = nlohmann::json::array();
    tracks.push_back(track("k1", "value", "float", nlohmann::json::array({key(0, 0), key(1, 1)})));
    const nlohmann::json file = fileJson(
        nlohmann::json::array({eventGraph(
            nlohmann::json::array({node("n1", "event.load"),
                                   timeline("n2", 1, false, false, tracks),
                                   setNode("n3", "v1"),
                                   node("n4", "flow.switch", {{"on", "text"}, {"cases", {"backward"}}}),
                                   node("n5", "flow.doOnce"),
                                   toastNode("n6", "backward"),
                                   node("n7", "flow.branch"),
                                   node("n8", "math.expression", {{"expression", "v <= 0.2"}}),
                                   getNode("n9", "v1"),
                                   node("n10", "flow.doOnce"),
                                   toastNode("n11", "low"),
                                   logNode("n12", "finished"),
                                   node("n13", "flow.sequence", {{"count", 2}})}),
            nlohmann::json::array({wire("n1", "then", "n2", "reverseFromEnd"),
                                   wire("n2", "update", "n3", "exec"),
                                   wire("n2", "track.k1", "n3", "value"),
                                   wire("n3", "then", "n13", "exec"),
                                   wire("n13", "o0", "n4", "exec"),
                                   wire("n13", "o1", "n7", "exec"),
                                   wire("n4", "c0", "n5", "exec"),
                                   wire("n5", "then", "n6", "exec"),
                                   wire("n7", "true", "n10", "exec"),
                                   wire("n10", "then", "n11", "exec"),
                                   wire("n8", "result", "n7", "condition"),
                                   wire("n9", "value", "n8", "v"),
                                   wire("n2", "direction", "n4", "value"),
                                   wire("n2", "finished", "n12", "exec")}))}),
        "profile", variables);
    Harness harness;
    harness.load({{"logic.js", compiled(file)}});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joinLines(harness.logs()) == "finished");
    CHECK(joinLines(harness.toasts()) == "backward|low");
}

TEST_CASE("R10: a looping timeline wraps, fires its event at the start of each pass and never finishes")
{
    nlohmann::json tracks = nlohmann::json::array();
    tracks.push_back(track("k1", "pass", "event", nlohmann::json::array({key(0, nullptr)})));
    const nlohmann::json file = fileJson(nlohmann::json::array({eventGraph(
        nlohmann::json::array({node("n1", "event.load"),
                               timeline("n2", 0.25, true, false, tracks),
                               logNode("n3", "pass"),
                               node("n4", "flow.doN", nlohmann::json::object(), {{"n", 3}}),
                               node("n5", "flow.branch"),
                               node("n6", "math.expression", {{"expression", "c >= 3"}}),
                               logNode("n7", "finished")}),
        nlohmann::json::array({wire("n1", "then", "n2", "playFromStart"),
                               wire("n2", "track.k1", "n3", "exec"),
                               wire("n3", "then", "n4", "exec"),
                               wire("n4", "then", "n5", "exec"),
                               wire("n5", "true", "n2", "stop"),
                               wire("n6", "result", "n5", "condition"),
                               wire("n4", "counter", "n6", "c"),
                               wire("n2", "finished", "n7", "exec")}))}));
    Harness harness;
    harness.load({{"logic.js", compiled(file)}});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joinLines(harness.logs()) == "pass|pass|pass");
}

TEST_CASE("R10: stop pauses, play goes on from the current time and set new time fires no event keys")
{
    nlohmann::json tracks = nlohmann::json::array();
    tracks.push_back(track("k1", "boom", "event", nlohmann::json::array({key(0.4, nullptr)})));
    nlohmann::json clock = timeline("n3", 1, false, false, tracks);
    clock["values"] = nlohmann::json{{"newTime", 0.6}};
    const nlohmann::json file = fileJson(nlohmann::json::array({eventGraph(
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "flow.sequence", {{"count", 2}}),
                               clock,
                               node("n4", "flow.delay", nlohmann::json::object(), {{"duration", 200}}),
                               node("n5", "flow.sequence", {{"count", 2}}),
                               node("n6", "flow.delay", nlohmann::json::object(), {{"duration", 100}}),
                               node("n7", "flow.sequence", {{"count", 2}}),
                               logNode("n8", "event"),
                               logNode("n9", "finished")}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"),
                               wire("n2", "o0", "n3", "playFromStart"),
                               wire("n2", "o1", "n4", "exec"),
                               wire("n4", "then", "n5", "exec"),
                               wire("n5", "o0", "n3", "stop"),
                               wire("n5", "o1", "n6", "exec"),
                               wire("n6", "then", "n7", "exec"),
                               wire("n7", "o0", "n3", "setNewTime"),
                               wire("n7", "o1", "n3", "play"),
                               wire("n3", "track.k1", "n8", "exec"),
                               wire("n3", "finished", "n9", "exec")}))}));
    Harness harness;
    harness.load({{"logic.js", compiled(file)}});
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joinLines(harness.logs()) == "finished");
}

TEST_CASE("R10: two placements of one component blueprint keep separate timelines")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "at"}, {"type", "float"}, {"default", 0}}});
    nlohmann::json tracks = nlohmann::json::array();
    tracks.push_back(track("k1", "value", "float", nlohmann::json::array({key(0, 0), key(1, 1)})));
    nlohmann::json component = fileJson(
        nlohmann::json::array({eventGraph(
            nlohmann::json::array({node("n1", "event.ready"),
                                   timeline("n2", 1, false, false, tracks),
                                   setNode("n3", "v1")}),
            nlohmann::json::array({wire("n1", "then", "n2", "playFromStart"),
                                   wire("n2", "update", "n3", "exec"),
                                   wire("n2", "track.k1", "n3", "value")}))}),
        "component", variables);
    component["component"] = nlohmann::json{{"name", "Replay"}, {"description", ""}, {"icon", "hold"},
                                             {"category", ""}, {"base", ""}};
    const std::string module = compiled(component, "component.gsbp", "component.gsbp");
    const std::string entry = R"js(
import Kind from "./component.gsbp";
const run = async () => {
    const first = new Kind({ id: "a" }, {});
    await sleep(400);
    const second = new Kind({ id: "b" }, {});
    await sleep(300);
    log.info(first.__bpvv1.toFixed(2) + "|" + second.__bpvv1.toFixed(2));
};
run();
)js";
    Harness harness;
    auto built = std::make_shared<gs::script::ScriptFiles>();
    (*built)["component.gsbp"] = module;
    harness.load({{"logic.js", entry}}, "logic.js", built);
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> lines = harness.logs();
    REQUIRE(lines.size() == 1);
    const std::vector<double> values = numbersOf(lines.front());
    REQUIRE(values.size() == 2);
    CHECK(values[0] == doctest::Approx(0.70).epsilon(0.15));
    CHECK(values[1] == doctest::Approx(0.30).epsilon(0.15));
}
