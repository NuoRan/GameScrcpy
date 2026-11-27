#include "gs/platform/WindowFrame.h"

#include <windows.h>

#include <dwmapi.h>

namespace gs::platform {

bool placeWindowFrame(std::uintptr_t window, int x, int y, int width, int height) noexcept
{
    const auto hwnd = reinterpret_cast<HWND>(window);
    if (hwnd == nullptr || width <= 0 || height <= 0) {
        return false;
    }
    RECT bounds{};
    RECT outer{};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))) ||
        !GetWindowRect(hwnd, &outer)) {
        return false;
    }
    const int left = bounds.left - outer.left;
    const int top = bounds.top - outer.top;
    const int right = outer.right - bounds.right;
    const int bottom = outer.bottom - bounds.bottom;
    return SetWindowPos(hwnd, nullptr, x - left, y - top, width + left + right, height + top + bottom,
                        SWP_NOZORDER | SWP_NOACTIVATE) != FALSE;
}

}