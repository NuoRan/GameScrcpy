#include "ScriptFixture.h"
#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>
#include <gs/script/LogicHost.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <set>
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

class MathServices final : public ScriptServices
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
};

class Harness
{
public:
    explicit Harness(std::uint64_t seed = 0)
        : m_sink([this](const Report& report) { m_reports.push_back(report); })
        , m_services(std::make_shared<MathServices>())
        , m_engine(m_sink, gs::script::Limits{}, m_stop, m_ids,
                   gs::script::detail::EngineOptions{.services = m_services, .clock = &m_clock, .seed = seed})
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
    std::shared_ptr<MathServices> m_services;
    gs::script::test::ScriptFolder m_folder;
    gs::script::detail::Engine m_engine;
};

}

namespace {

using Json = nlohmann::json;

Json node(std::string id, std::string type, Json data = Json::object(), Json values = Json::object())
{
    return {{"id", std::move(id)},   {"type", std::move(type)}, {"x", 0},   {"y", 0},
            {"data", std::move(data)}, {"values", std::move(values)}, {"comment", ""}};
}

Json wire(std::string from, std::string fromPin, std::string to, std::string toPin)
{
    return {{"from", {std::move(from), std::move(fromPin)}}, {"to", {std::move(to), std::move(toPin)}}};
}

Json variable(std::string id, std::string name, std::string type)
{
    return {{"id", std::move(id)}, {"name", std::move(name)}, {"type", std::move(type)}, {"default", nullptr}};
}

Json componentFile(Json nodes, Json wires, Json variables)
{
    Json graph = {{"id", "g1"},          {"kind", "event"},  {"name", "Graph"},
                  {"nodes", std::move(nodes)}, {"wires", std::move(wires)}, {"comments", Json::array()}};
    Json component = {{"name", "Maths"}, {"description", ""}, {"icon", "hold"}, {"category", ""}, {"base", ""}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "component"},
            {"component", std::move(component)},
            {"variables", std::move(variables)},
            {"structs", Json::array()},
            {"enums", Json::array()},
            {"dispatchers", Json::array()},
            {"graphs", Json::array({std::move(graph)})}};
}

struct Sample {
    std::string nodeType;
    std::string variableType;
    Json data = Json::object();
    Json values = Json::object();
};

Json componentOf(const std::vector<Sample>& samples)
{
    Json variables = Json::array();
    Json nodes = Json::array();
    Json wires = Json::array();
    nodes.push_back(node("n1", "event.ready"));
    std::string previous = "n1";
    std::string previousPin = "then";
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const std::string number = std::to_string(index + 1);
        const std::string blockId = "b" + number;
        const std::string setId = "s" + number;
        const std::string variableId = "v" + number;
        variables.push_back(variable(variableId, "Value" + number, samples[index].variableType));
        nodes.push_back(node(blockId, samples[index].nodeType, samples[index].data, samples[index].values));
        nodes.push_back(node(setId, "var.set", Json{{"variable", variableId}}));
        wires.push_back(wire(previous, previousPin, setId, "exec"));
        wires.push_back(wire(blockId, "result", setId, "value"));
        previous = setId;
        previousPin = "then";
    }
    return componentFile(std::move(nodes), std::move(wires), std::move(variables));
}

std::string compiled(const Json& file)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context("component.gsbp"),
                        gs::bp::CompileOptions{.module = "component.gsbp", .debug = false});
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

std::vector<std::string> splitBy(const std::string& text, char separator)
{
    std::vector<std::string> parts;
    std::size_t at = 0;
    while (true) {
        const std::size_t cut = text.find(separator, at);
        if (cut == std::string::npos) {
            parts.push_back(text.substr(at));
            return parts;
        }
        parts.push_back(text.substr(at, cut - at));
        at = cut + 1;
    }
}

std::string entryFor(std::size_t count)
{
    std::string text = "import Kind from \"./component.gsbp\";\nconst run = async () => {\n    const one = new Kind({ id: \"a\" }, {});\n    await sleep(1);\n    log.info([";
    for (std::size_t index = 1; index <= count; ++index) {
        if (index > 1) {
            text += ", ";
        }
        text += "one.__bpvv" + std::to_string(index);
    }
    text += "].join(\"|\"));\n};\nrun();\n";
    return text;
}

