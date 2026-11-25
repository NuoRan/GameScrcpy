#pragma once

#include <cstdint>
#include <optional>

namespace gs::platform {

using WindowProcedure = std::intptr_t (*)(std::uintptr_t window, unsigned message, std::uintptr_t wParam,
                                          std::intptr_t lParam);

[[nodiscard]] std::optional<std::intptr_t> keepFrameActive(const void* message, std::uintptr_t window,
                                                           WindowProcedure procedure = nullptr) noexcept;
void showFrameActivation(std::uintptr_t window, bool alwaysActive) noexcept;

}
