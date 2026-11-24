#include "ScriptCheckFailure.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

using gs::cli::CheckProblem;
using gs::cli::CompilerRun;
using gs::cli::compilerFailureOf;

TEST_CASE("R11: gs check blames the TypeScript compiler when it exits non-zero without a problem it can read")
{
    const CompilerRun run{.exitCode = 2, .output = "tsc: unknown option --nonsense\n", .timedOut = false};
    const std::optional<CheckProblem> failure = compilerFailureOf(run, 0);
    REQUIRE(failure.has_value());
    CHECK(failure->code == "GS-CHECK-012");
    CHECK(failure->message == "the TypeScript compiler failed (exit code 2): tsc: unknown option --nonsense");
}

TEST_CASE("R11: gs check keeps the problems a failing compiler did print, and adds nothing of its own")
{
    const CompilerRun run{.exitCode = 2, .output = "src/main.ts(3,5): error TS2304: Cannot find name 'x'.\n",
                          .timedOut = false};
    CHECK_FALSE(compilerFailureOf(run, 1).has_value());
}

TEST_CASE("R11: gs check reports a compiler that ran out of time")
{
    const CompilerRun run{.exitCode = 0, .output = "", .timedOut = true};
    const std::optional<CheckProblem> failure = compilerFailureOf(run, 0);
    REQUIRE(failure.has_value());
    CHECK(failure->code == "GS-CHECK-013");
    CHECK(failure->message == "the TypeScript compiler did not finish within 180 seconds");
}

TEST_CASE("R11: gs check stays quiet when the compiler says everything is fine")
{
    const CompilerRun run{.exitCode = 0, .output = "", .timedOut = false};
    CHECK_FALSE(compilerFailureOf(run, 0).has_value());
}
