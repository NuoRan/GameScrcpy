#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/base/Clock.h>
#include <gs/bp/Compile.h>
#include <gs/script/Services.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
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
using gs::script::Drawing;
using gs::script::Report;
using gs::script::ReportKind;
using gs::script::ScriptServices;
using gs::script::StateInfo;
using gs::script::VarValue;

struct DrawnText {
    std::string text;
    double x = 0;
    double y = 0;
    Microseconds at{0};
    Microseconds erasedAt{-1};
};

class FakeServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, gs::script::Point, double) override {}
    void swipe(std::uint64_t, gs::script::Point, gs::script::Point, double) override {}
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

    void draw(std::uint64_t id, const Drawing& drawing) override
    {
        m_drawn.push_back(DrawnText{.text = drawing.text, .x = drawing.at.x, .y = drawing.at.y,
                                    .at = clock == nullptr ? Microseconds{0} : clock->now()});
        m_ids.push_back(id);
    }

    void erase(std::uint64_t id) override
    {
        for (std::size_t index = 0; index < m_ids.size(); ++index) {
            if (m_ids[index] == id) {
                m_drawn[index].erasedAt = clock == nullptr ? Microseconds{0} : clock->now();
                return;
            }
        }
    }

    [[nodiscard]] const std::vector<std::string>& toasts() const noexcept { return m_toasts; }
    [[nodiscard]] const std::vector<DrawnText>& drawn() const noexcept { return m_drawn; }
    const gs::Clock* clock = nullptr;

private:
    std::vector<std::string> m_toasts;
    std::vector<DrawnText> m_drawn;
    std::vector<std::uint64_t> m_ids;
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
    {
        m_services->clock = &m_clock;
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
    [[nodiscard]] const std::vector<DrawnText>& drawn() const { return m_services->drawn(); }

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
    std::shared_ptr<FakeServices> m_services = std::make_shared<FakeServices>();
    gs::script::test::ScriptFolder m_folder;
    gs::script::detail::Engine m_engine{m_sink, gs::script::Limits{}, m_stop, m_ids,
                                        gs::script::detail::EngineOptions{.services = m_services,
                                                                          .clock = &m_clock}};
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

nlohmann::json toastNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}});
}

nlohmann::json bpfile(nlohmann::json nodes, nlohmann::json wires)
{
    nlohmann::json graphs = nlohmann::json::array();
    graphs.push_back({{"id", "g1"},
                      {"kind", "event"},
                      {"name", "Events"},
                      {"nodes", std::move(nodes)},
                      {"wires", std::move(wires)},
                      {"comments", nlohmann::json::array()}});
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", std::move(graphs)}};
}

std::string compiled(const nlohmann::json& file)
{
    const gs::bp::CompileResult result = gs::bp::compile(
        bp_test::parse(file.dump()), *bp_test::context("logic.gsbp"),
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

}

TEST_CASE("R10: Append joins text and Left, Right and Mid take the parts that are there")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "text.append", {{"count", 2}}, {{"s0", "总"}, {"s1", "分"}}),
                               toastNode("n3"),
                               bpn("n4", "text.left", nlohmann::json::object(), {{"text", "一二三四五"}, {"count", 2}}),
                               toastNode("n5"),
                               bpn("n6", "text.mid", nlohmann::json::object(),
                                   {{"text", "一二三四五"}, {"start", 1}, {"count", 2}}),
                               toastNode("n7"),
                               bpn("n8", "text.mid", nlohmann::json::object(),
                                   {{"text", "abc"}, {"start", 9}, {"count", 2}}),
                               toastNode("n9"),
                               bpn("n10", "text.right", nlohmann::json::object(),
                                   {{"text", "一二三四五"}, {"count", 2}}),
                               toastNode("n11")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "result", "n5", "message"),
                               bpw("n5", "then", "n7", "exec"), bpw("n6", "result", "n7", "message"),
                               bpw("n7", "then", "n9", "exec"), bpw("n8", "result", "n9", "message"),
                               bpw("n9", "then", "n11", "exec"), bpw("n10", "result", "n11", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "总分|一二|二三||四五");
}

TEST_CASE("R10: To Int and To Float give 0 and say when the text is not a number")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "text.toInt", nlohmann::json::object(), {{"text", "12abc"}}),
                               toastNode("n3"),
                               toastNode("n4"),
                               bpn("n5", "text.toInt", nlohmann::json::object(), {{"text", "-3.7"}}),
                               toastNode("n6"),
                               toastNode("n7"),
                               bpn("n8", "text.toFloat", nlohmann::json::object(), {{"text", " 1.5 "}}),
                               toastNode("n9"),
                               bpn("n10", "text.toFloat", nlohmann::json::object(), {{"text", ""}}),
                               toastNode("n11")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message"),
                               bpw("n3", "then", "n4", "exec"), bpw("n2", "valid", "n4", "message"),
                               bpw("n4", "then", "n6", "exec"), bpw("n5", "result", "n6", "message"),
                               bpw("n6", "then", "n7", "exec"), bpw("n5", "valid", "n7", "message"),
                               bpw("n7", "then", "n9", "exec"), bpw("n8", "result", "n9", "message"),
                               bpw("n9", "then", "n11", "exec"), bpw("n10", "result", "n11", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "0|false|-3|true|1.5|0");
}

