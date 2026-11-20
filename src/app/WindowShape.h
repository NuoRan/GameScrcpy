#pragma once

#include <QMargins>
#include <QRect>
#include <QSize>
#include <QtGlobal>

#include <cstdint>

namespace gs::app {

enum class ShapeEdge : std::uint8_t {
    None,
    Left,
    Right,
    Top,
    Bottom,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
};

struct WindowShape {
    QRect proposed;
    QRect previous;
    ShapeEdge edge = ShapeEdge::None;
    qreal aspect = 0;
    QMargins chrome;
    QSize leastView;
    QRect workArea;
};

[[nodiscard]] QRect shapedWindowRect(const WindowShape& shape);

}
