#pragma once

#include <gs/adb/DeviceList.h>

#include <cstdint>

namespace gs::app {

enum class DeviceReach : std::uint8_t { Online, Reconnecting, Unauthorized, Offline, Unusable, Missing };

[[nodiscard]] constexpr DeviceReach deviceReachOf(adb::DeviceState state) noexcept
{
    switch (state) {
    case adb::DeviceState::Device:
        return DeviceReach::Online;
    case adb::DeviceState::Unauthorized:
    case adb::DeviceState::Authorizing:
        return DeviceReach::Unauthorized;
    case adb::DeviceState::Offline:
        return DeviceReach::Offline;
    case adb::DeviceState::Connecting:
    case adb::DeviceState::Recovery:
    case adb::DeviceState::Sideload:
    case adb::DeviceState::Bootloader:
    case adb::DeviceState::NoPermissions:
    case adb::DeviceState::Host:
    case adb::DeviceState::Unknown:
        break;
    }
    return DeviceReach::Unusable;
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
