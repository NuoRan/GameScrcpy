#include "WindowShape.h"

#include <doctest/doctest.h>

using gs::app::ShapeEdge;
using gs::app::shapedWindowRect;
using gs::app::WindowShape;

namespace {

constexpr qreal kPortrait = 9.0 / 16.0;
constexpr qreal kWide = 1.5;
const QRect kArea(0, 0, 1920, 1080);
const QSize kLeast(64, 64);

WindowShape framed(const QRect& proposed, const QRect& previous, ShapeEdge edge,
                   qreal aspect = kPortrait)
{
    return {proposed, previous, edge, aspect, QMargins(), kLeast, kArea};
}

}

TEST_CASE("R10: the right edge leads the width and the height follows")
{
    CHECK(shapedWindowRect(framed({100, 100, 460, 640}, {100, 100, 360, 640}, ShapeEdge::Right)) ==
          QRect(100, 100, 460, 818));
    CHECK(shapedWindowRect(framed({100, 100, 300, 640}, {100, 100, 360, 640}, ShapeEdge::Right)) ==
          QRect(100, 100, 300, 533));
}

TEST_CASE("R10: the left edge keeps the right side where it was")
{
    CHECK(shapedWindowRect(framed({0, 100, 460, 640}, {100, 100, 360, 640}, ShapeEdge::Left)) ==
          QRect(0, 100, 460, 818));
    CHECK(shapedWindowRect(framed({200, 100, 260, 640}, {100, 100, 360, 640}, ShapeEdge::Left)) ==
          QRect(200, 100, 260, 462));
}

TEST_CASE("R10: the top and bottom edges keep the opposite side and the width follows")
{
    CHECK(shapedWindowRect(framed({100, 20, 360, 720}, {100, 100, 360, 640}, ShapeEdge::Top)) ==
          QRect(100, 20, 405, 720));
    CHECK(shapedWindowRect(framed({100, 100, 360, 800}, {100, 100, 360, 640}, ShapeEdge::Bottom)) ==
          QRect(100, 100, 450, 800));
}

TEST_CASE("R10: a corner follows the axis that moved further")
{
    CHECK(shapedWindowRect(framed({100, 0, 500, 430}, {0, 0, 400, 400}, ShapeEdge::BottomRight,
                                  1.0)) == QRect(100, 0, 500, 500));
    CHECK(shapedWindowRect(framed({0, 100, 420, 520}, {0, 0, 400, 400}, ShapeEdge::BottomRight,
                                  1.0)) == QRect(0, 100, 520, 520));
    CHECK(shapedWindowRect(framed({40, 60, 460, 440}, {100, 100, 400, 400}, ShapeEdge::TopLeft,
                                  1.0)) == QRect(40, 40, 460, 460));
    CHECK(shapedWindowRect(framed({100, 20, 360, 780}, {100, 100, 360, 640},
                                  ShapeEdge::TopRight)) == QRect(100, 20, 439, 780));
}

TEST_CASE("R10: the chrome band is taken out of the client rectangle")
{
    WindowShape shape = framed({0, 0, 460, 680}, {0, 0, 360, 680}, ShapeEdge::Right);
    shape.chrome = QMargins(0, 40, 0, 0);
    CHECK(shapedWindowRect(shape) == QRect(0, 0, 460, 858));

    WindowShape top = framed({0, 60, 500, 700}, {0, 100, 500, 600}, ShapeEdge::Top, 1.0);
    top.chrome = QMargins(0, 40, 0, 0);
    CHECK(shapedWindowRect(top) == QRect(0, 60, 660, 700));
}

TEST_CASE("R10: growing stops at the work area and the leading axis is clamped")
{
    CHECK(shapedWindowRect(framed({0, 100, 2000, 640}, {0, 100, 360, 640}, ShapeEdge::Right)) ==
          QRect(0, 100, 551, 980));
    CHECK(shapedWindowRect(framed({-500, 100, 860, 640}, {100, 100, 360, 640}, ShapeEdge::Left)) ==
          QRect(0, 100, 360, 640));
    CHECK(shapedWindowRect(framed({100, 100, 360, 2000}, {100, 100, 360, 640},
                                  ShapeEdge::Bottom)) == QRect(100, 100, 551, 980));
    CHECK(shapedWindowRect(framed({-50, -50, 550, 550}, {100, 100, 400, 400}, ShapeEdge::TopLeft,
                                  1.0)) == QRect(0, 0, 500, 500));

    WindowShape top = framed({0, -40, 500, 700}, {0, 0, 500, 600}, ShapeEdge::Top, 1.0);
    top.chrome = QMargins(0, 40, 0, 0);
    CHECK(shapedWindowRect(top) == QRect(0, 0, 620, 660));
}

TEST_CASE("R10: the window keeps a least view")
{
    CHECK(shapedWindowRect(framed({0, 0, 40, 60}, {0, 0, 360, 640}, ShapeEdge::Right)) ==
          QRect(0, 0, 64, 114));
    CHECK(shapedWindowRect(framed({0, 0, 100, 20}, {0, 0, 360, 640}, ShapeEdge::Right, 4.0)) ==
          QRect(0, 0, 256, 64));
}

TEST_CASE("R10: a shaped window stays put when it is shaped again")
{
    const QRect once =
        shapedWindowRect(framed({0, 0, 1001, 667}, {0, 0, 1001, 667}, ShapeEdge::Right, kWide));
    CHECK(once == QRect(0, 0, 1001, 667));
    CHECK(shapedWindowRect(framed(once, once, ShapeEdge::Right, kWide)) == once);

    const QRect corner =
        shapedWindowRect(framed({0, 0, 733, 917}, {0, 0, 640, 917}, ShapeEdge::BottomRight));
    CHECK(shapedWindowRect(framed(corner, corner, ShapeEdge::BottomRight)) == corner);
}

TEST_CASE("R10: a resize without an edge or an aspect is left alone")
{
    CHECK(shapedWindowRect(framed({0, 0, 460, 640}, {0, 0, 360, 640}, ShapeEdge::None)) ==
          QRect(0, 0, 460, 640));
    CHECK(shapedWindowRect(framed({0, 0, 460, 640}, {0, 0, 360, 640}, ShapeEdge::Right, 0.0)) ==
          QRect(0, 0, 460, 640));
}
