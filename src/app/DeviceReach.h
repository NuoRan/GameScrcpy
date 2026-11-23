#pragma once

#include <cstdint>

namespace gs::app {

enum class DeviceReach : std::uint8_t { Online, Reconnecting, Offline };

}