std::vector<std::string> runSamples(const std::vector<Sample>& samples, std::uint64_t seed = 20261121)
{
    auto built = std::make_shared<gs::script::ScriptFiles>();
    (*built)["component.gsbp"] = compiled(componentOf(samples));
    Harness harness(seed);
    harness.load({{"logic.js", entryFor(samples.size())}}, "logic.js", built);
    harness.runTimers();
    const bool broken = harness.failed();
    REQUIRE_MESSAGE(!broken, harness.failure());
    const std::vector<std::string> lines = harness.logs();
    REQUIRE(lines.size() == 1);
    return splitBy(lines.front(), '|');
}

double numberAt(const std::vector<std::string>& parts, std::size_t index)
{
    REQUIRE(index < parts.size());
    return std::strtod(parts[index].c_str(), nullptr);
}

}

TEST_CASE("R10: the math blocks compute their values in a run")
{
    const std::vector<std::string> parts = runSamples({
        {"math.round", "int", Json::object(), Json{{"value", 1.6}}},
        {"math.mapRange", "float", Json{{"clamped", true}},
         Json{{"value", 0.5}, {"inMin", 0}, {"inMax", 1}, {"outMin", 10}, {"outMax", 20}}},
        {"math.intDivide", "int", Json::object(), Json{{"a", 7}, {"b", 2}}},
        {"math.modulo", "int", Json::object(), Json{{"a", -7}, {"b", 3}}},
        {"math.sin", "float", Json::object(), Json{{"degrees", 30}}},
        {"math.atan2", "float", Json::object(), Json{{"y", 0}, {"x", 1}}},
        {"math.clamp", "int", Json::object(), Json{{"value", 12}, {"min", 0}, {"max", 5}}},
        {"math.min", "int", Json{{"count", 3}}, Json{{"a", 3}, {"b", 1}, {"c", 2}}},
        {"math.truncate", "int", Json::object(), Json{{"value", -2.7}}},
    });
    REQUIRE(parts.size() == 9);
    CHECK(parts[0] == "2");
    CHECK(parts[1] == "15");
    CHECK(parts[2] == "3");
    CHECK(parts[3] == "-1");
    CHECK(numberAt(parts, 4) == doctest::Approx(0.5).epsilon(1e-9));
    CHECK(numberAt(parts, 5) == doctest::Approx(0.0).epsilon(1e-9));
    CHECK(parts[6] == "5");
    CHECK(parts[7] == "1");
    CHECK(parts[8] == "-2");
}

TEST_CASE("R10: rounding cuts, rounds, floors and ceils in the run")
{
    const std::vector<std::string> parts = runSamples({
        {"math.truncate", "int", Json::object(), Json{{"value", 2.7}}},
        {"math.truncate", "int", Json::object(), Json{{"value", -2.7}}},
        {"math.round", "int", Json::object(), Json{{"value", 2.5}}},
        {"math.round", "int", Json::object(), Json{{"value", -2.5}}},
        {"math.floor", "int", Json::object(), Json{{"value", -1.2}}},
        {"math.ceil", "int", Json::object(), Json{{"value", -1.2}}},
    });
    REQUIRE(parts.size() == 6);
    CHECK(parts[0] == "2");
    CHECK(parts[1] == "-2");
    CHECK(parts[2] == "3");
    CHECK(parts[3] == "-2");
    CHECK(parts[4] == "-2");
    CHECK(parts[5] == "-1");
}

TEST_CASE("R10: clamp keeps its order and lerp and map range interpolate")
{
    const std::vector<std::string> parts = runSamples({
        {"math.clamp", "float", Json::object(), Json{{"value", 1.5}, {"min", 0}, {"max", 1}}},
        {"math.clamp", "float", Json::object(), Json{{"value", 5}, {"min", 4}, {"max", 1}}},
        {"math.lerp", "float", Json::object(), Json{{"a", 10}, {"b", 20}, {"alpha", 0.25}}},
        {"math.mapRange", "float", Json{{"clamped", true}},
         Json{{"value", 1.5}, {"inMin", 0}, {"inMax", 1}, {"outMin", 0}, {"outMax", 10}}},
        {"math.mapRange", "float", Json{{"clamped", false}},
         Json{{"value", 1.5}, {"inMin", 0}, {"inMax", 1}, {"outMin", 0}, {"outMax", 10}}},
        {"math.sign", "int", Json::object(), Json{{"value", -3}}},
        {"math.abs", "int", Json::object(), Json{{"value", -3}}},
        {"math.power", "float", Json::object(), Json{{"base", 2}, {"exponent", 10}}},
        {"math.sqrt", "float", Json::object(), Json{{"value", 9}}},
        {"math.exp", "float", Json::object(), Json{{"value", 0}}},
        {"math.log", "float", Json::object(), Json{{"value", 1}}},
        {"math.max", "int", Json{{"count", 2}}, Json{{"a", 2}, {"b", 7}}},
    });
    REQUIRE(parts.size() == 12);
    CHECK(parts[0] == "1");
    CHECK(parts[1] == "1");
    CHECK(numberAt(parts, 2) == doctest::Approx(12.5).epsilon(1e-9));
    CHECK(parts[3] == "10");
    CHECK(parts[4] == "15");
    CHECK(parts[5] == "-1");
    CHECK(parts[6] == "3");
    CHECK(numberAt(parts, 7) == doctest::Approx(1024.0).epsilon(1e-9));
    CHECK(numberAt(parts, 8) == doctest::Approx(3.0).epsilon(1e-9));
    CHECK(numberAt(parts, 9) == doctest::Approx(1.0).epsilon(1e-9));
    CHECK(numberAt(parts, 10) == doctest::Approx(0.0).epsilon(1e-9));
    CHECK(parts[11] == "7");
}

