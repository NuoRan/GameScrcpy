#include "CodeTypes.h"

#include "CompileShared.h"

#include <gs/tsstrip/Tokens.h>

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

using tsstrip::CodeToken;
using tsstrip::TokenKind;

bool opensBracket(std::string_view text) noexcept
{
    return text == "(" || text == "[" || text == "{";
}

bool closesBracket(std::string_view text) noexcept
{
    return text == ")" || text == "]" || text == "}";
}

std::string unquoted(std::string_view text)
{
    if (text.size() >= 2 && (text.front() == '"' || text.front() == '\'' || text.front() == '`')) {
        return std::string(text.substr(1, text.size() - 2));
    }
    return std::string(text);
}

std::optional<double> numberValue(std::string_view text)
{
    const std::string copy(text);
    char* stop = nullptr;
    const double value = std::strtod(copy.c_str(), &stop);
    if (stop == nullptr || *stop != '\0' || stop == copy.c_str()) {
        return std::nullopt;
    }
    return value;
}

struct RawField {
    std::string name;
    std::vector<std::string> type;
};

struct RawShape {
    std::string name;
    std::vector<RawField> fields;
};

struct RawEnum {
    std::string name;
    std::vector<std::string> options;
    std::vector<nlohmann::json> values;
};

struct RawFunction {
    std::string name;
    std::vector<std::vector<std::string>> params;
    std::vector<std::string> result;
};

bool readFields(const std::vector<CodeToken>& tokens, std::size_t& at, std::vector<RawField>& fields)
{
    if (at >= tokens.size() || tokens[at].text != "{") {
        return false;
    }
    ++at;
    while (at < tokens.size()) {
        const std::string_view text = tokens[at].text;
        if (text == "}") {
            ++at;
            return true;
        }
        if (text == "," || text == ";") {
            ++at;
            continue;
        }
        if (tokens[at].kind != TokenKind::Name) {
            return false;
        }
        RawField field;
        field.name = std::string(text);
        ++at;
        if (field.name == "readonly" && at < tokens.size() && tokens[at].kind == TokenKind::Name) {
            field.name = std::string(tokens[at].text);
            ++at;
        }
        if (at < tokens.size() && tokens[at].text == "?") {
            ++at;
        }
        if (at >= tokens.size() || tokens[at].text != ":") {
            return false;
        }
        ++at;
        int depth = 0;
        int angles = 0;
        while (at < tokens.size()) {
            const std::string_view part = tokens[at].text;
            if (depth == 0 && angles == 0 && (part == "," || part == ";" || part == "}")) {
                break;
            }
            if (opensBracket(part)) {
                ++depth;
            } else if (closesBracket(part)) {
                if (depth == 0) {
                    return false;
                }
                --depth;
            } else if (depth == 0 && part == "<") {
                ++angles;
            } else if (depth == 0 && angles > 0 && part == ">") {
                --angles;
            }
            field.type.emplace_back(part);
            ++at;
        }
        if (field.type.empty() || depth != 0 || angles != 0) {
            return false;
        }
        fields.push_back(std::move(field));
    }
    return false;
}

bool readEnumBody(const std::vector<CodeToken>& tokens, std::size_t& at, RawEnum& made)
{
    if (at >= tokens.size() || tokens[at].text != "{") {
        return false;
    }
    ++at;
    double next = 0;
    bool textLast = false;
    while (at < tokens.size()) {
        const std::string_view text = tokens[at].text;
        if (text == "}") {
            ++at;
            return !made.options.empty();
        }
        if (text == "," || text == ";") {
            ++at;
            continue;
        }
        if (tokens[at].kind != TokenKind::Name) {
            return false;
        }
        made.options.emplace_back(text);
        ++at;
        nlohmann::json value;
        if (at < tokens.size() && tokens[at].text == "=") {
            ++at;
            double sign = 1;
            if (at < tokens.size() && tokens[at].text == "-") {
                sign = -1;
                ++at;
            }
            if (at < tokens.size() && tokens[at].kind == TokenKind::Number) {
                const std::optional<double> number = numberValue(tokens[at].text);
                if (!number) {
                    return false;
                }
                value = *number * sign;
                next = *number * sign + 1;
                textLast = false;
                ++at;
            } else if (sign > 0 && at < tokens.size() && tokens[at].kind == TokenKind::String) {
                value = unquoted(tokens[at].text);
                textLast = true;
                ++at;
            } else {
                return false;
            }
        } else {
            if (textLast) {
                return false;
            }
            value = next;
            next += 1;
        }
        made.values.push_back(std::move(value));
    }
    return false;
}

