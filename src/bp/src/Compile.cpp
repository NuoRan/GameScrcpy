#include "CompileShared.h"

#include "MacroShared.h"
#include "gs/bp/Blueprint.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <utility>

namespace gs::bp {

namespace detail {

std::string jsString(std::string_view text)
{
    return nlohmann::json(std::string(text)).dump();
}

std::string numberText(double value)
{
    if (!std::isfinite(value)) {
        return "0";
    }
    if (std::abs(value) < 1e15 && value == std::floor(value)) {
        return std::format("{}", static_cast<long long>(value));
    }
    return std::format("{}", value);
}

std::string fillTemplate(std::string_view text, std::string_view first, std::string_view second)
{
    std::string out(text);
    const auto replace = [&out](std::string_view mark, std::string_view value) {
        const std::size_t at = out.find(mark);
        if (at != std::string::npos) {
            out.replace(at, mark.size(), value);
        }
    };
    replace("%1", first);
    replace("%2", second);
    replace("{0}", first);
    replace("{1}", second);
    return out;
}

namespace {

char32_t firstPoint(std::string_view text)
{
    if (text.empty()) {
        return 0;
    }
    const auto lead = static_cast<unsigned char>(text.front());
    const std::size_t size = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
    if (text.size() < size) {
        return 0;
    }
    char32_t point = size == 1 ? lead : static_cast<char32_t>(lead & (0x7F >> size));
    for (std::size_t at = 1; at < size; ++at) {
        point = (point << 6) | (static_cast<unsigned char>(text[at]) & 0x3F);
    }
    return point;
}

char32_t lastPoint(std::string_view text)
{
    std::size_t at = text.size();
    while (at > 0 && (static_cast<unsigned char>(text[at - 1]) & 0xC0) == 0x80) {
        --at;
    }
    return at > 0 ? firstPoint(text.substr(at - 1)) : 0;
}

bool widePoint(char32_t point)
{
    return (point >= 0x2E80 && point <= 0x9FFF) || (point >= 0xF900 && point <= 0xFAFF)
           || (point >= 0xFE30 && point <= 0xFE4F) || (point >= 0xFF00 && point <= 0xFFEF)
           || (point >= 0x20000 && point <= 0x3FFFF);
}

}

std::string joinName(std::string_view pattern, std::string_view name)
{
    const std::size_t at = pattern.find("%1");
    if (at == std::string_view::npos) {
        return std::string(pattern);
    }
    std::string_view left = pattern.substr(0, at);
    std::string_view right = pattern.substr(at + 2);
    while (!left.empty() && left.back() == ' ') {
        left.remove_suffix(1);
    }
    while (!right.empty() && right.front() == ' ') {
        right.remove_prefix(1);
    }
    std::string out(left);
    const auto join = [&out](std::string_view piece) {
        if (piece.empty()) {
            return;
        }
        if (!out.empty() && !(widePoint(lastPoint(out)) && widePoint(firstPoint(piece)))) {
            out.push_back(' ');
        }
        out.append(piece);
    };
    join(name);
    join(right);
    return out;
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

Build::Build(const Asset& source, const Context& seeing, std::string at)
    : asset(source)
    , context(seeing)
    , module(std::move(at))
{
}

void put(Build& b, std::string_view text)
{
    b.text.append(static_cast<std::size_t>(b.depth) * 4, ' ');
    b.text += text;
    b.text += '\n';
}

void putRaw(Build& b, std::string_view text)
{
    b.text += text;
}

const NodeSpec& specOfNode(Build& b, const Graph& graph, const Node& node)
{
    const auto found = b.specs.find(node.id);
    if (found != b.specs.end()) {
        return found->second;
    }
    return b.specs.emplace(node.id, specOf(b.asset, graph, node, b.context)).first->second;
}

std::string titleOf(Build& b, const Graph& graph, const Node& node)
{
    const std::string title = specOfNode(b, graph, node).title;
    return title.empty() ? node.type : title;
}

std::string say(Build& b, std::string_view key, std::string_view english)
{
    if (b.context.labels == nullptr) {
        return std::string(english);
    }
    const std::string text = b.context.labels->text(key);
    return text.empty() || std::string_view(text) == key ? std::string(english) : text;
}

std::string_view textKeyOf(std::string_view code)
{
    if (code == "bp.missingMember") {
        return "diag:missingExternal";
    }
    if (code == "bp.needControl") {
        return "diag:noControl";
    }
    if (code == "bp.missingDispatcher") {
        return "diag:missingDispatcher";
    }
    if (code == "bp.noCodeDispatcher") {
        return "diag:noCodeDispatcher";
    }
    return code;
}

void errorAt(Build& b, std::string_view code, std::string_view graph, std::string_view node, std::string_view pin,
             std::string_view english, std::string_view first, std::string_view second)
{
    Diagnostic made;
    made.severity = Severity::Error;
    made.code = std::string(code);
    made.graph = std::string(graph);
    made.node = std::string(node);
    made.pin = std::string(pin);
    made.text = fillTemplate(say(b, textKeyOf(code), english), first, second);
    b.diagnostics.push_back(std::move(made));
}

const Wire* wireFrom(const Graph& graph, std::string_view node, std::string_view pin)
{
    for (const Wire& wire : graph.wires) {
        if (std::string_view(wire.from.node) == node && std::string_view(wire.from.pin) == pin) {
            return &wire;
        }
    }
    return nullptr;
}

const Wire* wireTo(const Graph& graph, std::string_view node, std::string_view pin)
{
    for (const Wire& wire : graph.wires) {
        if (std::string_view(wire.to.node) == node && std::string_view(wire.to.pin) == pin) {
            return &wire;
        }
    }
    return nullptr;
}

bool execPin(Build& b, const Graph& graph, std::string_view node, std::string_view pin)
{
    const Node* found = findNode(graph, node);
    if (found == nullptr) {
        return false;
    }
    const PinSpec* spec = outputPin(specOfNode(b, graph, *found), pin);
    return spec != nullptr && spec->exec;
}

std::string runnerName(std::string_view graphId)
{
    return "__bpG" + std::string(graphId);
}

std::string functionName(std::string_view graphId)
{
    return "__bpF" + std::string(graphId);
}

std::string pureName(std::string_view nodeId)
{
    return "__bpP" + std::string(nodeId);
}

std::string eventName(std::string_view nodeId)
{
    return "__bpE" + std::string(nodeId);
}

std::string dispatcherName(std::string_view dispatcherId)
{
    return "__bpD" + std::string(dispatcherId);
}

std::string relativeModule(std::string_view from, std::string_view to)
{
    std::vector<std::string_view> fromParts;
    for (std::size_t at = 0; at <= from.size();) {
        const std::size_t slash = from.find('/', at);
        const std::size_t end = slash == std::string_view::npos ? from.size() : slash;
        fromParts.push_back(from.substr(at, end - at));
        if (slash == std::string_view::npos) {
            break;
        }
        at = slash + 1;
    }
    if (!fromParts.empty()) {
        fromParts.pop_back();
    }
    std::vector<std::string_view> toParts;
    for (std::size_t at = 0; at <= to.size();) {
        const std::size_t slash = to.find('/', at);
        const std::size_t end = slash == std::string_view::npos ? to.size() : slash;
        toParts.push_back(to.substr(at, end - at));
        if (slash == std::string_view::npos) {
            break;
        }
        at = slash + 1;
    }
    std::size_t same = 0;
    while (same < fromParts.size() && same + 1 < toParts.size() && fromParts[same] == toParts[same]) {
        ++same;
    }
    std::string path;
    for (std::size_t i = same; i < fromParts.size(); ++i) {
        path += "../";
    }
    if (path.empty()) {
        path = "./";
    }
    for (std::size_t i = same; i < toParts.size(); ++i) {
        if (i > same) {
            path += '/';
        }
        path += std::string(toParts[i]);
    }
    return path;
}

std::string variableExportName(std::string_view id)
{
    return "__bpVar_" + std::string(id);
}

std::string variableCellName(std::string_view file, std::string_view id)
{
    std::string name = "__bpV__";
    for (const char c : file) {
        const auto value = static_cast<unsigned char>(c);
        name += (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9')
                    ? c
                    : '_';
    }
    return name + "__" + std::string(id);
}

}

namespace {

using detail::Build;
using detail::boolData;
using detail::errorAt;
using detail::jsString;
using detail::numberData;
using detail::numberText;
using detail::put;
using detail::runnerName;
using detail::say;
using detail::textData;
using detail::titleOf;
using detail::wireFrom;
using detail::wireTo;

std::string lower(std::string text)
{
    std::ranges::transform(text, text.begin(), [](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    });
    return text;
}

std::string variableInit(Build& b, const Variable& variable)
{
    std::string init = variable.defaultValue.is_null() ? detail::defaultOf(b, variable.type)
                                                       : detail::literalOf(b, variable.type, variable.defaultValue);
    if (variable.keep) {
        init = "(globalThis.store.get(" + jsString(variable.name) + ") ?? " + init + ")";
    }
    return init;
}

bool firstIsDefaultAction(const Graph& graph, const Node& node)
{
    const Wire* wire = wireFrom(graph, node.id, "then");
    if (wire == nullptr) {
        return false;
    }
    const Node* target = findNode(graph, wire->to.node);
    return target != nullptr && target->type == "default.action";
}

std::string importedFileOf(const Node& node)
{
    if (node.type == "call.library" || node.type == "call.blueprint") {
        return textData(node, "file");
    }
    if (node.type == "var.get" || node.type == "var.set") {
        const std::optional<std::pair<std::string, std::string>> ref =
            blueprintVariableOf(textData(node, "blueprintVar"));
        return ref ? ref->first : std::string();
    }
    if (node.type == "event.codeDispatcher" || node.type == "call.codeDispatcher"
        || node.type == "bind.codeDispatcher" || node.type == "unbind.codeDispatcher") {
        return textData(node, "file", kCodeLibrary);
    }
    if (node.type != "delegate.create") {
        return {};
    }
    const std::string target = textData(node, "target");
    constexpr std::string_view kLibrary = "library:";
    if (!target.starts_with(kLibrary)) {
        return {};
    }
    const std::string rest = target.substr(kLibrary.size());
    const std::size_t colon = rest.rfind(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= rest.size()) {
        return {};
    }
    return rest.substr(0, colon);
}

void emitImports(Build& b)
{
    std::set<std::string, std::less<>> files;
    std::set<std::pair<std::string, std::string>> variableFiles;
    for (const Graph& graph : b.asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "var.get" || node.type == "var.set") {
                const std::optional<std::pair<std::string, std::string>> ref =
                    blueprintVariableOf(textData(node, "blueprintVar"));
                if (ref && ref->first != b.module) {
                    variableFiles.insert(*ref);
                }
                continue;
            }
            const std::string file = importedFileOf(node);
            if (!file.empty() && file != b.module) {
                files.insert(file);
            }
        }
    }
    std::size_t index = 0;
    for (const std::string& file : files) {
        const std::string name = "__bpM" + std::to_string(index++);
        b.imports.emplace(file, name);
        put(b, "import * as " + name + " from " + jsString(detail::relativeModule(b.module, file)) + ";");
    }
    for (const auto& [file, id] : variableFiles) {
        put(b, "import { " + detail::variableExportName(id) + " as " + detail::variableCellName(file, id) + " } from "
                + jsString(detail::relativeModule(b.module, file)) + ";");
    }
}

void emitVariables(Build& b)
{
    const bool exported = b.asset.scope == Scope::Global;
    for (const Variable& variable : b.asset.variables) {
        if (!validName(variable.name)) {
            continue;
        }
        put(b, "let " + variable.name + " = " + variableInit(b, variable) + ";");
        if (exported && variable.isPublic) {
            const std::string cell = detail::variableCellName(b.module, variable.id);
            put(b, "const " + cell + " = {");
            ++b.depth;
            put(b, "get value() { return " + variable.name + "; },");
            put(b, "set value(__v) { " + variable.name + " = __v; },");
            --b.depth;
            put(b, "};");
            put(b, "export { " + cell + " as " + detail::variableExportName(variable.id) + " };");
        }
    }
}

void emitHandler(Build& b, const Graph& graph, const Node& node, std::string_view params, std::string_view suffix)
{
    put(b, "async (" + std::string(params) + ") => {");
    ++b.depth;
    put(b, "const __f = __bp.frame(" + jsString(b.runaway) + ", "
            + (b.instance ? "this.__bpInst" : "__bpInst") + ");");
    if (b.instance) {
        put(b, "__f.self = this;");
    }
    const bool custom = node.type == "event.custom";
    const std::string extra = custom ? "(__x === null || __x === undefined ? undefined : __x.args)" : "__x";
    const std::string path = custom ? "__bp.path(__f, __bp.caller(__x))" : "__bp.path(__f)";
    put(b, "await " + runnerName(graph.id) + "(__f, " + path + ", " + jsString(node.id) + ", \"\", " + extra + ");");
    put(b, "__bp.done(__f);");
    --b.depth;
    put(b, "}" + std::string(suffix));
}

void emitLoad(Build& b, const Graph& graph, const Node& node)
{
    put(b, "__bp.task(");
    ++b.depth;
    emitHandler(b, graph, node, "__x", ");");
    --b.depth;
}

std::string joinArgs(const std::vector<std::string>& args)
{
    std::string text;
    for (const std::string& arg : args) {
        if (!text.empty()) {
            text += ", ";
        }
        text += arg;
    }
    return text;
}

bool pinGiven(const Graph& graph, const Node& node, std::string_view pin)
{
    return wireTo(graph, node.id, pin) != nullptr
        || (node.values.is_object() && node.values.contains(std::string(pin)));
}

void emitApiEvent(Build& b, const Graph& graph, const Node& node)
{
    const std::string label = textData(node, "member");
    bool handled = false;
    std::string callee;
    std::vector<std::string> head;
    std::vector<std::string> tail;
    if (label.starts_with("vars.") && label.ends_with(".onChange")) {
        const std::string id = label.substr(5, label.size() - 5 - 9);
        callee = "globalThis.vars[" + jsString(id) + "].onChange";
        handled = true;
    } else if (label.starts_with("globals.") && label.ends_with(".onChange") && label.size() > 17U) {
        const std::string name = label.substr(8, label.size() - 8 - 9);
        callee = "globalThis.globals.onChange";
        head.push_back(jsString(name));
        handled = true;
    }
    if (handled) {
        tail.push_back("{ again: \"parallel\" }");
    } else {
        const Api* api = b.context.api.get();
        const ApiMember* member = api == nullptr || label.empty() ? nullptr : eventMemberOf(*api, label);
        if (member == nullptr) {
            errorAt(b, "bp.missingMember", graph.id, node.id, "",
                    "Cannot find “%1”", label);
            return;
        }
        const bool extra = api->find(label) == nullptr;
        if (!member->owner.empty() && !extra) {
            if (api->space(member->owner) == nullptr) {
                errorAt(b, "bp.needReceiver", graph.id, node.id, "",
                        "“{0}” belongs to an object, and a blueprint cannot hold that object yet", member->label);
                return;
            }
            callee = "globalThis." + member->owner + "." + member->name;
        } else {
            callee = "globalThis." + label;
        }
        bool handler = false;
        for (const TypeParam& param : member->params) {
            if (isFunctionType(*api, param.type)) {
                if (handler) {
                    tail.push_back("undefined");
                } else {
                    handler = true;
                }
                continue;
            }
            if (param.name == "options") {
                (handler ? tail : head).push_back("{ again: \"parallel\" }");
                continue;
            }
            if (!pinGiven(graph, node, param.name) && param.optional) {
                (handler ? tail : head).push_back("undefined");
                continue;
            }
            (handler ? tail : head).push_back(detail::inExpr(b, graph, node, param.name));
        }
        if (!handler) {
            errorAt(b, "bp.unknownEvent", graph.id, node.id, "",
                    "“{0}” is not an event this version can listen to", member->label);
            return;
        }
    }
    const std::string lead = joinArgs(head);
    const std::string after = joinArgs(tail);
    const std::string inst = b.instance ? "this.__bpInst" : "__bpInst";
    put(b, "__bp.subscribe(" + inst + ", " + jsString(node.id) + ", () => " + callee + "("
            + (lead.empty() ? std::string() : lead + ", "));
    ++b.depth;
    emitHandler(b, graph, node, "__x", (after.empty() ? std::string() : ", " + after) + "));");
    --b.depth;
}

void emitKeyEvent(Build& b, const Graph& graph, const Node& node)
{
    const std::string key = textData(node, "key", "F");
    const std::string trigger = lower(textData(node, "trigger", "press"));
    const std::string variable = textData(node, "keyVariable");
    std::string keyExpr;
    if (variable.empty()) {
        keyExpr = jsString(key);
    } else {
        const Variable* found = findVariable(b.asset, variable, nullptr);
        if (found == nullptr || !validName(found->name)) {
            errorAt(b, "bp.missingVariable", graph.id, node.id, "", "This variable no longer exists");
            keyExpr = "\"\"";
        } else {
            keyExpr = b.instance ? "this.__bpv" + found->id : found->name;
        }
    }
    std::string method = "onPress";
    std::string lead;
    if (trigger == "press" || trigger == "down" || trigger == "onpress") {
        method = "onPress";
    } else if (trigger == "release" || trigger == "up" || trigger == "onrelease") {
        method = "onRelease";
    } else if (trigger == "held" || trigger == "whileheld" || trigger == "hold") {
        method = "whileHeld";
    } else if (trigger == "tap" || trigger == "ontap") {
        method = "onTap";
    } else if (trigger == "double" || trigger == "doubletap" || trigger == "doubleclick"
               || trigger == "ondoubletap") {
        method = "onDoubleTap";
    } else if (trigger == "long" || trigger == "longpress" || trigger == "onlongpress") {
        method = "onLongPress";
        double held = numberData(node, "holdMs", 0);
        if (held <= 0) {
            held = numberData(node, "duration", 500);
        }
        lead = numberText(held) + ", ";
    } else {
        errorAt(b, "bp.badTrigger", graph.id, node.id, "",
                "This version does not know the key event “%1”", trigger);
    }
    put(b, "if (" + keyExpr + " !== \"\" && " + keyExpr + " !== null && " + keyExpr + " !== undefined) {");
    ++b.depth;
    put(b, "globalThis.keys[" + keyExpr + "]." + method + "(" + lead);
    ++b.depth;
    emitHandler(b, graph, node, "__x", ", { again: \"parallel\" });");
    --b.depth;
    --b.depth;
    put(b, "}");
}

void emitControlEvent(Build& b, const Graph& graph, const Node& node)
{
    std::string control = textData(node, "control");
    if (control.empty()) {
        control = b.context.ownControl;
    }
    const std::string event = textData(node, "event", "onPress");
    const bool consume = !firstIsDefaultAction(graph, node);
    std::string target;
    bool own = false;
    if (control.empty() && b.asset.kind == AssetKind::Component) {
        target = "this." + event;
        own = true;
    } else if (control.empty()) {
        errorAt(b, "bp.needControl", graph.id, node.id, "",
                "This block has no component yet");
        return;
    } else {
        target = "globalThis.controls[" + jsString(control) + "]." + event;
    }
    const bool keyed = own && (event == "onPress" || event == "onRelease" || event == "whileHeld");
    if (keyed) {
        put(b, "if (this.key !== null) {");
        ++b.depth;
    }
    put(b, target + "(");
    ++b.depth;
    emitHandler(b, graph, node, "__x",
                std::string(", { again: \"parallel\", consume: ") + (consume ? "true" : "false") + " });");
    --b.depth;
    if (keyed) {
        --b.depth;
        put(b, "}");
    }
}

void emitCodeDispatcherEvent(Build& b, const Graph& graph, const Node& node)
{
    const std::string file = textData(node, "file", kCodeLibrary);
    const std::string name = textData(node, "name");
    const External* external = nullptr;
    for (const External& each : b.context.external) {
        if (each.kind == ExternalKind::Dispatcher && each.file == file && each.name == name) {
            external = &each;
            break;
        }
    }
    if (external == nullptr) {
        if (name.empty()) {
            errorAt(b, "bp.noCodeDispatcher", graph.id, node.id, "", "Choose the event dispatcher");
        } else {
            errorAt(b, "bp.missingDispatcher", graph.id, node.id, "",
                    "The event dispatcher “%1” does not exist", name);
        }
        return;
    }
    const auto imported = b.imports.find(file);
    if (imported == b.imports.end()) {
        errorAt(b, "bp.missingMember", graph.id, node.id, "", "“%1” cannot be imported", file);
        return;
    }
    std::string names = "[";
    bool first = true;
    for (const Param& param : external->signature.inputs) {
        if (!first) {
            names += ", ";
        }
        names += jsString(param.id);
        first = false;
    }
    names += "]";
    const std::string inst = b.instance ? "this.__bpInst" : "__bpInst";
    put(b, "__bp.subscribe(" + inst + ", " + jsString(node.id) + ", () => " + imported->second + "["
            + jsString(name) + "].on(__bp.eventArgs(" + names + ",");
    ++b.depth;
    emitHandler(b, graph, node, "__x", ")));");
    --b.depth;
}

void emitRegistration(Build& b, const Graph& graph, const Node& node)
{
    if (node.type == "event.key") {
        emitKeyEvent(b, graph, node);
    } else if (node.type == "event.control") {
        emitControlEvent(b, graph, node);
    } else if (node.type == "event.api") {
        emitApiEvent(b, graph, node);
    } else if (node.type == "event.codeDispatcher") {
        emitCodeDispatcherEvent(b, graph, node);
    }
}

bool startNode(const Node& node)
{
    return node.type == "event.load" || node.type == "event.task" || node.type == "event.ready"
        || node.type == "event.override";
}

void emitInterfaceRegistrations(Build& b, std::string_view control)
{
    for (const std::string& name : b.asset.interfaces) {
        std::vector<const Graph*> functions;
        for (const Graph& graph : b.asset.graphs) {
            if (graph.kind == GraphKind::Function && graph.interfaceName == name && validName(graph.name)) {
                functions.push_back(&graph);
            }
        }
        if (functions.empty()) {
            continue;
        }
        put(b, "__bp.registerInterface(" + std::string(control) + ", " + jsString(name) + ", {");
        ++b.depth;
        for (const Graph* graph : functions) {
            put(b, graph->name + ": (...__a) => {");
            ++b.depth;
            put(b, "const __f = __bp.frame(" + jsString(b.runaway) + ", "
                    + (b.instance ? "this.__bpInst" : "__bpInst") + ");");
            if (b.instance) {
                put(b, "__f.self = this;");
            }
            put(b, "return Promise.resolve(" + detail::functionName(graph->id) + "(__f, ...__a)).then((__o) => {");
            ++b.depth;
            put(b, "__bp.done(__f);");
            std::string list = "return [";
            for (const Param& param : graph->outputs) {
                list += "__o[" + jsString(param.id) + "], ";
            }
            put(b, list + "];");
            --b.depth;
            put(b, "}, (__e) => { throw __bp.blame(__e, " + jsString(graph->id) + "); });");
            --b.depth;
            put(b, "},");
        }
        --b.depth;
        put(b, "});");
    }
}

void emitRegistrations(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (!node.type.starts_with("event.") || node.type == "event.custom" || startNode(node)) {
                continue;
            }
            emitRegistration(b, graph, node);
        }
    }
}

