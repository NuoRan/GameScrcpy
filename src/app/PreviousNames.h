#pragma once

#include <string>
#include <string_view>

namespace gs::app {

[[nodiscard]] std::string earlierNamesOf(std::string_view name);

}
