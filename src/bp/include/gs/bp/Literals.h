#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>

namespace gs::bp {

[[nodiscard]] std::string literalProblem(const Asset& asset, const Context& context, std::string_view type,
                                         const nlohmann::json& value);

}
