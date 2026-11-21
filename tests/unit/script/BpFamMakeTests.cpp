#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>

#include <doctest/doctest.h>

#include <algorithm>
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
using gs::script::FindQuery;
using gs::script::Point;
using gs::script::Report;
using gs::script::ReportKind;
using gs::script::ScriptServices;
using gs::script::StateInfo;
using gs::script::VarValue;

class FakeServices final : public ScriptServices
{
public:
    DeviceInfo device() override { return {"Pixel", 15, 1080, 2400, 0}; }

    void tap(std::uint64_t, Point at, double) override { taps.push_back(at); }

    void swipe(std::uint64_t, Point, Point, double) override {}

    void key(std::string_view, bool) override {}

    std::vector<ControlInfo> controls() override { return {}; }

    bool pressControl(std::string_view, bool) override { return false; }

    bool enableControl(std::string_view, bool) override { return true; }

    std::vector<StateInfo> states() override { return {}; }

    std::optional<VarValue> stateValue(std::string_view) override { return std::nullopt; }

    bool setState(std::string_view, const VarValue&) override { return false; }

    std::optional<std::string> loadStore(std::string_view) override { return std::nullopt; }

    void saveStore(std::string_view, std::string_view contents) override { saved.emplace_back(contents); }

    void toast(std::string_view text) override { toasts.emplace_back(text); }

    void find(std::uint64_t request, const FindQuery& query) override
    {
        findRequest = request;
        queries.push_back(query);
    }

    std::vector<Point> taps;
    std::vector<std::string> toasts;
    std::vector<std::string> saved;
    std::vector<FindQuery> queries;
    std::uint64_t findRequest = 0;
};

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

    [[nodiscard]] FakeServices& services() noexcept { return *m_services; }

    void answer(std::uint64_t request, std::string_view json) { m_engine.answer(request, std::string(json)); }

    void settle()
    {
        m_engine.frame();
        for (int guard = 0; guard < 1000; ++guard) {
            const std::optional<Microseconds> next = m_engine.nextTimer();
            if (!next) {
                break;
            }
            m_clock.set(*next);
            m_engine.fireTimers();
        }
        m_engine.frame();
    }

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

nlohmann::json bpfile(nlohmann::json nodes, nlohmann::json wires, nlohmann::json variables = nlohmann::json::array(),
                      nlohmann::json structs = nlohmann::json::array())
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", std::move(structs)},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({{{"id", "g1"},
                                               {"kind", "event"},
                                               {"name", "Events"},
                                               {"nodes", std::move(nodes)},
                                               {"wires", std::move(wires)},
                                               {"comments", nlohmann::json::array()}}})}};
}

nlohmann::json structTargets()
{
    return nlohmann::json::array(
        {nlohmann::json{{"id", "t1"},
                        {"name", "Target"},
                        {"fields", nlohmann::json::array({
                                       nlohmann::json{{"id", "p1"}, {"name", "spot"}, {"type", "point"}},
                                       nlohmann::json{{"id", "p2"}, {"name", "speed"}, {"type", "float"}},
                                       nlohmann::json{{"id", "p3"}, {"name", "label"}, {"type", "text"}}})}}});
}

std::string compiled(const nlohmann::json& file)
{
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context("logic.gsbp"),
                                                         gs::bp::CompileOptions{.module = "logic.gsbp",
                                                                                .debug = false});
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

TEST_CASE("R10: a find takes the options that Make FindOptions built")
{
    const nlohmann::json options = {{"region", {{"x", 0.1}, {"y", 0.2}, {"width", 0.3}, {"height", 0.4}}},
                                    {"threshold", 0.7}};
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "call.api", {{"member", "vision.find"}}, {{"image", "res/pickup.png"}}),
                               bpn("n3", "make.object", {{"type", "FindOptions"}}, options),
                               bpn("n4", "call.api", {{"member", "touch.tap"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n3", "value", "n2", "options"),
                               bpw("n2", "then", "n4", "exec"), bpw("n2", "result", "n4", "x")}));
    Harness harness;
    harness.load(compiled(file));
    harness.settle();
    REQUIRE(harness.services().queries.size() == 1);
    const FindQuery& query = harness.services().queries.front();
    CHECK(query.image == "res/pickup.png");
    CHECK(query.file == "res/pickup.png");
    CHECK(query.threshold == doctest::Approx(0.7));
    CHECK(query.region.x == doctest::Approx(0.1));
    CHECK(query.region.y == doctest::Approx(0.2));
    CHECK(query.region.width == doctest::Approx(0.3));
    CHECK(query.region.height == doctest::Approx(0.4));
    CHECK(query.most == 16);
    CHECK(query.timeoutMs == doctest::Approx(2000.0));
    REQUIRE(harness.services().findRequest != 0);
    harness.answer(harness.services().findRequest, R"({"x":0.4,"y":0.6,"width":0.1,"height":0.1,"score":0.9})");
    harness.settle();
    CHECK_FALSE(harness.failed());
    REQUIRE(harness.services().taps.size() == 1);
    CHECK(harness.services().taps.front().x == doctest::Approx(0.4));
    CHECK(harness.services().taps.front().y == doctest::Approx(0.6));
}

