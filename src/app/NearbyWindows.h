#pragma once

#include "NearbyPhones.h"

#include <memory>

namespace gs::app {

[[nodiscard]] std::unique_ptr<NearbyBrowser> makeWindowsNearbyBrowser();

}