void emitLoads(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.load") {
                emitLoad(b, graph, node);
            }
        }
    }
}

void emitEventObjects(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type != "event.custom") {
                continue;
            }
            const std::string name = detail::eventName(node.id);
            put(b, "const " + name + " = __bp.event(");
            ++b.depth;
            emitHandler(b, graph, node, "__x", ",");
            put(b, jsString(textData(node, "name", node.id)) + ");");
            --b.depth;
            if (boolData(node, "public")) {
                put(b, "const __bpPe" + node.id + " = (...__a) => " + name + ".start(__a);");
            }
        }
    }
}

void emitDispatchers(Build& b)
{
    for (const Dispatcher& dispatcher : b.asset.dispatchers) {
        put(b, "const " + detail::dispatcherName(dispatcher.id) + " = __bp.dispatcher();");
        if (dispatcher.isPublic) {
            put(b, "const __bpPd" + dispatcher.id + " = __bp.publicDispatcher("
                    + detail::dispatcherName(dispatcher.id) + ");");
        }
    }
}

void emitExports(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind == GraphKind::Function && graph.isPublic && validName(graph.name)) {
            const std::string exported = "__bpEf" + graph.id;
            put(b, "const " + exported + " = (...__a) => " + detail::functionName(graph.id)
                    + "(__bp.child(__bp.frame(" + jsString(b.runaway) + ", __bpInst)), ...__a);");
            put(b, "export { " + exported + " as " + graph.name + " };");
        }
    }
    for (const Graph& graph : b.asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom" && boolData(node, "public") && validName(textData(node, "name"))) {
                put(b, "export { __bpPe" + node.id + " as " + textData(node, "name") + " };");
            }
        }
    }
    for (const Dispatcher& dispatcher : b.asset.dispatchers) {
        if (dispatcher.isPublic && validName(dispatcher.name)) {
            put(b, "export { __bpPd" + dispatcher.id + " as " + dispatcher.name + " };");
        }
    }
}

