#pragma once

#include <cstdint>

namespace gs::app {

enum class DeviceReach : std::uint8_t { Online, Reconnecting, Offline };

[[nodiscard]] constexpr DeviceReach shownReach(DeviceReach reach, bool listedByAdb) noexcept
{
    return listedByAdb && reach == DeviceReach::Offline ? DeviceReach::Online : reach;
}

}
