#pragma once

#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>

#include <span>
#include <vector>

namespace gs::app {

inline constexpr double kFallbackAspect = 9.0 / 16.0;

struct GridShape {
    int columns = 0;
    int rows = 0;

    friend bool operator==(const GridShape&, const GridShape&) = default;
};

struct GridItem {
    double aspect = 0;
    QSizeF chrome{0.0, 0.0};
};

struct GridFrame {
    double top = 0;
    double margin = 0;
    double gap = 0;

    friend bool operator==(const GridFrame&, const GridFrame&) = default;
};

struct GridFit {
    std::size_t cells = 0;
    std::size_t known = 0;
    double aspectSum = 0.0;
    double aspectSquares = 0.0;
    GridFrame frame;

    friend bool operator==(const GridFit&, const GridFit&) = default;
};

[[nodiscard]] GridShape gridShape(QSizeF area, std::span<const GridItem> items, double gap);
[[nodiscard]] std::vector<QRectF> gridCells(const QRectF& area, int count, GridShape shape, double gap);
[[nodiscard]] QRectF fittedPicture(const QRectF& bounds, double aspect);
[[nodiscard]] std::vector<QRect> tileWindows(const QRect& area, std::span<const GridItem> windows, int gap);
[[nodiscard]] QSize gridWindowSize(QSize workArea, std::span<const GridItem> items, const GridFrame& frame,
                                   double heightShare);
[[nodiscard]] GridFit gridFitOf(std::span<const GridItem> items, const GridFrame& frame);

}
