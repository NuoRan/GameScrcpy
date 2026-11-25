#pragma once

#include <gs/bp/Context.h>

#include <string>
#include <string_view>

namespace gs::app {

class BlueprintLabels final : public bp::Labels
{
public:
    [[nodiscard]] std::string text(std::string_view key) const override;
    [[nodiscard]] std::string english(std::string_view key) const override;
    [[nodiscard]] std::string keyName(std::string_view key) const override;
    [[nodiscard]] std::string earlierNames(std::string_view name) const override;
    [[nodiscard]] std::string rule(std::string_view code) const override;

    [[nodiscard]] static const char* source(std::string_view key) noexcept;
};

}
