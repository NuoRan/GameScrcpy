#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

using OpenTexts = std::map<std::string, std::string, std::less<>>;

[[nodiscard]] std::vector<std::string> referenceTargets(const Asset& asset, const Node& node, const Context& context);
[[nodiscard]] std::string referenceDetail(const Asset& asset, const Graph& graph, const Node& node,
                                         std::string_view what, const Context& context);
[[nodiscard]] std::string pageTitleOf(const Asset& asset, const Context& context, std::string_view page);
[[nodiscard]] std::string referenceName(const Asset& asset, const Context& context, std::string_view what);
[[nodiscard]] nlohmann::ordered_json referencesInFolder(const std::filesystem::path& folder, std::string_view origin,
                                                        std::string_view what, std::shared_ptr<const Api> api,
                                                        const Labels* labels, const OpenTexts& open = {});
[[nodiscard]] nlohmann::ordered_json findInFolder(const std::filesystem::path& folder, std::string_view query,
                                                  std::shared_ptr<const Api> api, const Labels* labels,
                                                  const OpenTexts& open = {});

}