void emitFunctions(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind == GraphKind::Function || graph.kind == GraphKind::State || graph.kind == GraphKind::Event) {
            detail::emitGraph(b, graph);
        }
    }
}

std::string componentBase(const Asset& asset)
{
    const std::string declared = asset.component.base;
    constexpr std::string_view prefix = "builtin:";
    if (!declared.starts_with(prefix)) {
        return "Component";
    }
    const std::string name = declared.substr(prefix.size());
    return name.empty() || name == "none" ? "Component" : name;
}

std::string componentClassName(const Asset& asset)
{
    const std::string declared = asset.component.name;
    return validName(declared) ? declared : "BlueprintComponent";
}

void emitStaticProps(Build& b)
{
    bool any = false;
    std::string text = "static props = {";
    for (const Variable& variable : b.asset.variables) {
        if (!variable.editable || !validName(variable.name)) {
            continue;
        }
        std::string kind = "value";
        std::string value;
        const auto parsed = parseType(variable.type);
        if (parsed) {
            switch (parsed->base) {
            case Base::Bool:
                kind = "toggle";
                break;
            case Base::Int:
            case Base::Float:
            case Base::Duration:
                kind = "number";
                break;
            case Base::Text:
            case Base::Image:
            case Base::Color:
            case Base::Enum:
            case Base::Any:
                kind = "text";
                break;
            case Base::Key:
                kind = "key";
                break;
            case Base::Point:
                kind = "position";
                break;
            case Base::Component:
                kind = "component";
                break;
            case Base::Region:
            case Base::Struct:
            case Base::Object:
                kind = "value";
                break;
            }
            if (parsed->container != Container::None) {
                kind = "value";
            }
        }
        if (kind == "position") {
            nlohmann::json value2 = variable.defaultValue;
            if (value2.is_null()) {
                value = "null";
            } else {
                if (!value2.is_object() || !value2.contains("x") || !value2.contains("y")) {
                    value2 = nlohmann::json{{"x", 0.5}, {"y", 0.5}};
                }
                value = "[" + numberText(value2.value("x", 0.5)) + ", " + numberText(value2.value("y", 0.5)) + "]";
            }
        } else if (variable.defaultValue.is_null() && (kind == "key" || kind == "component")) {
            value = "null";
        } else {
            value = variable.defaultValue.is_null() ? detail::defaultOf(b, variable.type)
                                                    : detail::literalOf(b, variable.type, variable.defaultValue);
        }
        std::string label = variable.name;
        if (variable.extra.is_object()) {
            const auto found = variable.extra.find("label");
            if (found != variable.extra.end() && found->is_string() && !found->get<std::string>().empty()) {
                label = found->get<std::string>();
            }
        }
        text += "\n" + std::string(static_cast<std::size_t>(b.depth + 1) * 4, ' ') + variable.name + ": { kind: "
              + jsString(kind) + ", value: " + value + ", label: " + jsString(label);
        if (variable.extra.is_object()) {
            for (const char* limit : {"min", "max"}) {
                const auto found = variable.extra.find(limit);
                if (found != variable.extra.end() && found->is_number()) {
                    text += ", " + std::string(limit) + ": " + numberText(found->get<double>());
                }
            }
        }
        text += " },";
        any = true;
    }
    if (!any) {
        return;
    }
    text += "\n" + std::string(static_cast<std::size_t>(b.depth) * 4, ' ') + "};";
    put(b, text);
}

