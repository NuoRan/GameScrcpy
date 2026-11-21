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
    return std::format("{:.4f} {:.4f}", at.x, at.y);
}

class PointServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point at, double) override { record("tap " + placeText(at)); }
    void swipe(std::uint64_t, Point, Point, double) override {}
    void key(std::string_view, bool) override {}
    std::vector<ControlInfo> controls() override { return {}; }
    bool pressControl(std::string_view, bool) override { return false; }
    bool enableControl(std::string_view, bool) override { return false; }
    std::vector<StateInfo> states() override { return {}; }
    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }
    bool setState(std::string_view, const VarValue&) override { return false; }
    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }
    void saveStore(std::string_view, std::string_view) override {}
    void toast(std::string_view text) override { record(std::string(text)); }
    std::optional<Point> cursor() override { return position; }

    std::optional<Point> position = Point{0.25, 0.75};

    [[nodiscard]] std::vector<std::string> events() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_events;
    }

private:
    void record(std::string text)
    {
        const std::scoped_lock lock(m_mutex);
        m_events.push_back(std::move(text));
    }

    mutable std::mutex m_mutex;
    std::vector<std::string> m_events;
};

class Harness
{
public:
    Harness()
        : m_sink([this](const Report& report) { m_reports.push_back(report); })
        , m_services(std::make_shared<PointServices>())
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

    [[nodiscard]] std::vector<std::string> events() const { return m_services->events(); }

    [[nodiscard]] PointServices& services() const { return *m_services; }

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
    std::shared_ptr<PointServices> m_services;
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

nlohmann::json bpfile(nlohmann::json nodes, nlohmann::json wires)
{
    nlohmann::json graph;
    graph["id"] = "g1";
    graph["kind"] = "event";
    graph["name"] = "Event";
    graph["nodes"] = std::move(nodes);
    graph["wires"] = std::move(wires);
    graph["comments"] = nlohmann::json::array();
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({graph})}};
}

std::string compiled(const nlohmann::json& file)
{
    const gs::bp::CompileResult result = gs::bp::compile(
        bp_test::parse(file.dump()), *bp_test::context(),
        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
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

nlohmann::json toastNode(std::string id)
{
    return bpn(std::move(id), "call.api", {{"member", "ui.toast"}});
}

int pointTapOverload()
{
    const gs::bp::ApiMember* member = bp_test::api()->find("touch.tap");
    REQUIRE(member != nullptr);
    int best = -1;
    for (std::size_t index = 0; index < member->overloads.size(); ++index) {
        const std::vector<gs::bp::TypeParam>& params = member->overloads[index];
        if (params.empty() || !gs::bp::isName(params.front().type, "PicturePoint")) {
            continue;
        }
        if (best < 0 || params.size() < member->overloads[static_cast<std::size_t>(best)].size()) {
            best = static_cast<int>(index);
        }
    }
    REQUIRE(best >= 0);
    return best;
}

}

TEST_CASE("R10: points add up, subtract, scale, lerp, offset and measure distance")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "input.cursor"}}),
                               bpn("n3", "point.make", nlohmann::json::object(), {{"x", 0.25}, {"y", 0.25}}),
                               bpn("n4", "point.add"),
                               bpn("n5", "call.api", {{"member", "touch.tap"}, {"overload", pointTapOverload()}},
                                   {{"durationMs", 50}}),
                               bpn("n6", "point.make", nlohmann::json::object(), {{"x", 0.75}, {"y", 0.75}}),
                               bpn("n7", "point.subtract"),
                               toastNode("n8"),
                               bpn("n9", "point.scale", nlohmann::json::object(), {{"factor", 2}}),
                               toastNode("n10"),
                               bpn("n11", "point.lerp", nlohmann::json::object(), {{"alpha", 0.5}}),
                               toastNode("n12"),
                               bpn("n13", "point.offset", nlohmann::json::object(), {{"dx", 0.125}, {"dy", -0.125}}),
                               toastNode("n14"),
                               bpn("n15", "point.distance"),
                               toastNode("n16")}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n2", "result", "n4", "a"),
                               bpw("n3", "point", "n4", "b"), bpw("n4", "point", "n5", "x"),
                               bpw("n5", "then", "n8", "exec"), bpw("n6", "point", "n7", "a"),
                               bpw("n3", "point", "n7", "b"), bpw("n7", "point", "n8", "message"),
                               bpw("n8", "then", "n10", "exec"), bpw("n3", "point", "n9", "point"),
                               bpw("n9", "point", "n10", "message"), bpw("n10", "then", "n12", "exec"),
                               bpw("n3", "point", "n11", "from"), bpw("n6", "point", "n11", "to"),
                               bpw("n11", "point", "n12", "message"), bpw("n12", "then", "n14", "exec"),
                               bpw("n3", "point", "n13", "point"), bpw("n13", "point", "n14", "message"),
                               bpw("n14", "then", "n16", "exec"), bpw("n3", "point", "n15", "from"),
                               bpw("n6", "point", "n15", "to"), bpw("n15", "distance", "n16", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() == 6);
    CHECK(events[0] == "tap 0.5000 1.0000");
    CHECK(events[1] == "0.5, 0.5");
    CHECK(events[2] == "0.5, 0.5");
    CHECK(events[3] == "0.5, 0.5");
    CHECK(events[4] == "0.375, 0.125");
    CHECK(std::stod(events[5]) == doctest::Approx(0.7071067811865476));
}

