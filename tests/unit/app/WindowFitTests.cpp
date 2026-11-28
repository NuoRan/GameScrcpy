#include "WindowFit.h"

#include <doctest/doctest.h>

#include <optional>

using gs::app::fitWindow;
using gs::app::pictureWindowSize;
using gs::app::settings::WindowPlacement;
using gs::app::windowSizeToSend;

namespace {

const QRect kPrimary(0, 0, 1920, 1032);
const QRect kRight(1920, 0, 2560, 1400);
const QSize kFallback(1180, 760);
const QSize kMinimum(880, 560);
const QRect kCentered(370, 136, 1180, 760);

}

TEST_CASE("a window never placed is centered on the primary screen")
{
    CHECK(fitWindow({}, {kPrimary, kRight}, kFallback, kMinimum) == kCentered);
}

TEST_CASE("a window goes back where it was, on any screen")
{
    CHECK(fitWindow({100, 80, 1300, 820, false}, {kPrimary}, kFallback, kMinimum) == QRect(100, 80, 1300, 820));
    CHECK(fitWindow({2100, 200, 1400, 900, true}, {kPrimary, kRight}, kFallback, kMinimum) ==
          QRect(2100, 200, 1400, 900));
}

TEST_CASE("R12: a window mostly off the screen comes back centered on the screen it was saved on")
{
    CHECK(fitWindow({1720, 300, 1180, 760, false}, {kPrimary}, kFallback, kMinimum) == kCentered);
    CHECK(fitWindow({4000, 200, 1400, 900, false}, {kPrimary, kRight}, kFallback, kMinimum) ==
          QRect(2500, 250, 1400, 900));
    CHECK(fitWindow({-40, 300, 1180, 760, false}, {kPrimary}, kFallback, kMinimum) == kCentered);
}

TEST_CASE("R12: a window whose screen is gone is centered on the primary screen")
{
    CHECK(fitWindow({2100, 200, 1400, 900, false}, {kPrimary}, kFallback, kMinimum) == QRect(260, 66, 1400, 900));
    CHECK(fitWindow({100, -500, 1180, 760, false}, {kPrimary}, kFallback, kMinimum) == kCentered);
    CHECK(fitWindow({1850, 100, 1180, 760, false}, {kPrimary}, kFallback, kMinimum) == kCentered);
}

TEST_CASE("R12: a window in reach stays where it was, also a little over the edge")
{
    CHECK(fitWindow({100, 80, 1180, 760, false}, {kPrimary}, kFallback, kMinimum) == QRect(100, 80, 1180, 760));
    CHECK(fitWindow({-40, 300, 900, 500, false}, {kPrimary}, kFallback, kMinimum) == QRect(510, 236, 900, 560));
}

TEST_CASE("the size fits the screen and keeps the minimum")
{
    CHECK(fitWindow({0, 0, 2400, 1400, false}, {kPrimary}, kFallback, kMinimum) == QRect(0, 0, 1920, 1032));
    CHECK(fitWindow({50, 50, 400, 300, false}, {kPrimary}, kFallback, kMinimum) == QRect(50, 50, 880, 560));
}

TEST_CASE("R10: a portrait phone bigger than the work area opens at the tallest size that fits it")
{
    const QMargins strips(0, 44, 0, 0);
    CHECK(pictureWindowSize({1080, 2400}, 1.0, strips, {1920, 1080}) == QSize(466, 1080));
    CHECK(pictureWindowSize({1080, 2400}, 1.0, {}, {1920, 1080}) == QSize(486, 1080));
    CHECK(pictureWindowSize({1080, 2400}, 1.0, QMargins(0, 44, 0, 32), {1920, 1080}) == QSize(452, 1080));
    CHECK(pictureWindowSize({1080, 2400}, 1.0, QMargins(8, 44 + 31, 8, 8), {1920, 1080}) == QSize(465, 1080));
}

TEST_CASE("R10: a landscape phone opens as wide as the work area allows, keeping its shape")
{
    CHECK(pictureWindowSize({2400, 1080}, 1.0, QMargins(0, 44, 0, 0), {1920, 1080}) == QSize(1920, 908));
    CHECK(pictureWindowSize({2400, 1080}, 1.0, QMargins(0, 44, 0, 0), {3440, 1440}) == QSize(2400, 1124));
    CHECK(pictureWindowSize({2400, 1080}, 1.0, {}, {1280, 720}) == QSize(1280, 576));
}

TEST_CASE("R10: a screen at 200% opens the phone at half its pixels, and smaller when the picture still does not fit")
{
    const QMargins strips(0, 44, 0, 0);
    CHECK(pictureWindowSize({1080, 2400}, 2.0, strips, {2560, 1400}) == QSize(540, 1244));
    CHECK(pictureWindowSize({1080, 2400}, 2.0, strips, {1920, 1080}) == QSize(466, 1080));
}

TEST_CASE("R10: a picture smaller than the work area opens at its own size and is never blown up")
{
    const QMargins strips(0, 44, 0, 0);
    CHECK(pictureWindowSize({288, 640}, 1.0, strips, {1920, 1080}) == QSize(288, 684));
    CHECK(pictureWindowSize({1080, 2400}, 1.0, {}, {1440, 2560}) == QSize(1080, 2400));
}

