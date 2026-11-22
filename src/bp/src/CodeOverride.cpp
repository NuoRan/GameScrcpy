#include "gs/bp/Context.h"

#include "gs/bp/Api.h"
#include "gs/bp/Asset.h"
#include "gs/bp/Blueprint.h"

#include <gs/tsstrip/Strip.h>
#include <gs/tsstrip/Tokens.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>

namespace gs::bp {

namespace {

constexpr std::size_t kMostComponentBytes = std::size_t{1} << 20;

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

std::vector<std::string_view> splitLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    std::size_t at = 0;
    while (at <= text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        lines.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    return lines;
}

std::vector<std::string> docLines(const std::vector<std::string_view>& lines, std::size_t before)
{
    std::size_t at = before;
    while (at > 0) {
        const std::string_view previous = trimmed(lines[at - 1]);
        if (previous.empty()) {
            --at;
            continue;
        }
        if (!previous.ends_with("*/")) {
            return {};
        }
        std::size_t start = at - 1;
        bool opened = trimmed(lines[start]).starts_with("/**");
        while (!opened) {
            if (start == 0) {
                return {};
            }
            --start;
            opened = trimmed(lines[start]).starts_with("/**");
        }
        std::vector<std::string> made;
        for (std::size_t index = start; index < at; ++index) {
            std::string_view line = trimmed(lines[index]);
            if (index == start) {
                line.remove_prefix(3);
            }
            if (line.ends_with("*/")) {
                line.remove_suffix(2);
            }
            if (!line.empty() && line.front() == '*') {
                line.remove_prefix(1);
            }
            line = trimmed(line);
            if (!line.empty()) {
                made.emplace_back(line);
            }
        }
        return made;
    }
    return {};
}

bool wordStart(std::string_view line, std::size_t at) noexcept
{
    if (at == 0) {
        return true;
    }
    const char before = line[at - 1];
    return before == ' ' || before == '\t' || before == '*';
}

bool wordEnd(std::string_view line, std::size_t at) noexcept
{
    if (at >= line.size()) {
        return true;
    }
    const char after = line[at];
    return after == ' ' || after == '\t' || after == '.' || after == ',' || after == ')';
}

bool hasTag(const std::vector<std::string>& doc, std::string_view tag)
{
    for (const std::string& line : doc) {
        const std::size_t at = line.find(tag);
        if (at != std::string::npos && wordStart(line, at) && wordEnd(line, at + tag.size())) {
            return true;
        }
    }
    return false;
}

std::string joined(const std::vector<tsstrip::CodeToken>& tokens, std::size_t from, std::size_t to)
{
    std::string text;
    for (std::size_t at = from; at < to && at < tokens.size(); ++at) {
        text += tokens[at].text;
    }
    return text;
}

std::string mappedType(std::string_view type, bool* latent = nullptr)
{
    std::string text(trimmed(type));
    if (text.empty()) {
        return {};
    }
    constexpr std::string_view kPromise = "Promise<";
    if (text.starts_with(kPromise) && text.ends_with('>')) {
        const std::string inner = text.substr(kPromise.size(), text.size() - kPromise.size() - 1);
        if (latent != nullptr) {
            *latent = true;
        }
        return mappedType(inner, latent);
    }
    if (text == "number") {
        return "float";
    }
    if (text == "string") {
        return "text";
    }
    if (text == "boolean") {
        return "bool";
    }
    if (text == "number[]") {
        return "list<float>";
    }
    if (text == "string[]") {
        return "list<text>";
    }
    if (text == "boolean[]") {
        return "list<bool>";
    }
    if (text == "void" || text == "undefined" || text == "null") {
        return "void";
    }
    return "any";
}

bool isVoidType(const TypeRef& type, const Api& api, int depth = 0)
{
    if (type == nullptr || depth > 8) {
        return true;
    }
    const TypeRef resolved = api.resolve(type);
    if (resolved == nullptr) {
        return true;
    }
    if (resolved->kind == TypeNode::Kind::Union) {
        for (const TypeRef& item : resolved->items) {
            if (!isVoidType(item, api, depth + 1)) {
                return false;
            }
        }
        return !resolved->items.empty();
    }
    if (isName(resolved, "void") || isName(resolved, "undefined") || isName(resolved, "null")) {
        return true;
    }
    if (isName(resolved, "Promise") && !resolved->items.empty()) {
        return isVoidType(resolved->items.front(), api, depth + 1);
    }
    return resolved->kind == TypeNode::Kind::Unknown;
}

std::string overridesOf(const Context& context)
{
    if (context.api == nullptr) {
        return {};
    }
    const std::string shape = baseShapeOf(context);
    if (shape == "Component") {
        return context.api->interfaces.contains("ComponentOverrides") ? "ComponentOverrides" : std::string();
    }
    const auto found = context.api->values.find(shape);
    if (found == context.api->values.end() || found->second == nullptr) {
        return {};
    }
    const TypeRef& type = found->second;
    if (type->items.size() != 2 || type->items[1] == nullptr || type->items[1]->name.empty()) {
        return {};
    }
    return type->items[1]->name;
}

std::string memberTitleOf(const Context& context, std::string_view shape, std::string_view name)
{
    const auto lookup = [&context](const std::string& key) {
        if (context.labels == nullptr) {
            return std::string();
        }
        const std::string text = context.labels->text(key);
        return text == key ? std::string() : text;
    };
    std::string title = lookup(std::string(shape) + "." + std::string(name));
    if (!title.empty()) {
        return title;
    }
    title = lookup("Component." + std::string(name));
    if (!title.empty()) {
        return title;
    }
    return std::string(name);
}

bool opensBracket(std::string_view text) noexcept
{
    return text == "(" || text == "[" || text == "{";
}

bool closesBracket(std::string_view text) noexcept
{
    return text == ")" || text == "]" || text == "}";
}

std::size_t matching(std::size_t open, const std::vector<tsstrip::CodeToken>& tokens, std::string_view left,
                     std::string_view right)
{
    int depth = 0;
    for (std::size_t at = open; at < tokens.size(); ++at) {
        if (tokens[at].text == left) {
            ++depth;
        } else if (tokens[at].text == right) {
            --depth;
            if (depth == 0) {
                return at;
            }
        }
    }
    return tokens.size();
}

struct ParamRange {
    std::size_t begin = 0;
    std::size_t end = 0;
};

std::vector<ParamRange> splitParams(const std::vector<tsstrip::CodeToken>& tokens, std::size_t open, std::size_t close)
{
    std::vector<ParamRange> ranges;
    std::size_t start = open + 1;
    int depth = 0;
    for (std::size_t at = open + 1; at < close; ++at) {
        const std::string_view text = tokens[at].text;
        if (opensBracket(text)) {
            ++depth;
            continue;
        }
        if (closesBracket(text)) {
            --depth;
            continue;
        }
        if (depth == 0 && text == ",") {
            ranges.push_back({.begin = start, .end = at});
            start = at + 1;
        }
    }
    if (start < close) {
        ranges.push_back({.begin = start, .end = close});
    }
    return ranges;
}

Param paramOf(const std::vector<tsstrip::CodeToken>& tokens, const ParamRange& range, std::size_t order)
{
    Param param;
    std::size_t at = range.begin;
    while (at < range.end && (tokens[at].text == "public" || tokens[at].text == "private"
                              || tokens[at].text == "protected" || tokens[at].text == "readonly")) {
        ++at;
    }
    const bool pattern = at < range.end && (tokens[at].text == "{" || tokens[at].text == "[");
    std::string name;
    if (!pattern && at < range.end && tokens[at].kind == tsstrip::TokenKind::Name) {
        name = std::string(tokens[at].text);
        ++at;
    }
    if (at < range.end && tokens[at].text == "?") {
        ++at;
    }
    std::string type;
    if (at < range.end && tokens[at].text == ":") {
        const std::size_t begin = ++at;
        int depth = 0;
        while (at < range.end) {
            const std::string_view text = tokens[at].text;
            if (opensBracket(text)) {
                ++depth;
            } else if (closesBracket(text)) {
                --depth;
            } else if (depth == 0 && text == "=") {
                break;
            }
            ++at;
        }
        type = joined(tokens, begin, at);
    }
    bool optional = at < range.end && tokens[at].text == "=";
    for (std::size_t scan = range.begin; scan < range.end; ++scan) {
        optional = optional || tokens[scan].text == "?";
    }
    if (name.empty() || !validName(name)) {
        name = "p" + std::to_string(order + 1);
    }
    param.name = name;
    param.id = name;
    const std::string mapped = mappedType(type);
    param.type = mapped.empty() || mapped == "void" ? "any" : mapped;
    param.defaultValue = nlohmann::json();
    param.extra = nlohmann::json::object();
    if (optional) {
        param.extra["optional"] = true;
    }
    return param;
}

}

std::vector<CodeMethod> codeOverrideMethods(std::string_view typescript)
{
    std::vector<CodeMethod> found;
    const tsstrip::Result stripped = tsstrip::strip(typescript, tsstrip::Offsets::Bytes);
    for (const tsstrip::Problem& problem : stripped.problems) {
        if (problem.code == tsstrip::ProblemCode::Syntax || problem.code == tsstrip::ProblemCode::Jsx) {
            return found;
        }
    }
    const std::vector<tsstrip::CodeToken> tokens = tsstrip::tokenize(typescript);
    const std::vector<std::string_view> lines = splitLines(typescript);
    std::size_t classBody = tokens.size();
    for (std::size_t at = 0; at + 1 < tokens.size(); ++at) {
        if (tokens[at].kind != tsstrip::TokenKind::Name || tokens[at].text != "class") {
            continue;
        }
        std::size_t open = at + 1;
        while (open < tokens.size() && tokens[open].text != "{") {
            ++open;
        }
        if (open >= tokens.size()) {
            return found;
        }
        classBody = open;
        break;
    }
    if (classBody >= tokens.size()) {
        return found;
    }
    const std::size_t classEnd = matching(classBody, tokens, "{", "}");
    int depth = 0;
    std::size_t at = classBody + 1;
    while (at < classEnd) {
        const tsstrip::CodeToken& token = tokens[at];
        if (token.text == "{") {
            ++depth;
            ++at;
            continue;
        }
        if (token.text == "}") {
            depth = std::max(0, depth - 1);
            ++at;
            continue;
        }
        if (depth != 0) {
            ++at;
            continue;
        }
        std::size_t nameAt = at;
        bool asynchronous = false;
        while (nameAt < classEnd
               && (tokens[nameAt].text == "static" || tokens[nameAt].text == "async" || tokens[nameAt].text == "get"
                   || tokens[nameAt].text == "set" || tokens[nameAt].text == "public"
                   || tokens[nameAt].text == "private" || tokens[nameAt].text == "protected"
                   || tokens[nameAt].text == "readonly")) {
            asynchronous = asynchronous || tokens[nameAt].text == "async";
            ++nameAt;
        }
        if (nameAt < classEnd && tokens[nameAt].text == "*") {
            ++nameAt;
        }
        if (nameAt + 1 < classEnd && tokens[nameAt].kind == tsstrip::TokenKind::Name
            && tokens[nameAt].text != "constructor" && tokens[nameAt + 1].text == "(") {
            const std::size_t closeParen = matching(nameAt + 1, tokens, "(", ")");
            if (closeParen >= tokens.size()) {
                return found;
            }
            std::size_t open = closeParen + 1;
            while (open < classEnd && tokens[open].text != "{" && tokens[open].text != ";") {
                ++open;
            }
            if (open < classEnd && tokens[open].text == "{") {
                const std::size_t close = matching(open, tokens, "{", "}");
                if (close >= tokens.size()) {
                    return found;
                }
                const std::vector<std::string> doc =
                    docLines(lines, tokens[nameAt].line > 0 ? tokens[nameAt].line - 1 : 0);
                if (hasTag(doc, "@blueprintEvent")) {
                    CodeMethod method;
                    method.name = std::string(tokens[nameAt].text);
                    if (!validName(method.name)) {
                        at = close + 1;
                        continue;
                    }
                    std::size_t scan = closeParen + 1;
                    if (scan < tokens.size() && tokens[scan].text == ":") {
                        ++scan;
                        const std::size_t begin = scan;
                        int angles = 0;
                        while (scan < close) {
                            const std::string_view text = tokens[scan].text;
                            if (text == "<") {
                                ++angles;
                            } else if (text == ">") {
                                --angles;
                            } else if (angles <= 0 && text == "{") {
                                break;
                            }
                            ++scan;
                        }
                        method.returnType = mappedType(joined(tokens, begin, scan), &method.latent);
                    }
                    const std::vector<ParamRange> ranges = splitParams(tokens, nameAt + 1, closeParen);
                    std::size_t order = 0;
                    for (const ParamRange& range : ranges) {
                        method.params.push_back(paramOf(tokens, range, order));
                        ++order;
                    }
                    bool any = false;
                    for (std::size_t body = open + 1; body < close; ++body) {
                        if (tokens[body].text != ";") {
                            any = true;
                            break;
                        }
                    }
                    method.hasDefault = any;
                    method.latent = method.latent || asynchronous;
                    if (method.returnType == "void") {
                        method.returnType.clear();
                    }
                    found.push_back(std::move(method));
                }
                at = close + 1;
                continue;
            }
        }
        ++at;
    }
    return found;
}

const CodeMethod* findCodeMethod(const Context& context, std::string_view name) noexcept
{
    const auto found = std::find_if(context.codeMethods.begin(), context.codeMethods.end(),
                                    [name](const CodeMethod& method) { return method.name == name; });
    return found == context.codeMethods.end() ? nullptr : &*found;
}

std::string codeOverrideOf(const Graph& graph)
{
    if (!graph.extra.is_object()) {
        return {};
    }
    const auto found = graph.extra.find("override");
    return found != graph.extra.end() && found->is_string() ? found->get<std::string>() : std::string();
}

std::vector<OverrideChoice> overridableMembers(const Context& context)
{
    std::vector<OverrideChoice> made;
    const std::string shape = baseShapeOf(context);
    const std::string overrides = overridesOf(context);
    if (context.api != nullptr && !overrides.empty()) {
        for (const ApiMember* member : context.api->members(overrides)) {
            if (member == nullptr || member->construct || member->property || member->name == "setup") {
                continue;
            }
            OverrideChoice choice;
            choice.name = member->name;
            choice.title = memberTitleOf(context, shape, member->name);
            choice.returns = !isVoidType(member->returns, *context.api);
            choice.hasDefault = false;
            made.push_back(std::move(choice));
        }
    }
    for (const CodeMethod& method : context.codeMethods) {
        const bool known = std::ranges::any_of(made, [&method](const OverrideChoice& each) {
            return each.name == method.name;
        });
        if (known) {
            continue;
        }
        OverrideChoice choice;
        choice.name = method.name;
        choice.title = method.name;
        choice.code = true;
        choice.returns = !method.returnType.empty();
        choice.hasDefault = method.hasDefault;
        made.push_back(std::move(choice));
    }
    return made;
}

Asset syncCodeOverrides(const Asset& asset, const Context& context, std::vector<Diagnostic>* problems)
{
    if (asset.kind != AssetKind::Component || context.codeMethods.empty()) {
        return asset;
    }
    Asset next = asset;
    for (Graph& graph : next.graphs) {
        if (graph.kind != GraphKind::Function) {
            continue;
        }
        std::string name = codeOverrideOf(graph);
        const CodeMethod* method = name.empty() ? nullptr : findCodeMethod(context, name);
        if (method == nullptr && name.empty()) {
            const auto byName = std::find_if(context.codeMethods.begin(), context.codeMethods.end(),
                                             [&graph](const CodeMethod& each) { return each.name == graph.name; });
            if (byName == context.codeMethods.end() || byName->returnType.empty()) {
                continue;
            }
            name = byName->name;
            method = &*byName;
            if (!graph.extra.is_object()) {
                graph.extra = nlohmann::json::object();
            }
            graph.extra["override"] = name;
        }
        if (method == nullptr || method->returnType.empty()) {
            if (!name.empty() && graph.extra.is_object()) {
                graph.extra.erase("override");
                if (problems != nullptr) {
                    Diagnostic made;
                    made.severity = Severity::Warning;
                    made.code = "bp.overrideGone";
                    made.graph = graph.id;
                    const std::string said =
                        context.labels != nullptr ? context.labels->text("diag:overrideGone") : std::string();
                    made.text = said.empty() || said == "diag:overrideGone"
                                    ? "“" + name + "” is no longer a code method, so this page is a plain function"
                                    : said;
                    if (made.text.find("%1") != std::string::npos) {
                        made.text.replace(made.text.find("%1"), 2, name);
                    }
                    problems->push_back(std::move(made));
                }
            }
            continue;
        }
        std::vector<Param> inputs;
        for (const Param& wanted : method->params) {
            Param copy = wanted;
            copy.id.clear();
            for (const Param& old : graph.inputs) {
                if (old.name == wanted.name) {
                    copy.id = old.id;
                    break;
                }
            }
            inputs.push_back(std::move(copy));
        }
        graph.inputs = std::move(inputs);
        for (Param& param : graph.inputs) {
            if (param.id.empty()) {
                param.id = freshId(next, 'p');
            }
        }
        std::vector<Param> outputs;
        Param result;
        result.name = "result";
        result.type = method->returnType;
        result.defaultValue = nlohmann::json();
        result.extra = nlohmann::json::object();
        for (const Param& old : graph.outputs) {
            if (old.name == result.name) {
                result.id = old.id;
                break;
            }
        }
        if (result.id.empty()) {
            result.id = freshId(next, 'p');
        }
        outputs.push_back(std::move(result));
        graph.outputs = std::move(outputs);
    }
    return next;
}

void readCodeOverride(Context& context, const std::filesystem::path& folder)
{
    if (context.baseRef.empty()) {
        return;
    }
    const std::size_t slash = context.baseRef.find('/');
    if (slash == std::string::npos || slash == 0) {
        return;
    }
    const std::filesystem::path shelf = folder.parent_path();
    if (shelf.filename().string() != context.baseRef.substr(0, slash)) {
        return;
    }
    const std::filesystem::path base = shelf.parent_path() / std::filesystem::path(context.baseRef);
    for (const char* name : {"component.ts", "component.js"}) {
        const std::filesystem::path file = base / name;
        std::error_code failure;
        if (!std::filesystem::is_regular_file(file, failure)) {
            continue;
        }
        if (failure || std::filesystem::file_size(file, failure) > kMostComponentBytes) {
            return;
        }
        std::ifstream in(file, std::ios::binary);
        if (!in) {
            return;
        }
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        context.codeMethods = codeOverrideMethods(text);
        return;
    }
}

}
