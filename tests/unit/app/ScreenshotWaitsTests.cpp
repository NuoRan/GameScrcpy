#include "ScreenshotWaits.h"

#include <doctest/doctest.h>

#include <QImage>

#include <cstdint>
#include <utility>
#include <vector>

using gs::app::ScreenshotWaits;

namespace {

struct Answer {
    std::uint32_t id;
    QImage image;
    QString problem;
};

}

TEST_CASE("R10: the seventeenth screenshot request ends the oldest one with a reason instead of waiting forever")
{
    ScreenshotWaits waits;
    std::vector<Answer> answered;
    int owner = 0;
    std::uint32_t id = 1;
    while (waits.size() < ScreenshotWaits::kMost) {
        const std::uint32_t added = id++;
        waits.add(added, &owner, [&answered, added](const QImage& image, const QString& problem) {
            answered.push_back(Answer{added, image, problem});
        });
    }
    CHECK(waits.size() == ScreenshotWaits::kMost);
    CHECK(answered.empty());

    const std::uint32_t extra = static_cast<std::uint32_t>(ScreenshotWaits::kMost) + 1;
    waits.add(extra, &owner, [&answered, extra](const QImage& image, const QString& problem) {
        answered.push_back(Answer{extra, image, problem});
    });
    CHECK(waits.size() == ScreenshotWaits::kMost);
    REQUIRE(answered.size() == 1);
    CHECK(answered.front().id == std::uint32_t{1});
    CHECK(answered.front().image.isNull());
    CHECK_FALSE(answered.front().problem.isEmpty());

    const QImage picture(4, 4, QImage::Format_RGB32);
    CHECK(waits.finish(2, picture));
    REQUIRE(answered.size() == 2);
    CHECK(answered.back().id == std::uint32_t{2});
    CHECK(answered.back().image.size() == picture.size());
    CHECK(answered.back().problem.isEmpty());
    CHECK_FALSE(waits.finish(2, picture));
    CHECK_FALSE(waits.finish(99, picture));
}

TEST_CASE("R10: a waiting screenshot request answers once and leaves the list")
{
    ScreenshotWaits waits;
    int owner = 0;
    int answered = 0;
    waits.add(7, &owner, [&answered](const QImage&, const QString&) { ++answered; });
    CHECK(waits.finish(7, {}));
    CHECK_FALSE(waits.finish(7, {}));
    CHECK(answered == 1);
    CHECK(waits.size() == 0);
}

TEST_CASE("R11: the screenshot waits of a session end with its reason when that session ends")
{
    ScreenshotWaits waits;
    int phone = 0;
    int other = 0;
    std::vector<Answer> answered;
    waits.add(10, &phone, [&answered](const QImage& image, const QString& problem) {
        answered.push_back(Answer{10, image, problem});
    });
    waits.add(11, &phone, [&answered](const QImage& image, const QString& problem) {
        answered.push_back(Answer{11, image, problem});
    });
    int otherAnswered = 0;
    waits.add(12, &other, [&otherAnswered](const QImage&, const QString&) { ++otherAnswered; });

    CHECK(waits.failAll(&phone, QStringLiteral("the session ended")) == 2);
    REQUIRE(answered.size() == 2);
    CHECK(answered[0].image.isNull());
    CHECK(answered[0].problem == QStringLiteral("the session ended"));
    CHECK(answered[1].problem == QStringLiteral("the session ended"));
    CHECK(otherAnswered == 0);
    CHECK(waits.size() == 1);

    CHECK(waits.failAll(&phone, QStringLiteral("again")) == 0);
    CHECK(waits.size() == 1);
}

TEST_CASE("R11: a screenshot that arrives after its request ended does not answer twice")
{
    ScreenshotWaits waits;
    int phone = 0;
    int answered = 0;
    waits.add(21, &phone, [&answered](const QImage&, const QString&) { ++answered; });
    CHECK(waits.failAll(&phone, QStringLiteral("the session ended")) == 1);
    CHECK_FALSE(waits.finish(21, QImage(4, 4, QImage::Format_RGB32)));
    CHECK(answered == 1);
}

TEST_CASE("R11: a screenshot asked for again while the waits of its session end keeps waiting")
{
    ScreenshotWaits waits;
    int phone = 0;
    int ended = 0;
    int retried = 0;
    for (std::uint32_t id = 1; id <= ScreenshotWaits::kMost; ++id) {
        waits.add(id, &phone, [&waits, &phone, &ended, &retried, id](const QImage&, const QString&) {
            ++ended;
            waits.add(100 + id, &phone, [&retried](const QImage&, const QString&) { ++retried; });
        });
    }
    CHECK(waits.failAll(&phone, QStringLiteral("the session ended")) == ScreenshotWaits::kMost);
    CHECK(ended == static_cast<int>(ScreenshotWaits::kMost));
    CHECK(retried == 0);
    CHECK(waits.size() == ScreenshotWaits::kMost);
}
