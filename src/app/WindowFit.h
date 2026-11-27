#pragma once

#include "Settings.h"

#include <QList>
#include <QMargins>
#include <QRect>
#include <QSize>

#include <optional>

namespace gs::app {

[[nodiscard]] QRect fitWindow(const settings::WindowPlacement& saved, const QList<QRect>& screens, QSize fallback,
                              QSize minimum);
[[nodiscard]] QSize pictureWindowSize(QSize frame, qreal devicePixelRatio, const QMargins& strips, QSize workArea);

[[nodiscard]] std::optional<QSize> windowSizeToSend(bool sizing, QSize pixels, QSize sent);

[[nodiscard]] QRect frameInPixels(QRect frame, qreal ratio) noexcept;

struct WindowSizing {
    bool resizable = false;
    bool callerSized = false;
};

[[nodiscard]] bool pictureOwnsWindowSize(const WindowSizing& sizing) noexcept;

}