bool readParams(const std::vector<CodeToken>& tokens, std::size_t& at,
                std::vector<std::vector<std::string>>& params)
{
    if (at >= tokens.size() || tokens[at].text != "(") {
        return false;
    }
    ++at;
    std::vector<std::string> current;
    int depth = 0;
    int angles = 0;
    bool closed = false;
    while (at < tokens.size()) {
        const std::string_view text = tokens[at].text;
        if (opensBracket(text)) {
            ++depth;
            current.emplace_back(text);
            ++at;
            continue;
        }
        if (closesBracket(text)) {
            if (depth == 0) {
                ++at;
                closed = true;
                break;
            }
            --depth;
            current.emplace_back(text);
            ++at;
            continue;
        }
        if (depth == 0 && text == "<") {
            ++angles;
            current.emplace_back(text);
            ++at;
            continue;
        }
        if (depth == 0 && text == ">" && angles > 0) {
            --angles;
            current.emplace_back(text);
            ++at;
            continue;
        }
        if (depth == 0 && angles == 0 && text == ",") {
            params.push_back(std::move(current));
            current.clear();
            ++at;
            continue;
        }
        current.emplace_back(text);
        ++at;
    }
    if (!closed) {
        return false;
    }
    if (!current.empty()) {
        params.push_back(std::move(current));
    }
    return true;
}

std::vector<std::string> typeOfParam(const std::vector<std::string>& chunk)
{
    int depth = 0;
    for (std::size_t index = 0; index < chunk.size(); ++index) {
        const std::string& part = chunk[index];
        if (opensBracket(part)) {
            ++depth;
        } else if (closesBracket(part)) {
            depth = std::max(0, depth - 1);
        } else if (depth == 0 && part == ":") {
            std::vector<std::string> type;
            int inner = 0;
            for (std::size_t scan = index + 1; scan < chunk.size(); ++scan) {
                const std::string& piece = chunk[scan];
                if (opensBracket(piece)) {
                    ++inner;
                } else if (closesBracket(piece)) {
                    if (inner == 0) {
                        break;
                    }
                    --inner;
                } else if (inner == 0 && piece == "=") {
                    break;
                }
                type.push_back(piece);
            }
            return type;
        }
    }
    return {};
}

std::vector<std::string> typeOfResult(const std::vector<CodeToken>& tokens, std::size_t& at)
{
    std::vector<std::string> type;
    if (at >= tokens.size() || tokens[at].text != ":") {
        return type;
    }
    ++at;
    int depth = 0;
    while (at < tokens.size()) {
        const std::string_view text = tokens[at].text;
        if (depth == 0 && (text == "{" || text == "=>" || text == ";")) {
            break;
        }
        if (opensBracket(text)) {
            ++depth;
        } else if (closesBracket(text)) {
            if (depth == 0) {
                break;
            }
            --depth;
        }
        type.emplace_back(text);
        ++at;
    }
    if (type.size() >= 3 && type.front() == "Promise" && type[1] == "<" && type.back() == ">") {
        type = std::vector<std::string>(type.begin() + 2, type.end() - 1);
    }
    return type;
}

bool parseExport(const std::vector<CodeToken>& tokens, std::size_t& at, std::vector<RawShape>& shapes,
                 std::vector<RawEnum>& enums, std::vector<RawFunction>& functions)
{
    std::size_t cursor = at + 1;
    if (cursor < tokens.size() && tokens[cursor].text == "async") {
        ++cursor;
    }
    if (cursor >= tokens.size() || tokens[cursor].kind != TokenKind::Name) {
        return false;
    }
    const std::string keyword(tokens[cursor].text);
    if (keyword == "function") {
        ++cursor;
        if (cursor >= tokens.size() || tokens[cursor].kind != TokenKind::Name) {
            return false;
        }
        RawFunction made;
        made.name = std::string(tokens[cursor].text);
        ++cursor;
        if (cursor < tokens.size() && tokens[cursor].text == "<") {
            return false;
        }
        std::vector<std::vector<std::string>> chunks;
        if (!readParams(tokens, cursor, chunks)) {
            return false;
        }
        for (const std::vector<std::string>& chunk : chunks) {
            made.params.push_back(typeOfParam(chunk));
        }
        made.result = typeOfResult(tokens, cursor);
        functions.push_back(std::move(made));
        at = cursor;
        return true;
    }
    if (keyword == "enum") {
        ++cursor;
        if (cursor >= tokens.size() || tokens[cursor].kind != TokenKind::Name) {
            return false;
        }
        RawEnum made;
        made.name = std::string(tokens[cursor].text);
        ++cursor;
        if (!readEnumBody(tokens, cursor, made)) {
            return false;
        }
        enums.push_back(std::move(made));
        at = cursor;
        return true;
    }
    if (keyword == "interface") {
        ++cursor;
        if (cursor >= tokens.size() || tokens[cursor].kind != TokenKind::Name) {
            return false;
        }
        RawShape made;
        made.name = std::string(tokens[cursor].text);
        ++cursor;
        if (cursor < tokens.size() && (tokens[cursor].text == "<" || tokens[cursor].text == "extends")) {
            return false;
        }
        if (!readFields(tokens, cursor, made.fields)) {
            return false;
        }
        shapes.push_back(std::move(made));
        at = cursor;
        return true;
    }
    if (keyword == "type") {
        ++cursor;
        if (cursor >= tokens.size() || tokens[cursor].kind != TokenKind::Name) {
            return false;
        }
        RawShape made;
        made.name = std::string(tokens[cursor].text);
        ++cursor;
        if (cursor < tokens.size() && tokens[cursor].text == "<") {
            return false;
        }
        if (cursor >= tokens.size() || tokens[cursor].text != "=") {
            return false;
        }
        ++cursor;
        if (!readFields(tokens, cursor, made.fields)) {
            return false;
        }
        if (cursor < tokens.size() && (tokens[cursor].text == "&" || tokens[cursor].text == "|")) {
            return false;
        }
        shapes.push_back(std::move(made));
        at = cursor;
        return true;
    }
    return false;
}