void emitInstanceFields(Build& b)
{
    put(b, "__bpInst = __bp.inst();");
    for (const Variable& variable : b.asset.variables) {
        if (!validName(variable.name)) {
            continue;
        }
        const std::string init = variable.editable ? "this.props[" + jsString(variable.name) + "]"
                                                   : variableInit(b, variable);
        put(b, "__bpv" + variable.id + " = " + init + ";");
    }
}

bool needsConstructor(Build& b)
{
    if (!b.context.codeMethods.empty()) {
        return true;
    }
    if (!b.asset.dispatchers.empty() || !b.asset.interfaces.empty()) {
        return true;
    }
    for (const Graph& graph : b.asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom") {
                return true;
            }
        }
    }
    return false;
}

void emitConstructor(Build& b)
{
    if (!needsConstructor(b)) {
        return;
    }
    put(b, "constructor(...__args) {");
    ++b.depth;
    put(b, "super(...__args);");
    if (!b.context.codeMethods.empty()) {
        put(b, "this.__bpSuper = {");
        ++b.depth;
        for (const CodeMethod& method : b.context.codeMethods) {
            if (method.hasDefault && validName(method.name)) {
                put(b, method.name + ": (...__a) => super." + method.name + "(...__a),");
            }
        }
        --b.depth;
        put(b, "};");
    }
    for (const Graph& graph : b.asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type != "event.custom") {
                continue;
            }
            const std::string name = detail::eventName(node.id);
            const std::string shown = textData(node, "name", node.id);
            put(b, "this." + name + " = __bp.event(");
            ++b.depth;
            emitHandler(b, graph, node, "__x", ",");
            put(b, jsString(shown) + ");");
            --b.depth;
            if (boolData(node, "public") && validName(shown)) {
                put(b, "this." + name + " = __bp.publicEvent(this." + name + ", " + jsString(shown) + ");");
                put(b, "this[" + jsString(shown) + "] = this." + name + ";");
            }
        }
    }
    for (const Dispatcher& dispatcher : b.asset.dispatchers) {
        put(b, "this." + detail::dispatcherName(dispatcher.id) + " = __bp.dispatcher();");
    }
    emitInterfaceRegistrations(b, "this");
    --b.depth;
    put(b, "}");
}

