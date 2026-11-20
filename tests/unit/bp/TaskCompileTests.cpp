#include "Fixture.h"

#include <gs/bp/Compile.h>
#include <gs/bp/Nodes.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace {

nlohmann::json taskFile(nlohmann::json variables)
{
    nlohmann::json task = {{"id", "n1"},
                           {"type", "event.task"},
                           {"x", 40},
                           {"y", 60},
                           {"data", nlohmann::json::object()},
                           {"values", nlohmann::json::object()},
                           {"comment", ""}};
    nlohmann::json graph = {{"id", "g1"},
                            {"kind", "event"},
                            {"name", "Started"},
                            {"nodes", nlohmann::json::array({task})},
                            {"wires", nlohmann::json::array()},
                            {"comments", nlohmann::json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", "task"},
            {"variables", std::move(variables)},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({graph})}};
}

std::string compiled(const nlohmann::json& file)
{
    const gs::bp::CompileResult result =
        gs::bp::compile(bp_test::parse(file.dump()), *bp_test::context("task.gsbp"),
                        gs::bp::CompileOptions{.module = "task.gsbp", .debug = false});
    REQUIRE(result.ok);
    return result.javascript;
}

nlohmann::json blueprintFile(std::string kind, nlohmann::json nodes, nlohmann::json wires)
{
    nlohmann::json graph = {{"id", "g1"},
                            {"kind", "event"},
                            {"name", "Started"},
                            {"nodes", std::move(nodes)},
                            {"wires", std::move(wires)},
                            {"comments", nlohmann::json::array()}};
    return {{"format", "gamescrcpy.blueprint"},
            {"version", 1},
            {"kind", std::move(kind)},
            {"variables", nlohmann::json::array()},
            {"structs", nlohmann::json::array()},
            {"enums", nlohmann::json::array()},
            {"dispatchers", nlohmann::json::array()},
            {"graphs", nlohmann::json::array({graph})}};
}

nlohmann::json progressFile(std::string kind, std::string text = "1 / 2")
{
    nlohmann::json nodes = nlohmann::json::array(
        {{{"id", "n1"}, {"type", "event.task"}, {"x", 40}, {"y", 60}, {"data", nlohmann::json::object()},
          {"values", nlohmann::json::object()}, {"comment", ""}},
         {{"id", "n2"}, {"type", "task.progress"}, {"x", 40}, {"y", 210}, {"data", nlohmann::json::object()},
          {"values", {{"text", std::move(text)}}}, {"comment", ""}}});
    nlohmann::json wires =
        nlohmann::json::array({{{"from", {"n1", "then"}}, {"to", {"n2", "exec"}}}});
    return blueprintFile(std::move(kind), std::move(nodes), std::move(wires));
}

}

TEST_CASE("R10: a task's editable variables become its params, with their labels and limits")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "waitMs"}, {"type", "int"}, {"default", 30000}, {"editable", true},
          {"label", "Wait up to (ms)"}, {"min", 1000}, {"max", 600000}},
         {{"id", "v2"}, {"name", "app"}, {"type", "text"}, {"default", "com.android.settings"}, {"editable", true},
          {"label", "App to open (package name)"}},
         {{"id", "v3"}, {"name", "deadline"}, {"type", "float"}, {"default", 0}}});
    const std::string javascript = compiled(taskFile(variables));
    CHECK(javascript.find("static params = {") != std::string::npos);
    CHECK(javascript.find("waitMs: globalThis.param.number(30000, { label: \"Wait up to (ms)\", min: 1000, max: "
                          "600000 }),") != std::string::npos);
    CHECK(javascript.find("app: globalThis.param.text(\"com.android.settings\", { label: \"App to open (package "
                          "name)\" }),") != std::string::npos);
    CHECK(javascript.find("waitMs = this.params[\"waitMs\"];") != std::string::npos);
    CHECK(javascript.find("app = this.params[\"app\"];") != std::string::npos);
    CHECK(javascript.find("deadline = this.params[\"deadline\"];") == std::string::npos);
    CHECK(javascript.find("deadline: globalThis.param") == std::string::npos);
}

TEST_CASE("R10: a task without editable variables declares no params")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "deadline"}, {"type", "float"}, {"default", 0}}});
    const std::string javascript = compiled(taskFile(variables));
    CHECK(javascript.find("static params = {};") != std::string::npos);
    CHECK(javascript.find("this.params") == std::string::npos);
}

TEST_CASE("R10: a task's point and region settings keep their defaults without becoming text")
{
    nlohmann::json variables = nlohmann::json::array(
        {{{"id", "v1"}, {"name", "place"}, {"type", "point"}, {"default", {{"x", 0.25}, {"y", 0.75}}},
          {"editable", true}},
         {{"id", "v2"}, {"name", "screen"}, {"type", "region"}, {"editable", true}}});
    const std::string javascript = compiled(taskFile(variables));
    CHECK(javascript.find("place: { value: { x: 0.25, y: 0.75 } },") != std::string::npos);
    CHECK(javascript.find("screen: { value: ") != std::string::npos);
    CHECK(javascript.find("place = this.params[\"place\"];") != std::string::npos);
}

