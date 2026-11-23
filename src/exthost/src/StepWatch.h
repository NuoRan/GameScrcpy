#pragma once

#include <chrono>
#include <cstdint>

namespace gs::exthost::detail {

struct StepWatch
{
    std::uint64_t count = 0;
    std::chrono::steady_clock::time_point lastLine{};
    bool lineWritten = false;

    [[nodiscard]] bool note(std::chrono::steady_clock::time_point now, std::chrono::seconds window) noexcept
    {
        ++count;
        if (lineWritten && now - lastLine < window) {
            return false;
        }
        lineWritten = true;
        lastLine = now;
        return true;
    }
};

}
