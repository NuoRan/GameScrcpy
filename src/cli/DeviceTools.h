#pragma once

#include <string_view>
#include <vector>

namespace gs::cli {

[[nodiscard]] int runDeviceCommand(const std::vector<std::wstring_view>& args);

}