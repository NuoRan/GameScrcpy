#pragma once

#include "Settings.h"

namespace gs::app {

struct AppDisplaySize {
    int width = 0;
    int height = 0;
    int density = 0;

    friend bool operator==(const AppDisplaySize&, const AppDisplaySize&) = default;
};

[[nodiscard]] AppDisplaySize independentDisplaySize(const settings::IndependentDisplay& setting, int naturalWidth,
                                                    int naturalHeight, int screenWidth = 0,
                                                    int screenHeight = 0);

}
