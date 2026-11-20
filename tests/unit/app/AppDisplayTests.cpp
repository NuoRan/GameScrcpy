#include "AppDisplay.h"

#include <doctest/doctest.h>

using gs::app::AppDisplaySize;
using gs::app::independentDisplaySize;
using gs::app::settings::AppDisplayPreset;
using gs::app::settings::IndependentDisplay;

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
