#include "StepWatch.h"

#include <doctest/doctest.h>

#include <chrono>

TEST_CASE("R10: a step that times out is counted and its warning is written at most once a minute")
{
    gs::exthost::detail::StepWatch watch;
    const auto start = std::chrono::steady_clock::time_point{} + std::chrono::seconds{1000};
    constexpr std::chrono::seconds kWindow{60};

    CHECK(watch.note(start, kWindow));
    CHECK(watch.count == 1);
    CHECK_FALSE(watch.note(start + std::chrono::seconds{1}, kWindow));
    CHECK_FALSE(watch.note(start + std::chrono::seconds{59}, kWindow));
    CHECK(watch.count == 3);
    CHECK(watch.note(start + std::chrono::seconds{60}, kWindow));
    CHECK(watch.count == 4);
    CHECK_FALSE(watch.note(start + std::chrono::seconds{61}, kWindow));
    CHECK(watch.count == 5);
}