void emitSetup(Build& b)
{
    std::vector<std::pair<const Graph*, const Node*>> ready;
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.ready") {
                ready.emplace_back(&graph, &node);
            }
        }
    }
    bool registrations = false;
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.key" || node.type == "event.control" || node.type == "event.api"
                || node.type == "event.codeDispatcher") {
                registrations = true;
            }
        }
    }
    const auto autoTimeline = [](const Asset& asset) {
        for (const Graph& graph : asset.graphs) {
            if (graph.kind != GraphKind::Event) {
                continue;
            }
            for (const Node& node : graph.nodes) {
                if (node.type == "flow.timeline" && boolData(node, "autoPlay")) {
                    return true;
                }
            }
        }
        return false;
    };
    bool loads = false;
    if (b.asset.kind == AssetKind::Component) {
        for (const Graph& graph : b.asset.graphs) {
            if (graph.kind != GraphKind::Event) {
                continue;
            }
            for (const Node& node : graph.nodes) {
                if (node.type == "event.load") {
                    loads = true;
                }
            }
        }
    }
    const bool autoplay = autoTimeline(b.asset);
    if (ready.empty() && !registrations && !autoplay && !loads) {
        return;
    }
    put(b, "setup() {");
    ++b.depth;
    if (!b.context.baseRef.empty()) {
        put(b, "super.setup();");
    }
    if (autoplay) {
        emitTimelineAutoplay(b);
    }
    if (loads) {
        emitLoads(b);
    }
    if (registrations) {
        emitRegistrations(b);
    }
    if (!ready.empty()) {
        put(b, "return Promise.all([");
        ++b.depth;
        for (const auto& [graph, node] : ready) {
            put(b, "(");
            ++b.depth;
            emitHandler(b, *graph, *node, "__x", ")(),");
            --b.depth;
        }
        --b.depth;
        put(b, "]);");
    }
    --b.depth;
    put(b, "}");
}

