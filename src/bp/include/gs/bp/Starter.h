#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"

#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

[[nodiscard]] std::vector<std::string> controlEventsOf(const Context& environment, std::string_view shape);
[[nodiscard]] Asset controlStarter(const Context& environment, std::string_view control);
[[nodiscard]] bool isControlStarter(const Asset& asset, const Context& environment);

}
