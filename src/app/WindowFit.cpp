#include "WindowFit.h"

#include <algorithm>

namespace gs::app {

namespace {

constexpr int kGripWidth = 120;
constexpr int kGripHeight = 32;

}

std::optional<QSize> windowSizeToSend(bool sizing, QSize pixels, QSize sent)
{
    if (sizing || pixels.isEmpty() || pixels == sent) {
        return std::nullopt;
    }
    return pixels;
}

bool pictureOwnsWindowSize(const WindowSizing& sizing) noexcept
{
    return sizing.resizable && !sizing.callerSized;
}

WindowSizing advance(WindowSizing sizing, SizingEvent event) noexcept
{
    sizing.callerSized = event == SizingEvent::Pin;
    return sizing;
}

bool sizeChosenElsewhere(QSize became, QSize fitted) noexcept
{
    return became.isValid() && fitted.isValid() && became != fitted;
}

QRect frameInPixels(QRect frame, qreal ratio, QPoint origin) noexcept
{
    const qreal factor = ratio > 0 ? ratio : 1;
    const auto point = [factor, origin](int x, int y) {
        return QPoint(qRound((x - origin.x()) * factor) + origin.x(), qRound((y - origin.y()) * factor) + origin.y());
    };
    const QPoint left = point(frame.x(), frame.y());
    const QPoint right = point(frame.x() + frame.width(), frame.y() + frame.height());
    return {left, right - left};
}

QRect fitWindow(const settings::WindowPlacement& saved, const QList<QRect>& screens, QSize fallback, QSize minimum)
{
    const bool placed = saved.width > 0 && saved.height > 0;
    QSize size = placed ? QSize(saved.width, saved.height) : fallback;
    if (screens.isEmpty()) {
        return {QPoint(saved.x, saved.y), size.expandedTo(minimum)};
    }
    if (placed) {
        const QRect grip(saved.x, saved.y, size.width(), kGripHeight);
        for (const QRect& screen : screens) {
            const QRect reachable = grip.intersected(screen);
            if (reachable.width() >= kGripWidth && reachable.height() >= kGripHeight) {
                return {QPoint(saved.x, saved.y), size.boundedTo(screen.size()).expandedTo(minimum)};
            }
        }
    }
    const QRect& primary = screens.front();
    size = size.boundedTo(primary.size()).expandedTo(minimum);
    return {primary.x() + (primary.width() - size.width()) / 2, primary.y() + (primary.height() - size.height()) / 2,
            size.width(), size.height()};
}

QSize pictureWindowSize(QSize frame, qreal devicePixelRatio, const QMargins& strips, QSize workArea)
{
    if (frame.isEmpty()) {
        return {};
    }
    const qreal ratio = devicePixelRatio > 0 ? devicePixelRatio : 1;
    const qreal pictureWidth = frame.width() / ratio;
    const qreal pictureHeight = frame.height() / ratio;
    const qreal roomWidth = workArea.width() - strips.left() - strips.right();
    const qreal roomHeight = workArea.height() - strips.top() - strips.bottom();
    const qreal height = std::max(std::min({pictureHeight, roomHeight, roomWidth * pictureHeight / pictureWidth}),
                                  1.0);
    const int width = std::max(1, qRound(height * pictureWidth / pictureHeight));
    return {width + strips.left() + strips.right(), qRound(height) + strips.top() + strips.bottom()};
}

}
