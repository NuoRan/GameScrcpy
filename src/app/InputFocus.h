#pragma once

namespace gs::app {

[[nodiscard]] constexpr bool inputFocused(bool prompting, bool popupOpen) noexcept
{
    return !prompting && !popupOpen;
}

}
