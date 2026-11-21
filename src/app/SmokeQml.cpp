#include "SmokeQml.h"

#include <array>
#include <cstddef>

namespace gs::app {
namespace {

constexpr std::string_view kQmlCategory = "qml";
constexpr std::string_view kJsCategory = "js";
constexpr std::string_view kQmlCategoryPrefix = "qt.qml.";
constexpr std::string_view kResourcePrefix = "qrc:";
constexpr std::string_view kQmlSuffix = ".qml";

struct Harmless {
    std::string_view text;
    std::string_view source;
};

constexpr std::array<Harmless, 0> kHarmless{};

constexpr std::array kProblemTexts{
    std::string_view("Cannot override FINAL property"),
    std::string_view("is not a type"),
    std::string_view("not created"),
    std::string_view("ReferenceError"),
    std::string_view("TypeError"),
    std::string_view("Cannot assign to non-existent property"),
    std::string_view("Binding loop detected"),
    std::string_view("Unable to assign"),
    std::string_view("Cannot read property"),
};

constexpr bool startsWith(std::string_view text, std::string_view prefix) noexcept
{
    return text.size() >= prefix.size() && text.substr(0, prefix.size()) == prefix;
}

constexpr char lower(char value) noexcept
{
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
}

constexpr bool endsWithIgnoreCase(std::string_view text, std::string_view suffix) noexcept
{
    if (text.size() < suffix.size()) {
        return false;
    }
    const std::string_view tail = text.substr(text.size() - suffix.size());
    for (std::size_t index = 0; index < tail.size(); ++index) {
        if (lower(tail[index]) != lower(suffix[index])) {
            return false;
        }
    }
    return true;
}

constexpr bool typeUnavailable(std::string_view text) noexcept
{
    const std::size_t start = text.find("Type ");
    return start != std::string_view::npos && text.find(" unavailable", start + 5) != std::string_view::npos;
}

}

bool smokeFromQml(std::string_view category, std::string_view file) noexcept
{
    if (category == kQmlCategory || category == kJsCategory || startsWith(category, kQmlCategoryPrefix)) {
        return true;
    }
    return startsWith(file, kResourcePrefix) || endsWithIgnoreCase(file, kQmlSuffix);
}

bool smokeKnownHarmless(std::string_view text) noexcept
{
    for (const Harmless& entry : kHarmless) {
        if (!entry.text.empty() && text.find(entry.text) != std::string_view::npos) {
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
    if (smokeKnownHarmless(message.text)) {
        return false;
    }
    if (smokeFromQml(message.category, message.file) || typeUnavailable(message.text)) {
        return true;
    }
    for (const std::string_view problem : kProblemTexts) {
        if (message.text.find(problem) != std::string_view::npos) {
            return true;
        }
    }
    return false;
}

}
