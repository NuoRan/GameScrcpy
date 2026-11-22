#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"

#include <nlohmann/json.hpp>

#include <string>
#include <string_view>

namespace gs::bp {

void readCodeTypes(Context& context, std::string_view typescript);

[[nodiscard]] const StructDef* findStruct(const Context& context, const Asset& asset, std::string_view id) noexcept;
[[nodiscard]] const EnumDef* findEnum(const Context& context, const Asset& asset, std::string_view id) noexcept;

[[nodiscard]] bool isCodeType(std::string_view id) noexcept;
[[nodiscard]] bool isCodeEnum(const EnumDef& def) noexcept;
[[nodiscard]] nlohmann::json enumValueOf(const EnumDef& def, std::string_view option);
[[nodiscard]] std::string enumValueText(const EnumDef& def, std::string_view option);
[[nodiscard]] bool enumHasValue(const EnumDef& def, const nlohmann::json& value);

}
