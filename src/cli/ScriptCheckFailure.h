#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace gs::cli {

constexpr unsigned long kCompilerBudgetSeconds = 180;

struct CompilerRun {
    unsigned long exitCode = 0;
    std::string output;
    bool timedOut = false;
};

struct CheckProblem {
    std::string code;
    std::string message;
};

[[nodiscard]] std::optional<CheckProblem> compilerFailureOf(const CompilerRun& run, std::size_t parsedProblems);

}