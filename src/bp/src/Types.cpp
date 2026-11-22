#include "gs/bp/Types.h"

#include "gs/bp/Api.h"

#include <algorithm>
#include <array>

namespace gs::bp {

namespace {

struct BaseName {
    std::string_view name;
    Base base;
};

constexpr std::array<BaseName, 12> kBases{{
    {"bool", Base::Bool},
    {"int", Base::Int},
    {"float", Base::Float},
    {"text", Base::Text},
    {"point", Base::Point},
    {"region", Base::Region},
    {"image", Base::Image},
    {"color", Base::Color},
    {"key", Base::Key},
    {"duration", Base::Duration},
    {"component", Base::Component},
    {"any", Base::Any},
}};

bool nameStart(char c) noexcept
{
    const auto value = static_cast<unsigned char>(c);
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || value >= 0x80;
}

bool namePart(char c) noexcept
{
    return nameStart(c) || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

class Reader
{
public:
    explicit Reader(std::string_view text) noexcept : m_text(text) {}

    void skip() noexcept
    {
        while (m_at < m_text.size() && (m_text[m_at] == ' ' || m_text[m_at] == '\t' || m_text[m_at] == '\n'
                                        || m_text[m_at] == '\r')) {
            ++m_at;
        }
    }

    [[nodiscard]] bool done()
    {
        skip();
        return m_at >= m_text.size();
    }

    [[nodiscard]] bool accept(std::string_view token)
    {
        skip();
        if (m_text.substr(m_at).starts_with(token)) {
            m_at += token.size();
            return true;
        }
        return false;
    }

    [[nodiscard]] std::string_view name()
    {
        skip();
        const std::size_t start = m_at;
        if (m_at >= m_text.size() || !nameStart(m_text[m_at])) {
            return {};
        }
        while (m_at < m_text.size() && namePart(m_text[m_at])) {
            ++m_at;
        }
        return m_text.substr(start, m_at - start);
    }

    [[nodiscard]] std::string_view qualified()
    {
        skip();
        const std::size_t start = m_at;
        if (m_at >= m_text.size() || !nameStart(m_text[m_at])) {
            return {};
        }
        while (m_at < m_text.size() && (namePart(m_text[m_at]) || m_text[m_at] == ':')) {
            ++m_at;
        }
        return m_text.substr(start, m_at - start);
    }

private:
    std::string_view m_text;
    std::size_t m_at = 0;
};

std::optional<Base> baseOf(std::string_view name) noexcept
{
    const auto found = std::find_if(kBases.begin(), kBases.end(),
                                    [name](const BaseName& entry) { return entry.name == name; });
    return found == kBases.end() ? std::nullopt : std::optional<Base>(found->base);
}

std::optional<Type> readType(Reader& reader, int depth)
{
    if (depth > 4) {
        return std::nullopt;
    }
    reader.skip();
    if (reader.accept("list<")) {
        const std::optional<Type> element = readType(reader, depth + 1);
        if (!element || isContainer(*element) || !reader.accept(">")) {
            return std::nullopt;
        }
        Type made = *element;
        made.container = Container::List;
        return made;
    }
    if (reader.accept("set<")) {
        const std::optional<Type> element = readType(reader, depth + 1);
        if (!element || isContainer(*element) || !reader.accept(">")) {
            return std::nullopt;
        }
        Type made = *element;
        made.container = Container::Set;
        return made;
    }
    if (reader.accept("dict<")) {
        if (!reader.accept("text")) {
            return std::nullopt;
        }
        if (!reader.accept(",")) {
            return std::nullopt;
        }
        const std::optional<Type> element = readType(reader, depth + 1);
        if (!element || isContainer(*element) || !reader.accept(">")) {
            return std::nullopt;
        }
        Type made = *element;
        made.container = Container::Dict;
        return made;
    }
    const std::string_view word = reader.name();
    if (word.empty()) {
        return std::nullopt;
    }
    if (word == "struct" || word == "enum" || word == "object") {
        if (!reader.accept(":")) {
            return std::nullopt;
        }
        const std::string_view name = reader.qualified();
        if (name.empty()) {
            return std::nullopt;
        }
        Type made;
        made.base = word == "struct" ? Base::Struct : word == "enum" ? Base::Enum : Base::Object;
        made.name = std::string(name);
        return made;
    }
    const std::optional<Base> base = baseOf(word);
    if (!base) {
        return std::nullopt;
    }
    Type made;
    made.base = *base;
    return made;
}

std::string_view baseText(Base base) noexcept
{
    for (const BaseName& entry : kBases) {
        if (entry.base == base) {
            return entry.name;
        }
    }
    switch (base) {
    case Base::Struct:
        return "struct";
    case Base::Enum:
        return "enum";
    case Base::Object:
        return "object";
    case Base::Bool:
    case Base::Int:
    case Base::Float:
    case Base::Text:
    case Base::Point:
    case Base::Region:
    case Base::Image:
    case Base::Color:
    case Base::Key:
    case Base::Duration:
    case Base::Component:
    case Base::Any:
        break;
    }
    return "any";
}

}

std::optional<Type> parseType(std::string_view text)
{
    Reader reader(text);
    std::optional<Type> type = readType(reader, 0);
    if (!type || !reader.done()) {
        return std::nullopt;
    }
    return type;
}

std::string formatType(const Type& type)
{
    std::string inside;
    switch (type.base) {
    case Base::Struct:
        inside = "struct:" + type.name;
        break;
    case Base::Enum:
        inside = "enum:" + type.name;
        break;
    case Base::Object:
        inside = "object:" + type.name;
        break;
    case Base::Bool:
    case Base::Int:
    case Base::Float:
    case Base::Text:
    case Base::Point:
    case Base::Region:
    case Base::Image:
    case Base::Color:
    case Base::Key:
    case Base::Duration:
    case Base::Component:
    case Base::Any:
        inside = std::string(baseText(type.base));
        break;
    }
    switch (type.container) {
    case Container::None:
        return inside;
    case Container::List:
        return "list<" + inside + ">";
    case Container::Set:
        return "set<" + inside + ">";
    case Container::Dict:
        return "dict<text," + inside + ">";
    }
    return inside;
}

Type elementOf(const Type& type)
{
    Type made = type;
    made.container = Container::None;
    return made;
}

Type listOf(const Type& element)
{
    Type made = element;
    made.container = Container::List;
    return made;
}

bool isContainer(const Type& type) noexcept
{
    return type.container != Container::None;
}

bool converts(const Type& from, const Type& to) noexcept
{
    if (from.container != Container::None || to.container != Container::None) {
        return false;
    }
    if (to.base == Base::Text) {
        if (from.base == Base::Int || from.base == Base::Float || from.base == Base::Bool || from.base == Base::Point
            || from.base == Base::Enum || from.base == Base::Key || from.base == Base::Component) {
            return true;
        }
    }
    if (to.base == Base::Float
        && (from.base == Base::Int || from.base == Base::Duration || from.base == Base::Text)) {
        return true;
    }
    if (to.base == Base::Int && (from.base == Base::Text || from.base == Base::Enum)) {
        return true;
    }
    if (to.base == Base::Enum && from.base == Base::Text) {
        return true;
    }
    if (to.base == Base::Duration && (from.base == Base::Float || from.base == Base::Int)) {
        return true;
    }
    return to.base == Base::Point && from.base == Base::Region;
}

Fit fit(const Type& from, const Type& to)
{
    if (from == to) {
        return Fit::Same;
    }
    if (from.container == Container::None && from.base == Base::Any) {
        return Fit::Wildcard;
    }
    if (to.container == Container::None && to.base == Base::Any) {
        return Fit::Wildcard;
    }
    if (from.container == to.container) {
        if (from.container == Container::None) {
            return converts(from, to) ? Fit::Convert : Fit::None;
        }
        const Fit inner = fit(elementOf(from), elementOf(to));
        return inner == Fit::Same || inner == Fit::Wildcard ? inner : Fit::None;
    }
    if (from.container == Container::List && to.container == Container::None && to.base == Base::Text) {
        return Fit::Convert;
    }
    return Fit::None;
}

Fit fit(std::string_view from, std::string_view to)
{
    const std::optional<Type> source = parseType(from);
    const std::optional<Type> target = parseType(to);
    if (!source || !target) {
        return Fit::None;
    }
    return fit(*source, *target);
}

bool explicitConvert(const Type& from, const Type& to)
{
    if (from.container == Container::None && to.container == Container::None && from.base == Base::Float
        && to.base == Base::Int) {
        return true;
    }
    return fit(from, to) == Fit::Convert;
}

bool explicitConvert(std::string_view from, std::string_view to)
{
    const std::optional<Type> source = parseType(from);
    const std::optional<Type> target = parseType(to);
    if (!source || !target) {
        return false;
    }
    return explicitConvert(*source, *target);
}

Fit fit(const Type& from, const Type& to, const Api* api)
{
    if (api != nullptr && from.container == to.container) {
        if (from.container == Container::None) {
            if (from.base == Base::Object && to.base == Base::Object && from.name != to.name
                && api->derives(from.name, to.name)) {
                return Fit::Same;
            }
            if (from.base == Base::Object && to.base == Base::Component && api->derives(from.name, "Component")) {
                return Fit::Same;
            }
        } else {
            const Fit inner = fit(elementOf(from), elementOf(to), api);
            if (inner == Fit::Same || inner == Fit::Wildcard) {
                return inner;
            }
        }
    }
    return fit(from, to);
}

Fit fit(std::string_view from, std::string_view to, const Api* api)
{
    const std::optional<Type> source = parseType(from);
    const std::optional<Type> target = parseType(to);
    if (!source || !target) {
        return Fit::None;
    }
    return fit(*source, *target, api);
}

}
