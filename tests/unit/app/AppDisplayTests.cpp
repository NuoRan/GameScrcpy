#include "AppDisplay.h"

#include <doctest/doctest.h>

using gs::app::AppDisplayPlan;
using gs::app::AppDisplayProblem;
using gs::app::AppDisplaySize;
using gs::app::appDisplayProblemText;
using gs::app::independentDisplayPlan;
using gs::app::independentDisplaySize;
using gs::app::settings::AppDisplayPreset;
using gs::app::settings::IndependentDisplay;
using gs::app::windowDisplaySize;

namespace {

IndependentDisplay preset(AppDisplayPreset size)
{
    IndependentDisplay setting;
    setting.size = size;
    return setting;
}

constexpr int kTallWidth = 1220;
constexpr int kTallHeight = 2712;

}

TEST_CASE("R10: an independent display follows the phone unless another size is chosen")
{
    CHECK(independentDisplaySize({}, kTallWidth, kTallHeight) == AppDisplaySize{0, 0, 0});
    CHECK(independentDisplaySize({}, 0, 0) == AppDisplaySize{0, 0, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Same), 720, 1640) == AppDisplaySize{0, 0, 0});
}

TEST_CASE("R10: a preset names the short side and keeps the phone's proportions in portrait and landscape")
{
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P720), kTallWidth, kTallHeight) ==
          AppDisplaySize{720, 1600, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P1080), kTallWidth, kTallHeight) ==
          AppDisplaySize{1080, 2400, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P1440), kTallWidth, kTallHeight) ==
          AppDisplaySize{1440, 3200, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P1080), kTallHeight, kTallWidth) ==
          AppDisplaySize{2400, 1080, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P1080), 720, 1640) == AppDisplaySize{1080, 2464, 0});
}

TEST_CASE("R10: a preset without a known phone size falls back to the phone's own")
{
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P1080), 0, 0) == AppDisplaySize{0, 0, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::P1080), -1, 2712) == AppDisplaySize{0, 0, 0});
}

TEST_CASE("R10: the computer screen gives the independent display its shape and the phone's short side")
{
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 1920, 1080) ==
          AppDisplaySize{1920, 1080, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1440, 3200, 2560, 1440) ==
          AppDisplaySize{2560, 1440, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2400, 3440, 1440) ==
          AppDisplaySize{2584, 1080, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), kTallWidth, kTallHeight, 1920, 1200) ==
          AppDisplaySize{1952, 1220, 0});
}

TEST_CASE("R10: a portrait computer screen gives a portrait independent display")
{
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 1080, 1920) ==
          AppDisplaySize{1080, 1920, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 1440, 2560) ==
          AppDisplaySize{1080, 1920, 0});
}

TEST_CASE("R10: without the computer screen's size the same preset gives the phone's own size")
{
    const AppDisplaySize own = independentDisplaySize(preset(AppDisplayPreset::Same), 1080, 2340);
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340) == own);
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 0, 1080) == own);
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 1920, -1) == own);
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 0, 0, 1920, 1080) == own);
}

TEST_CASE("R11: an independent display whose size cannot be worked out says which size is missing instead of being sent "
          "as zero")
{
    CHECK(independentDisplayPlan(preset(AppDisplayPreset::P1080), kTallWidth, kTallHeight).ok());
    CHECK(independentDisplayPlan(preset(AppDisplayPreset::Same), 0, 0).ok());
    CHECK(independentDisplayPlan(preset(AppDisplayPreset::Custom), 0, 0).ok());

    const AppDisplayPlan unknownPhone = independentDisplayPlan(preset(AppDisplayPreset::P1080), 0, 0);
    CHECK_FALSE(unknownPhone.ok());
    CHECK(unknownPhone.problem == AppDisplayProblem::PhoneSizeUnknown);
    CHECK(appDisplayProblemText(unknownPhone.problem).contains(QStringLiteral("mirror")));

    const AppDisplayPlan unknownScreen =
        independentDisplayPlan(preset(AppDisplayPreset::Screen), kTallWidth, kTallHeight);
    CHECK_FALSE(unknownScreen.ok());
    CHECK(unknownScreen.problem == AppDisplayProblem::ScreenSizeUnknown);

    const AppDisplayPlan zero = independentDisplayPlan(preset(AppDisplayPreset::P1080), -1, kTallHeight);
    CHECK(zero.problem == AppDisplayProblem::PhoneSizeUnknown);
    CHECK(appDisplayProblemText(AppDisplayProblem::NoUsableSize).contains(QStringLiteral("no usable size")));
}

