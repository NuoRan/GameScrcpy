#include "AppDisplay.h"

#include <algorithm>
#include <cmath>

namespace gs::app {

namespace {

constexpr int kAlignment = 8;
constexpr int kMinimumSide = 320;
constexpr int kMaximumSide = 8192;
constexpr int kMinimumDensity = 72;
constexpr int kMaximumDensity = 640;

int aligned(int value)
{
    const int rounded = (std::max(value, 0) + kAlignment / 2) / kAlignment * kAlignment;
    return std::clamp(rounded, kAlignment, kMaximumSide);
}

int longSideOf(int shortSide, int naturalWidth, int naturalHeight)
{
    const int naturalShort = std::min(naturalWidth, naturalHeight);
    if (naturalWidth <= 0 || naturalHeight <= 0 || naturalShort <= 0) {
        return 0;
    }
    const int naturalLong = std::max(naturalWidth, naturalHeight);
    const double scale = static_cast<double>(shortSide) / naturalShort;
    return aligned(static_cast<int>(std::lround(naturalLong * scale)));
}

int shortSideOf(settings::AppDisplayPreset preset)
{
    switch (preset) {
    case settings::AppDisplayPreset::P720:
        return 720;
    case settings::AppDisplayPreset::P1080:
        return 1080;
    case settings::AppDisplayPreset::P1440:
        return 1440;
    case settings::AppDisplayPreset::Same:
    case settings::AppDisplayPreset::Custom:
        break;
    }
    return 0;
}

}

AppDisplaySize independentDisplaySize(const settings::IndependentDisplay& setting, int naturalWidth, int naturalHeight)
{
    AppDisplaySize size;
    if (const int shortSide = shortSideOf(setting.size); shortSide > 0) {
        if (const int longSide = longSideOf(shortSide, naturalWidth, naturalHeight); longSide > 0) {
            const bool widthIsLong = naturalWidth >= naturalHeight;
            size.width = widthIsLong ? longSide : shortSide;
            size.height = widthIsLong ? shortSide : longSide;
        }
    } else if (setting.size == settings::AppDisplayPreset::Custom) {
        size.width = std::clamp(aligned(setting.width), kMinimumSide, kMaximumSide);
        size.height = std::clamp(aligned(setting.height), kMinimumSide, kMaximumSide);
    }
    if (setting.density > 0) {
        size.density = std::clamp(setting.density, kMinimumDensity, kMaximumDensity);
    }
    return size;
}

}
