#include "Families.h"

#include <gs/tsstrip/Strip.h>
#include <gs/tsstrip/Tokens.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

std::string_view trimmedText(std::string_view text)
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
        const std::string_view previous = trimmedText(lines[at - 1]);
        if (previous.empty()) {
            --at;
            continue;
        }
        if (!previous.ends_with("*/")) {
            return {};
        }
        std::size_t start = at - 1;
        bool opened = trimmedText(lines[start]).starts_with("/**");
        while (!opened) {
            if (start == 0) {
                return {};
            }
            --start;
            opened = trimmedText(lines[start]).starts_with("/**");
        }
        std::vector<std::string> made;
        for (std::size_t index = start; index < at; ++index) {
            std::string_view line = trimmedText(lines[index]);
            if (index == start) {
                line.remove_prefix(3);
            }
            if (line.ends_with("*/")) {
                line.remove_suffix(2);
            }
            if (!line.empty() && line.front() == '*') {
                line.remove_prefix(1);
            }
            line = trimmedText(line);
            if (!line.empty()) {
                made.emplace_back(line);
            }
        }
        return made;
    }
    return {};
}

std::string sentenceOf(const std::vector<std::string>& doc)
{
    std::string text;
    for (const std::string& line : doc) {
        if (!line.empty() && line.front() == '@') {
            break;
        }
        if (!text.empty()) {
            text.push_back(' ');
        }
        text.append(line);
        const std::size_t stop = text.find(". ");
        if (stop != std::string::npos) {
            text.resize(stop);
            break;
        }
        if (text.ends_with('.')) {
            text.pop_back();
            break;
        }
    }
    return text;
}

std::string tagOf(const std::vector<std::string>& doc, std::string_view tag)
{
    for (const std::string& line : doc) {
        if (!line.starts_with(tag)) {
            continue;
        }
        if (line.size() == tag.size()) {
            return {};
        }
        if (line[tag.size()] != ' ' && line[tag.size()] != '\t') {
            continue;
        }
        return std::string(trimmedText(std::string_view(line).substr(tag.size())));
    }
    return {};
}

bool opensBracket(std::string_view text) noexcept
{
    return text == "(" || text == "[" || text == "{";
}

bool closesBracket(std::string_view text) noexcept
{
    return text == ")" || text == "]" || text == "}";
}

std::string pinTypeOf(std::string_view typescript)
{
    if (typescript == "number" || typescript == "int") {
        return "float";
    }
    if (typescript == "string") {
        return "text";
    }
    if (typescript == "boolean" || typescript == "bool") {
        return "bool";
    }
    return "any";
}

std::size_t readTuple(const std::vector<tsstrip::CodeToken>& tokens, std::size_t at, std::vector<Param>& params)
{
    if (at >= tokens.size() || tokens[at].text != "<") {
        return tokens.size();
    }
    std::size_t scan = at + 1;
    if (scan >= tokens.size() || tokens[scan].text != "[") {
        return tokens.size();
    }
    ++scan;
    std::vector<Param> made;
    while (scan < tokens.size() && tokens[scan].text != "]") {
        if (tokens[scan].text == ",") {
            ++scan;
            continue;
        }
        if (tokens[scan].kind != tsstrip::TokenKind::Name) {
            return tokens.size();
        }
        Param param;
        param.id = std::string(tokens[scan].text);
        param.name = param.id;
        ++scan;
        bool optional = false;
        if (scan < tokens.size() && tokens[scan].text == "?") {
            optional = true;
            ++scan;
        }
        if (scan >= tokens.size() || tokens[scan].text != ":") {
            return tokens.size();
        }
        ++scan;
        std::string type;
        int depth = 0;
        while (scan < tokens.size()) {
            const std::string_view piece = tokens[scan].text;
            if (depth == 0 && (piece == "," || piece == "]")) {
                break;
            }
            if (opensBracket(piece) || piece == "<") {
                ++depth;
            } else if (closesBracket(piece) || piece == ">") {
                --depth;
            }
            type.append(piece);
            ++scan;
        }
        param.type = pinTypeOf(type);
        if (optional) {
            param.extra = nlohmann::json{{"optional", true}};
        }
        made.push_back(std::move(param));
    }
    if (scan >= tokens.size() || tokens[scan].text != "]") {
        return tokens.size();
    }
    ++scan;
    if (scan >= tokens.size() || tokens[scan].text != ">") {
        return tokens.size();
    }
    ++scan;
    params = std::move(made);
    return scan;
}

}