TEST_CASE("R10: Digits Only keeps the number of a line, Pad Left fills it up and Repeat copies it")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "text.digits", nlohmann::json::object(), {{"text", "得分: -12.30 分"}}),
                               toastNode("n3"),
                               bpn("n4", "text.padLeft", nlohmann::json::object(),
                                   {{"text", "7"}, {"width", 3}, {"fill", "0"}}),
                               toastNode("n5"),
                               bpn("n6", "text.padLeft", nlohmann::json::object(),
                                   {{"text", "12345"}, {"width", 3}, {"fill", "0"}}),
                               toastNode("n7"),
                               bpn("n8", "text.repeat", nlohmann::json::object(), {{"text", "ab"}, {"times", 3}}),
                               toastNode("n9"),
                               bpn("n10", "text.repeat", nlohmann::json::object(), {{"text", "ab"}}),
                               toastNode("n11")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "result", "n5", "message"),
                               bpw("n5", "then", "n7", "exec"), bpw("n6", "result", "n7", "message"),
                               bpw("n7", "then", "n9", "exec"), bpw("n8", "result", "n9", "message"),
                               bpw("n9", "then", "n11", "exec"), bpw("n10", "result", "n11", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "-12.30|007|12345|ababab|abab");
}

TEST_CASE("R10: Starts With, Ends With and Contains can ignore case")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "text.startsWith", {{"ignoreCase", true}}, {{"text", "Hello"}, {"part", "he"}}),
                               toastNode("n3"),
                               bpn("n4", "text.contains", {{"ignoreCase", false}}, {{"text", "Hello"}, {"part", "he"}}),
                               toastNode("n5"),
                               bpn("n6", "text.endsWith", {{"ignoreCase", true}}, {{"text", "Hello"}, {"part", "LO"}}),
                               toastNode("n7")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "result", "n5", "message"),
                               bpw("n5", "then", "n7", "exec"), bpw("n6", "result", "n7", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "true|false|true");
}

TEST_CASE("R10: Print String writes the log and draws the text for the duration")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "text.print", nlohmann::json::object(), {{"text", "分数 12"}}),
                               bpn("n6", "flow.delay", nlohmann::json::object(), {{"duration", 3000}}),
                               bpn("n3", "text.print", nlohmann::json::object(),
                                   {{"text", "only log"}, {"toScreen", false}}),
                               bpn("n4", "text.print", nlohmann::json::object(), {{"text", "no time"}, {"duration", 0}}),
                               bpn("n7", "text.print", nlohmann::json::object(), {{"text", ""}, {"toLog", false}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}}, {{"message", "done"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n6", "exec"),
                               bpw("n6", "then", "n3", "exec"), bpw("n3", "then", "n4", "exec"),
                               bpw("n4", "then", "n7", "exec"), bpw("n7", "then", "n5", "exec")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.logs()) == "分数 12|only log|no time");
    REQUIRE(harness.drawn().size() == 1);
    CHECK(harness.drawn()[0].text == "分数 12");
    CHECK(harness.drawn()[0].x == 0.05);
    CHECK(harness.drawn()[0].y == 0.05);
    CHECK(harness.drawn()[0].erasedAt - harness.drawn()[0].at == std::chrono::milliseconds(2000));
    CHECK(joined(harness.toasts()) == "done");
}

TEST_CASE("R10: the added text blocks reverse, compare, read characters and format numbers")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "text.reverse", nlohmann::json::object(), {{"text", "一二三"}}),
                               toastNode("n3"),
                               bpn("n4", "text.isEmpty", nlohmann::json::object(), {{"text", ""}}),
                               toastNode("n5"),
                               bpn("n6", "text.equalsIgnoreCase", nlohmann::json::object(),
                                   {{"a", "Hello"}, {"b", "hello"}}),
                               toastNode("n7"),
                               bpn("n8", "text.charAt", nlohmann::json::object(),
                                   {{"text", "一二三"}, {"index", 1}}),
                               toastNode("n9"),
                               bpn("n10", "text.charAt", nlohmann::json::object(),
                                   {{"text", "abc"}, {"index", 9}}),
                               bpn("n11", "text.isEmpty"), toastNode("n12"),
                               bpn("n13", "text.findLast", nlohmann::json::object(),
                                   {{"text", "abab"}, {"part", "ab"}}),
                               toastNode("n14"),
                               bpn("n15", "text.padRight", nlohmann::json::object(),
                                   {{"text", "7"}, {"width", 3}, {"fill", "0"}}),
                               toastNode("n16"),
                               bpn("n17", "text.fromNumber", nlohmann::json::object(),
                                   {{"value", 1234.5}, {"decimals", 2}, {"grouping", true}}),
                               toastNode("n18"),
                               bpn("n19", "text.fromNumber", nlohmann::json::object(), {{"value", -1234.5}}),
                               toastNode("n20"),
                               bpn("n21", "text.charAt", nlohmann::json::object(),
                                   {{"text", "abc"}, {"index", -1}}),
                               bpn("n22", "text.isEmpty"), toastNode("n23")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "message"),
                               bpw("n3", "then", "n5", "exec"), bpw("n4", "result", "n5", "message"),
                               bpw("n5", "then", "n7", "exec"), bpw("n6", "result", "n7", "message"),
                               bpw("n7", "then", "n9", "exec"), bpw("n8", "result", "n9", "message"),
                               bpw("n9", "then", "n12", "exec"), bpw("n10", "result", "n11", "text"),
                               bpw("n11", "result", "n12", "message"), bpw("n12", "then", "n14", "exec"),
                               bpw("n13", "index", "n14", "message"), bpw("n14", "then", "n16", "exec"),
                               bpw("n15", "result", "n16", "message"), bpw("n16", "then", "n18", "exec"),
                               bpw("n17", "result", "n18", "message"), bpw("n18", "then", "n20", "exec"),
                               bpw("n19", "result", "n20", "message"), bpw("n20", "then", "n23", "exec"),
                               bpw("n21", "result", "n22", "text"), bpw("n22", "result", "n23", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "三二一|true|true|二|true|2|700|1,234.50|-1234.50|true");
}