struct Known {
    std::set<std::string, std::less<>> enums;
    std::set<std::string, std::less<>> structs;
};

std::optional<std::string> namedType(std::string_view name, const Known& known)
{
    if (name == "number") {
        return "float";
    }
    if (name == "string") {
        return "text";
    }
    if (name == "boolean") {
        return "bool";
    }
    if (name == "any" || name == "unknown") {
        return "any";
    }
    if (name == "PicturePoint" || name == "Point") {
        return "point";
    }
    if (name == "Region") {
        return "region";
    }
    if (name == "TemplateName") {
        return "image";
    }
    if (name == "InputName") {
        return "key";
    }
    if (name == "HexColor") {
        return "color";
    }
    if (known.enums.contains(std::string(name))) {
        return "enum:code:" + std::string(name);
    }
    if (known.structs.contains(std::string(name))) {
        return "struct:code:" + std::string(name);
    }
    return std::nullopt;
}

std::optional<std::string> mappedType(const std::vector<std::string>& tokens, const Known& known, int depth = 0)
{
    if (depth > 4 || tokens.empty()) {
        return std::nullopt;
    }
    if (tokens.size() == 1) {
        return namedType(tokens.front(), known);
    }
    if (tokens.size() >= 3 && tokens[tokens.size() - 2] == "[" && tokens.back() == "]") {
        const std::vector<std::string> inner(tokens.begin(), tokens.end() - 2);
        const std::optional<std::string> element = mappedType(inner, known, depth + 1);
        return element ? std::optional<std::string>("list<" + *element + ">") : std::nullopt;
    }
    if (tokens.size() >= 4 && tokens[1] == "<" && tokens.back() == ">") {
        const std::vector<std::string> inner(tokens.begin() + 2, tokens.end() - 1);
        const std::string_view head = tokens.front();
        if (head == "Array" || head == "ReadonlyArray") {
            const std::optional<std::string> element = mappedType(inner, known, depth + 1);
            return element ? std::optional<std::string>("list<" + *element + ">") : std::nullopt;
        }
        if (head == "Set" || head == "ReadonlySet") {
            const std::optional<std::string> element = mappedType(inner, known, depth + 1);
            return element ? std::optional<std::string>("set<" + *element + ">") : std::nullopt;
        }
        if ((head == "Record" || head == "Map") && inner.size() >= 3 && inner[0] == "string" && inner[1] == ",") {
            const std::vector<std::string> rest(inner.begin() + 2, inner.end());
            const std::optional<std::string> element = mappedType(rest, known, depth + 1);
            return element ? std::optional<std::string>("dict<text," + *element + ">") : std::nullopt;
        }
    }
    return std::nullopt;
}

bool makeShape(const RawShape& raw, const Known& known, StructDef& made)
{
    made.id = "code:" + raw.name;
    made.name = raw.name;
    made.extra = nlohmann::json{{"code", true}};
    for (const RawField& field : raw.fields) {
        const std::optional<std::string> type = mappedType(field.type, known);
        if (!type) {
            return false;
        }
        Param param;
        param.id = field.name;
        param.name = field.name;
        param.type = *type;
        made.fields.push_back(std::move(param));
    }
    return true;
}

}

bool isCodeType(std::string_view id) noexcept
{
    return id.starts_with("code:");
}

