#pragma once

#include <QPointF>
#include <QRectF>
#include <QSizeF>

namespace gs::app {

struct ZoomedPicture {
    QRectF picture;
    QPointF scroll;
};

[[nodiscard]] ZoomedPicture zoomedPicture(const QRectF& view, QSizeF frame, double zoom, QPointF scroll);

[[nodiscard]] QRectF pictureCard(const QRectF& view, QSizeF frame);

[[nodiscard]] QRectF zoomViewport(const QRectF& view, QSizeF frame, bool editing);

[[nodiscard]] QPointF scrollKeeping(const QRectF& view, QSizeF frame, double from, double to, QPointF scroll,
                                    QPointF anchor);

}