void emitOverrides(Build& b)
{
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type != "event.override") {
                continue;
            }
            const std::string event = textData(node, "event");
            if (event.empty() || !validName(event)) {
                errorAt(b, "bp.missingEvent", graph.id, node.id, "",
                        "Choose the event of the base component this overrides");
                continue;
            }
            if (const CodeMethod* method = findCodeMethod(b.context, event); method != nullptr) {
                if (!method->returnType.empty()) {
                    errorAt(b, "bp.overrideReturns", graph.id, node.id, "",
                            "“%1” returns a value: override it as a function page", event);
                    continue;
                }
                std::string params;
                std::string args;
                for (const Param& param : method->params) {
                    if (!param.name.empty()) {
                        params += (params.empty() ? "" : ", ") + param.name;
                        args += (args.empty() ? "" : ", ") + param.name;
                    }
                }
                put(b, event + "(" + params + ") {");
                ++b.depth;
                put(b, "return (async () => {");
                ++b.depth;
                put(b, "const __f = __bp.frame(" + jsString(b.runaway) + ", this.__bpInst);");
                put(b, "__f.self = this;");
                put(b, "await " + runnerName(graph.id) + "(__f, __bp.path(__f), " + jsString(node.id)
                        + ", \"\", [" + args + "]);");
                put(b, "__bp.done(__f);");
                --b.depth;
                put(b, "})();");
                --b.depth;
                put(b, "}");
                continue;
            }
            put(b, event + "(__first, __options) {");
            ++b.depth;
            put(b, "if (typeof __first === \"function\") {");
            ++b.depth;
            put(b, "return super." + event + "(__first, __options);");
            --b.depth;
            put(b, "}");
            put(b, "return (async () => {");
            ++b.depth;
            put(b, "const __f = __bp.frame(" + jsString(b.runaway) + ", this.__bpInst);");
            put(b, "__f.self = this;");
            put(b, "await " + runnerName(graph.id) + "(__f, __bp.path(__f), " + jsString(node.id) + ", \"\", __first);");
            put(b, "__bp.done(__f);");
            --b.depth;
            put(b, "})();");
            --b.depth;
            put(b, "}");
        }
    }
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Function) {
            continue;
        }
        const std::string name = codeOverrideOf(graph);
        const CodeMethod* method = name.empty() ? nullptr : findCodeMethod(b.context, name);
        if (method == nullptr || method->returnType.empty() || graph.outputs.empty() || !validName(name)) {
            continue;
        }
        std::string params;
        for (const Param& param : method->params) {
            if (!param.name.empty()) {
                params += (params.empty() ? "" : ", ") + param.name;
            }
        }
        std::string args;
        for (const Param& param : method->params) {
            args += (args.empty() ? "" : ", ") + param.name;
        }
        const bool waits = detail::graphWaits(b, graph);
        put(b, std::string(waits ? "async " : "") + name + "(" + params + ") {");
        ++b.depth;
        put(b, "const __f = __bp.frame(" + jsString(b.runaway) + ", this.__bpInst);");
        put(b, "__f.self = this;");
        put(b, (waits ? "const __o = await " : "const __o = ") + detail::functionName(graph.id) + "(__f"
                + (args.empty() ? "" : ", " + args) + ");");
        put(b, "__bp.done(__f);");
        put(b, "return __o[" + jsString(graph.outputs.front().id) + "];");
        --b.depth;
        put(b, "}");
    }
}

std::string componentBaseExpression(const Build& b)
{
    if (!b.context.baseRef.empty()) {
        return "__bpBase";
    }
    return "globalThis." + componentBase(b.asset);
}

void emitComponentClass(Build& b)
{
    put(b, "export default class " + componentClassName(b.asset) + " extends " + componentBaseExpression(b) + " {");
    ++b.depth;
    emitStaticProps(b);
    emitInstanceFields(b);
    emitTimelineFields(b);
    emitConstructor(b);
    emitSetup(b);
    emitOverrides(b);
    --b.depth;
    put(b, "}");
}

