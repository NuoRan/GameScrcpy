#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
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

class TimeServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point, double) override {}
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
    void toast(std::string_view text) override
    {
        const std::scoped_lock lock(m_mutex);
        m_events.emplace_back(text);
    }

    [[nodiscard]] std::vector<std::string> events() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_events;
    }

private:
    mutable std::mutex m_mutex;
    std::vector<std::string> m_events;
};

constexpr std::int64_t kFakeWallMs = 1749988800000;

class Harness
{
public:
    Harness()
        : m_sink([this](const Report& report) { m_reports.push_back(report); })
        , m_services(std::make_shared<TimeServices>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{
                       .services = m_services, .clock = &m_clock, .wallEpochMs = kFakeWallMs})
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
    std::shared_ptr<TimeServices> m_services;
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

}

TEST_CASE("R10: a made date keeps every part and formats as local time")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025},
                                    {"month", 3},
                                    {"day", 5},
                                    {"hour", 14},
                                    {"minute", 30},
                                    {"second", 15},
                                    {"millisecond", 250}}),
                               bpn("n3", "time.break"),
                               toastNode("n4"),
                               toastNode("n5"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9"),
                               toastNode("n10"),
                               toastNode("n11"),
                               toastNode("n12"),
                               bpn("n13", "time.format"),
                               toastNode("n14")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n3", "year", "n4", "message"), bpw("n4", "then", "n5", "exec"),
                               bpw("n3", "month", "n5", "message"), bpw("n5", "then", "n6", "exec"),
                               bpw("n3", "day", "n6", "message"), bpw("n6", "then", "n7", "exec"),
                               bpw("n3", "hour", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n3", "minute", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n3", "second", "n9", "message"), bpw("n9", "then", "n10", "exec"),
                               bpw("n3", "millisecond", "n10", "message"), bpw("n10", "then", "n11", "exec"),
                               bpw("n3", "dayOfWeek", "n11", "message"), bpw("n11", "then", "n12", "exec"),
                               bpw("n3", "dayOfYear", "n12", "message"), bpw("n12", "then", "n14", "exec"),
                               bpw("n2", "time", "n13", "time"), bpw("n13", "result", "n14", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "2025|3|5|14|30|15|250|3|64|2025-03-05 14:30:15");
}

TEST_CASE("R10: a format pattern keeps the characters it does not use")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025},
                                    {"month", 3},
                                    {"day", 5},
                                    {"hour", 4},
                                    {"minute", 6},
                                    {"second", 7},
                                    {"millisecond", 8}}),
                               bpn("n3", "time.format", nlohmann::json::object(),
                                   {{"format", "HH:mm:ss.SSS (d/M/yyyy) H M d"}}),
                               toastNode("n4"),
                               bpn("n5", "time.format", nlohmann::json::object(), {{"format", ""}}),
                               toastNode("n6")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n3", "result", "n4", "message"), bpw("n4", "then", "n6", "exec"),
                               bpw("n2", "time", "n5", "time"), bpw("n5", "result", "n6", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "04:06:07.008 (5/3/2025) 4 3 5|2025-03-05 04:06:07");
}

