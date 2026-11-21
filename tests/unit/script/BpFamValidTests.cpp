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
using gs::script::FindQuery;
using gs::script::Point;
using gs::script::Report;
using gs::script::ReportKind;
using gs::script::ScriptServices;
using gs::script::StateInfo;
using gs::script::VarValue;

class ValidServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }
    void tap(std::uint64_t, Point at, double) override { m_taps.push_back(at); }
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
    void find(std::uint64_t request, const FindQuery&) override { m_finds.push_back(request); }

    [[nodiscard]] const std::vector<std::string>& toasts() const noexcept { return m_toasts; }
    [[nodiscard]] const std::vector<Point>& taps() const noexcept { return m_taps; }
    [[nodiscard]] const std::vector<std::uint64_t>& finds() const noexcept { return m_finds; }

private:
    std::vector<std::string> m_toasts;
    std::vector<Point> m_taps;
    std::vector<std::uint64_t> m_finds;
};

std::string joined(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines) {
        if (!text.empty()) {
            text += "|";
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
        , m_services(std::make_shared<ValidServices>())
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

    void answer(std::uint64_t request, const std::string& json) { m_engine.answer(request, json); }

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

    [[nodiscard]] const ValidServices& services() const noexcept { return *m_services; }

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
    std::shared_ptr<ValidServices> m_services;
    gs::script::test::ScriptFolder m_folder;
    gs::script::detail::Engine m_engine;
};

nlohmann::json node(std::string id, std::string type, nlohmann::json data = nlohmann::json::object(),
                    nlohmann::json values = nlohmann::json::object())
{
    return {{"id", std::move(id)},       {"type", std::move(type)}, {"x", 0.0},   {"y", 0.0},
            {"data", std::move(data)},   {"values", std::move(values)}, {"comment", ""}};
}

nlohmann::json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

nlohmann::json blueprint(nlohmann::json nodes, nlohmann::json wires, nlohmann::json variables)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({{{"id", "g1"},
                                               {"kind", "event"},
                                               {"name", "Run"},
                                               {"nodes", std::move(nodes)},
                                               {"wires", std::move(wires)},
                                               {"comments", nlohmann::json::array()}}})}};
}

std::string compiled(const nlohmann::json& file)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(),
                        gs::bp::CompileOptions{.module = "logic.gsbp", .debug = false});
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

}

TEST_CASE("R10: Is Valid tells a missing picture from a found one")
{
    const nlohmann::json file = blueprint(
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "call.api", {{"member", "vision.find"}}, {{"image", "res/pickup.png"}}),
                               node("n3", "valid.is"),
                               node("n4", "valid.branch"),
                               node("n5", "call.api", {{"member", "ui.toast"}}, {{"message", "found"}}),
                               node("n6", "call.api", {{"member", "ui.toast"}}, {{"message", "missing"}}),
                               node("n7", "flow.branch"),
                               node("n8", "call.api", {{"member", "ui.toast"}}, {{"message", "valid"}}),
                               node("n9", "call.api", {{"member", "ui.toast"}}, {{"message", "empty"}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n4", "exec"),
                               wire("n2", "result", "n3", "value"), wire("n2", "result", "n4", "value"),
                               wire("n4", "isValid", "n5", "exec"), wire("n4", "isNotValid", "n6", "exec"),
                               wire("n5", "then", "n7", "exec"), wire("n6", "then", "n7", "exec"),
                               wire("n3", "valid", "n7", "condition"), wire("n7", "true", "n8", "exec"),
                               wire("n7", "false", "n9", "exec")}),
        nlohmann::json::array());

    Harness missing;
    missing.load(compiled(file));
    missing.runTimers();
    REQUIRE(missing.services().finds().size() == 1);
    missing.answer(missing.services().finds().front(), "null");
    missing.runTimers();
    CHECK_FALSE(missing.failed());
    CHECK(joined(missing.services().toasts()) == "missing|empty");

    Harness found;
    found.load(compiled(file));
    found.runTimers();
    REQUIRE(found.services().finds().size() == 1);
    found.answer(found.services().finds().front(), R"({"x":0.7,"y":0.8,"width":0.1,"height":0.05,"score":0.9})");
    found.runTimers();
    CHECK_FALSE(found.failed());
    CHECK(joined(found.services().toasts()) == "found|valid");
}

TEST_CASE("R10: value or fallback hands the found point on and uses the backup when the picture is missing")
{
    const nlohmann::json file = blueprint(
        nlohmann::json::array({node("n1", "event.load"),
                               node("n2", "call.api", {{"member", "vision.find"}}, {{"image", "res/pickup.png"}}),
                               node("n3", "var.get", {{"variable", "v1"}}),
                               node("n4", "valid.or"),
                               node("n5", "call.api", {{"member", "touch.tap"}})}),
        nlohmann::json::array({wire("n1", "then", "n2", "exec"), wire("n2", "then", "n5", "exec"),
                               wire("n2", "result", "n4", "value"), wire("n3", "value", "n4", "fallback"),
                               wire("n4", "result", "n5", "x")}),
        nlohmann::json::array({{{"id", "v1"},
                                {"name", "backup"},
                                {"type", "point"},
                                {"default", {{"x", 0.1}, {"y", 0.2}}}}}));

    Harness missing;
    missing.load(compiled(file));
    missing.runTimers();
    REQUIRE(missing.services().finds().size() == 1);
    missing.answer(missing.services().finds().front(), "null");
    missing.runTimers();
    CHECK_FALSE(missing.failed());
    REQUIRE(missing.services().taps().size() == 1);
    CHECK(missing.services().taps().front().x == doctest::Approx(0.1));
    CHECK(missing.services().taps().front().y == doctest::Approx(0.2));

    Harness found;
    found.load(compiled(file));
    found.runTimers();
    REQUIRE(found.services().finds().size() == 1);
    found.answer(found.services().finds().front(), R"({"x":0.7,"y":0.8,"width":0.1,"height":0.05,"score":0.9})");
    found.runTimers();
    CHECK_FALSE(found.failed());
    REQUIRE(found.services().taps().size() == 1);
    CHECK(found.services().taps().front().x == doctest::Approx(0.7));
    CHECK(found.services().taps().front().y == doctest::Approx(0.8));
}
