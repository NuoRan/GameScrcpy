#include "gs/platform/WindowFrame.h"

#include <windows.h>

#include <dwmapi.h>

namespace gs::platform {

namespace {

struct Border {
    LONG left = 0;
    LONG top = 0;
    LONG right = 0;
    LONG bottom = 0;
};

bool visibleBorder(const HWND hwnd, Border& border)
{
    RECT bounds{};
    RECT outer{};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds))) ||
        !GetWindowRect(hwnd, &outer)) {
        return false;
    }
    border = {bounds.left - outer.left, bounds.top - outer.top, outer.right - bounds.right,
              outer.bottom - bounds.bottom};
    return true;
}

bool clientBorder(const HWND hwnd, Border& border)
{
    RECT outer{};
    RECT client{};
    POINT origin{};
    if (!GetWindowRect(hwnd, &outer) || !GetClientRect(hwnd, &client) || !ClientToScreen(hwnd, &origin)) {
        return false;
    }
    border = {origin.x - outer.left, origin.y - outer.top, outer.right - (origin.x + client.right),
              outer.bottom - (origin.y + client.bottom)};
    return true;
}

bool borderOf(const HWND hwnd, Border& border)
{
    if (visibleBorder(hwnd, border)) {
        return true;
    }
    return clientBorder(hwnd, border);
}

bool frameOf(const Border& border, int x, int y, int width, int height, RECT& frame)
{
    frame.left = x - border.left;
    frame.top = y - border.top;
    frame.right = frame.left + width + border.left + border.right;
    frame.bottom = frame.top + height + border.top + border.bottom;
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
    Border border{};
    RECT frame{};
    if (!borderOf(hwnd, border) || !frameOf(border, x, y, width, height, frame)) {
        return false;
    }
    if (!SetWindowPos(hwnd, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                      SWP_NOZORDER | SWP_NOACTIVATE)) {
        return false;
    }
    if (placedExactly(hwnd, frame)) {
        return true;
    }
    if (!borderOf(hwnd, border) || !frameOf(border, x, y, width, height, frame)) {
        return false;
    }
    if (!SetWindowPos(hwnd, nullptr, frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top,
                      SWP_NOZORDER | SWP_NOACTIVATE)) {
        return false;
    }
    return placedExactly(hwnd, frame);
}

}