TEST_CASE("R10: adding time moves it by the unit in the details")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 8}}),
                               bpn("n3", "time.add", {{"unit", "s"}}, {{"amount", 90}}),
                               bpn("n4", "time.break"),
                               bpn("n5", "time.add", {{"unit", "min"}}, {{"amount", 2}}),
                               bpn("n6", "time.break"),
                               bpn("n7", "time.add", {{"unit", "h"}}, {{"amount", 3}}),
                               bpn("n8", "time.break"),
                               bpn("n9", "time.add", {{"unit", "d"}}, {{"amount", 2}}),
                               bpn("n10", "time.break"),
                               bpn("n11", "time.add", {{"unit", "ms"}}, {{"amount", 500}}),
                               bpn("n12", "time.break"),
                               toastNode("n13"),
                               toastNode("n14"),
                               toastNode("n15"),
                               toastNode("n16"),
                               toastNode("n17"),
                               toastNode("n18"),
                               toastNode("n19")}),
        nlohmann::json::array({bpw("n1", "then", "n13", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n3", "time", "n4", "time"), bpw("n4", "hour", "n13", "message"),
                               bpw("n13", "then", "n14", "exec"), bpw("n4", "minute", "n14", "message"),
                               bpw("n14", "then", "n15", "exec"), bpw("n4", "second", "n15", "message"),
                               bpw("n15", "then", "n16", "exec"), bpw("n2", "time", "n5", "time"),
                               bpw("n5", "time", "n6", "time"), bpw("n6", "minute", "n16", "message"),
                               bpw("n16", "then", "n17", "exec"), bpw("n2", "time", "n7", "time"),
                               bpw("n7", "time", "n8", "time"), bpw("n8", "hour", "n17", "message"),
                               bpw("n17", "then", "n18", "exec"), bpw("n2", "time", "n9", "time"),
                               bpw("n9", "time", "n10", "time"), bpw("n10", "day", "n18", "message"),
                               bpw("n18", "then", "n19", "exec"), bpw("n2", "time", "n11", "time"),
                               bpw("n11", "time", "n12", "time"), bpw("n12", "millisecond", "n19", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "8|1|30|2|11|12|500");
}

TEST_CASE("R10: the time between two dates comes out in the unit of the details")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 8}}),
                               bpn("n3", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 9}, {"minute", 30}}),
                               bpn("n4", "time.between", {{"unit", "min"}}),
                               bpn("n5", "time.between", {{"unit", "h"}}),
                               bpn("n6", "time.between", {{"unit", "s"}}),
                               bpn("n7", "time.between", {{"unit", "d"}}),
                               toastNode("n8"),
                               toastNode("n9"),
                               toastNode("n10"),
                               toastNode("n11")}),
        nlohmann::json::array({bpw("n1", "then", "n8", "exec"), bpw("n2", "time", "n4", "from"),
                               bpw("n3", "time", "n4", "to"), bpw("n4", "result", "n8", "message"),
                               bpw("n8", "then", "n9", "exec"), bpw("n2", "time", "n5", "from"),
                               bpw("n3", "time", "n5", "to"), bpw("n5", "result", "n9", "message"),
                               bpw("n9", "then", "n10", "exec"), bpw("n2", "time", "n6", "from"),
                               bpw("n3", "time", "n6", "to"), bpw("n6", "result", "n10", "message"),
                               bpw("n10", "then", "n11", "exec"), bpw("n2", "time", "n7", "from"),
                               bpw("n3", "time", "n7", "to"), bpw("n7", "result", "n11", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "90|1.5|5400|0.0625");
}

TEST_CASE("R10: the start of the day is midnight and today at is the local clock")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.todayAt", nlohmann::json::object(), {{"hour", 9}, {"minute", 30}}),
                               bpn("n3", "time.break"),
                               bpn("n4", "time.startOfDay"),
                               bpn("n5", "time.break"),
                               bpn("n6", "time.between", {{"unit", "h"}}),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9"),
                               toastNode("n10"),
                               toastNode("n11"),
                               toastNode("n12")}),
        nlohmann::json::array({bpw("n1", "then", "n7", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n3", "hour", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n3", "minute", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n3", "second", "n9", "message"), bpw("n2", "time", "n4", "time"),
                               bpw("n4", "time", "n5", "time"), bpw("n5", "hour", "n10", "message"),
                               bpw("n9", "then", "n10", "exec"), bpw("n10", "then", "n11", "exec"),
                               bpw("n5", "day", "n11", "message"), bpw("n2", "time", "n6", "to"),
                               bpw("n4", "time", "n6", "from"), bpw("n11", "then", "n12", "exec"),
                               bpw("n6", "result", "n12", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() == 6);
    CHECK(events[0] == "9");
    CHECK(events[1] == "30");
    CHECK(events[2] == "0");
    CHECK(events[3] == "0");
    CHECK(events[5] == "9.5");
}

TEST_CASE("R10: the start of the day keeps the local date")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.todayAt", nlohmann::json::object(), {{"hour", 23}, {"minute", 59}}),
                               bpn("n3", "time.break"),
                               bpn("n4", "time.startOfDay"),
                               bpn("n5", "time.break"),
                               toastNode("n6"),
                               toastNode("n7"),
                               toastNode("n8")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n2", "time", "n4", "time"), bpw("n4", "time", "n5", "time"),
                               bpw("n3", "day", "n6", "message"), bpw("n6", "then", "n7", "exec"),
                               bpw("n5", "day", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n5", "hour", "n8", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() == 3);
    CHECK(events[0] == events[1]);
    CHECK(events[2] == "0");
}

TEST_CASE("R10: a time of day is inside or outside a range and crosses midnight")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 23}}),
                               bpn("n3", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 5}}),
                               bpn("n4", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 12}}),
                               bpn("n5", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "09:00"}, {"to", "17:00"}}),
                               bpn("n6", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "22:00"}, {"to", "06:00"}}),
                               bpn("n7", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "22:00"}, {"to", "06:00"}}),
                               toastNode("n8"),
                               toastNode("n9"),
                               toastNode("n10")}),
        nlohmann::json::array({bpw("n1", "then", "n8", "exec"), bpw("n4", "time", "n5", "time"),
                               bpw("n5", "result", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n2", "time", "n6", "time"), bpw("n6", "result", "n9", "message"),
                               bpw("n9", "then", "n10", "exec"), bpw("n3", "time", "n7", "time"),
                               bpw("n7", "result", "n10", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "true|true|true");
}

TEST_CASE("R10: a time outside the range and an unreadable clock give false")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 20}}),
                               bpn("n3", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "09:00"}, {"to", "17:00"}}),
                               bpn("n4", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "25:00"}, {"to", "17:00"}}),
                               bpn("n5", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "10:00"}, {"to", "10:00"}}),
                               bpn("n6", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 10}, {"minute", 30}}),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9")}),
        nlohmann::json::array({bpw("n1", "then", "n7", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n3", "result", "n7", "message"), bpw("n7", "then", "n8", "exec"),
                               bpw("n2", "time", "n4", "time"), bpw("n4", "result", "n8", "message"),
                               bpw("n8", "then", "n9", "exec"), bpw("n6", "time", "n5", "time"),
                               bpw("n5", "result", "n9", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "false|false|false");
}

TEST_CASE("R10: a time of day range that starts at the same minute takes only that minute")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 10}}),
                               bpn("n3", "time.make", nlohmann::json::object(),
                                   {{"year", 2025}, {"month", 6}, {"day", 10}, {"hour", 10}, {"minute", 1}}),
                               bpn("n4", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "10:00"}, {"to", "10:00"}}),
                               bpn("n5", "time.isTimeOfDayBetween", nlohmann::json::object(),
                                   {{"from", "10:00"}, {"to", "10:00"}}),
                               toastNode("n6"),
                               toastNode("n7")}),
        nlohmann::json::array({bpw("n1", "then", "n6", "exec"), bpw("n2", "time", "n4", "time"),
                               bpw("n4", "result", "n6", "message"), bpw("n6", "then", "n7", "exec"),
                               bpw("n3", "time", "n5", "time"), bpw("n5", "result", "n7", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "true|false");
}

TEST_CASE("R10: now is the wall clock of the engine")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.now"),
                               bpn("n3", "time.break"),
                               bpn("n4", "time.todayAt", nlohmann::json::object(), {{"hour", 0}, {"minute", 0}}),
                               bpn("n5", "time.break"),
                               bpn("n6", "time.format", nlohmann::json::object(), {{"format", "ss.SSS"}}),
                               toastNode("n7"),
                               toastNode("n8"),
                               toastNode("n9")}),
        nlohmann::json::array({bpw("n1", "then", "n7", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n2", "time", "n6", "time"), bpw("n3", "day", "n7", "message"),
                               bpw("n7", "then", "n8", "exec"), bpw("n4", "time", "n5", "time"),
                               bpw("n5", "day", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n6", "result", "n9", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> events = harness.events();
    REQUIRE(events.size() == 3);
    CHECK(events[0] == events[1]);
    CHECK(events[2] == "00.000");
}

TEST_CASE("R10: an empty time counts as zero milliseconds and does not fail")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "time.add", {{"unit", "s"}}, {{"amount", 1.5}}),
                               bpn("n3", "time.break"),
                               toastNode("n4"),
                               toastNode("n5"),
                               bpn("n6", "time.startOfDay"),
                               bpn("n7", "time.break"),
                               toastNode("n8")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "time", "n3", "time"),
                               bpw("n3", "second", "n4", "message"), bpw("n4", "then", "n5", "exec"),
                               bpw("n3", "millisecond", "n5", "message"), bpw("n5", "then", "n8", "exec"),
                               bpw("n6", "time", "n7", "time"), bpw("n7", "hour", "n8", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.events()) == "1|500|0");
}
