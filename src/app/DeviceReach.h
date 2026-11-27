#pragma once

#include <cstdint>

namespace gs::app {

enum class DeviceReach : std::uint8_t { Online, Reconnecting, Offline };

struct RowSources {
    bool listed = false;
    bool demo = false;
    bool aoaOnly = false;
    bool capture = false;
    bool provided = false;
    bool transported = false;

    friend bool operator==(const RowSources&, const RowSources&) = default;
};

[[nodiscard]] constexpr bool listedByAdb(RowSources sources) noexcept
{
    return sources.listed && !sources.demo && !sources.aoaOnly && !sources.capture && !sources.provided &&
           !sources.transported;
}

[[nodiscard]] constexpr DeviceReach shownReach(DeviceReach reach, bool listed) noexcept
{
    return listed && reach == DeviceReach::Offline ? DeviceReach::Online : reach;
}

struct ScreenshotChannel {
    bool phone = false;
    bool streaming = false;
    bool controller = false;
    bool appDisplay = false;
    bool bulkReady = false;
    bool capability = false;

    friend bool operator==(const ScreenshotChannel&, const ScreenshotChannel&) = default;
};

enum class ScreenshotProblem : std::uint8_t {
    None,
    NotAPhone,
    NotMirroring,
    NoControlChannel,
    AppDisplay,
    ChannelNotOpen,
    NoCapability,
};

[[nodiscard]] constexpr ScreenshotProblem screenshotProblem(ScreenshotChannel channel) noexcept
{
    if (!channel.phone) {
        return ScreenshotProblem::NotAPhone;
    }
    if (!channel.streaming) {
        return ScreenshotProblem::NotMirroring;
    }
    if (!channel.controller) {
        return ScreenshotProblem::NoControlChannel;
    }
    if (channel.appDisplay) {
        return ScreenshotProblem::AppDisplay;
    }
    if (!channel.bulkReady) {
        return ScreenshotProblem::ChannelNotOpen;
    }
    if (!channel.capability) {
        return ScreenshotProblem::NoCapability;
    }
    return ScreenshotProblem::None;
}

[[nodiscard]] constexpr bool screenshotPossible(ScreenshotChannel channel) noexcept
{
    return screenshotProblem(channel) == ScreenshotProblem::None;
}

}
