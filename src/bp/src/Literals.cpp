#include "gs/bp/Literals.h"

#include "gs/bp/Api.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace gs::bp {

namespace {

using Json = nlohmann::json;

constexpr int kMaxDepth = 8;
constexpr std::size_t kMaxItems = 1024;

std::string labelText(const Context& context, std::string_view key)
{
    const std::string said = context.labels != nullptr ? context.labels->text(key) : std::string();
    return said.empty() ? std::string(key) : said;
}

std::string filled(std::string pattern, std::string_view value)
{
    if (const std::size_t at = pattern.find("%1"); at != std::string::npos) {
        pattern.replace(at, 2, value);
    }
    return pattern;
}

std::string under(std::string_view base, std::string_view name)
{
    return "." + std::string(name) + std::string(base);
}

std::string itemAt(std::string_view base, std::size_t index)
{
    return "[" + std::to_string(index) + "]" + std::string(base);
}

bool fitsApi(const Api& api, const TypeRef& type, const Json& value, std::string& rel, int depth);

bool fitsProperties(const Api& api, const std::vector<TypeProp>& props, const Json& value, std::string& rel, int depth)
{
    rel.clear();
    if (!value.is_object() || value.size() > kMaxItems) {
        return false;
    }
    const TypeProp* extra = nullptr;
    for (const TypeProp& prop : props) {
        if (prop.name == "[]") {
            extra = &prop;
        }
    }
    for (auto it = value.begin(); it != value.end(); ++it) {
        const TypeProp* found = extra;
        for (const TypeProp& prop : props) {
            if (prop.name == it.key()) {
                found = &prop;
                break;
            }
        }
        if (found == nullptr) {
            rel = "." + it.key();
            return false;
        }
        std::string child;
        if (!fitsApi(api, found->type, *it, child, depth + 1)) {
            rel = under(child, it.key());
            return false;
        }
    }
    return true;
}

bool fitsItems(const Api& api, const TypeRef& element, const Json& value, std::string& rel, int depth)
{
    rel.clear();
    if (!value.is_array() || value.size() > kMaxItems) {
        return false;
    }
    std::size_t index = 0;
    for (const Json& item : value) {
        std::string child;
        if (!fitsApi(api, element, item, child, depth + 1)) {
            rel = itemAt(child, index);
            return false;
        }
        ++index;
    }
    return true;
}

bool fitsKeyed(const Api& api, const TypeRef& element, const Json& value, std::string& rel, int depth)
{
    rel.clear();
    if (!value.is_object() || value.size() > kMaxItems) {
        return false;
    }
    for (auto it = value.begin(); it != value.end(); ++it) {
        std::string child;
        if (!fitsApi(api, element, *it, child, depth + 1)) {
            rel = under(child, it.key());
            return false;
        }
    }
    return true;
}

bool fitsLiteral(std::string_view text, const Json& value, std::string& rel)
{
    rel.clear();
    if (text.size() >= 2 && (text.front() == '"' || text.front() == '\'')) {
        const std::string inner(text.substr(1, text.size() - 2));
        return value.is_string() && value.get<std::string>() == inner;
    }
    if (text == "true") {
        return value.is_boolean() && value.get<bool>();
    }
    if (text == "false") {
        return value.is_boolean() && !value.get<bool>();
    }
    if (text == "null") {
        return value.is_null();
    }
    const Json literal = Json::parse(text.begin(), text.end(), nullptr, false);
    if (!literal.is_discarded() && literal.is_number()) {
        return value.is_number() && value.get<double>() == literal.get<double>();
    }
    return value.is_string() && value.get<std::string>() == text;
}

bool fitsApi(const Api& api, const TypeRef& raw, const Json& value, std::string& rel, int depth)
{
    rel.clear();
    if (depth > kMaxDepth) {
        return false;
    }
    const TypeRef type = api.resolve(raw);
    if (type == nullptr) {
        return true;
    }
    switch (type->kind) {
    case TypeNode::Kind::Unknown:
        return true;
    case TypeNode::Kind::Name: {
        const std::string& name = type->name;
        if (name == "any" || name == "unknown") {
            return true;
        }
        if (name == "never") {
            return false;
        }
        if (name == "null" || name == "undefined" || name == "void") {
            return value.is_null();
        }
        if (name == "number") {
            return value.is_number();
        }
        if (name == "string") {
            return value.is_string();
        }
        if (name == "boolean" || name == "true" || name == "false") {
            return value.is_boolean();
        }
        if (name == "object") {
            return value.is_object();
        }
        if (name == "Function") {
            return value.is_null();
        }
        if (name == "Array" || name == "ReadonlyArray" || name == "Set" || name == "ReadonlySet") {
            return fitsItems(api, type->items.empty() ? nullptr : type->items.front(), value, rel, depth);
        }
        if (name == "Map" || name == "ReadonlyMap" || name == "Record") {
            const TypeRef element = type->items.size() > 1 ? type->items[1] : nullptr;
            return fitsKeyed(api, element, value, rel, depth);
        }
        if (name == "Promise") {
            return fitsApi(api, type->result, value, rel, depth + 1);
        }
        if (api.interfaces.contains(name)) {
            std::vector<TypeProp> props;
            for (const ApiMember* member : api.members(name)) {
                if (member != nullptr && member->property) {
                    props.push_back(TypeProp{.name = member->name,
                                             .type = member->type,
                                             .optional = false,
                                             .readonly = member->readonly,
                                             .method = false});
                }
            }
            return fitsProperties(api, props, value, rel, depth);
        }
        const std::vector<TypeProp> props = propsOf(api, type);
        if (!props.empty()) {
            return fitsProperties(api, props, value, rel, depth);
        }
        return true;
    }
    case TypeNode::Kind::Literal:
        return fitsLiteral(type->name, value, rel);
    case TypeNode::Kind::Object:
        return fitsProperties(api, type->props, value, rel, depth);
    case TypeNode::Kind::Array:
        return fitsItems(api, type->items.empty() ? nullptr : type->items.front(), value, rel, depth);
    case TypeNode::Kind::Tuple:
        return fitsItems(api, type->items.empty() ? nullptr : type->items.front(), value, rel, depth);
    case TypeNode::Kind::Keyof:
        return value.is_string();
    case TypeNode::Kind::Template:
        return value.is_string();
    case TypeNode::Kind::Function:
        return value.is_null();
    case TypeNode::Kind::Union: {
        std::string best;
        for (const TypeRef& part : type->items) {
            std::string child;
            if (fitsApi(api, part, value, child, depth + 1)) {
                return true;
            }
            if (child.size() > best.size()) {
                best = std::move(child);
            }
        }
        rel = std::move(best);
        return false;
    }
    case TypeNode::Kind::Intersection: {
        for (const TypeRef& part : type->items) {
            std::string child;
            if (!fitsApi(api, part, value, child, depth + 1)) {
                rel = std::move(child);
                return false;
            }
        }
        return true;
    }
    }
    return true;
}

bool fitsValue(const Asset& asset, const Context& context, const Type& type, const Json& value, std::string& rel,
               int depth)
{
    rel.clear();
    if (depth > kMaxDepth) {
        return false;
    }
    switch (type.container) {
    case Container::List:
    case Container::Set: {
        if (!value.is_array() || value.size() > kMaxItems) {
            return false;
        }
        const Type element = elementOf(type);
        std::size_t index = 0;
        for (const Json& item : value) {
            std::string child;
            if (!fitsValue(asset, context, element, item, child, depth + 1)) {
                rel = itemAt(child, index);
                return false;
            }
            ++index;
        }
        return true;
    }
    case Container::Dict: {
        if (!value.is_object() || value.size() > kMaxItems) {
            return false;
        }
        const Type element = elementOf(type);
        for (auto it = value.begin(); it != value.end(); ++it) {
            std::string child;
            if (!fitsValue(asset, context, element, *it, child, depth + 1)) {
                rel = under(child, it.key());
                return false;
            }
        }
        return true;
    }
    case Container::None:
        break;
    }
    switch (type.base) {
    case Base::Bool:
        return value.is_boolean();
    case Base::Int:
        if (value.is_number_integer()) {
            return true;
        }
        return value.is_number_float() && std::floor(value.get<double>()) == value.get<double>();
    case Base::Float:
    case Base::Duration:
        return value.is_number();
    case Base::Text:
    case Base::Image:
    case Base::Key:
    case Base::Color:
    case Base::Component:
        return value.is_string();
    case Base::Point: {
        if (!value.is_object()) {
            return false;
        }
        if (value.contains("point")) {
            return value["point"].is_string();
        }
        if (!value.contains("x") || !value.contains("y")) {
            return false;
        }
        if (!value["x"].is_number()) {
            rel = ".x";
            return false;
        }
        if (!value["y"].is_number()) {
            rel = ".y";
            return false;
        }
        return true;
    }
    case Base::Region: {
        if (!value.is_object()) {
            return false;
        }
        if (value.contains("region")) {
            return value["region"].is_string();
        }
        for (const char* field : {"x", "y", "width", "height"}) {
            if (!value.contains(field)) {
                return false;
            }
            if (!value[field].is_number()) {
                rel = std::string(".") + field;
                return false;
            }
        }
        return true;
    }
    case Base::Struct: {
        const StructDef* definition = findStruct(asset, type.name);
        if (definition == nullptr) {
            return value.is_object();
        }
        if (!value.is_object() || value.size() > kMaxItems) {
            return false;
        }
        for (auto it = value.begin(); it != value.end(); ++it) {
            const auto field = std::find_if(definition->fields.begin(), definition->fields.end(),
                                            [&it](const Param& param) { return param.name == it.key(); });
            if (field == definition->fields.end()) {
                rel = "." + it.key();
                return false;
            }
            const std::optional<Type> fieldType = parseType(field->type);
            if (!fieldType.has_value()) {
                continue;
            }
            std::string child;
            if (!fitsValue(asset, context, *fieldType, *it, child, depth + 1)) {
                rel = under(child, it.key());
                return false;
            }
        }
        return true;
    }
    case Base::Enum: {
        const EnumDef* definition = findEnum(asset, type.name);
        if (definition == nullptr) {
            return value.is_string();
        }
        if (!value.is_string()) {
            return false;
        }
        const std::string option = value.get<std::string>();
        return std::find(definition->options.begin(), definition->options.end(), option) != definition->options.end();
    }
    case Base::Object: {
        if (!value.is_object()) {
            return false;
        }
        if (context.api == nullptr) {
            return true;
        }
        return fitsApi(*context.api, parseTypeText(type.name), value, rel, depth + 1);
    }
    case Base::Any:
        return true;
    }
    return true;
}

}

std::string literalProblem(const Asset& asset, const Context& context, std::string_view type,
                           const nlohmann::json& value)
{
    const std::optional<Type> parsed = parseType(type);
    if (!parsed.has_value()) {
        return {};
    }
    std::string rel;
    if (fitsValue(asset, context, *parsed, value, rel, 0)) {
        return {};
    }
    const std::string path = !rel.empty() && rel.front() == '.' ? rel.substr(1) : rel;
    if (path.empty()) {
        return labelText(context, "reason:badValue");
    }
    return filled(labelText(context, "reason:badValueAt"), path);
}

}
