#include "BackdropSource.h"

#include <QBrush>
#include <QPainter>

#include <algorithm>
#include <array>
#include <cmath>

namespace gs::app {

namespace {

constexpr double kBrightestShare = 0.997;

double linearChannel(int value) noexcept
{
    const double shown = std::clamp(value, 0, 255) / 255.0;
    return shown <= 0.04045 ? shown / 12.92 : std::pow((shown + 0.055) / 1.055, 2.4);
}

QRectF centred(double width, double height, QSize monitor)
{
    return {(monitor.width() - width) / 2.0, (monitor.height() - height) / 2.0, width, height};
}

QImage smallCopy(const QImage& image, int longSide)
{
    if (image.isNull() || longSide <= 0) {
        return {};
    }
    const int side = std::max(image.width(), image.height());
    if (side <= longSide) {
        return image.convertToFormat(QImage::Format_RGB32);
    }
    return image.scaled(longSide, longSide, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_RGB32);
}

}

QString backdropKindName(BackdropKind kind)
{
    switch (kind) {
    case BackdropKind::Phone:
        return QStringLiteral("phone");
    case BackdropKind::Wallpaper:
        return QStringLiteral("wallpaper");
    case BackdropKind::Studio:
        return QStringLiteral("studio");
    case BackdropKind::Solid:
        break;
    }
    return QStringLiteral("solid");
}

QRectF wallpaperPlacement(platform::WallpaperLayout layout, QSize wallpaper, QSize monitor, QRect desktop,
                          QPoint monitorAt)
{
    const double width = wallpaper.width() > 0 ? wallpaper.width() : 1;
    const double height = wallpaper.height() > 0 ? wallpaper.height() : 1;
    const double monitorWidth = std::max(1, monitor.width());
    const double monitorHeight = std::max(1, monitor.height());
    switch (layout) {
    case platform::WallpaperLayout::Stretch:
        return {0.0, 0.0, monitorWidth, monitorHeight};
    case platform::WallpaperLayout::Fit: {
        const double scale = std::min(monitorWidth / width, monitorHeight / height);
        return centred(width * scale, height * scale, monitor);
    }
    case platform::WallpaperLayout::Center:
        return centred(width, height, monitor);
    case platform::WallpaperLayout::Tile:
        return {0.0, 0.0, width, height};
    case platform::WallpaperLayout::Span: {
        const double desktopWidth = std::max(1, desktop.width());
        const double desktopHeight = std::max(1, desktop.height());
        const double scale = std::max(desktopWidth / width, desktopHeight / height);
        const double left = desktop.x() + (desktopWidth - width * scale) / 2.0 - monitorAt.x();
        const double top = desktop.y() + (desktopHeight - height * scale) / 2.0 - monitorAt.y();
        return {left, top, width * scale, height * scale};
    }
    case platform::WallpaperLayout::Fill:
    default: {
        const double scale = std::max(monitorWidth / width, monitorHeight / height);
        return centred(width * scale, height * scale, monitor);
    }
    }
}

QImage wallpaperOnMonitor(const QImage& wallpaper, platform::WallpaperLayout layout, QSize monitor, QRect desktop,
                          QPoint monitorAt, QRgb colour, int longSide)
{
    if (monitor.isEmpty() || longSide <= 0) {
        return {};
    }
    const double scale = longSide / static_cast<double>(std::max(monitor.width(), monitor.height()));
    const QSize target(std::max(1, static_cast<int>(std::lround(monitor.width() * scale))),
                       std::max(1, static_cast<int>(std::lround(monitor.height() * scale))));
    QImage made(target, QImage::Format_RGB32);
    made.fill(colour);
    if (wallpaper.isNull()) {
        return made;
    }
    QPainter painter(&made);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.scale(scale, scale);
    const QRectF drawn = wallpaperPlacement(layout, wallpaper.size(), monitor, desktop, monitorAt);
    if (layout == platform::WallpaperLayout::Tile) {
        painter.setBrushOrigin(drawn.topLeft().toPoint());
        painter.fillRect(QRectF(QPointF(0.0, 0.0), QSizeF(monitor)), QBrush(wallpaper));
    } else {
        painter.drawImage(drawn, wallpaper);
    }
    painter.end();
    return made;
}

double relativeLuma(QRgb colour) noexcept
{
    return std::clamp(0.2126 * linearChannel(qRed(colour)) + 0.7152 * linearChannel(qGreen(colour)) +
                          0.0722 * linearChannel(qBlue(colour)),
                      0.0, 1.0);
}

double brightestLuma(const QImage& image) noexcept
{
    if (image.isNull()) {
        return 0.0;
    }
    const QImage shown = image.format() == QImage::Format_RGB32 ? image : image.convertToFormat(QImage::Format_RGB32);
    std::array<std::uint64_t, 256> bins{};
    std::uint64_t total = 0;
    for (int y = 0; y < shown.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(shown.constScanLine(y));
        for (int x = 0; x < shown.width(); ++x) {
            const int bin = std::clamp(static_cast<int>(std::lround(relativeLuma(line[x]) * 255.0)), 0, 255);
            ++bins[static_cast<std::size_t>(bin)];
            ++total;
        }
    }
    if (total == 0) {
        return 0.0;
    }
    const auto wanted = static_cast<std::uint64_t>(std::ceil(kBrightestShare * static_cast<double>(total)));
    std::uint64_t seen = 0;
    for (std::size_t bin = 0; bin < bins.size(); ++bin) {
        seen += bins[bin];
        if (seen >= wanted) {
            return static_cast<double>(bin) / 255.0;
        }
    }
    return 1.0;
}

QImage studioLight(int width, int height)
{
    if (width <= 0 || height <= 0) {
        return {};
    }
    QImage made(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height; ++y) {
        auto* line = reinterpret_cast<QRgb*>(made.scanLine(y));
        for (int x = 0; x < width; ++x) {
            const double across = (x + 0.5) / width;
            const double down = (y + 0.5) / height;
            const double top = std::clamp(1.0 - down * 1.35, 0.0, 1.0);
            const double corner = std::clamp(1.0 - std::hypot(1.0 - across, down) * 1.6, 0.0, 1.0);
            const double cool = 0.10 + 0.30 * top * top + 0.08 * std::clamp(across - 0.5, 0.0, 1.0);
            const double warm = 0.22 * corner * corner;
            const int red = static_cast<int>(std::lround(std::clamp(cool * 0.86 + warm, 0.0, 1.0) * 255.0));
            const int green = static_cast<int>(std::lround(std::clamp(cool * 0.91 + warm * 0.82, 0.0, 1.0) * 255.0));
            const int blue = static_cast<int>(std::lround(std::clamp(cool + warm * 0.55, 0.0, 1.0) * 255.0));
            line[x] = qRgb(red, green, blue);
        }
    }
    return made;
}

bool BackdropThrottle::offer(const QImage& image, std::chrono::steady_clock::time_point now)
{
    if (image.isNull()) {
        return false;
    }
    const QImage small = smallCopy(image, 256);
    if (m_hasShown && m_shown == small) {
        return false;
    }
    if (m_hasShown && now - m_publishedAt < kInterval) {
        return false;
    }
    m_shown = small;
    m_publishedAt = now;
    m_hasShown = true;
    return true;
}

}