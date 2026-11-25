#pragma once

#include "gs/bp/Rules.h"

#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

class Labels;

[[nodiscard]] std::string_view ruleTemplate(std::string_view code) noexcept;
[[nodiscard]] int ruleArgumentCount(std::string_view code) noexcept;
[[nodiscard]] std::vector<std::string_view> ruleCodes();
[[nodiscard]] std::string fillRuleText(std::string_view pattern, const std::vector<std::string>& args);
[[nodiscard]] std::string ruleSentence(std::string_view code, const std::vector<std::string>& args);
[[nodiscard]] std::string ruleText(const Labels* labels, std::string_view code, const std::vector<std::string>& args);
[[nodiscard]] Diagnostic ruleProblem(Severity severity, std::string_view code, std::string_view graph,
                                     std::string_view node, std::string_view pin, std::vector<std::string> args);

}