void emitTaskParams(Build& b)
{
    bool any = false;
    std::string text = "static params = {";
    for (const Variable& variable : b.asset.variables) {
        if (!variable.editable || !validName(variable.name)) {
            continue;
        }
        std::string kind = "value";
        if (const auto parsed = parseType(variable.type); parsed.has_value() && parsed->container == Container::None) {
            switch (parsed->base) {
            case Base::Bool:
                kind = "toggle";
                break;
            case Base::Int:
            case Base::Float:
            case Base::Duration:
                kind = "number";
                break;
            case Base::Text:
            case Base::Color:
            case Base::Key:
            case Base::Enum:
            case Base::Image:
                kind = "text";
                break;
            case Base::Point:
            case Base::Region:
            case Base::Component:
            case Base::Any:
            case Base::Struct:
            case Base::Object:
                break;
            }
        }
        const std::string value = variable.defaultValue.is_null() ? detail::defaultOf(b, variable.type)
                                                                  : detail::literalOf(b, variable.type,
                                                                                      variable.defaultValue);
        std::string label = variable.name;
        std::vector<std::pair<std::string, double>> limits;
        if (variable.extra.is_object()) {
            const auto shown = variable.extra.find("label");
            if (shown != variable.extra.end() && shown->is_string()) {
                label = shown->get<std::string>();
            }
            for (const char* limit : {"min", "max"}) {
                const auto found = variable.extra.find(limit);
                if (found != variable.extra.end() && found->is_number()) {
                    limits.emplace_back(limit, found->get<double>());
                }
            }
        }
        std::string declaration;
        if (kind == "value") {
            declaration = "{ value: " + value + " }";
        } else {
            std::string options = "{ label: " + jsString(label);
            for (const auto& [name, number] : limits) {
                options += ", " + name + ": " + numberText(number);
            }
            options += " }";
            declaration = "globalThis.param." + kind + "(" + value + ", " + options + ")";
        }
        text += "\n" + std::string(static_cast<std::size_t>(b.depth + 1) * 4, ' ') + variable.name + ": "
              + declaration + ",";
        any = true;
    }
    if (!any) {
        put(b, "static params = {};");
        return;
    }
    text += "\n" + std::string(static_cast<std::size_t>(b.depth) * 4, ' ') + "};";
    put(b, text);
}

void emitTaskClass(Build& b)
{
    put(b, "export default class __bpTask extends globalThis.Task {");
    ++b.depth;
    emitTaskParams(b);
    put(b, "async run(__ctx) {");
    ++b.depth;
    for (const Variable& variable : b.asset.variables) {
        if (variable.editable && validName(variable.name)) {
            put(b, variable.name + " = this.params[" + jsString(variable.name) + "];");
        }
    }
    emitRegistrations(b);
    emitLoads(b);
    std::size_t index = 0;
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type != "event.task") {
                continue;
            }
            const std::string frame = "__f" + std::to_string(index++);
            put(b, "const " + frame + " = __bp.frame(" + jsString(b.runaway) + ", __bpInst);");
            put(b, "await " + runnerName(graph.id) + "(" + frame + ", __bp.path(" + frame + "), " + jsString(node.id)
                    + ", \"\", __ctx);");
            put(b, "__bp.done(" + frame + ");");
        }
    }
    --b.depth;
    put(b, "}");
    --b.depth;
    put(b, "}");
}

void emitModule(Build& b)
{
    emitImports(b);
    if (b.asset.kind == AssetKind::Component && !b.context.baseRef.empty()) {
        put(b, "import __bpBase from " + jsString("@component/" + b.context.baseRef) + ";");
    }
    if (b.debug) {
        put(b, "const __gs = __gsFor(" + jsString(b.module) + ");");
    }
    put(b, "const __bp = globalThis.__bp;");
    put(b, "const __bpN = Object.create(null);");
    if (b.asset.kind != AssetKind::Component) {
        put(b, "const __bpInst = __bp.inst();");
    }
    if (b.asset.kind == AssetKind::Component) {
        emitFunctions(b);
        emitComponentClass(b);
        return;
    }
    emitVariables(b);
    emitFunctions(b);
    if (b.asset.kind == AssetKind::Task) {
        emitEventObjects(b);
        emitDispatchers(b);
        emitTimelines(b);
        emitTaskClass(b);
        emitExports(b);
        return;
    }
    emitEventObjects(b);
    emitDispatchers(b);
    emitTimelines(b);
    if (b.asset.kind == AssetKind::Control && !b.context.ownControl.empty()) {
        emitInterfaceRegistrations(b, "globalThis.controls[" + jsString(b.context.ownControl) + "]");
    }
    emitRegistrations(b);
    emitLoads(b);
    emitExports(b);
}

std::string paramList(Build& b, const std::vector<Param>& params)
{
    std::string text;
    for (const Param& param : params) {
        if (!text.empty()) {
            text += ", ";
        }
        text += param.name + ": " + detail::tsType(b, param.type);
    }
    return text;
}

std::string outputType(Build& b, const std::vector<Param>& outputs)
{
    if (outputs.empty()) {
        return "void";
    }
    std::string text = "{ ";
    for (const Param& param : outputs) {
        if (text.size() > 2) {
            text += "; ";
        }
        text += param.name + ": " + detail::tsType(b, param.type);
    }
    text += " }";
    return text;
}

std::string codeMethodDeclaration(Build& b, const CodeMethod& method)
{
    std::string params;
    for (const Param& param : method.params) {
        if (!params.empty()) {
            params += ", ";
        }
        const bool optional = param.extra.is_object() && param.extra.value("optional", false);
        params += param.name + (optional ? "?: " : ": ") + detail::tsType(b, param.type);
    }
    std::string result = method.returnType.empty() ? "void" : detail::tsType(b, method.returnType);
    if (method.latent) {
        result = "Promise<" + result + ">";
    }
    return method.name + "(" + params + "): " + result;
}

