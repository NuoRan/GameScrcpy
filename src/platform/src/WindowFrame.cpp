#include "gs/platform/WindowFrame.h"

#include <windows.h>

#include <dwmapi.h>

namespace gs::platform {

namespace {

bool frameBorder(const HWND hwnd, RECT& bounds, RECT& outer)
{
    return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))) &&
           GetWindowRect(hwnd, &outer);
}

}

bool placeWindowFrame(std::uintptr_t window, int x, int y, int width, int height) noexcept
{
    const auto hwnd = reinterpret_cast<HWND>(window);
    if (hwnd == nullptr || width <= 0 || height <= 0) {
        return false;
    }
    if (!SetWindowPos(hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE)) {
        return false;
    }
    RECT bounds{};
    RECT outer{};
    if (!frameBorder(hwnd, bounds, outer)) {
        return false;
    }
    const LONG left = bounds.left - outer.left;
    const LONG top = bounds.top - outer.top;
    const LONG right = outer.right - bounds.right;
    const LONG bottom = outer.bottom - bounds.bottom;
    const LONG frameX = x - left;
    const LONG frameY = y - top;
    const LONG frameWidth = width + left + right;
    const LONG frameHeight = height + top + bottom;
    if (outer.left == frameX && outer.top == frameY && outer.right - outer.left == frameWidth &&
        outer.bottom - outer.top == frameHeight) {
        return true;
    }
    return SetWindowPos(hwnd, nullptr, frameX, frameY, frameWidth, frameHeight, SWP_NOZORDER | SWP_NOACTIVATE) != FALSE;
}

}