#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace gs::bp {

class Api;

enum class Base : std::uint8_t {
    Bool,
    Int,
    Float,
    Text,
    Point,
    Region,
    Image,
    Color,
    Key,
    Duration,
    Component,
    Any,
    Struct,
    Enum,
    Object,
};

enum class Container : std::uint8_t { None, List, Set, Dict };

struct Type {
    Base base = Base::Any;
    std::string name;
    Container container = Container::None;

    friend bool operator==(const Type&, const Type&) = default;
};

enum class Fit : std::uint8_t { Same, Wildcard, Convert, None };

[[nodiscard]] std::optional<Type> parseType(std::string_view text);
[[nodiscard]] std::string formatType(const Type& type);
[[nodiscard]] Type elementOf(const Type& type);
[[nodiscard]] Type listOf(const Type& element);
[[nodiscard]] bool isContainer(const Type& type) noexcept;
[[nodiscard]] Fit fit(const Type& from, const Type& to);
[[nodiscard]] Fit fit(std::string_view from, std::string_view to);
[[nodiscard]] bool converts(const Type& from, const Type& to) noexcept;
[[nodiscard]] bool explicitConvert(const Type& from, const Type& to);
[[nodiscard]] bool explicitConvert(std::string_view from, std::string_view to);
[[nodiscard]] Fit fit(const Type& from, const Type& to, const Api* api);
[[nodiscard]] Fit fit(std::string_view from, std::string_view to, const Api* api);

}