TEST_CASE("R10: the trigonometry blocks work in degrees")
{
    const std::vector<std::string> parts = runSamples({
        {"math.sin", "float", Json::object(), Json{{"degrees", 90}}},
        {"math.cos", "float", Json::object(), Json{{"degrees", 180}}},
        {"math.tan", "float", Json::object(), Json{{"degrees", 45}}},
        {"math.asin", "float", Json::object(), Json{{"value", 1}}},
        {"math.acos", "float", Json::object(), Json{{"value", 0}}},
        {"math.atan", "float", Json::object(), Json{{"value", 1}}},
        {"math.atan2", "float", Json::object(), Json{{"y", 1}, {"x", 1}}},
    });
    REQUIRE(parts.size() == 7);
    CHECK(numberAt(parts, 0) == doctest::Approx(1.0).epsilon(1e-9));
    CHECK(numberAt(parts, 1) == doctest::Approx(-1.0).epsilon(1e-9));
    CHECK(numberAt(parts, 2) == doctest::Approx(1.0).epsilon(1e-9));
    CHECK(numberAt(parts, 3) == doctest::Approx(90.0).epsilon(1e-9));
    CHECK(numberAt(parts, 4) == doctest::Approx(90.0).epsilon(1e-9));
    CHECK(numberAt(parts, 5) == doctest::Approx(45.0).epsilon(1e-9));
    CHECK(numberAt(parts, 6) == doctest::Approx(45.0).epsilon(1e-9));
}

TEST_CASE("R10: the random blocks stay in range and repeat with the same seed")
{
    const std::vector<Sample> samples{
        {"math.randomIntInRange", "int", Json::object(), Json{{"min", 1}, {"max", 6}}},
        {"math.randomFloatInRange", "float", Json::object(), Json{{"min", 0.25}, {"max", 0.75}}},
        {"math.randomBool", "bool", Json::object(), Json::object()},
    };
    auto built = std::make_shared<gs::script::ScriptFiles>();
    (*built)["component.gsbp"] = compiled(componentOf(samples));
    const std::string entry = R"js(
import Kind from "./component.gsbp";
const run = async () => {
    const rows = [];
    for (let index = 0; index < 40; index += 1) {
        const one = new Kind({ id: "k" + index }, {});
        await sleep(1);
        rows.push(one.__bpvv1 + "," + one.__bpvv2 + "," + one.__bpvv3);
    }
    log.info(rows.join("|"));
};
run();
)js";
    const auto once = [&built, &entry](std::uint64_t seed) {
        Harness harness(seed);
        harness.load({{"logic.js", entry}}, "logic.js", built);
        harness.runTimers();
        const bool broken = harness.failed();
        REQUIRE_MESSAGE(!broken, harness.failure());
        const std::vector<std::string> lines = harness.logs();
        REQUIRE(lines.size() == 1);
        return splitBy(lines.front(), '|');
    };
    const std::vector<std::string> first = once(20261121);
    const std::vector<std::string> again = once(20261121);
    REQUIRE(first.size() == 40);
    CHECK(first == again);
    std::set<int> dice;
    bool sawTrue = false;
    bool sawFalse = false;
    for (const std::string& row : first) {
        const std::vector<std::string> fields = splitBy(row, ',');
        REQUIRE(fields.size() == 3);
        const int die = std::atoi(fields[0].c_str());
        CHECK(die >= 1);
        CHECK(die <= 6);
        dice.insert(die);
        const double half = std::strtod(fields[1].c_str(), nullptr);
        CHECK(half >= 0.25);
        CHECK(half < 0.75);
        if (fields[2] == "true") {
            sawTrue = true;
        }
        if (fields[2] == "false") {
            sawFalse = true;
        }
    }
    CHECK(dice.size() > 1);
    CHECK(sawTrue);
    CHECK(sawFalse);
}