void declarations(Build& b, std::string& out)
{
    const auto line = [&out](std::string text) {
        out += text;
        out += '\n';
    };
    bool named = false;
    if (b.asset.kind == AssetKind::Component) {
        line("export default class " + componentClassName(b.asset) + " extends " + componentBase(b.asset) + " {");
        line("    static props: Record<string, unknown>;");
        for (const CodeMethod& method : b.context.codeMethods) {
            line("    " + codeMethodDeclaration(b, method) + ";");
        }
        line("}");
        return;
    }
    if (b.asset.kind == AssetKind::Task) {
        line("export default class BlueprintTask extends Task {");
        line("    run(context: TaskContext): Promise<void>;");
        line("}");
    }
    for (const Graph& graph : b.asset.graphs) {
        if (graph.kind != GraphKind::Function || !graph.isPublic || !validName(graph.name)) {
            continue;
        }
        std::string result = outputType(b, graph.outputs);
        if (isLatentFunction(b.asset, graph, b.context)) {
            result = "Promise<" + result + ">";
        }
        line("export declare function " + graph.name + "(" + paramList(b, graph.inputs) + "): " + result + ";");
        named = true;
    }
    for (const Graph& graph : b.asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type != "event.custom" || !boolData(node, "public")) {
                continue;
            }
            const std::string name = textData(node, "name");
            if (!validName(name)) {
                continue;
            }
            std::vector<Param> params;
            const auto found = node.data.find("params");
            if (found != node.data.end() && found->is_array()) {
                for (const nlohmann::json& item : *found) {
                    if (!item.is_object()) {
                        continue;
                    }
                    Param param;
                    param.id = item.value("id", std::string());
                    param.name = item.value("name", std::string());
                    param.type = item.value("type", std::string("any"));
                    if (!param.name.empty()) {
                        params.push_back(std::move(param));
                    }
                }
            }
            line("export declare function " + name + "(" + paramList(b, params) + "): Promise<void>;");
            named = true;
        }
    }
    for (const Dispatcher& dispatcher : b.asset.dispatchers) {
        if (!dispatcher.isPublic || !validName(dispatcher.name)) {
            continue;
        }
        const std::string params = paramList(b, dispatcher.params);
        line("export declare const " + dispatcher.name + ": ((" + params + ") => void) & Dispatcher<[" + params
             + "]>;");
        named = true;
    }
    if (!named) {
        line("export {};");
    }
}

}

CompileResult compile(const Asset& asset, const Context& context, const CompileOptions& options)
{
    std::vector<Diagnostic> expansion;
    const Asset healed = syncCodeOverrides(syncInterfaces(asset, context, nullptr), context, nullptr);
    const std::optional<Asset> plain =
        hasGhosts(healed) ? std::optional<Asset>(withoutGhosts(healed)) : std::nullopt;
    const Asset expanded = detail::expandNested(plain.has_value() ? *plain : healed, context, expansion);
    detail::Build build(expanded, context, options.module.empty() ? context.fileName : options.module);
    build.debug = options.debug;
    build.instance = healed.kind == AssetKind::Component;
    build.runaway = detail::say(build, "bp.runaway", "Probably an endless loop: stopped at “{0}”");
    build.diagnostics = validate(healed, context);
    const std::size_t validated = build.diagnostics.size();
    CompileResult result;
    if (!hasErrors(build.diagnostics)) {
        emitModule(build);
    }
    declarations(build, result.declarations);
    for (std::size_t at = validated; at < build.diagnostics.size(); ++at) {
        std::string& node = build.diagnostics[at].node;
        const std::size_t dot = node.find('.');
        if (dot != std::string::npos) {
            node.resize(dot);
        }
    }
    result.ok = !hasErrors(build.diagnostics);
    if (result.ok) {
        result.javascript = std::move(build.text);
    }
    result.diagnostics = std::move(build.diagnostics);
    return result;
}

std::vector<std::string> blueprintModules(const std::filesystem::path& folder, std::string* problem)
{
    std::vector<std::string> modules;
    const auto scan = [&folder, &modules, problem](std::string_view subfolder) {
        std::error_code error;
        const std::filesystem::path where = subfolder.empty() ? folder : folder / detail::pathOf(subfolder);
        for (std::filesystem::directory_iterator it(where, error), end; !error && it != end; it.increment(error)) {
            std::error_code kind;
            if (!it->is_regular_file(kind)) {
                continue;
            }
            const std::u8string file = it->path().filename().u8string();
            std::string name(reinterpret_cast<const char*>(file.data()), file.size());
            if (name.ends_with(".gsbp")) {
                modules.push_back(subfolder.empty() ? name : std::string(subfolder) + "/" + name);
            }
        }
        if (error && error != std::errc::no_such_file_or_directory && problem != nullptr && problem->empty()) {
            const std::u8string text = where.generic_u8string();
            *problem = "the folder cannot be read: " +
                       std::string(reinterpret_cast<const char*>(text.data()), text.size()) + ": " +
                       error.message();
        }
    };
    scan("");
    scan("controls");
    scan(std::string(kKeyFolder));
    scan(std::string(kGlobalFolder));
    scan(std::string(kLibraryFolder));
    std::ranges::sort(modules);
    modules.erase(std::unique(modules.begin(), modules.end()), modules.end());
    return modules;
}

FolderResult compileFolder(const std::filesystem::path& folder, const ContextFor& contextFor, bool debug)
{
    FolderResult out;
    std::string listing;
    const std::vector<std::string> modules = blueprintModules(folder, &listing);
    if (!listing.empty()) {
        out.unreadable.emplace(std::string(), listing);
    }
    for (const std::string& module : modules) {
        const std::shared_ptr<const Context> context = contextFor ? contextFor(module) : nullptr;
        if (context == nullptr) {
            out.unreadable.emplace(module, "there is no context for this file");
            continue;
        }
        std::ifstream in(folder / detail::pathOf(module), std::ios::binary);
        if (!in) {
            out.unreadable.emplace(module, "the file cannot be read");
            continue;
        }
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        ReadResult read = readAsset(text);
        if (!read.asset) {
            out.unreadable.emplace(module, read.error.empty() ? "the file is not a blueprint" : read.error);
            continue;
        }
        CompileResult result = compile(*read.asset, *context, CompileOptions{.module = module, .debug = debug});
        if (result.ok) {
            out.modules.emplace(module, result.javascript);
        }
        out.results.emplace(module, std::move(result));
    }
    return out;
}

}
