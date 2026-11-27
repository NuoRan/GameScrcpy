#pragma once

namespace gs::platform {

[[nodiscard]] bool systemAnimationsOn() noexcept;
[[nodiscard]] bool systemTransparencyOn() noexcept;
[[nodiscard]] bool uiAutomationClientsListening() noexcept;

}