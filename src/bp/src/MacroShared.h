#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/Rules.h"

#include <string>
#include <string_view>
#include <vector>

namespace gs::bp::detail {

[[nodiscard]] bool execType(std::string_view type);
[[nodiscard]] bool nestedKind(GraphKind kind) noexcept;
[[nodiscard]] std::string_view entryTypeOf(GraphKind kind) noexcept;
[[nodiscard]] std::string_view exitTypeOf(GraphKind kind) noexcept;
[[nodiscard]] const Graph* nestedGraphOf(const Asset& asset, const Context& context, const Node& node);
[[nodiscard]] Asset expandNested(const Asset& asset, const Context& context, std::vector<Diagnostic>& problems);

}
