#include "FailingServices.h"

#include "../script/src/Failure.h"

#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using gs::script::Report;
using gs::script::ReportKind;
using gs::script::ScriptHost;
using gs::script::ScriptId;
using gs::script::TaskId;
using gs::script::test::loadScript;
using gs::script::test::logged;
using gs::script::test::Recorder;
using gs::script::test::ScriptFolder;
using gs::script::test::taskEnded;
using gs::script::test::ThrowingServices;

namespace {

struct Rig {
    ScriptFolder folder;
    Recorder recorder;
    std::shared_ptr<ThrowingServices> services = std::make_shared<ThrowingServices>();
    std::unique_ptr<ScriptHost> host = std::make_unique<ScriptHost>(recorder.sink(), gs::script::Limits{}, services);

    ScriptId load(std::string_view main)
    {
        folder.write("main.js", main);
        ScriptId id = 0;
        const auto report = loadScript(*host, recorder, folder.source(), &id);
        REQUIRE(report.has_value());
        INFO(gs::script::describe(*report));
        REQUIRE(report->kind == ReportKind::ScriptLoaded);
        return id;
    }

    Report run(ScriptId script, const std::string& handler)
    {
        const TaskId task = host->start(script, handler);
        const auto ended = recorder.waitFor(taskEnded(task));
        REQUIRE(ended.has_value());
        return ended->report;
    }
};

bool mentions(const Report& report, std::string_view part)
{
    return report.message.find(part) != std::string::npos;
}

}

TEST_CASE("R11: a cancelled gesture that cannot be lifted reports which step failed and why")
{
    Rig rig;
    const ScriptId script = rig.load(R"js(export async function hold() {
    log.info("holding");
    await touch.tap(0.5, 0.5, 60000);
}
)js");
    const TaskId task = rig.host->start(script, "hold");
    REQUIRE(rig.recorder.waitFor(logged("holding", task)).has_value());
    rig.services->throwOnLift = true;
    rig.host->cancel(task);
    const auto ended = rig.recorder.waitFor(taskEnded(task));
    REQUIRE(ended.has_value());
    CHECK(ended->report.kind == ReportKind::TaskCancelled);
    const auto failure = rig.recorder.waitFor([](const Report& report) {
        return report.kind == ReportKind::Log && report.level == gs::log::Level::Warning &&
               report.message.find("could not be lifted") != std::string::npos;
    });
    REQUIRE(failure.has_value());
    CHECK(mentions(failure->report, "boom"));
    CHECK(rig.services->lifts() == 0);
}

TEST_CASE("R11: more unhandled rejections than the list holds are counted and reported instead of dropped")
{
    Rig rig;
    const ScriptId script = rig.load(R"js(export async function flood() {
    for (let at = 0; at < 300; at += 1) {
        Promise.reject(new Error("lost " + at));
    }
    await sleep(1);
}
)js");
    const Report ended = rig.run(script, "flood");
    CHECK(ended.kind == ReportKind::TaskFinished);
    const auto dropped = rig.recorder.waitFor([](const Report& report) {
        return report.kind == ReportKind::UnhandledRejection && report.level == gs::log::Level::Warning &&
               report.message.find("were not listed") != std::string::npos;
    });
    REQUIRE(dropped.has_value());
    CHECK(mentions(dropped->report, "44"));
}

TEST_CASE("R11: a failure that ends the script thread carries the exception's own words")
{
    using gs::script::detail::describeFailure;
    using gs::script::detail::exceptionText;
    CHECK(describeFailure("a script command failed", std::make_exception_ptr(std::runtime_error("boom"))) ==
          "a script command failed: boom");
    CHECK(describeFailure("a script timer failed", std::make_exception_ptr(std::bad_alloc{})) ==
          "a script timer failed: it ran out of memory");
    CHECK(describeFailure("a script timer failed", std::make_exception_ptr(7)) ==
          "a script timer failed: an unknown exception");
    CHECK(describeFailure("could not arm the script timer", nullptr) == "could not arm the script timer");
    CHECK(exceptionText(nullptr).empty());

    ScriptFolder folder;
    Recorder recorder;
    ScriptHost host(recorder.sink());
    REQUIRE(host.started());
    folder.write("main.js", "export function run() {}\n");
    ScriptId script = 0;
    REQUIRE(loadScript(host, recorder, folder.source(), &script).has_value());
    CHECK(host.problem().empty());
}