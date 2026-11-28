#pragma once

#include "Settings.h"

#include <QList>
#include <QMargins>
#include <QRect>
#include <QSize>

#include <cstdint>
#include <optional>

namespace gs::app {

[[nodiscard]] QRect fitWindow(const settings::WindowPlacement& saved, const QList<QRect>& screens, QSize fallback,
                              QSize minimum);
[[nodiscard]] QSize pictureWindowSize(QSize frame, qreal devicePixelRatio, const QMargins& strips, QSize workArea);

[[nodiscard]] std::optional<QSize> windowSizeToSend(bool sizing, QSize pixels, QSize sent);

[[nodiscard]] QRect frameInPixels(QRect frame, qreal ratio, QPoint origin) noexcept;

struct WindowSizing {
    bool resizable = false;
    bool callerSized = false;

    friend bool operator==(const WindowSizing&, const WindowSizing&) = default;
};

enum class SizingEvent : std::uint8_t { Pin, Unpin };

[[nodiscard]] WindowSizing advance(WindowSizing sizing, SizingEvent event) noexcept;
[[nodiscard]] bool pictureOwnsWindowSize(const WindowSizing& sizing) noexcept;
[[nodiscard]] bool sizeChosenElsewhere(QSize became, QSize fitted) noexcept;

}