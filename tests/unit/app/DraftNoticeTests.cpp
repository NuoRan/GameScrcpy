#include "DraftNotice.h"

#include <doctest/doctest.h>

using gs::app::DraftNoticeState;
using gs::app::DraftNoticeWhere;
using gs::app::draftNoticeWhere;

TEST_CASE("R12: a draft problem goes to the window the user can see it in")
{
    CHECK(draftNoticeWhere({.mirror = true, .mirrorShows = true, .inGrid = false, .gridShows = false}) ==
          DraftNoticeWhere::Mirror);
    CHECK(draftNoticeWhere({.mirror = true, .mirrorShows = true, .inGrid = true, .gridShows = true}) ==
          DraftNoticeWhere::Mirror);
    CHECK(draftNoticeWhere({.mirror = false, .mirrorShows = false, .inGrid = true, .gridShows = true}) ==
          DraftNoticeWhere::Grid);
    CHECK(draftNoticeWhere({.mirror = true, .mirrorShows = false, .inGrid = true, .gridShows = true}) ==
          DraftNoticeWhere::Grid);
    CHECK(draftNoticeWhere({.mirror = true, .mirrorShows = false, .inGrid = false, .gridShows = false}) ==
          DraftNoticeWhere::Main);
    CHECK(draftNoticeWhere({.mirror = true, .mirrorShows = false, .inGrid = true, .gridShows = false}) ==
          DraftNoticeWhere::Main);
    CHECK(draftNoticeWhere({.mirror = false, .mirrorShows = false, .inGrid = false, .gridShows = false}) ==
          DraftNoticeWhere::Main);
    CHECK(draftNoticeWhere({.mirror = false, .mirrorShows = true, .inGrid = false, .gridShows = false}) ==
          DraftNoticeWhere::Main);
}