#include <gs/codedebug/Instrument.h>
#include <gs/script/EventEntries.h>
#include <gs/tsstrip/Strip.h>

#include <quickjs.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

using namespace gs::codedebug;

namespace {

class Js
{
public:
    Js() : m_runtime(JS_NewRuntime()), m_context(JS_NewContext(m_runtime)) {}
    ~Js()
    {
        JS_FreeContext(m_context);
        JS_FreeRuntime(m_runtime);
    }
    Js(const Js&) = delete;
    Js& operator=(const Js&) = delete;

    std::string run(const std::string& code, int flags, const char* name = "fixture.js")
    {
        const JSValue value = JS_Eval(m_context, code.c_str(), code.size(), name, flags);
        std::string problem;
        if (JS_IsException(value)) {
            const JSValue error = JS_GetException(m_context);
            const char* text = JS_ToCString(m_context, error);
            problem = text != nullptr ? text : "exception";
            JS_FreeCString(m_context, text);
            JS_FreeValue(m_context, error);
        }
        JS_FreeValue(m_context, value);
        return problem;
    }

    void settle()
    {
        JSContext* context = nullptr;
        while (JS_ExecutePendingJob(m_runtime, &context) > 0) {
        }
    }

    std::string text(const std::string& expression)
    {
        const JSValue value = JS_Eval(m_context, expression.c_str(), expression.size(), "read.js", JS_EVAL_TYPE_GLOBAL);
        const char* text = JS_ToCString(m_context, value);
        std::string out = text != nullptr ? text : std::string();
        JS_FreeCString(m_context, text);
        JS_FreeValue(m_context, value);
        return out;
    }

private:
    JSRuntime* m_runtime;
    JSContext* m_context;
};

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string lf(std::string text)
{
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n') {
            continue;
        }
        out.push_back(text[i]);
    }
    return out;
}

std::size_t lineCount(std::string_view text)
{
    return static_cast<std::size_t>(std::ranges::count(text, '\n')) + 1;
}

std::vector<std::filesystem::path> sources()
{
    std::vector<std::filesystem::path> found;
    for (const auto& root : {std::filesystem::path(GS_CODEDEBUG_DATA_DIR), std::filesystem::path(GS_EXAMPLES_DIR),
                             std::filesystem::path(GS_SCRIPTS_DATA_DIR)}) {
        if (!std::filesystem::exists(root)) {
            continue;
        }
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
            if (entry.is_regular_file() && entry.path().extension() == ".ts") {
                found.push_back(entry.path());
            }
        }
    }
    return found;
}

const Probe* probeAt(const Instrumented& result, std::string_view position)
{
    for (const Probe& probe : result.probes) {
        if (probe.position == position) {
            return &probe;
        }
    }
    return nullptr;
}

constexpr std::string_view kPrelude = R"(const calls = [];
globalThis.__gs = {
  probe(at, values) { calls.push("probe " + at + " " + Object.keys(values).sort().join(",")); return at === "11:10"; },
  pause(at) { calls.push("pause " + at); return Promise.resolve(); },
  enter(at) { calls.push("enter " + at); return at; },
  exit(frame) { calls.push("exit " + frame); },
};
globalThis.keys = { F: { onTap(h) { h({}); } }, G: { onTap(h) { h({}); } } };
globalThis.log = { info() {} };
globalThis.sleep = () => Promise.resolve();
)";

constexpr std::string_view kRun = R"(function pick(n) {
  let total = 0
  if (n > 1) total = 10
  else total = 1
  while (n > 0) n--
  return total
}
keys.F.onTap(() => log.info(pick(2)))
keys.G.onTap(async (e) => {
  const v = pick(0)
  if (v) await sleep(1)
  for (const x of [1, 2]) log.info(x)
})
)";

}

const std::vector<std::string> kTestGlobals = {"every", "after"};
const std::vector<std::string> kTestMembers = {"onTap", "onPress", "whileHeld", "on", "watch"};
const EventEntries kEvents{kTestGlobals, kTestMembers};

