#include "SmokeQml.h"

#include <array>

namespace gs::app {
namespace {

constexpr std::string_view kQmlCategory = "qml";
constexpr std::string_view kJsCategory = "js";

struct Harmless {
    std::string_view text;
    std::string_view source;
};

constexpr std::array<Harmless, 0> kHarmless{};

constexpr bool mentions(std::string_view text, std::string_view part) noexcept
{
    return text.find(part) != std::string_view::npos;
}

}

bool smokeFromQml(std::string_view category) noexcept
{
    return category == kQmlCategory || category == kJsCategory;
}

bool smokeKnownHarmless(std::string_view text, std::string_view source) noexcept
{
    for (const Harmless& entry : kHarmless) {
        if (!entry.text.empty() && !entry.source.empty() && mentions(text, entry.text) &&
            mentions(source, entry.source)) {
            return true;
        }
    }
    return false;
}

bool smokeReportsProblem(const SmokeMessage& message) noexcept
{
    if (message.type != QtWarningMsg && message.type != QtCriticalMsg && message.type != QtFatalMsg) {
        return false;
    }
    return !smokeKnownHarmless(message.text, message.file);
}

}
