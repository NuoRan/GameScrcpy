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
