#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace gs::platform {

enum class WallpaperLayout : std::uint8_t { Center, Tile, Stretch, Fit, Fill, Span };

struct WallpaperArea {
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;

    friend bool operator==(const WallpaperArea&, const WallpaperArea&) = default;
};

struct WallpaperFacts {
    WallpaperLayout layout = WallpaperLayout::Fill;
    std::uint32_t colour = 0;
    WallpaperArea monitor;
    WallpaperArea desktop;
    std::wstring file;

    friend bool operator==(const WallpaperFacts&, const WallpaperFacts&) = default;
};

class WallpaperReader
{
public:
    virtual ~WallpaperReader() = default;

    [[nodiscard]] virtual std::optional<WallpaperFacts> ofMonitor(std::uintptr_t monitor) const = 0;
};

[[nodiscard]] std::unique_ptr<WallpaperReader> makeWallpaperReader();

}