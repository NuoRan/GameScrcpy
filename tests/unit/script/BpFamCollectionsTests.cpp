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

    [[nodiscard]] std::vector<std::string> toasts() const { return m_services->toasts(); }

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

nlohmann::json bpfile(nlohmann::json nodes, nlohmann::json wires, nlohmann::json variables = nlohmann::json::array())
{
    nlohmann::json graph = {{"id", "g1"},
                            {"kind", "event"},
                            {"name", "Event"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({graph})}};
}

std::string compiled(const nlohmann::json& file, std::string module = "logic.gsbp")
{
    const gs::bp::CompileResult result = gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context(module),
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

nlohmann::json joinNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "text.join"}});
}

nlohmann::json toastNode(std::string id)
{
    return bpn(id, "call.api", {{"member", "ui.toast"}});
}

}

TEST_CASE("R10: a list in a variable changes in place and reaches Join")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "array.add"), bpn("n3", "array.add"),
                               bpn("n4", "var.get", {{"variable", "v1"}}), joinNode("n5"), toastNode("n6")}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "then", "n3", "exec"),
                               bpw("n3", "then", "n6", "exec"), bpw("n4", "value", "n2", "list"),
                               bpw("n4", "value", "n3", "list"), bpw("n4", "value", "n5", "parts"),
                               bpw("n5", "result", "n6", "message")}),
        nlohmann::json::array(
            {{{"id", "v1"}, {"name", "items"}, {"type", "list<text>"}, {"default", nlohmann::json::array()}}}));
    nlohmann::json withValues = file;
    withValues["graphs"][0]["nodes"][1]["values"] = {{"item", "a"}};
    withValues["graphs"][0]["nodes"][2]["values"] = {{"item", "b"}};
    withValues["graphs"][0]["nodes"][4]["values"] = {{"separator", "-"}};
    Harness harness;
    harness.load(compiled(withValues));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "a-b");
}

TEST_CASE("R10: a removal block runs only when its exec output is taken")
{
    const auto fileWith = [](bool run) {
        nlohmann::json file = bpfile(
            nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "array.add"),
                                   bpn("n3", "var.get", {{"variable", "v1"}}),
                                   bpn("n4", "flow.sequence", {{"count", 2}}),
                                   bpn("n5", "flow.branch"), bpn("n6", "array.clear"), joinNode("n7"),
                                   toastNode("n8")}),
            nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n3", "value", "n2", "list"),
                                   bpw("n2", "then", "n4", "exec"), bpw("n4", "o0", "n5", "exec"),
                                   bpw("n4", "o1", "n8", "exec"), bpw("n5", "true", "n6", "exec"),
                                   bpw("n3", "value", "n6", "list"), bpw("n3", "value", "n7", "parts"),
                                   bpw("n7", "result", "n8", "message")}),
            nlohmann::json::array(
                {{{"id", "v1"}, {"name", "items"}, {"type", "list<text>"}, {"default", nlohmann::json::array()}}}));
        file["graphs"][0]["nodes"][1]["values"] = {{"item", "a"}};
        file["graphs"][0]["nodes"][4]["values"] = {{"condition", run}};
        return file;
    };
    Harness kept;
    kept.load(compiled(fileWith(false)));
    kept.runTimers();
    CHECK_FALSE(kept.failed());
    CHECK(joined(kept.toasts()) == "a");
    Harness cleared;
    cleared.load(compiled(fileWith(true)));
    cleared.runTimers();
    CHECK_FALSE(cleared.failed());
    CHECK(joined(cleared.toasts()).empty());
}

TEST_CASE("R10: a map finds and reports what was put in")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "map.make", {{"count", 2}},
                                   {{"k0", "a"}, {"v0", "one"}, {"k1", "b"}, {"v1", "two"}}),
                               bpn("n3", "map.find", nlohmann::json::object(), {{"key", "b"}}),
                               bpn("n4", "flow.sequence", {{"count", 2}}), bpn("n5", "flow.branch"),
                               toastNode("n6"), bpn("n7", "call.api", {{"member", "ui.toast"}},
                                                   {{"message", "missing"}}),
                               bpn("n8", "map.contains",
                               nlohmann::json::object(), {{"key", "a"}}),
                               toastNode("n9")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n4", "o0", "n5", "exec"),
                               bpw("n4", "o1", "n9", "exec"), bpw("n5", "true", "n6", "exec"),
                               bpw("n5", "false", "n7", "exec"), bpw("n2", "result", "n3", "map"),
                               bpw("n3", "found", "n5", "condition"), bpw("n3", "value", "n6", "message"),
                               bpw("n2", "result", "n8", "map"), bpw("n8", "result", "n9", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "two|true");
}

