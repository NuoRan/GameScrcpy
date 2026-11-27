#include "DraftNotice.h"

#include <doctest/doctest.h>

using gs::app::DraftNoticeState;
using gs::app::DraftNoticeWhere;
using gs::app::draftNoticeWhere;

TEST_CASE("R12: a draft problem goes to the window the user can see it in")
{
    const auto where = [](bool mirror, bool mirrorShows, bool inGrid, bool gridShows) {
        return draftNoticeWhere(
            {.mirror = mirror, .mirrorShows = mirrorShows, .inGrid = inGrid, .gridShows = gridShows});
    };
    CHECK(where(true, true, false, false) == DraftNoticeWhere::Mirror);
    CHECK(where(true, true, true, true) == DraftNoticeWhere::Mirror);
    CHECK(where(false, false, true, true) == DraftNoticeWhere::Grid);
    CHECK(where(true, false, true, true) == DraftNoticeWhere::Grid);
    CHECK(where(true, false, false, false) == DraftNoticeWhere::Main);
    CHECK(where(true, false, true, false) == DraftNoticeWhere::Main);
    CHECK(where(false, false, false, false) == DraftNoticeWhere::Main);
    CHECK(where(false, true, false, false) == DraftNoticeWhere::Main);
    CHECK(where(false, false, true, false) == DraftNoticeWhere::Main);
    CHECK(where(true, true, true, false) == DraftNoticeWhere::Mirror);
}