TEST_CASE("BP-040 instrumented fixtures keep their lines and still compile")
{
    std::size_t checked = 0;
    for (const std::filesystem::path& path : sources()) {
        CAPTURE(path.string());
        const std::string source = lf(readFile(path));
        const gs::script::EventEntryNames names = gs::script::eventEntryNames();
        const Instrumented result = instrument(source, {names.globals, names.members});
        CHECK(lineCount(result.javascript) == lineCount(source));
        const std::string plain = gs::tsstrip::strip(source, gs::tsstrip::Offsets::Bytes).javascript;
        Js js;
        if (!js.run(plain, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY).empty()) {
            continue;
        }
        Js again;
        CHECK(again.run(result.javascript, JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY) == "");
        CHECK(result.problems.empty());
        ++checked;
    }
    CHECK(checked >= 6);
}

TEST_CASE("BP-041 probes, pauses and frames run in order through branches, loops and arrows")
{
    const Instrumented result = instrument(kRun, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(lineCount(result.javascript) == lineCount(kRun));
    Js js;
    REQUIRE(js.run(std::string(kPrelude), JS_EVAL_TYPE_GLOBAL, "prelude.js") == "");
    REQUIRE(js.run(result.javascript, JS_EVAL_TYPE_GLOBAL) == "");
    js.settle();
    CHECK(js.text("calls.join('\\n')")
          == "probe 8:1 \n"
             "enter 8:14\n"
             "probe 8:20 \n"
             "enter 1:1\n"
             "probe 2:3 n\n"
             "probe 3:3 n,total\n"
             "probe 3:14 n,total\n"
             "probe 5:3 n,total\n"
             "probe 5:17 n,total\n"
             "probe 5:17 n,total\n"
             "probe 6:3 n,total\n"
             "exit 1:1\n"
             "exit 8:14\n"
             "probe 9:1 \n"
             "enter 9:14\n"
             "probe 10:3 e\n"
             "enter 1:1\n"
             "probe 2:3 n\n"
             "probe 3:3 n,total\n"
             "probe 4:8 n,total\n"
             "probe 5:3 n,total\n"
             "probe 6:3 n,total\n"
             "exit 1:1\n"
             "probe 11:3 e,v\n"
             "probe 11:10 e,v\n"
             "pause 11:10\n"
             "probe 12:3 e,v\n"
             "probe 12:27 e,v,x\n"
             "probe 12:27 e,v,x\n"
             "exit 9:14");
    const Probe* functionEntry = probeAt(result, "1:1");
    REQUIRE(functionEntry != nullptr);
    CHECK(functionEntry->kind == "entry");
    CHECK_FALSE(functionEntry->async);
    const Probe* wait = probeAt(result, "11:10");
    REQUIRE(wait != nullptr);
    CHECK(wait->kind == "statement");
    CHECK(wait->async);
    const Probe* assignment = probeAt(result, "3:14");
    REQUIRE(assignment != nullptr);
    CHECK(assignment->kind == "statement");
    CHECK_FALSE(assignment->async);
}

TEST_CASE("BP-042 every stop has a probe and a stop needs an async body")
{
    const Instrumented result = instrument(kRun, kEvents);
    REQUIRE(result.problems.empty());
    const Probe* wait = probeAt(result, "11:10");
    REQUIRE(wait != nullptr);
    CHECK(wait->kind == "statement");
    CHECK(wait->async);
    const Probe* assignment = probeAt(result, "3:14");
    REQUIRE(assignment != nullptr);
    CHECK(assignment->kind == "statement");
    CHECK_FALSE(assignment->async);
    const Probe* entry = probeAt(result, "8:14");
    REQUIRE(entry != nullptr);
    CHECK(entry->kind == "entry");
    CHECK_FALSE(entry->async);
    const std::size_t entries = static_cast<std::size_t>(
        std::ranges::count_if(result.probes, [](const Probe& probe) { return probe.kind == "entry"; }));
    CHECK(entries == 3);
}

TEST_CASE("R10: a non-async function gets probes but no way to pause")
{
    const std::string source = "function step(n) {\n  let total = n\n  total = total + 1\n  return total\n}\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(result.javascript.find("__gs.enter(\"1:1\")") != std::string::npos);
    CHECK(result.javascript.find("__gs.exit(__gsf)") != std::string::npos);
    CHECK(result.javascript.find("__gs.probe(\"2:3\",{n})") != std::string::npos);
    CHECK(result.javascript.find("__gs.probe(\"3:3\",{n,total})") != std::string::npos);
    CHECK(result.javascript.find("__gs.pause") == std::string::npos);
    CHECK(result.javascript.find("await") == std::string::npos);
    CHECK(lineCount(result.javascript) == lineCount(source));
}

