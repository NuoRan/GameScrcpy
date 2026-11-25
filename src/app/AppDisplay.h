#pragma once

#include "Settings.h"

#include <QString>

#include <cstdint>

namespace gs::app {

struct AppDisplaySize {
    int width = 0;
    int height = 0;
    int density = 0;

    friend bool operator==(const AppDisplaySize&, const AppDisplaySize&) = default;
};

enum class AppDisplayProblem : std::uint8_t { None, PhoneSizeUnknown, ScreenSizeUnknown, NoUsableSize };

struct AppDisplayPlan {
    AppDisplaySize size;
    AppDisplayProblem problem = AppDisplayProblem::None;

    [[nodiscard]] bool ok() const noexcept { return problem == AppDisplayProblem::None; }

    friend bool operator==(const AppDisplayPlan&, const AppDisplayPlan&) = default;
};

[[nodiscard]] AppDisplayPlan independentDisplayPlan(const settings::IndependentDisplay& setting, int naturalWidth,
                                                    int naturalHeight, int screenWidth = 0, int screenHeight = 0);

[[nodiscard]] QString appDisplayProblemText(AppDisplayProblem problem);

[[nodiscard]] AppDisplaySize independentDisplaySize(const settings::IndependentDisplay& setting, int naturalWidth,
                                                    int naturalHeight, int screenWidth = 0,
                                                    int screenHeight = 0);

[[nodiscard]] AppDisplaySize windowDisplaySize(int widthPixels, int heightPixels);

}