TEST_CASE("R10: a made region reaches a touch through its center and gives its numbers")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "region.make", nlohmann::json::object(),
                                   {{"x", 0.25}, {"y", 0.25}, {"width", 0.5}, {"height", 0.5}}),
                               bpn("n3", "region.center"),
                               bpn("n4", "call.api", {{"member", "touch.tap"}, {"overload", pointTapOverload()}},
                                   {{"durationMs", 50}}),
                               bpn("n5", "region.break"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9"),
                               bpn("n10", "region.size"),
                               toastNode("n11"),
                               toastNode("n12")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "region", "n3", "region"),
                               bpw("n3", "point", "n4", "x"), bpw("n4", "then", "n6", "exec"),
                               bpw("n2", "region", "n5", "region"), bpw("n5", "x", "n6", "message"),
                               bpw("n6", "then", "n7", "exec"), bpw("n5", "y", "n7", "message"),
                               bpw("n7", "then", "n8", "exec"), bpw("n5", "width", "n8", "message"),
                               bpw("n8", "then", "n9", "exec"), bpw("n5", "height", "n9", "message"),
                               bpw("n9", "then", "n11", "exec"), bpw("n2", "region", "n10", "region"),
                               bpw("n10", "width", "n11", "message"), bpw("n11", "then", "n12", "exec"),
                               bpw("n10", "height", "n12", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "tap 0.5000 0.5000|0.25|0.25|0.5|0.5|0.5|0.5");
}

TEST_CASE("R10: two corners in any order make a region")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "point.make", nlohmann::json::object(), {{"x", 0.75}, {"y", 0.625}}),
                               bpn("n3", "point.make", nlohmann::json::object(), {{"x", 0.25}, {"y", 0.125}}),
                               bpn("n4", "region.fromCorners"),
                               bpn("n5", "region.break"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n2", "point", "n4", "a"),
                               bpw("n3", "point", "n4", "b"), bpw("n4", "region", "n5", "region"),
                               bpw("n5", "x", "n6", "message"), bpw("n6", "then", "n7", "exec"),
                               bpw("n5", "y", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n5", "width", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n5", "height", "n9", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "0.25|0.125|0.5|0.5");
}

TEST_CASE("R10: expanding a region grows it by the same amount on every side")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "region.make", nlohmann::json::object(),
                                   {{"x", 0.25}, {"y", 0.25}, {"width", 0.25}, {"height", 0.25}}),
                               bpn("n3", "region.expand", nlohmann::json::object(), {{"by", 0.125}}),
                               bpn("n4", "region.break"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n2", "region", "n3", "region"),
                               bpw("n3", "region", "n4", "region"), bpw("n4", "x", "n6", "message"),
                               bpw("n6", "then", "n7", "exec"), bpw("n4", "y", "n7", "message"),
                               bpw("n7", "then", "n8", "exec"), bpw("n4", "width", "n8", "message"),
                               bpw("n8", "then", "n9", "exec"), bpw("n4", "height", "n9", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "0.125|0.125|0.5|0.5");
}

