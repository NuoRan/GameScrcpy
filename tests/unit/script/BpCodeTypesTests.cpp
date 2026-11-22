#include "ScriptFixture.h"

#include "../bp/Fixture.h"

#include "Engine.h"

#include <gs/bp/Compile.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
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
    void toast(std::string_view) override {}
    void find(std::uint64_t, const gs::script::FindQuery&) override {}
    bool claimKey(std::string_view name) override { return !name.empty(); }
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
        m_engine.load(1, m_folder.source("logic.js"));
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

void writeFile(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

std::shared_ptr<gs::bp::Context> codeContext(std::string_view library)
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "gs-bp-r10-code-run";
    std::error_code failure;
    std::filesystem::remove_all(folder, failure);
    writeFile(folder / "library.ts", library);
    auto context = gs::bp::readContext(folder, "logic.gsbp", bp_test::api(), &bp_test::labels());
    std::filesystem::remove_all(folder, failure);
    return context;
}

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

nlohmann::json bpfile(nlohmann::json variables, nlohmann::json nodes, nlohmann::json wires)
{
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "profile"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({nlohmann::json{{"id", "g1"},
                                                             {"kind", "event"},
                                                             {"name", "Events"},
                                                             {"nodes", std::move(nodes)},
                                                             {"wires", std::move(wires)},
                                                             {"comments", nlohmann::json::array()}}})}};
}

nlohmann::json logNode(std::string id, std::string text)
{
    return bpn(std::move(id), "call.api", {{"member", "log.info"}},
               {{"values", nlohmann::json::array({std::move(text)})}});
}

std::string compiled(const nlohmann::json& file, const gs::bp::Context& context)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), context, gs::bp::CompileOptions{.module = "logic.gsbp"});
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
            text += "|";
        }
        text += line;
    }
    return text;
}

struct Run {
    std::vector<std::string> logs;
    bool failed = false;
};

Run runBlueprint(const gs::bp::Context& context, const nlohmann::json& file)
{
    Harness harness;
    harness.load(compiled(file, context));
    harness.runTimers();
    return Run{.logs = harness.logs(), .failed = harness.failed()};
}

}

TEST_CASE("R10: a numeric code enum reaches the right switch exit at run time")
{
    const std::shared_ptr<gs::bp::Context> context = codeContext("export enum Mode { Easy, Hard }\n");
    const nlohmann::json file = bpfile(
        nlohmann::json::array(),
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "flow.switch", {{"on", "enum:code:Mode"}}),
                               logNode("n3", "easy"),
                               logNode("n4", "hard"),
                               logNode("n5", "other"),
                               bpn("n6", "enum.value", {{"enum", "code:Mode"}, {"option", "Hard"}})}),
        nlohmann::json::array({bpw("n1", "then", "n2", "exec"), bpw("n2", "c0", "n3", "exec"),
                               bpw("n2", "c1", "n4", "exec"), bpw("n2", "default", "n5", "exec"),
                               bpw("n6", "value", "n2", "value")}));
    const Run run = runBlueprint(*context, file);
    CHECK_FALSE(run.failed);
    CHECK(joined(run.logs) == "hard");
}

TEST_CASE("R10: a string code enum carries the text TypeScript gives it")
{
    const std::shared_ptr<gs::bp::Context> context =
        codeContext("export enum Weapon { Rifle = \"rifle\", Bow = \"bow\" }\n");
    const nlohmann::json file = bpfile(
        nlohmann::json::array(),
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "compare.equal", nlohmann::json::object(), {{"b", "bow"}}),
                               bpn("n3", "flow.branch"),
                               logNode("n4", "same"),
                               logNode("n5", "other"),
                               bpn("n6", "enum.value", {{"enum", "code:Weapon"}, {"option", "Bow"}})}),
        nlohmann::json::array({bpw("n1", "then", "n3", "exec"), bpw("n2", "result", "n3", "condition"),
                               bpw("n3", "true", "n4", "exec"), bpw("n3", "false", "n5", "exec"),
                               bpw("n6", "value", "n2", "a")}));
    const Run run = runBlueprint(*context, file);
    CHECK_FALSE(run.failed);
    CHECK(joined(run.logs) == "same");
}