TEST_CASE("R10: an arrow with an expression body gets the entry wrapper")
{
    const std::string source = "keys.F.onTap(() => log.info(\"go\"));\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(result.javascript.find("__gs.probe(\"1:1\",{})") != std::string::npos);
    CHECK(result.javascript.find("__gs.enter(\"1:14\")") != std::string::npos);
    CHECK(result.javascript.find("{const __gsf=__gs.enter(\"1:14\");try{__gs.probe(\"1:20\",{});return (")
          != std::string::npos);
    CHECK(result.javascript.find(")}finally{__gs.exit(__gsf)}}") != std::string::npos);
    const Probe* entry = probeAt(result, "1:14");
    REQUIRE(entry != nullptr);
    CHECK(entry->kind == "entry");
    CHECK_FALSE(entry->async);
    const Probe* statement = probeAt(result, "1:20");
    REQUIRE(statement != nullptr);
    CHECK(statement->kind == "statement");
}

TEST_CASE("R10: a single-statement if and loop body get braces")
{
    const std::string source = "async function walk(n) {\n  if (n > 0) await sleep(1)\n  while (n > 0) n--\n}\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(result.javascript.find("if (n > 0) {if(__gs.probe(\"2:14\",{n}))await __gs.pause(\"2:14\");await sleep(1)}")
          != std::string::npos);
    CHECK(result.javascript.find("while (n > 0) {if(__gs.probe(\"3:17\",{n}))await __gs.pause(\"3:17\");n--}")
          != std::string::npos);
    CHECK(result.javascript.find("__gs.enter(\"1:1\")") != std::string::npos);
    CHECK(lineCount(result.javascript) == lineCount(source));
}

TEST_CASE("R10: statements at the top level of a module get probes")
{
    const std::string source = "import { log } from \"gamescrcpy\";\nlog.info(\"one\");\nconst answer = 42;\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(result.javascript.find("__gs.probe(\"2:1\",{})") != std::string::npos);
    CHECK(result.javascript.find("__gs.probe(\"3:1\",{})") != std::string::npos);
    CHECK(result.javascript.find("__gs.probe(\"1:1\"") == std::string::npos);
    CHECK(result.javascript.find("__gs.enter") == std::string::npos);
    CHECK(lineCount(result.javascript) == lineCount(source));
}

TEST_CASE("R10: a vision.find and the check right after it are one stop")
{
    const std::string source =
        "const found = await vision.find(\"res/x.png\");\nif (found) {\n  await touch.tap(found.x, found.y);\n}\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(probeAt(result, "1:1") != nullptr);
    CHECK(probeAt(result, "2:1") == nullptr);
    const Probe* body = probeAt(result, "3:3");
    REQUIRE(body != nullptr);
    CHECK(body->kind == "statement");
    CHECK(lineCount(result.javascript) == lineCount(source));
}

TEST_CASE("R10: a setup that only registers handlers gets no frame of its own")
{
    const std::string source = "export default class Burst extends Component {\n"
                               "    setup() {\n"
                               "        this.props.key.onPress(async () => {\n"
                               "            await tap();\n"
                               "        });\n"
                               "    }\n"
                               "}\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE(result.problems.empty());
    CHECK(probeAt(result, "2:10") == nullptr);
    CHECK(result.javascript.find("__gs.enter(\"2:10\")") == std::string::npos);
    CHECK(result.javascript.find("setup() {const __gsf") == std::string::npos);
    const Probe* entry = probeAt(result, "3:32");
    REQUIRE(entry != nullptr);
    CHECK(entry->kind == "entry");
    CHECK(entry->async);
    CHECK(probeAt(result, "4:13") != nullptr);
    CHECK(result.javascript.find("__gs.exit(__gsf)") != std::string::npos);
}