TEST_CASE("R10: intersecting regions gives the overlap and whether they overlap")
{
    const nlohmann::json overlap = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "region.make", nlohmann::json::object(),
                                   {{"x", 0}, {"y", 0}, {"width", 0.5}, {"height", 0.5}}),
                               bpn("n3", "region.make", nlohmann::json::object(),
                                   {{"x", 0.25}, {"y", 0.25}, {"width", 0.5}, {"height", 0.5}}),
                               bpn("n4", "region.intersect"),
                               bpn("n5", "region.break"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9"),
                               toastNode("n10")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n2", "region", "n4", "a"),
                               bpw("n3", "region", "n4", "b"), bpw("n4", "region", "n5", "region"),
                               bpw("n5", "x", "n6", "message"), bpw("n6", "then", "n7", "exec"),
                               bpw("n5", "y", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n5", "width", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n5", "height", "n9", "message"), bpw("n9", "then", "n10", "exec"),
                               bpw("n4", "overlaps", "n10", "message")}));
    Harness one;
    one.load(compiled(overlap));
    one.runTimers();
    CHECK_FALSE(one.failed());
    CHECK(joined(one.events()) == "0.25|0.25|0.25|0.25|true");

    const nlohmann::json apart = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "region.make", nlohmann::json::object(),
                                   {{"x", 0}, {"y", 0}, {"width", 0.125}, {"height", 0.125}}),
                               bpn("n3", "region.make", nlohmann::json::object(),
                                   {{"x", 0.5}, {"y", 0.5}, {"width", 0.25}, {"height", 0.25}}),
                               bpn("n4", "region.intersect"),
                               bpn("n5", "region.break"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n2", "region", "n4", "a"),
                               bpw("n3", "region", "n4", "b"), bpw("n4", "region", "n5", "region"),
                               bpw("n4", "overlaps", "n6", "message"), bpw("n6", "then", "n7", "exec"),
                               bpw("n5", "width", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n5", "x", "n8", "message")}));
    Harness two;
    two.load(compiled(apart));
    two.runTimers();
    CHECK_FALSE(two.failed());
    CHECK(joined(two.events()) == "false|0|0.5");
}

TEST_CASE("R10: a random point of a region stays inside it")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "region.make", nlohmann::json::object(),
                                   {{"x", 0.2}, {"y", 0.4}, {"width", 0.2}, {"height", 0.1}}),
                               bpn("n3", "region.randomPoint"),
                               toastNode("n4"),
                               bpn("n5", "region.contains"),
                               toastNode("n6")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "region", "n3", "region"),
                               bpw("n3", "point", "n4", "message"), bpw("n4", "then", "n6", "exec"),
                               bpw("n2", "region", "n5", "region"), bpw("n3", "point", "n5", "point"),
                               bpw("n5", "result", "n6", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() == 2);
    CHECK(events[1] == "true");
    const std::size_t comma = events[0].find(", ");
    REQUIRE(comma != std::string::npos);
    const double x = std::stod(events[0].substr(0, comma));
    const double y = std::stod(events[0].substr(comma + 2));
    CHECK(x >= 0.2);
    CHECK(x <= 0.4);
    CHECK(y >= 0.4);
    CHECK(y <= 0.5);
}

TEST_CASE("R10: an empty point counts as the middle of the picture and does not fail")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "input.cursor"}}),
                               bpn("n3", "point.make", nlohmann::json::object(), {{"x", 0.5}, {"y", 0.5}}),
                               bpn("n4", "point.add"),
                               bpn("n5", "call.api", {{"member", "touch.tap"}, {"overload", pointTapOverload()}},
                                   {{"durationMs", 50}})}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n2", "result", "n4", "a"),
                               bpw("n3", "point", "n4", "b"), bpw("n4", "point", "n5", "x")}));
    Harness harness;
    harness.services().position = std::nullopt;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "tap 1.0000 1.0000");
}