std::vector<External> codeDispatchers(std::string_view typescript)
{
    std::vector<External> found;
    const tsstrip::Result stripped = tsstrip::strip(typescript, tsstrip::Offsets::Bytes);
    for (const tsstrip::Problem& problem : stripped.problems) {
        if (problem.code == tsstrip::ProblemCode::Syntax || problem.code == tsstrip::ProblemCode::Jsx) {
            return found;
        }
    }
    const std::vector<tsstrip::CodeToken> tokens = tsstrip::tokenize(typescript);
    const std::vector<std::string_view> lines = splitLines(typescript);
    std::size_t index = 0;
    int depth = 0;
    while (index < tokens.size()) {
        const tsstrip::CodeToken& token = tokens[index];
        if (depth == 0 && token.kind == tsstrip::TokenKind::Name && token.text == "export") {
            const std::size_t at = index + 1;
            if (at + 3 < tokens.size() && tokens[at].text == "const"
                && tokens[at + 1].kind == tsstrip::TokenKind::Name && tokens[at + 2].text == "="
                && tokens[at + 3].text == "createDispatcher") {
                std::size_t scan = at + 4;
                std::vector<Param> params;
                if (scan < tokens.size() && tokens[scan].text == "<") {
                    scan = readTuple(tokens, scan, params);
                }
                if (scan + 1 < tokens.size() && tokens[scan].text == "(" && tokens[scan + 1].text == ")") {
                    const std::vector<std::string> doc = docLines(lines, token.line > 0 ? token.line - 1 : 0);
                    External entry;
                    entry.file = std::string(kCodeLibrary);
                    entry.name = std::string(tokens[at + 1].text);
                    entry.kind = ExternalKind::Dispatcher;
                    entry.signature.inputs = std::move(params);
                    entry.signature.description = sentenceOf(doc);
                    entry.signature.category = tagOf(doc, "@category");
                    found.push_back(std::move(entry));
                    index = scan + 2;
                    continue;
                }
            }
        }
        if (opensBracket(token.text)) {
            ++depth;
        } else if (closesBracket(token.text)) {
            depth = std::max(0, depth - 1);
        }
        ++index;
    }
    return found;
}

