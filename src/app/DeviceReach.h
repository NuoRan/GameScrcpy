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

}