TEST_CASE("R10: set union, intersection and difference keep order")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "set.make", {{"count", 2}}, {{"0", "a"}, {"1", "b"}}),
                               bpn("n3", "set.make", {{"count", 2}}, {{"0", "b"}, {"1", "c"}}),
                               bpn("n4", "set.union"), bpn("n5", "set.intersection"), bpn("n6", "set.difference"),
                               bpn("n7", "set.toArray"), bpn("n8", "set.toArray"), bpn("n9", "set.toArray"),
                               joinNode("n10"), joinNode("n11"), joinNode("n12"), bpn("n13", "flow.sequence",
                               {{"count", 3}}),
                               toastNode("n14"), toastNode("n15"), toastNode("n16")}),
        nlohmann::json::array({bpw("n1", "then", "n13", "exec"), bpw("n13", "o0", "n14", "exec"),
                               bpw("n13", "o1", "n15", "exec"), bpw("n13", "o2", "n16", "exec"),
                               bpw("n2", "result", "n4", "set"), bpw("n3", "result", "n4", "source"),
                               bpw("n2", "result", "n5", "set"), bpw("n3", "result", "n5", "source"),
                               bpw("n2", "result", "n6", "set"), bpw("n3", "result", "n6", "source"),
                               bpw("n4", "result", "n7", "set"), bpw("n5", "result", "n8", "set"),
                               bpw("n6", "result", "n9", "set"), bpw("n7", "items", "n10", "parts"),
                               bpw("n8", "items", "n11", "parts"), bpw("n9", "items", "n12", "parts"),
                               bpw("n10", "result", "n14", "message"), bpw("n11", "result", "n15", "message"),
                               bpw("n12", "result", "n16", "message")}));
    nlohmann::json withValues = file;
    for (const std::size_t index : {std::size_t(9), std::size_t(10), std::size_t(11)}) {
        withValues["graphs"][0]["nodes"][index]["values"] = {{"separator", ","}};
    }
    Harness harness;
    harness.load(compiled(withValues));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "a,b,c|b|a");
}

TEST_CASE("R10: Make Array feeds Join")
{
    nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "array.make", {{"count", 2}}, {{"0", "a"}, {"1", "b"}}), joinNode("n3"),
                               toastNode("n4")}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n2", "result", "n3", "parts"),
                               bpw("n3", "result", "n4", "message")}));
    file["graphs"][0]["nodes"][2]["values"] = {{"separator", "-"}};
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "a-b");
}

TEST_CASE("R10: an index out of range gives the default and valid says so")
{
    const auto fileWith = [](int index) {
        nlohmann::json file = bpfile(
            nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "array.get"),
                                   bpn("n3", "array.make", {{"count", 1}}, {{"0", "a"}}), bpn("n4", "flow.branch"),
                                   toastNode("n5"), toastNode("n6")}),
            nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n3", "result", "n2", "list"),
                                   bpw("n2", "valid", "n4", "condition"), bpw("n4", "true", "n5", "exec"),
                                   bpw("n4", "false", "n6", "exec"), bpw("n2", "value", "n5", "message")}));
        file["graphs"][0]["nodes"][1]["values"] = {{"index", index}};
        file["graphs"][0]["nodes"][4]["values"] = {{"message", "found"}};
        file["graphs"][0]["nodes"][5]["values"] = {{"message", "missing"}};
        return file;
    };
    Harness missing;
    missing.load(compiled(fileWith(5)));
    missing.runTimers();
    CHECK_FALSE(missing.failed());
    CHECK(joined(missing.toasts()) == "missing");
    Harness found;
    found.load(compiled(fileWith(0)));
    found.runTimers();
    CHECK_FALSE(found.failed());
    CHECK(joined(found.toasts()) == "a");
}

TEST_CASE("R10: first, last, empty and random read the list")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "array.make", {{"count", 3}}, {{"0", "a"}, {"1", "b"}, {"2", "c"}}),
                               bpn("n3", "list.first"), bpn("n4", "list.last"), bpn("n5", "list.isEmpty"),
                               bpn("n6", "array.slice", nlohmann::json::object(), {{"start", 0}, {"count", 0}}),
                               bpn("n7", "list.isEmpty"), bpn("n8", "list.random"), bpn("n9", "list.random"),
                               toastNode("n10"), toastNode("n11"), toastNode("n12"), toastNode("n13"),
                               toastNode("n14"), toastNode("n15")}),
        nlohmann::json::array({bpw("n1", "then", "n10", "exec"), bpw("n2", "result", "n3", "list"),
                               bpw("n3", "value", "n10", "message"), bpw("n10", "then", "n11", "exec"),
                               bpw("n2", "result", "n4", "list"), bpw("n4", "value", "n11", "message"),
                               bpw("n11", "then", "n12", "exec"), bpw("n2", "result", "n5", "list"),
                               bpw("n5", "result", "n12", "message"), bpw("n12", "then", "n13", "exec"),
                               bpw("n2", "result", "n6", "list"), bpw("n6", "result", "n7", "list"),
                               bpw("n7", "result", "n13", "message"),
                               bpw("n13", "then", "n14", "exec"), bpw("n2", "result", "n8", "list"),
                               bpw("n8", "value", "n14", "message"), bpw("n14", "then", "n15", "exec"),
                               bpw("n6", "result", "n9", "list"), bpw("n9", "index", "n15", "message")}));
    Harness harness;
    harness.load(compiled(file));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    const std::vector<std::string> heard = harness.toasts();
    REQUIRE(heard.size() == 6);
    CHECK(heard[0] == "a");
    CHECK(heard[1] == "c");
    CHECK(heard[2] == "false");
    CHECK(heard[3] == "true");
    CHECK((heard[4] == "a" || heard[4] == "b" || heard[4] == "c"));
    CHECK(heard[5] == "-1");
}