TEST_CASE("R10: a handler passed to an extension-only registrar is left alone")
{
    const std::string source = "ext.provide(\"x\", async () => {\n    run();\n});\n";
    const gs::script::EventEntryNames names = gs::script::eventEntryNames();
    const Instrumented result = instrument(source, {names.globals, names.members});
    REQUIRE(result.problems.empty());
    CHECK(result.javascript.find("__gs.probe(\"1:1\",{})") != std::string::npos);
    CHECK(result.javascript.find("__gs.enter") == std::string::npos);
    CHECK(result.javascript.find("__gs.exit") == std::string::npos);
    CHECK(result.javascript.find("__gs.probe(\"2:5\"") == std::string::npos);
    CHECK(probeAt(result, "2:5") == nullptr);
    CHECK(lineCount(result.javascript) == lineCount(source));
}

TEST_CASE("R10: a file that does not parse returns problems and the stripped JavaScript")
{
    const std::string source = "function broken( {\n  return 1\n}\n";
    const Instrumented result = instrument(source, kEvents);
    REQUIRE_FALSE(result.problems.empty());
    CHECK(result.problems.front().starts_with("line "));
    CHECK(result.javascript == gs::tsstrip::strip(source, gs::tsstrip::Offsets::Bytes).javascript);
    CHECK(result.javascript.find("__gs.probe") == std::string::npos);
    CHECK(result.probes.empty());
}

TEST_CASE("R10: every event entry of the script API table is instrumented")
{
    const gs::script::EventEntryNames names = gs::script::eventEntryNames();
    REQUIRE_FALSE(names.globals.empty());
    REQUIRE_FALSE(names.members.empty());
    const EventEntries events{names.globals, names.members};
    for (const std::string& name : names.globals) {
        CAPTURE(name);
        const std::string source = name + "(() => {\n  hit();\n});\n";
        const Instrumented result = instrument(source, events);
        REQUIRE(result.problems.empty());
        CHECK(probeAt(result, "2:3") != nullptr);
    }
    for (const std::string& name : names.members) {
        CAPTURE(name);
        const std::string source = "target." + name + "(() => {\n  hit();\n});\n";
        const Instrumented result = instrument(source, events);
        REQUIRE(result.problems.empty());
        CHECK(probeAt(result, "2:3") != nullptr);
    }
    CHECK(std::ranges::find(names.members, std::string("onPress")) != names.members.end());
    CHECK(std::ranges::find(names.members, std::string("whileHeld")) != names.members.end());
    CHECK(std::ranges::find(names.members, std::string("watch")) != names.members.end());
    CHECK(std::ranges::find(names.globals, std::string("every")) != names.globals.end());
    CHECK(std::ranges::find(names.globals, std::string("after")) != names.globals.end());
    CHECK(std::ranges::find(names.members, std::string("provide")) == names.members.end());
}

TEST_CASE("R12: the instrumenter names a function as a task step only when the steps are recorded")
{
    const std::string source = "function farm() {\n  hit();\n}\nfarm();\n";
    const Instrumented plain = instrument(source, kEvents);
    REQUIRE(plain.problems.empty());
    CHECK(plain.javascript.find("__gs.named(") == std::string::npos);

    const Instrumented named = instrument(source, kEvents, true);
    REQUIRE(named.problems.empty());
    CHECK(named.javascript.find("__gs.named(") != std::string::npos);
    CHECK(named.javascript.find(R"(,"farm");)") != std::string::npos);
    CHECK(lineCount(named.javascript) == lineCount(source));
}

TEST_CASE("R12: a class method is named as a task step by its member name, and a callback inside it is not")
{
    const std::string source = "export default class Steps extends Task {\n"
                               "  async run() {\n"
                               "    [1, 2].forEach(() => {\n"
                               "      hit();\n"
                               "    });\n"
                               "  }\n"
                               "}\n";
    const Instrumented named = instrument(source, kEvents, true);
    REQUIRE(named.problems.empty());
    const std::string marker = R"(,"run");)";
    const std::size_t first = named.javascript.find(marker);
    CHECK(first != std::string::npos);
    CHECK(named.javascript.find(marker, first + 1) == std::string::npos);
    CHECK(lineCount(named.javascript) == lineCount(source));
}
