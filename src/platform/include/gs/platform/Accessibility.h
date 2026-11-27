#pragma once

#include <optional>

namespace gs::platform {

[[nodiscard]] bool systemAnimationsOn() noexcept;
[[nodiscard]] bool systemTransparencyOn() noexcept;
[[nodiscard]] std::optional<bool> uiAutomationClientsListening() noexcept;

}
