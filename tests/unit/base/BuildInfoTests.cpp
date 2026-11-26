#include "gs/base/BuildInfo.h"

#include <doctest/doctest.h>

#include <cctype>

TEST_CASE("buildInfo reports the project version configured by CMake")
{
    const gs::BuildInfo info = gs::buildInfo();
    CHECK(info.version == GS_EXPECTED_VERSION);
    CHECK_FALSE(info.revision.empty());
}

TEST_CASE("buildInfo dates the source by its last commit, as year-month-day")
{
    const gs::BuildInfo info = gs::buildInfo();
    if (info.revision == "unknown") {
        CHECK(info.date.empty());
        return;
    }
    const std::string_view date = info.date;
    REQUIRE(date.size() == 10);
    CHECK(date[4] == '-');
    CHECK(date[7] == '-');
    for (const std::size_t index : {0U, 1U, 2U, 3U, 5U, 6U, 8U, 9U})
        CHECK(std::isdigit(static_cast<unsigned char>(date[index])) != 0);
}