TEST_CASE("R10: Break FindOptions hands each property on to the next block")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "make.object", {{"type", "FindOptions"}}, {{"threshold", 0.7}}),
                               bpn("n3", "break.object", {{"type", "FindOptions"}}),
                               bpn("n4", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "value", "n3", "value"),
                               bpw("n3", "threshold", "n4", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.settle();
    CHECK_FALSE(harness.failed());
    REQUIRE(harness.services().toasts.size() == 1);
    CHECK(harness.services().toasts.front() == "0.7");
}

TEST_CASE("R10: Make JSON turns a dictionary of dictionaries into the plain object the store keeps")
{
    const nlohmann::json variables = nlohmann::json::array(
        {nlohmann::json{{"id", "v1"}, {"name", "outer"}, {"type", "dict<text,any>"}, {"default", nlohmann::json::object()}},
         nlohmann::json{{"id", "v2"}, {"name", "inner"}, {"type", "dict<text,any>"},
                        {"default", nlohmann::json::object()}}});
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n3", "call.api", {{"member", "dict.set"}}, {{"key", "b"}, {"value", 2}}),
                               bpn("n4", "call.api", {{"member", "dict.set"}}, {{"key", "a"}}),
                               bpn("n5", "make.json"),
                               bpn("n6", "call.api", {{"member", "store.set"}}, {{"key", "saved"}}),
                               bpn("n7", "var.get", {{"variable", "v2"}}),
                               bpn("n8", "var.get", {{"variable", "v1"}}),
                               bpn("n9", "var.get", {{"variable", "v2"}}),
                               bpn("n10", "var.get", {{"variable", "v1"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n7", "value", "n3", "map"),
                               bpw("n3", "then", "n4", "exec"), bpw("n8", "value", "n4", "map"),
                               bpw("n9", "value", "n4", "value"), bpw("n4", "then", "n6", "exec"),
                               bpw("n10", "value", "n5", "value"), bpw("n5", "result", "n6", "value")}),
        variables);
    Harness harness;
    harness.load(compiled(file));
    harness.settle();
    CHECK_FALSE(harness.failed());
    REQUIRE_FALSE(harness.services().saved.empty());
    const std::string& saved = harness.services().saved.back();
    CHECK(saved.find("\"saved\":{\"a\":{\"b\":2}}") != std::string::npos);
}

TEST_CASE("R10: Set Members keeps the fields it did not touch, exposed or not")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "struct.make", {{"struct", "t1"}},
                                    {{"p1", {{"x", 0.2}, {"y", 0.3}}}, {"p2", 1.5}, {"p3", "keep"}}),
                               bpn("n3", "struct.setMembers", {{"struct", "t1"}, {"expose", {"p1", "p2"}}},
                                    {{"p2", 9}}),
                               bpn("n4", "struct.break", {{"struct", "t1"}}),
                               bpn("n5", "call.api", {{"member", "ui.toast"}}),
                               bpn("n6", "call.api", {{"member", "ui.toast"}}),
                               bpn("n7", "call.api", {{"member", "ui.toast"}})}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n5", "then", "n6", "exec"),
                               bpw("n6", "then", "n7", "exec"), bpw("n2", "value", "n3", "value"),
                               bpw("n3", "result", "n4", "value"), bpw("n4", "p3", "n5", "message"),
                               bpw("n4", "p2", "n6", "message"), bpw("n4", "p1", "n7", "message")}),
        nlohmann::json::array(), structTargets());
    Harness harness;
    harness.load(compiled(file));
    harness.settle();
    CHECK_FALSE(harness.failed());
    REQUIRE(harness.services().toasts.size() == 3);
    CHECK(harness.services().toasts.front() == "keep");
    CHECK(harness.services().toasts[1] == "9");
    CHECK(harness.services().toasts.back() == "0.2, 0.3");
}