TEST_CASE("R10: list sum and average add the numbers and an empty list gives zero")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "array.make", {{"count", 3}}, {{"0", 1}, {"1", 2}, {"2", 3}}),
                               bpn("n3", "list.sum"), bpn("n4", "list.average"),
                               bpn("n5", "array.slice", nlohmann::json::object(), {{"start", 0}, {"count", 0}}),
                               bpn("n6", "list.sum"), bpn("n7", "list.average"), toastNode("n8"), toastNode("n9"),
                               toastNode("n10"), toastNode("n11")}),
        nlohmann::json::array({bpw("n1", "then", "n8", "exec"), bpw("n2", "result", "n3", "list"),
                               bpw("n3", "result", "n8", "message"), bpw("n8", "then", "n9", "exec"),
                               bpw("n2", "result", "n4", "list"), bpw("n4", "result", "n9", "message"),
                               bpw("n9", "then", "n10", "exec"), bpw("n2", "result", "n5", "list"),
                               bpw("n5", "result", "n6", "list"),
                               bpw("n6", "result", "n10", "message"), bpw("n10", "then", "n11", "exec"),
                               bpw("n5", "result", "n7", "list"), bpw("n7", "result", "n11", "message")}));
    nlohmann::json withValues = file;
    withValues["graphs"][0]["nodes"][4]["values"] = {{"start", 0}, {"count", 0}};
    Harness harness;
    harness.load(compiled(withValues));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "6|2|0|0");
}

TEST_CASE("R10: swap and resize change the list in place")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "var.get", {{"variable", "v1"}}),
                               bpn("n3", "list.swap"), bpn("n4", "list.resize"), bpn("n5", "list.resize"),
                               joinNode("n6"), joinNode("n7"), joinNode("n8"), toastNode("n9"), toastNode("n10"),
                               toastNode("n11")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n9", "exec"),
                               bpw("n9", "then", "n4", "exec"), bpw("n4", "then", "n10", "exec"),
                               bpw("n10", "then", "n5", "exec"), bpw("n5", "then", "n11", "exec"),
                               bpw("n2", "value", "n3", "list"), bpw("n2", "value", "n6", "parts"),
                               bpw("n2", "value", "n4", "list"), bpw("n2", "value", "n5", "list"),
                               bpw("n2", "value", "n7", "parts"), bpw("n2", "value", "n8", "parts"),
                               bpw("n6", "result", "n9", "message"), bpw("n7", "result", "n10", "message"),
                               bpw("n8", "result", "n11", "message")}),
        nlohmann::json::array({{{"id", "v1"},
                                {"name", "items"},
                                {"type", "list<text>"},
                                {"default", nlohmann::json::array({"a", "b", "c"})}}}));
    nlohmann::json withValues = file;
    withValues["graphs"][0]["nodes"][2]["values"] = {{"a", 0}, {"b", 2}};
    withValues["graphs"][0]["nodes"][3]["values"] = {{"size", 2}};
    withValues["graphs"][0]["nodes"][4]["values"] = {{"size", 4}};
    for (const std::size_t index : {std::size_t(5), std::size_t(6), std::size_t(7)}) {
        withValues["graphs"][0]["nodes"][index]["values"] = {{"separator", ","}};
    }
    Harness harness;
    harness.load(compiled(withValues));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "c,b,a|c,b|c,b,,");
}

TEST_CASE("R10: swapping outside the list changes nothing")
{
    const nlohmann::json file = bpfile(
        nlohmann::json::array({bpn("n1", "event.load"), bpn("n2", "var.get", {{"variable", "v1"}}),
                               bpn("n3", "list.swap"), joinNode("n4"), toastNode("n5")}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n3", "then", "n5", "exec"),
                               bpw("n2", "value", "n3", "list"), bpw("n2", "value", "n4", "parts"),
                               bpw("n4", "result", "n5", "message")}),
        nlohmann::json::array({{{"id", "v1"},
                                {"name", "items"},
                                {"type", "list<text>"},
                                {"default", nlohmann::json::array({"a", "b"})}}}));
    nlohmann::json withValues = file;
    withValues["graphs"][0]["nodes"][2]["values"] = {{"a", 0}, {"b", 5}};
    withValues["graphs"][0]["nodes"][3]["values"] = {{"separator", ","}};
    Harness harness;
    harness.load(compiled(withValues));
    harness.runTimers();
    CHECK_FALSE(harness.failed());
    CHECK(joined(harness.toasts()) == "a,b");
}
