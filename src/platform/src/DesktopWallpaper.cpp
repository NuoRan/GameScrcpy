#include "gs/platform/DesktopWallpaper.h"

#include <windows.h>
#include <shobjidl.h>

#include <string>
#include <string_view>

namespace gs::platform {

namespace {

WallpaperLayout layoutOf(DESKTOP_WALLPAPER_POSITION position) noexcept
{
    switch (position) {
    case DWPOS_CENTER:
        return WallpaperLayout::Center;
    case DWPOS_TILE:
        return WallpaperLayout::Tile;
    case DWPOS_STRETCH:
        return WallpaperLayout::Stretch;
    case DWPOS_FIT:
        return WallpaperLayout::Fit;
    case DWPOS_SPAN:
        return WallpaperLayout::Span;
    case DWPOS_FILL:
    default:
        return WallpaperLayout::Fill;
    }
}

WallpaperArea areaOf(const RECT& rect) noexcept
{
    return {.left = rect.left, .top = rect.top, .width = rect.right - rect.left, .height = rect.bottom - rect.top};
}

class ComScope
{
public:
    ComScope() : m_joined(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {}
    ~ComScope()
    {
        if (m_joined) {
            CoUninitialize();
        }
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool m_joined = false;
};

std::wstring monitorIdAt(IDesktopWallpaper& desktop, HMONITOR monitor)
{
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info) == FALSE) {
        return {};
    }
    UINT count = 0;
    if (FAILED(desktop.GetMonitorDevicePathCount(&count))) {
        return {};
    }
    for (UINT index = 0; index < count; ++index) {
        LPWSTR path = nullptr;
        if (FAILED(desktop.GetMonitorDevicePathAt(index, &path)) || path == nullptr) {
            continue;
        }
        const std::wstring id(path);
        CoTaskMemFree(path);
        RECT area{};
        if (FAILED(desktop.GetMonitorRECT(id.c_str(), &area))) {
            continue;
        }
        if (area.left == info.rcMonitor.left && area.top == info.rcMonitor.top && area.right == info.rcMonitor.right &&
            area.bottom == info.rcMonitor.bottom) {
            return id;
        }
    }
    return {};
}

class SystemWallpaperReader final : public WallpaperReader
{
public:
    [[nodiscard]] std::optional<WallpaperFacts> ofMonitor(std::uintptr_t monitor) const override
    {
        if (monitor == 0) {
            return std::nullopt;
        }
        ComScope com;
        IDesktopWallpaper* desktop = nullptr;
        if (FAILED(CoCreateInstance(CLSID_DesktopWallpaper, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&desktop))) ||
            desktop == nullptr) {
            return std::nullopt;
        }
        std::optional<WallpaperFacts> facts = read(*desktop, reinterpret_cast<HMONITOR>(monitor));
        desktop->Release();
        return facts;
    }

private:
    static std::optional<WallpaperFacts> read(IDesktopWallpaper& desktop, HMONITOR monitor)
    {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(monitor, &info) == FALSE) {
            return std::nullopt;
        }
        WallpaperFacts facts;
        facts.monitor = areaOf(info.rcMonitor);
        if (facts.monitor.width <= 0 || facts.monitor.height <= 0) {
            return std::nullopt;
        }
        RECT desktopArea{GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
                         GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                         GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
        if (desktopArea.right <= desktopArea.left || desktopArea.bottom <= desktopArea.top) {
            desktopArea = info.rcMonitor;
        }
        facts.desktop = areaOf(desktopArea);
        DESKTOP_WALLPAPER_POSITION position = DWPOS_FILL;
        if (SUCCEEDED(desktop.GetPosition(&position))) {
            facts.layout = layoutOf(position);
        }
        COLORREF colour = RGB(0, 0, 0);
        if (SUCCEEDED(desktop.GetBackgroundColor(&colour))) {
            facts.colour = RGB(GetRValue(colour), GetGValue(colour), GetBValue(colour));
        }
        const std::wstring monitorId = monitorIdAt(desktop, monitor);
        if (monitorId.empty()) {
            return facts;
        }
        LPWSTR file = nullptr;
        if (SUCCEEDED(desktop.GetWallpaper(monitorId.c_str(), &file)) && file != nullptr) {
            facts.file = std::wstring(file);
            CoTaskMemFree(file);
        }
        return facts;
    }
};

}

std::unique_ptr<WallpaperReader> makeWallpaperReader()
{
    return std::make_unique<SystemWallpaperReader>();
}

}