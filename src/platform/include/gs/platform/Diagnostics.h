#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gs::platform {

struct StackFrame {
    std::string module;
    std::uint64_t moduleOffset = 0;
    std::uint64_t address = 0;
    std::string symbol;
    std::uint64_t symbolOffset = 0;
};

[[nodiscard]] std::uint32_t currentThreadId() noexcept;

void prepareStackWalk() noexcept;

[[nodiscard]] std::vector<StackFrame> stackOfThread(std::uint32_t threadId, std::size_t limit);

}
