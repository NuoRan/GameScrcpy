#pragma once

#include <gs/platform/DesktopWallpaper.h>

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QString>

#include <chrono>
#include <cstdint>

namespace gs::app {

enum class BackdropKind : std::uint8_t { Phone, Wallpaper, Studio, Solid };

[[nodiscard]] QString backdropKindName(BackdropKind kind);

[[nodiscard]] QRectF wallpaperPlacement(platform::WallpaperLayout layout, QSize wallpaper, QSize monitor, QRect desktop,
                                        QPoint monitorAt);
[[nodiscard]] QImage wallpaperOnMonitor(const QImage& wallpaper, platform::WallpaperLayout layout, QSize monitor,
                                        QRect desktop, QPoint monitorAt, QRgb colour, int longSide);
[[nodiscard]] double relativeLuma(QRgb colour) noexcept;
[[nodiscard]] double brightestLuma(const QImage& image) noexcept;
[[nodiscard]] QImage studioLight(int width, int height);

class BackdropThrottle
{
public:
    static constexpr auto kInterval = std::chrono::seconds(2);

    [[nodiscard]] bool offer(const QImage& image, std::chrono::steady_clock::time_point now);
    [[nodiscard]] const QImage& shown() const noexcept { return m_shown; }

private:
    QImage m_shown;
    std::chrono::steady_clock::time_point m_publishedAt{};
    bool m_hasShown = false;
};

}