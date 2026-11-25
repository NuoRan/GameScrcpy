#include "gs/platform/WindowFrame.h"

#include <windows.h>

namespace gs::platform {

namespace {

std::intptr_t defaultProcedure(std::uintptr_t window, unsigned message, std::uintptr_t wParam,
                               std::intptr_t lParam)
{
    return DefWindowProcW(reinterpret_cast<HWND>(window), message, wParam, lParam);
}

}

std::optional<std::intptr_t> keepFrameActive(const void* message, std::uintptr_t window,
                                             WindowProcedure procedure) noexcept
{
    const auto* msg = static_cast<const MSG*>(message);
    if (msg == nullptr || window == 0 || reinterpret_cast<std::uintptr_t>(msg->hwnd) != window ||
        msg->message != WM_NCACTIVATE) {
        return std::nullopt;
    }
    (procedure != nullptr ? procedure : defaultProcedure)(window, WM_NCACTIVATE, TRUE, msg->lParam);
    return TRUE;
}

void showFrameActivation(std::uintptr_t window, bool alwaysActive) noexcept
{
    const auto handle = reinterpret_cast<HWND>(window);
    if (handle == nullptr) {
        return;
    }
    DefWindowProcW(handle, WM_NCACTIVATE, (alwaysActive || GetActiveWindow() == handle) ? TRUE : FALSE, 0);
}

}