TEST_CASE("R10: a code enum converted to an int keeps the number it was declared with")
{
    const std::shared_ptr<gs::bp::Context> context = codeContext("export enum Rank { Low = 5, High = 9 }\n");
    const nlohmann::json file = bpfile(
        nlohmann::json::array(),
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "convert", {{"from", "enum:code:Rank"}, {"to", "int"}}),
                               bpn("n3", "compare.equal", nlohmann::json::object(), {{"b", 9}}),
                               bpn("n4", "flow.branch"),
                               logNode("n5", "nine"),
                               logNode("n6", "other"),
                               bpn("n7", "enum.value", {{"enum", "code:Rank"}, {"option", "High"}})}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n3", "result", "n4", "condition"),
                               bpw("n4", "true", "n5", "exec"), bpw("n4", "false", "n6", "exec"),
                               bpw("n7", "value", "n2", "value"), bpw("n2", "result", "n3", "a")}));
    const Run run = runBlueprint(*context, file);
    CHECK_FALSE(run.failed);
    CHECK(joined(run.logs) == "nine");
}

TEST_CASE("R10: a code enum converted to text gives the name of its option")
{
    const std::shared_ptr<gs::bp::Context> context =
        codeContext("export enum Weapon { Rifle = \"rifle\", Bow = \"bow\" }\n");
    const nlohmann::json file = bpfile(
        nlohmann::json::array(),
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "convert", {{"from", "enum:code:Weapon"}, {"to", "text"}}),
                               bpn("n3", "compare.equal", nlohmann::json::object(), {{"b", "Bow"}}),
                               bpn("n4", "flow.branch"),
                               logNode("n5", "name"),
                               logNode("n6", "other"),
                               bpn("n7", "enum.value", {{"enum", "code:Weapon"}, {"option", "Bow"}})}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n3", "result", "n4", "condition"),
                               bpw("n4", "true", "n5", "exec"), bpw("n4", "false", "n6", "exec"),
                               bpw("n7", "value", "n2", "value"), bpw("n2", "result", "n3", "a")}));
    const Run run = runBlueprint(*context, file);
    CHECK_FALSE(run.failed);
    CHECK(joined(run.logs) == "name");
}

TEST_CASE("R10: text converted to a code enum gives the value the enum declares")
{
    const std::shared_ptr<gs::bp::Context> context = codeContext("export enum Mode { Easy, Hard }\n");
    const nlohmann::json file = bpfile(
        nlohmann::json::array(),
        nlohmann::json::array({bpn("n1", "event.load", nlohmann::json::object(), nlohmann::json::object()),
                               bpn("n2", "convert", {{"from", "text"}, {"to", "enum:code:Mode"}},
                                   {{"value", "Hard"}}),
                               bpn("n3", "compare.equal"),
                               bpn("n4", "flow.branch"),
                               logNode("n5", "hard"),
                               logNode("n6", "other"),
                               bpn("n7", "enum.value", {{"enum", "code:Mode"}, {"option", "Hard"}})}),
        nlohmann::json::array({bpw("n1", "then", "n4", "exec"), bpw("n3", "result", "n4", "condition"),
                               bpw("n4", "true", "n5", "exec"), bpw("n4", "false", "n6", "exec"),
                               bpw("n2", "result", "n3", "a"), bpw("n7", "value", "n3", "b")}));
    const Run run = runBlueprint(*context, file);
    CHECK_FALSE(run.failed);
    CHECK(joined(run.logs) == "hard");
}

TEST_CASE("R10: a code structure is a plain object when the logic runs")
{
    const std::shared_ptr<gs::bp::Context> context = codeContext(
        "export interface Loot { name: string; count: number; rare?: boolean }\n");
    const nlohmann::json file = bpfile(
        nlohmann::json::array(),
        nlohmann::json::array({bpn("n1", "event.load"),
                               bpn("n2", "struct.make", {{"struct", "code:Loot"}},
                                   {{"name", "sword"}, {"count", 3}, {"rare", true}}),
                               bpn("n3", "struct.break", {{"struct", "code:Loot"}}),
                               bpn("n4", "compare.equal", nlohmann::json::object(), {{"b", "sword"}}),
                               bpn("n5", "flow.branch"),
                               logNode("n6", "same"),
                               logNode("n7", "other")}),
        nlohmann::json::array({bpw("n1", "then", "n5", "exec"), bpw("n2", "value", "n3", "value"),
                               bpw("n3", "name", "n4", "a"), bpw("n4", "result", "n5", "condition"),
                               bpw("n5", "true", "n6", "exec"), bpw("n5", "false", "n7", "exec")}));
    const Run run = runBlueprint(*context, file);
    CHECK_FALSE(run.failed);
    CHECK(joined(run.logs) == "same");
}