TEST_CASE("R10: without a picture, or in a work area too small for the strips, a size is still usable")
{
    CHECK(pictureWindowSize({}, 1.0, {}, {1920, 1080}).isEmpty());
    CHECK(pictureWindowSize({1080, 2400}, 0.0, {}, {1920, 1080}) == QSize(486, 1080));
    const QSize tiny = pictureWindowSize({1080, 2400}, 1.0, QMargins(0, 44, 0, 0), {100, 40});
    CHECK(tiny.width() >= 1);
    CHECK(tiny.height() >= 1);
}

TEST_CASE("R12: a window size is sent once the drag has ended, never during it, and only when it changed")
{
    CHECK_FALSE(windowSizeToSend(true, {1600, 900}, {}).has_value());
    CHECK(windowSizeToSend(false, {1600, 900}, {}) == std::optional<QSize>(QSize(1600, 900)));
    CHECK_FALSE(windowSizeToSend(false, {1600, 900}, {1600, 900}).has_value());
    CHECK(windowSizeToSend(false, {1601, 900}, {1600, 900}) == std::optional<QSize>(QSize(1601, 900)));
    CHECK_FALSE(windowSizeToSend(false, {}, {}).has_value());
}

TEST_CASE("R12: a window whose size something else picked does not resize itself to the picture")
{
    using gs::app::WindowSizing;
    CHECK(gs::app::pictureOwnsWindowSize(WindowSizing{.resizable = true, .callerSized = false}));
    CHECK_FALSE(gs::app::pictureOwnsWindowSize(WindowSizing{.resizable = false, .callerSized = false}));
    CHECK_FALSE(gs::app::pictureOwnsWindowSize(WindowSizing{.resizable = true, .callerSized = true}));
    CHECK_FALSE(gs::app::pictureOwnsWindowSize(gs::app::advance(WindowSizing{.resizable = true},
                                                                gs::app::SizingEvent::Pin)));
}

TEST_CASE("R12: the size of a mirror window belongs to the picture until tiling or the user takes it over")
{
    using gs::app::advance;
    using gs::app::pictureOwnsWindowSize;
    using gs::app::SizingEvent;
    using gs::app::WindowSizing;

    WindowSizing sizing{.resizable = true};
    CHECK(pictureOwnsWindowSize(sizing));

    sizing = advance(sizing, SizingEvent::Pin);
    CHECK_FALSE(pictureOwnsWindowSize(sizing));
    sizing = advance(sizing, SizingEvent::Pin);
    CHECK_FALSE(pictureOwnsWindowSize(sizing));
    sizing = advance(sizing, SizingEvent::Unpin);
    CHECK(pictureOwnsWindowSize(sizing));

    CHECK_FALSE(pictureOwnsWindowSize(WindowSizing{.resizable = false}));
    CHECK_FALSE(advance(WindowSizing{.resizable = false}, SizingEvent::Unpin).callerSized);
}

TEST_CASE("R12: a size the grid window did not fit itself counts as the user's, however it was chosen")
{
    using gs::app::sizeChosenElsewhere;
    CHECK(sizeChosenElsewhere(QSize(900, 700), QSize(1200, 800)));
    CHECK_FALSE(sizeChosenElsewhere(QSize(1200, 800), QSize(1200, 800)));
    CHECK_FALSE(sizeChosenElsewhere(QSize(1200, 800), QSize()));
    CHECK_FALSE(sizeChosenElsewhere(QSize(), QSize(1200, 800)));
    CHECK(sizeChosenElsewhere(QSize(1200, 800), QSize(1201, 800)));
}

TEST_CASE("R12: a work area in logical pixels becomes whole native pixels without losing a row")
{
    using gs::app::frameInPixels;
    const QPoint origin(0, 0);
    CHECK(frameInPixels(QRect(0, 0, 2048, 1104), 1.25, origin) == QRect(0, 0, 2560, 1380));
    CHECK(frameInPixels(QRect(0, 0, 1920, 1040), 1.0, origin) == QRect(0, 0, 1920, 1040));
    CHECK(frameInPixels(QRect(0, 0, 100, 100), 0.0, origin) == QRect(0, 0, 100, 100));

    const QRect tile = frameInPixels(QRect(0, 0, 2048, 1104), 1.25, origin);
    CHECK(tile.top() == 0);
    CHECK(tile.bottom() == 1379);
    CHECK(tile.width() == 2560);

    CHECK(frameInPixels(QRect(0, 1, 2048, 1103), 1.25, origin) == QRect(0, 1, 2560, 1379));
    CHECK(frameInPixels(QRect(0, 0, 1, 1), 1.25, origin) == QRect(0, 0, 1, 1));
}

TEST_CASE("R12: a second screen keeps its own place, so only the size of a tile is scaled")
{
    using gs::app::frameInPixels;
    const QRect right(1920, 0, 2560, 1400);
    const QRect tile = frameInPixels(right, 1.75, right.topLeft());
    CHECK(tile.topLeft() == QPoint(1920, 0));
    CHECK(tile.width() == 4480);
    CHECK(tile.height() == 2450);

    const QRect half = frameInPixels(QRect(1920, 0, 1280, 700), 1.75, right.topLeft());
    CHECK(half.topLeft() == QPoint(1920, 0));
    CHECK(half.width() == 2240);
    CHECK(half.height() == 1225);

    const QRect below(0, 1400, 1920, 1080);
    const QRect lower = frameInPixels(QRect(0, 1400, 1920, 1080), 1.5, below.topLeft());
    CHECK(lower.topLeft() == QPoint(0, 1400));
    CHECK(lower.width() == 2880);
    CHECK(lower.height() == 1620);

    CHECK(frameInPixels(QRect(1920, 0, 100, 100), 1.0, right.topLeft()) == QRect(1920, 0, 100, 100));
}