TEST_CASE("R10: the arithmetic blocks add, subtract, multiply and divide in a run")
{
    const std::vector<std::string> parts = runSamples({
        {"math.add", "int", Json{{"count", 2}}, Json{{"a", 2}, {"b", 3}}},
        {"math.add", "int", Json{{"count", 3}}, Json{{"a", 1}, {"b", 2}, {"c", 3}}},
        {"math.subtract", "int", Json::object(), Json{{"a", 2}, {"b", 5}}},
        {"math.multiply", "float", Json::object(), Json{{"a", 4}, {"b", 2.5}}},
        {"math.multiply", "int", Json::object(), Json{{"a", 4}}},
        {"math.divide", "int", Json::object(), Json{{"a", 7}, {"b", 2}}},
        {"math.divide", "int", Json::object(), Json{{"a", -7}, {"b", 2}}},
        {"math.divide", "float", Json::object(), Json{{"a", 7}, {"b", 2.5}}},
        {"math.divide", "int", Json::object(), Json{{"a", 5}, {"b", 0}}},
        {"math.divide", "float", Json::object(), Json{{"a", 1.5}, {"b", 0.0}}},
        {"math.divide", "int", Json::object(), Json{{"a", 9}}},
    });
    REQUIRE(parts.size() == 11);
    CHECK(parts[0] == "5");
    CHECK(parts[1] == "6");
    CHECK(parts[2] == "-3");
    CHECK(parts[3] == "10");
    CHECK(parts[4] == "0");
    CHECK(parts[5] == "3");
    CHECK(parts[6] == "-3");
    CHECK(parts[7] == "2.8");
    CHECK(parts[8] == "0");
    CHECK(parts[9] == "0");
    CHECK(parts[10] == "9");
}

TEST_CASE("R10: wrap keeps the value inside the range for integers and floats")
{
    const std::vector<std::string> parts = runSamples({
        {"math.wrap", "int", Json::object(), Json{{"value", -1}, {"min", 0}, {"max", 3}}},
        {"math.wrap", "int", Json::object(), Json{{"value", 7}, {"min", 0}, {"max", 3}}},
        {"math.wrap", "int", Json::object(), Json{{"value", 3}, {"min", 0}, {"max", 3}}},
        {"math.wrap", "int", Json::object(), Json{{"value", 5}, {"min", 2}, {"max", 2}}},
        {"math.wrap", "float", Json::object(), Json{{"value", 3.5}, {"min", 0}, {"max", 3}}},
        {"math.wrap", "float", Json::object(), Json{{"value", -0.5}, {"min", 0}, {"max", 1}}},
    });
    REQUIRE(parts.size() == 6);
    CHECK(parts[0] == "3");
    CHECK(parts[1] == "3");
    CHECK(parts[2] == "3");
    CHECK(parts[3] == "2");
    CHECK(numberAt(parts, 4) == doctest::Approx(0.5).epsilon(1e-9));
    CHECK(numberAt(parts, 5) == doctest::Approx(0.5).epsilon(1e-9));
}

TEST_CASE("R10: fraction, snap and interp to follow Unreal")
{
    const std::vector<std::string> parts = runSamples({
        {"math.fraction", "float", Json::object(), Json{{"value", -1.25}}},
        {"math.fraction", "float", Json::object(), Json{{"value", 2}}},
        {"math.snap", "float", Json::object(), Json{{"value", 4.6}, {"grid", 2}}},
        {"math.snap", "float", Json::object(), Json{{"value", 4.6}, {"grid", 0}}},
        {"math.interpTo", "float", Json::object(),
         Json{{"current", 0}, {"target", 10}, {"deltaTime", 0.25}, {"speed", 2}}},
        {"math.interpTo", "float", Json::object(),
         Json{{"current", 0}, {"target", 10}, {"deltaTime", 1}, {"speed", 0}}},
        {"math.interpTo", "float", Json::object(),
         Json{{"current", 5}, {"target", 5}, {"deltaTime", 1}, {"speed", 1}}},
    });
    REQUIRE(parts.size() == 7);
    CHECK(numberAt(parts, 0) == doctest::Approx(0.75).epsilon(1e-9));
    CHECK(numberAt(parts, 1) == doctest::Approx(0.0).epsilon(1e-9));
    CHECK(numberAt(parts, 2) == doctest::Approx(4.0).epsilon(1e-9));
    CHECK(numberAt(parts, 3) == doctest::Approx(4.6).epsilon(1e-9));
    CHECK(numberAt(parts, 4) == doctest::Approx(5.0).epsilon(1e-9));
    CHECK(numberAt(parts, 5) == doctest::Approx(10.0).epsilon(1e-9));
    CHECK(numberAt(parts, 6) == doctest::Approx(5.0).epsilon(1e-9));
}

