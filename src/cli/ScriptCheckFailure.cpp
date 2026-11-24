#include "ScriptCheckFailure.h"

#include <format>
#include <string>

namespace gs::cli {

namespace {

std::string trailingLine(const std::string& output)
{
    std::string last;
    std::size_t start = 0;
    while (start < output.size()) {
        std::size_t end = output.find('\n', start);
        if (end == std::string::npos) {
            end = output.size();
        }
        std::string line = output.substr(start, end - start);
        std::erase(line, '\r');
        if (!line.empty()) {
            last = std::move(line);
        }
        start = end + 1;
    }
    return last;
}

}

std::optional<CheckProblem> compilerFailureOf(const CompilerRun& run, std::size_t parsedProblems)
{
    if (run.timedOut) {
        return CheckProblem{.code = "GS-CHECK-013",
                            .message = std::format("the TypeScript compiler did not finish within {} seconds",
                                                   kCompilerBudgetSeconds),
                            .arguments = {std::to_string(kCompilerBudgetSeconds)}};
    }
    if (run.exitCode != 0 && parsedProblems == 0) {
        return CheckProblem{.code = "GS-CHECK-012",
                            .message = std::format("the TypeScript compiler failed (exit code {}): {}",
                                                   run.exitCode, trailingLine(run.output)),
                            .arguments = {std::to_string(run.exitCode), trailingLine(run.output)}};
    }
    return std::nullopt;
}

}
