#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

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
    std::vector<std::string> arguments;
};

[[nodiscard]] std::optional<CheckProblem> compilerFailureOf(const CompilerRun& run, std::size_t parsedProblems);

}
