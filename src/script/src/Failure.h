#pragma once

#include <exception>
#include <new>
#include <string>
#include <string_view>

namespace gs::script::detail {

[[nodiscard]] inline std::string exceptionText(std::exception_ptr failure) noexcept
{
    try {
        if (failure != nullptr) {
            std::rethrow_exception(failure);
        }
    } catch (const std::bad_alloc&) {
        return "it ran out of memory";
    } catch (const std::exception& error) {
        return error.what();
    } catch (...) {
        return "an unknown exception";
    }
    return {};
}

[[nodiscard]] inline std::string describeFailure(std::string_view stage,
                                                 std::exception_ptr failure = std::current_exception()) noexcept
{
    std::string text(stage);
    const std::string what = exceptionText(failure);
    if (!what.empty()) {
        text += ": ";
        text += what;
    }
    return text;
}

}