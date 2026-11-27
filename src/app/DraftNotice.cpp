#include "DraftNotice.h"

namespace gs::app {

DraftNoticeWhere draftNoticeWhere(const DraftNoticeState& state)
{
    if (state.mirror && state.mirrorShows) {
        return DraftNoticeWhere::Mirror;
    }
    if (state.inGrid && state.gridShows) {
        return DraftNoticeWhere::Grid;
    }
    return DraftNoticeWhere::Main;
}

}