const StructDef* findStruct(const Context& context, const Asset& asset, std::string_view id) noexcept
{
    if (const StructDef* own = findStruct(asset, id); own != nullptr) {
        return own;
    }
    for (const StructDef& def : context.codeStructs) {
        if (def.id == id || def.name == id) {
            return &def;
        }
    }
    return nullptr;
}

const EnumDef* findEnum(const Context& context, const Asset& asset, std::string_view id) noexcept
{
    if (const EnumDef* own = findEnum(asset, id); own != nullptr) {
        return own;
    }
    for (const EnumDef& def : context.codeEnums) {
        if (def.id == id || def.name == id) {
            return &def;
        }
    }
    return nullptr;
}

bool isCodeEnum(const EnumDef& def) noexcept
{
    return def.extra.is_object() && def.extra.contains("values") && def.extra["values"].is_array();
}

nlohmann::json enumValueOf(const EnumDef& def, std::string_view option)
{
    if (!isCodeEnum(def)) {
        return std::string(option);
    }
    const nlohmann::json& values = def.extra["values"];
    for (std::size_t index = 0; index < def.options.size() && index < values.size(); ++index) {
        if (def.options[index] == option) {
            return values[index];
        }
    }
    return values.empty() ? nlohmann::json(std::string(option)) : values.front();
}

std::string enumValueText(const EnumDef& def, std::string_view option)
{
    const nlohmann::json value = enumValueOf(def, option);
    if (value.is_number()) {
        return detail::numberText(value.get<double>());
    }
    if (value.is_string()) {
        return detail::jsString(value.get<std::string>());
    }
    return "null";
}

bool enumHasValue(const EnumDef& def, const nlohmann::json& value)
{
    if (value.is_string()) {
        const std::string text = value.get<std::string>();
        if (std::ranges::find(def.options, text) != def.options.end()) {
            return true;
        }
    }
    if (!isCodeEnum(def)) {
        return false;
    }
    const nlohmann::json& values = def.extra["values"];
    return std::ranges::find(values, value) != values.end();
}

void readCodeTypes(Context& context, std::string_view typescript)
{
    const std::vector<CodeToken> tokens = tsstrip::tokenize(typescript);
    std::vector<RawShape> rawShapes;
    std::vector<RawEnum> rawEnums;
    std::vector<RawFunction> rawFunctions;
    int depth = 0;
    std::size_t at = 0;
    while (at < tokens.size()) {
        if (depth == 0 && tokens[at].kind == TokenKind::Name && tokens[at].text == "export") {
            std::size_t cursor = at;
            if (parseExport(tokens, cursor, rawShapes, rawEnums, rawFunctions)) {
                at = cursor;
                continue;
            }
        }
        if (opensBracket(tokens[at].text)) {
            ++depth;
        } else if (closesBracket(tokens[at].text)) {
            depth = std::max(0, depth - 1);
        }
        ++at;
    }

    Known known;
    for (const RawEnum& raw : rawEnums) {
        known.enums.insert(raw.name);
    }
    for (const RawShape& raw : rawShapes) {
        known.structs.insert(raw.name);
    }

    for (const RawEnum& raw : rawEnums) {
        if (raw.options.size() != raw.values.size()) {
            continue;
        }
        if (std::ranges::any_of(context.codeEnums, [&raw](const EnumDef& def) { return def.name == raw.name; })) {
            continue;
        }
        EnumDef made;
        made.id = "code:" + raw.name;
        made.name = raw.name;
        made.options = raw.options;
        made.extra = nlohmann::json::object();
        made.extra["code"] = true;
        nlohmann::json values = nlohmann::json::array();
        for (const nlohmann::json& value : raw.values) {
            values.push_back(value);
        }
        made.extra["values"] = std::move(values);
        context.codeEnums.push_back(std::move(made));
    }

    for (const RawShape& raw : rawShapes) {
        if (std::ranges::any_of(context.codeStructs, [&raw](const StructDef& def) { return def.name == raw.name; })) {
            continue;
        }
        StructDef made;
        if (!makeShape(raw, known, made)) {
            continue;
        }
        context.codeStructs.push_back(std::move(made));
    }

    for (const RawFunction& raw : rawFunctions) {
        for (External& external : context.external) {
            if (external.file != kCodeLibrary || external.kind != ExternalKind::Function || external.name != raw.name) {
                continue;
            }
            for (std::size_t index = 0; index < raw.params.size() && index < external.signature.inputs.size(); ++index) {
                const std::optional<std::string> type = mappedType(raw.params[index], known);
                if (type) {
                    external.signature.inputs[index].type = *type;
                }
            }
            const std::optional<std::string> result = mappedType(raw.result, known);
            if (result && !external.signature.outputs.empty()) {
                external.signature.outputs.front().type = *result;
            }
        }
    }
}

}
