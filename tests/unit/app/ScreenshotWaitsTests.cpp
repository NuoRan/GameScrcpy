#include "ScreenshotWaits.h"

#include <doctest/doctest.h>

#include <QImage>

#include <cstdint>
#include <utility>
#include <vector>

using gs::app::ScreenshotWaits;

TEST_CASE("R10: the seventeenth screenshot request ends the oldest one with an empty picture instead of waiting forever")
{
    ScreenshotWaits waits;
    std::vector<std::pair<std::uint32_t, QImage>> answered;
    std::uint32_t id = 1;
    while (waits.size() < ScreenshotWaits::kMost) {
        const std::uint32_t added = id++;
        waits.add(added, [&answered, added](const QImage& image) { answered.emplace_back(added, image); });
    }
    CHECK(waits.size() == ScreenshotWaits::kMost);
    CHECK(answered.empty());

    const std::uint32_t extra = static_cast<std::uint32_t>(ScreenshotWaits::kMost) + 1;
    waits.add(extra, [&answered, extra](const QImage& image) { answered.emplace_back(extra, image); });
    CHECK(waits.size() == ScreenshotWaits::kMost);
    REQUIRE(answered.size() == 1);
    CHECK(answered.front().first == std::uint32_t{1});
    CHECK(answered.front().second.isNull());

    const QImage picture(4, 4, QImage::Format_RGB32);
    CHECK(waits.finish(2, picture));
    REQUIRE(answered.size() == 2);
    CHECK(answered.back().first == std::uint32_t{2});
    CHECK(answered.back().second.size() == picture.size());
    CHECK_FALSE(waits.finish(2, picture));
    CHECK_FALSE(waits.finish(99, picture));
}

TEST_CASE("R10: a waiting screenshot request answers once and leaves the list")
{
    ScreenshotWaits waits;
    int answered = 0;
    waits.add(7, [&answered](const QImage&) { ++answered; });
    CHECK(waits.finish(7, {}));
    CHECK_FALSE(waits.finish(7, {}));
    CHECK(answered == 1);
    CHECK(waits.size() == 0);
}
