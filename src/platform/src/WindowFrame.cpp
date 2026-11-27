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

bool frameOf(const RECT& bounds, const RECT& outer, int x, int y, int width, int height, RECT& frame)
{
    const LONG left = bounds.left - outer.left;
    const LONG top = bounds.top - outer.top;
    frame.left = x - left;
    frame.top = y - top;
    frame.right = frame.left + width + left + (outer.right - bounds.right);
    frame.bottom = frame.top + height + top + (outer.bottom - bounds.bottom);
    return frame.right > frame.left && frame.bottom > frame.top;
}

bool placedExactly(const HWND hwnd, const RECT& frame)
{
    RECT moved{};
    return GetWindowRect(hwnd, &moved) && moved.left == frame.left && moved.top == frame.top &&
           moved.right == frame.right && moved.bottom == frame.bottom;
}

}

bool placeWindowFrame(std::uintptr_t window, int x, int y, int width, int height) noexcept
{
    const auto hwnd = reinterpret_cast<HWND>(window);
    if (hwnd == nullptr || width <= 0 || height <= 0) {
        return false;
    }
    RECT bounds{};
    RECT outer{};
    RECT frame{};
    if (!frameBorder(hwnd, bounds, outer) || !frameOf(bounds, outer, x, y, width, height, frame)) {
        return false;
    }
    if (!SetWindowPos(hwnd, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                      SWP_NOZORDER | SWP_NOACTIVATE)) {
        return false;
    }
    if (placedExactly(hwnd, frame)) {
        return true;
    }
    if (!frameBorder(hwnd, bounds, outer) || !frameOf(bounds, outer, x, y, width, height, frame)) {
        return false;
    }
    if (!SetWindowPos(hwnd, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                      SWP_NOZORDER | SWP_NOACTIVATE)) {
        return false;
    }
    return placedExactly(hwnd, frame);
}

}