namespace detail {

namespace {

constexpr std::string_view kEventType = "event.codeDispatcher";
constexpr std::string_view kCallType = "call.codeDispatcher";
constexpr std::string_view kBindType = "bind.codeDispatcher";
constexpr std::string_view kUnbindType = "unbind.codeDispatcher";

[[nodiscard]] bool dispatcherNodeType(std::string_view type)
{
    return type == kEventType || type == kCallType || type == kBindType || type == kUnbindType;
}

[[nodiscard]] std::string fileOf(const Node& node)
{
    return textData(node, "file", kCodeLibrary);
}

[[nodiscard]] const External* dispatcherOf(const Context& context, std::string_view file, std::string_view name)
{
    if (name.empty()) {
        return nullptr;
    }
    for (const External& external : context.external) {
        if (external.kind == ExternalKind::Dispatcher && std::string_view(external.file) == file
            && std::string_view(external.name) == name) {
            return &external;
        }
    }
    return nullptr;
}

void addDiagnostic(std::vector<Diagnostic>& out, std::string_view code, std::string_view graph, std::string_view node,
                   std::string text)
{
    Diagnostic made;
    made.severity = Severity::Error;
    made.code = std::string(code);
    made.graph = std::string(graph);
    made.node = std::string(node);
    made.text = std::move(text);
    out.push_back(std::move(made));
}

[[nodiscard]] bool optionalParam(const Param& param)
{
    if (!param.extra.is_object()) {
        return false;
    }
    const auto found = param.extra.find("optional");
    return found != param.extra.end() && found->is_boolean() && found->get<bool>();
}

[[nodiscard]] bool codeEventsSpec(const Asset& asset, const Graph&, const Node& node, const Context& context,
                                  NodeSpec& spec)
{
    const std::string_view type = node.type;
    if (!dispatcherNodeType(type)) {
        return false;
    }
    const std::string name = textData(node, "name");
    const std::string file = fileOf(node);
    const External* external = dispatcherOf(context, file, name);
    const std::string shown =
        name.empty() ? nodeText(context, "detail:codeDispatcherNone", "None") : name;
    spec.known = true;
    spec.icon = "zap";
    spec.subtitle = file;
    spec.badge = nodeText(context, "badge:library", "Library");
    if (type == kEventType) {
        spec.event = true;
        spec.tone = Tone::Event;
        spec.title = fillTemplate(nodeText(context, "node:codeDispatcherEvent", "On %1"), shown);
        spec.outputs.push_back(execPinOf("then", std::string()));
        if (external != nullptr) {
            for (const Param& param : external->signature.inputs) {
                spec.outputs.push_back(paramPinOf(asset, context, param, false));
            }
        }
    } else {
        spec.tone = Tone::Action;
        if (type == kCallType) {
            spec.title = fillTemplate(nodeText(context, "node:codeDispatcherCall", "Call %1"), shown);
        } else if (type == kBindType) {
            spec.title = fillTemplate(nodeText(context, "node:codeDispatcherBind", "Bind Event to %1"), shown);
        } else {
            spec.title = fillTemplate(nodeText(context, "node:codeDispatcherUnbind", "Unbind Event from %1"), shown);
        }
        spec.inputs.push_back(execPinOf("exec", std::string()));
        if (type == kCallType) {
            if (external != nullptr) {
                for (const Param& param : external->signature.inputs) {
                    spec.inputs.push_back(paramPinOf(asset, context, param, optionalParam(param)));
                }
            }
        } else {
            spec.inputs.push_back(dataPinOf("event", nodeText(context, "pin:event", "Event"), "object:Delegate",
                                            false, asset, context));
        }
        spec.outputs.push_back(execPinOf("then", std::string()));
    }
    if (external == nullptr) {
        spec.problem =
            name.empty()
                ? nodeText(context, "diag:noCodeDispatcher", "Choose the event dispatcher")
                : fillTemplate(nodeText(context, "diag:missingDispatcher",
                                        "The event dispatcher “%1” does not exist"),
                               name);
    }
    return true;
}

void codeEventsCatalog(const Asset&, const Graph&, const Context& context, std::vector<FamilyEntry>& entries)
{
    for (const External& external : context.external) {
        if (external.kind != ExternalKind::Dispatcher || external.name.empty()) {
            continue;
        }
        const std::string category = external.signature.category;
        const std::string group = category.empty() ? std::string("functions") : "category:" + category;
        const std::string keywords = "dispatcher event " + external.name + " " + external.file;
        const auto entry = [&](std::string type, std::string english, std::string more) {
            FamilyEntry made;
            made.id = std::string(type) + ":" + external.file + ":" + external.name;
            made.group = group;
            made.groupTitle = category;
            made.node.type = std::move(type);
            made.node.data = nlohmann::json{{"file", external.file}, {"name", external.name}};
            made.english = std::move(english);
            made.keywords = keywords + " " + std::move(more);
            entries.push_back(std::move(made));
        };
        entry(std::string(kEventType), "On " + external.name, "on");
        entry(std::string(kCallType), "Call " + external.name, "call emit trigger");
        entry(std::string(kBindType), "Bind Event to " + external.name, "bind subscribe");
        entry(std::string(kUnbindType), "Unbind Event from " + external.name, "unbind unsubscribe");
    }
}

void codeEventsFields(const Asset&, const Graph&, const Node& node, const Context& context,
                      nlohmann::ordered_json& fields, FamilyNames& named)
{
    if (!dispatcherNodeType(node.type)) {
        return;
    }
    named.insert("name");
    named.insert("file");
    if (node.type == kBindType || node.type == kUnbindType) {
        named.insert("event");
    }
    nlohmann::ordered_json which = detailField("name", nodeText(context, "detail:codeDispatcher", "Event dispatcher"),
                                               "choice", textData(node, "name"));
    which["choices"].push_back(detailChoice("", nodeText(context, "detail:codeDispatcherNone", "None")));
    for (const External& external : context.external) {
        if (external.kind == ExternalKind::Dispatcher && !external.name.empty()) {
            which["choices"].push_back(detailChoice(external.name, external.name));
        }
    }
    fields.push_back(std::move(which));
}

FamilyEdit codeEventsEdit(Asset&, Graph&, Node& node, const std::string& field, const nlohmann::json& value,
                          const Context& context)
{
    FamilyEdit result;
    if (!dispatcherNodeType(node.type) || field != "name") {
        return result;
    }
    result.handled = true;
    const std::string name = value.is_string() ? value.get<std::string>() : std::string();
    if (!name.empty() && dispatcherOf(context, kCodeLibrary, name) == nullptr) {
        result.reason = fillTemplate(nodeText(context, "diag:missingDispatcher",
                                             "The event dispatcher “%1” does not exist"),
                                     name);
        return result;
    }
    if (!node.data.is_object()) {
        node.data = nlohmann::json::object();
    }
    node.data["file"] = std::string(kCodeLibrary);
    node.data["name"] = name;
    return result;
}

bool codeEventsExec(Build& b, const Graph& graph, const Node& node, std::string_view)
{
    const std::string_view type = node.type;
    if (type != kCallType && type != kBindType && type != kUnbindType) {
        return false;
    }
    const std::string file = fileOf(node);
    const std::string name = textData(node, "name");
    const External* external = dispatcherOf(b.context, file, name);
    if (external == nullptr) {
        if (name.empty()) {
            errorAt(b, "bp.noCodeDispatcher", graph.id, node.id, "", "Choose the event dispatcher");
        } else {
            errorAt(b, "bp.missingDispatcher", graph.id, node.id, "",
                    "The event dispatcher “%1” does not exist", name);
        }
        emitEnd(b);
        return true;
    }
    const auto imported = b.imports.find(file);
    if (imported == b.imports.end()) {
        errorAt(b, "bp.missingMember", graph.id, node.id, "", "“%1” cannot be imported", file);
        emitEnd(b);
        return true;
    }
    const std::string reference = imported->second + "[" + jsString(name) + "]";
    if (type == kCallType) {
        std::string args = "[";
        bool first = true;
        for (const Param& param : external->signature.inputs) {
            if (!first) {
                args += ", ";
            }
            args += inExpr(b, graph, node, param.id);
            first = false;
        }
        args += "]";
        put(b, std::string(b.awaiting ? "await " : "") + reference + ".emit(" + args + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == kBindType) {
        put(b, "const __bpe = " + inExpr(b, graph, node, "event") + ";");
        put(b, "if (__bpe !== null && __bpe !== undefined) { " + reference + ".on(__bpe); }");
        emitNext(b, graph, node, "then");
        return true;
    }
    put(b, reference + ".off(" + inExpr(b, graph, node, "event") + ");");
    emitNext(b, graph, node, "then");
    return true;
}

void codeEventsCheck(const Asset&, const Graph& graph, const Node& node, const Context& context,
                     std::vector<Diagnostic>& out)
{
    if (!dispatcherNodeType(node.type)) {
        return;
    }
    const std::string name = textData(node, "name");
    if (name.empty()) {
        addDiagnostic(out, "bp.noCodeDispatcher", graph.id, node.id,
                      nodeText(context, "diag:noCodeDispatcher", "Choose the event dispatcher"));
        return;
    }
    if (dispatcherOf(context, fileOf(node), name) == nullptr) {
        addDiagnostic(out, "bp.missingDispatcher", graph.id, node.id,
                      fillTemplate(nodeText(context, "diag:missingDispatcher",
                                            "The event dispatcher “%1” does not exist"),
                                   name));
    }
}

bool codeEventsHidesApi(std::string_view member)
{
    return member == "createDispatcher";
}

}

const Family& codeEventsFamily()
{
    static const Family family{.spec = &codeEventsSpec,
                               .catalog = &codeEventsCatalog,
                               .fields = &codeEventsFields,
                               .edit = &codeEventsEdit,
                               .exec = &codeEventsExec,
                               .hidesApi = &codeEventsHidesApi,
                               .check = &codeEventsCheck};
    return family;
}

}

}
