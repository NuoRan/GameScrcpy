#include "ScreenshotWaits.h"

#include <doctest/doctest.h>

#include <QImage>

#include <cstdint>
#include <vector>

using gs::app::ScreenshotWaits;

TEST_CASE("R10: the seventeenth screenshot request ends the oldest one with an empty picture instead of waiting forever")
{
    ScreenshotWaits waits;
    std::vector<std::pair<std::uint32_t, QImage>> answered;
    for (std::uint32_t id = 1; id <= ScreenshotWaits::kMost; ++id) {
        waits.add(id, [&answered, id](const QImage& image) { answered.emplace_back(id, image); });
    }
    CHECK(waits.size() == ScreenshotWaits::kMost);
    CHECK(answered.empty());

    waits.add(ScreenshotWaits::kMost + 1,
              [&answered](const QImage& image) { answered.emplace_back(ScreenshotWaits::kMost + 1, image); });
    CHECK(waits.size() == ScreenshotWaits::kMost);
    REQUIRE(answered.size() == 1);
    CHECK(answered.front().first == 1);
    CHECK(answered.front().second.isNull());

    const QImage picture(4, 4, QImage::Format_RGB32);
    CHECK(waits.finish(2, picture));
    REQUIRE(answered.size() == 2);
    CHECK(answered.back().first == 2);
    CHECK(answered.back().second.size() == picture.size());
    CHECK_FALSE(waits.finish(2, picture));
    CHECK_FALSE(waits.finish(99, picture));
}

TEST_CASE("R10: a waiting screenshot request answers once and leaves the list")
{
    ScreenshotWaits waits;
    int answered = 0;
    waits.add(7, [&answered](const QImage&) { ++answered; });
    waits.finish(7, {});
    waits.finish(7, {});
    CHECK(answered == 1);
    CHECK(waits.size() == 0);
}