TEST_CASE("R10: the task progress block has exec in and out and a required progress text")
{
    bp_test::KeyLabels labels;
    labels.texts["node:taskProgress"] = "Set Task Progress";
    labels.texts["pin:progressText"] = "Progress";
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("task.gsbp");
    context->labels = &labels;
    const gs::bp::Asset task = bp_test::parse(progressFile("task").dump());
    const gs::bp::Graph* graph = gs::bp::findGraph(task, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* node = gs::bp::findNode(*graph, "n2");
    REQUIRE(node != nullptr);
    const gs::bp::NodeSpec spec = gs::bp::specOf(task, *graph, *node, *context);
    CHECK(spec.known);
    CHECK(spec.title == "Set Task Progress");
    CHECK(spec.tone == gs::bp::Tone::Action);
    CHECK(spec.icon == "gauge");
    CHECK_FALSE(spec.pure);
    CHECK_FALSE(spec.latent);
    CHECK(spec.problem.empty());
    REQUIRE(spec.inputs.size() == 2);
    CHECK(spec.inputs[0].id == "exec");
    CHECK(spec.inputs[0].exec);
    CHECK(spec.inputs[1].id == "text");
    CHECK(spec.inputs[1].type == "text");
    CHECK(spec.inputs[1].label == "Progress");
    CHECK(spec.inputs[1].editor == "text");
    CHECK_FALSE(spec.inputs[1].optional);
    REQUIRE(spec.outputs.size() == 1);
    CHECK(spec.outputs[0].id == "then");
    CHECK(spec.outputs[0].exec);
}

TEST_CASE("R10: the task progress block is offered only in a task blueprint")
{
    bp_test::KeyLabels labels;
    labels.texts["node:taskProgress"] = "Set Task Progress";
    labels.texts["group:task"] = "Task";
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("task.gsbp");
    context->labels = &labels;
    const gs::bp::Asset task = bp_test::parse(progressFile("task").dump());
    const gs::bp::Graph* graph = gs::bp::findGraph(task, "g1");
    REQUIRE(graph != nullptr);
    const std::vector<gs::bp::CatalogEntry> offered = gs::bp::catalog(task, *graph, *context, "", "", "");
    const auto entry = std::find_if(offered.begin(), offered.end(),
                                    [](const gs::bp::CatalogEntry& each) { return each.id == "task.progress"; });
    REQUIRE(entry != offered.end());
    CHECK(entry->group == "task");
    CHECK(entry->groupTitle == "Task");
    CHECK(entry->title == "Set Task Progress");
    CHECK(entry->tone == gs::bp::Tone::Action);

    const gs::bp::Asset profile = bp_test::parse(progressFile("profile").dump());
    const gs::bp::Graph* profileGraph = gs::bp::findGraph(profile, "g1");
    REQUIRE(profileGraph != nullptr);
    const std::vector<gs::bp::CatalogEntry> others = gs::bp::catalog(profile, *profileGraph, *context, "", "", "");
    CHECK(std::none_of(others.begin(), others.end(),
                       [](const gs::bp::CatalogEntry& each) { return each.id == "task.progress"; }));
}

TEST_CASE("R10: the task progress block outside a task is refused with a reason")
{
    const std::shared_ptr<gs::bp::Context> context = bp_test::context("logic.gsbp");
    const gs::bp::Asset profile = bp_test::parse(progressFile("profile").dump());
    const gs::bp::Graph* graph = gs::bp::findGraph(profile, "g1");
    REQUIRE(graph != nullptr);
    const gs::bp::Node* node = gs::bp::findNode(*graph, "n2");
    REQUIRE(node != nullptr);
    CHECK_FALSE(gs::bp::specOf(profile, *graph, *node, *context).problem.empty());
    const std::vector<gs::bp::Diagnostic> problems = gs::bp::validate(profile, *context);
    const auto refused = std::find_if(problems.begin(), problems.end(),
                                      [](const gs::bp::Diagnostic& each) { return each.code == "bp.taskOnly"; });
    REQUIRE(refused != problems.end());
    CHECK(refused->severity == gs::bp::Severity::Error);
    CHECK(refused->graph == "g1");
    CHECK(refused->node == "n2");

    const std::shared_ptr<gs::bp::Context> taskContext = bp_test::context("task.gsbp");
    const gs::bp::Asset task = bp_test::parse(progressFile("task").dump());
    CHECK(gs::bp::validate(task, *taskContext).empty());
}

TEST_CASE("R10: the task progress block compiles to the taskProgress call")
{
    const std::string javascript = compiled(progressFile("task"));
    CHECK(javascript.find("__bp.progress(\"1 / 2\");") != std::string::npos);
}
