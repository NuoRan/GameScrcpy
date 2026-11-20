#include "WindowShape.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace gs::app {

namespace {

bool movesLeft(ShapeEdge edge)
{
    return edge == ShapeEdge::Left || edge == ShapeEdge::TopLeft || edge == ShapeEdge::BottomLeft;
}

bool movesRight(ShapeEdge edge)
{
    return edge == ShapeEdge::Right || edge == ShapeEdge::TopRight ||
           edge == ShapeEdge::BottomRight;
}

bool movesTop(ShapeEdge edge)
{
    return edge == ShapeEdge::Top || edge == ShapeEdge::TopLeft || edge == ShapeEdge::TopRight;
}

bool movesBottom(ShapeEdge edge)
{
    return edge == ShapeEdge::Bottom || edge == ShapeEdge::BottomLeft ||
           edge == ShapeEdge::BottomRight;
}

int bounded(int value, int least, int most)
{
    return std::min(std::max(value, least), std::max(least, most));
}

int roomAcross(const QRect& proposed, const QRect& area, bool toRight, bool sideways, int chrome)
{
    if (toRight || !sideways) {
        if (proposed.left() >= area.left() && proposed.left() <= area.right()) {
            return area.right() + 1 - proposed.left() - chrome;
        }
    } else if (proposed.right() >= area.left() && proposed.right() <= area.right()) {
        return proposed.right() + 1 - area.left() - chrome;
    }
    return area.width() - chrome;
}

int roomDown(const QRect& proposed, const QRect& area, bool down, bool upright, int chrome)
{
    if (down || !upright) {
        if (proposed.top() >= area.top() && proposed.top() <= area.bottom()) {
            return area.bottom() + 1 - proposed.top() - chrome;
        }
    } else if (proposed.bottom() >= area.top() && proposed.bottom() <= area.bottom()) {
        return proposed.bottom() + 1 - area.top() - chrome;
    }
    return area.height() - chrome;
}

}

QRect shapedWindowRect(const WindowShape& shape)
{
    if (shape.edge == ShapeEdge::None || !(shape.aspect > 0.0) || shape.proposed.isEmpty()) {
        return shape.proposed;
    }
    const int chromeWidth = shape.chrome.left() + shape.chrome.right();
    const int chromeHeight = shape.chrome.top() + shape.chrome.bottom();
    if (chromeWidth < 0 || chromeHeight < 0 || shape.workArea.isEmpty()) {
        return shape.proposed;
    }
    const int proposedWidth = shape.proposed.width() - chromeWidth;
    const int proposedHeight = shape.proposed.height() - chromeHeight;
    if (proposedWidth <= 0 || proposedHeight <= 0) {
        return shape.proposed;
    }
    const bool sideways = movesLeft(shape.edge) || movesRight(shape.edge);
    const bool upright = movesTop(shape.edge) || movesBottom(shape.edge);
    if (!sideways && !upright) {
        return shape.proposed;
    }
    bool widthLeads = sideways && !upright;
    if (sideways && upright) {
        const int lastWidth = shape.previous.width() - chromeWidth;
        const int lastHeight = shape.previous.height() - chromeHeight;
        const int movedWidth = std::abs(proposedWidth - lastWidth);
        const int movedHeight = std::abs(proposedHeight - lastHeight);
        widthLeads = shape.previous.isEmpty() || movedWidth >= movedHeight;
    }
    const int leastWidth = std::max(1, shape.leastView.width());
    const int leastHeight = std::max(1, shape.leastView.height());
    const int roomWidth =
        roomAcross(shape.proposed, shape.workArea, movesRight(shape.edge), sideways, chromeWidth);
    const int roomHeight =
        roomDown(shape.proposed, shape.workArea, movesBottom(shape.edge), upright, chromeHeight);
    int width = 0;
    int height = 0;
    if (widthLeads) {
        width = bounded(proposedWidth, leastWidth, roomWidth);
        height = static_cast<int>(std::lround(width / shape.aspect));
        if (height < leastHeight || height > roomHeight) {
            height = bounded(height, leastHeight, roomHeight);
            const int aligned = static_cast<int>(std::lround(height * shape.aspect));
            width = bounded(aligned, leastWidth, roomWidth);
        }
    } else {
        height = bounded(proposedHeight, leastHeight, roomHeight);
        width = static_cast<int>(std::lround(height * shape.aspect));
        if (width < leastWidth || width > roomWidth) {
            width = bounded(width, leastWidth, roomWidth);
            const int aligned = static_cast<int>(std::lround(width / shape.aspect));
            height = bounded(aligned, leastHeight, roomHeight);
        }
    }
    const QSize total(std::max(1, width) + chromeWidth, std::max(1, height) + chromeHeight);
    QPoint corner = shape.proposed.topLeft();
    if (movesLeft(shape.edge)) {
        corner.setX(shape.proposed.right() + 1 - total.width());
    }
    if (movesTop(shape.edge)) {
        corner.setY(shape.proposed.bottom() + 1 - total.height());
    }
    return {corner, total};
}

}
