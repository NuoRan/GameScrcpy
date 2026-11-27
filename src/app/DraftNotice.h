#pragma once

#include <cstdint>

namespace gs::app {

enum class DraftNoticeWhere : std::uint8_t { Mirror, Grid, Main };

struct DraftNoticeState {
    bool mirror = false;
    bool mirrorShows = false;
    bool inGrid = false;
    bool gridShows = false;
};

[[nodiscard]] DraftNoticeWhere draftNoticeWhere(const DraftNoticeState& state);

}