TEST_CASE("R10: ease shapes alpha with the curve from the details")
{
    const std::vector<std::string> parts = runSamples({
        {"math.ease", "float", Json{{"curve", "linear"}}, Json{{"a", 10}, {"b", 20}, {"alpha", 0.5}}},
        {"math.ease", "float", Json{{"curve", "easeIn"}}, Json{{"a", 0}, {"b", 8}, {"alpha", 0.5}}},
        {"math.ease", "float", Json{{"curve", "sineOut"}}, Json{{"a", 0}, {"b", 1}, {"alpha", 0.5}}},
        {"math.ease", "float", Json{{"curve", "linear"}}, Json{{"a", 0}, {"b", 10}, {"alpha", 2}}},
        {"math.ease", "float", Json{{"curve", "linear"}}, Json{{"a", 0}, {"b", 10}, {"alpha", -1}}},
    });
    REQUIRE(parts.size() == 5);
    CHECK(numberAt(parts, 0) == doctest::Approx(15.0).epsilon(1e-9));
    CHECK(numberAt(parts, 1) == doctest::Approx(1.0).epsilon(1e-9));
    CHECK(numberAt(parts, 2) == doctest::Approx(0.70710678).epsilon(1e-6));
    CHECK(numberAt(parts, 3) == doctest::Approx(10.0).epsilon(1e-9));
    CHECK(numberAt(parts, 4) == doctest::Approx(0.0).epsilon(1e-9));
}

TEST_CASE("R10: log base, square and the angle conversions compute in a run")
{
    const std::vector<std::string> parts = runSamples({
        {"math.logBase", "float", Json::object(), Json{{"value", 8}, {"base", 2}}},
        {"math.logBase", "float", Json::object(), Json{{"value", 100}, {"base", 10}}},
        {"math.logBase", "float", Json::object(), Json{{"value", 5}, {"base", 1}}},
        {"math.square", "int", Json::object(), Json{{"value", -3}}},
        {"math.square", "float", Json::object(), Json{{"value", 1.5}}},
        {"math.degToRad", "float", Json::object(), Json{{"degrees", 180}}},
        {"math.radToDeg", "float", Json::object(), Json{{"radians", 1}}},
    });
    REQUIRE(parts.size() == 7);
    CHECK(numberAt(parts, 0) == doctest::Approx(3.0).epsilon(1e-9));
    CHECK(numberAt(parts, 1) == doctest::Approx(2.0).epsilon(1e-9));
    CHECK(numberAt(parts, 2) == doctest::Approx(0.0).epsilon(1e-9));
    CHECK(parts[3] == "9");
    CHECK(numberAt(parts, 4) == doctest::Approx(2.25).epsilon(1e-9));
    CHECK(numberAt(parts, 5) == doctest::Approx(3.14159265).epsilon(1e-6));
    CHECK(numberAt(parts, 6) == doctest::Approx(57.29577951).epsilon(1e-6));
}

TEST_CASE("R10: the bit blocks work on 32 bit signed integers")
{
    const std::vector<std::string> parts = runSamples({
        {"math.bitAnd", "int", Json::object(), Json{{"a", 6}, {"b", 3}}},
        {"math.bitOr", "int", Json::object(), Json{{"a", 6}, {"b", 3}}},
        {"math.bitXor", "int", Json::object(), Json{{"a", 6}, {"b", 3}}},
        {"math.bitNot", "int", Json::object(), Json{{"value", 0}}},
        {"math.bitNot", "int", Json::object(), Json{{"value", 5}}},
        {"math.shiftLeft", "int", Json::object(), Json{{"value", 1}, {"shift", 4}}},
        {"math.shiftRight", "int", Json::object(), Json{{"value", -8}, {"shift", 1}}},
        {"math.shiftRight", "int", Json::object(), Json{{"value", -1}, {"shift", 1}}},
    });
    REQUIRE(parts.size() == 8);
    CHECK(parts[0] == "2");
    CHECK(parts[1] == "7");
    CHECK(parts[2] == "5");
    CHECK(parts[3] == "-1");
    CHECK(parts[4] == "-6");
    CHECK(parts[5] == "16");
    CHECK(parts[6] == "-4");
    CHECK(parts[7] == "-1");
}