TEST_CASE("R10: an extreme screen shape keeps the largest side and the phone's short side")
{
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 3200, 400) ==
          AppDisplaySize{8192, 1080, 0});
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Screen), 1080, 2340, 400, 3200) ==
          AppDisplaySize{1080, 8192, 0});
}

TEST_CASE("R10: the computer screen's preset takes the density as the others do")
{
    IndependentDisplay setting = preset(AppDisplayPreset::Screen);
    setting.density = 420;
    CHECK(independentDisplaySize(setting, 1080, 2340, 1920, 1080) == AppDisplaySize{1920, 1080, 420});

    setting.density = 10;
    CHECK(independentDisplaySize(setting, 1080, 2340, 1920, 1080).density == 72);
}

TEST_CASE("R10: a custom size is rounded to a multiple of eight and kept in range")
{
    IndependentDisplay setting;
    setting.size = AppDisplayPreset::Custom;
    setting.width = 1001;
    setting.height = 2001;
    CHECK(independentDisplaySize(setting, kTallWidth, kTallHeight) == AppDisplaySize{1000, 2000, 0});

    setting.width = 100;
    setting.height = 10000;
    CHECK(independentDisplaySize(setting, kTallWidth, kTallHeight) == AppDisplaySize{320, 8192, 0});

    setting.width = 0;
    setting.height = 0;
    CHECK(independentDisplaySize(setting, kTallWidth, kTallHeight) == AppDisplaySize{320, 320, 0});
}

TEST_CASE("R10: the density stays the phone's unless it is set, and is kept in range")
{
    IndependentDisplay setting = preset(AppDisplayPreset::P1080);
    setting.density = 420;
    CHECK(independentDisplaySize(setting, kTallWidth, kTallHeight) == AppDisplaySize{1080, 2400, 420});

    setting.density = 10;
    CHECK(independentDisplaySize(setting, kTallWidth, kTallHeight).density == 72);
    setting.density = 2000;
    CHECK(independentDisplaySize(setting, kTallWidth, kTallHeight).density == 640);

    IndependentDisplay custom;
    custom.size = AppDisplayPreset::Custom;
    custom.width = 1000;
    custom.height = 1000;
    custom.density = 160;
    CHECK(independentDisplaySize(custom, 0, 0) == AppDisplaySize{1000, 1000, 160});
}

TEST_CASE("R12: the window preset starts at the phone's own size and is always a usable size")
{
    CHECK(independentDisplaySize(preset(AppDisplayPreset::Window), kTallWidth, kTallHeight) == AppDisplaySize{0, 0, 0});
    CHECK(independentDisplayPlan(preset(AppDisplayPreset::Window), 0, 0).ok());
    CHECK(independentDisplayPlan(preset(AppDisplayPreset::Window), -1, kTallHeight).ok());
}

TEST_CASE("R12: a window size becomes pixels aligned to eight and kept in range")
{
    CHECK(windowDisplaySize(1600, 900) == AppDisplaySize{1600, 900, 0});
    CHECK(windowDisplaySize(1601, 903) == AppDisplaySize{1600, 904, 0});
    CHECK(windowDisplaySize(100, 100) == AppDisplaySize{320, 320, 0});
    CHECK(windowDisplaySize(10000, 10000) == AppDisplaySize{8192, 8192, 0});
    CHECK(windowDisplaySize(0, 900).width == 0);
    CHECK(windowDisplaySize(1600, -1).height == 0);
    CHECK(windowDisplaySize(0, 0) == AppDisplaySize{0, 0, 0});
}
