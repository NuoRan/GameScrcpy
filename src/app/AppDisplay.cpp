#include "AppDisplay.h"

#include <QCoreApplication>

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
    case settings::AppDisplayPreset::Screen:
    case settings::AppDisplayPreset::Window:
    case settings::AppDisplayPreset::Custom:
        break;
    }
    return 0;
}

AppDisplaySize screenDisplaySize(int naturalWidth, int naturalHeight, int screenWidth,
                                 int screenHeight)
{
    if (naturalWidth <= 0 || naturalHeight <= 0 || screenWidth <= 0 || screenHeight <= 0) {
        return {};
    }
    const int screenLong = std::max(screenWidth, screenHeight);
    const int screenShort = std::min(screenWidth, screenHeight);
    const int shortSide =
        std::clamp(std::min(naturalWidth, naturalHeight), kMinimumSide, kMaximumSide);
    const double scale = static_cast<double>(screenLong) / screenShort;
    const int longSide = aligned(static_cast<int>(std::lround(shortSide * scale)));
    const bool widthIsLong = screenWidth >= screenHeight;
    AppDisplaySize size;
    size.width = widthIsLong ? longSide : shortSide;
    size.height = widthIsLong ? shortSide : longSide;
    return size;
}

}

AppDisplaySize independentDisplaySize(const settings::IndependentDisplay& setting, int naturalWidth,
                                      int naturalHeight, int screenWidth, int screenHeight)
{
    AppDisplaySize size;
    if (setting.size == settings::AppDisplayPreset::Screen) {
        size = screenDisplaySize(naturalWidth, naturalHeight, screenWidth, screenHeight);
    } else if (const int shortSide = shortSideOf(setting.size); shortSide > 0) {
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

AppDisplaySize windowDisplaySize(int windowWidth, int windowHeight)
{
    if (windowWidth <= 0 || windowHeight <= 0) {
        return {};
    }
    AppDisplaySize size;
    size.width = std::clamp(aligned(windowWidth), kMinimumSide, kMaximumSide);
    size.height = std::clamp(aligned(windowHeight), kMinimumSide, kMaximumSide);
    return size;
}

QString appDisplayProblemText(AppDisplayProblem problem)
{
    switch (problem) {
    case AppDisplayProblem::PhoneSizeUnknown:
        return QCoreApplication::translate("AppDisplay", "This phone's screen size is not known yet, so an "
                                                        "independent display cannot be sized; mirror the phone's "
                                                        "screen once first.");
    case AppDisplayProblem::ScreenSizeUnknown:
        return QCoreApplication::translate("AppDisplay", "This computer's screen size is not known, so a display "
                                                        "shaped like it cannot be described.");
    case AppDisplayProblem::NoUsableSize:
        return QCoreApplication::translate("AppDisplay", "The independent display has no usable size.");
    case AppDisplayProblem::None:
        break;
    }
    return {};
}

AppDisplayPlan independentDisplayPlan(const settings::IndependentDisplay& setting, int naturalWidth,
                                      int naturalHeight, int screenWidth, int screenHeight)
{
    AppDisplayPlan plan;
    plan.size = independentDisplaySize(setting, naturalWidth, naturalHeight, screenWidth, screenHeight);
    if (setting.size == settings::AppDisplayPreset::Same || setting.size == settings::AppDisplayPreset::Window ||
        (plan.size.width > 0 && plan.size.height > 0)) {
        return plan;
    }
    if (naturalWidth <= 0 || naturalHeight <= 0) {
        plan.problem = AppDisplayProblem::PhoneSizeUnknown;
        return plan;
    }
    if (setting.size == settings::AppDisplayPreset::Screen && (screenWidth <= 0 || screenHeight <= 0)) {
        plan.problem = AppDisplayProblem::ScreenSizeUnknown;
        return plan;
    }
    plan.problem = AppDisplayProblem::NoUsableSize;
    return plan;
}

}
