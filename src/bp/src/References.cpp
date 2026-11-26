#include "gs/bp/References.h"

#include "CodeTypes.h"

#include "gs/bp/Api.h"
#include "gs/bp/Blueprint.h"
#include "gs/bp/Nodes.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace gs::bp {

using Ordered = nlohmann::ordered_json;

namespace {

constexpr std::size_t kMostFileBytes = std::size_t{4} << 20;

std::string utf8Of(const std::filesystem::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path pathOf(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size()));
}

std::string dataText(const nlohmann::json& data, std::string_view key)
{
    if (!data.is_object()) {
        return {};
    }
    const auto found = data.find(std::string(key));
    if (found == data.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

std::string knownLabel(const Context& context, std::string_view key)
{
    const Labels* labels = context.labels;
    if (labels == nullptr) {
        return {};
    }
    std::string text = labels->text(key);
    if (!text.empty() && text != key) {
        return text;
    }
    text = labels->english(key);
    if (!text.empty() && text != key) {
        return text;
    }
    return {};
}

std::string label(const Context& context, std::string_view key)
{
    std::string found = knownLabel(context, key);
    if (!found.empty()) {
        return found;
    }
    const std::size_t colon = key.find(':');
    return std::string(colon == std::string_view::npos ? key : key.substr(colon + 1));
}

std::string detailText(const Context& context, std::string_view kind)
{
    return label(context, "ref:" + std::string(kind));
}

std::string graphTitleOf(const Context& context, const Asset& asset, const Graph& wanted)
{
    if (!wanted.name.empty()) {
        return wanted.name;
    }
    int ordinal = 0;
    if (wanted.kind == GraphKind::Event) {
        for (const Graph& graph : asset.graphs) {
            if (&graph == &wanted) {
                break;
            }
            if (graph.kind == GraphKind::Event && graph.name.empty()) {
                ++ordinal;
            }
        }
    }
    std::string text;
    if (wanted.kind == GraphKind::Event) {
        text = label(context, "page:events");
    } else if (wanted.kind == GraphKind::Function) {
        text = label(context, "page:function");
    } else if (wanted.kind == GraphKind::Machine) {
        text = label(context, "page:machine");
    } else if (wanted.kind == GraphKind::State) {
        text = label(context, "page:state");
    }
    if (ordinal > 0) {
        text += " " + std::to_string(ordinal + 1);
    }
    return text;
}

std::string controlName(const Context& context, std::string_view id)
{
    for (const ControlInfo& control : context.controls) {
        if (control.id == id) {
            return control.name.empty() ? control.id : control.name;
        }
    }
    return std::string(id);
}

std::string apiName(const Context& context, std::string_view member)
{
    if (context.api != nullptr) {
        for (const ApiNamespace& space : context.api->namespaces) {
            for (const ApiMember& each : space.functions) {
                if (each.label == member) {
                    const std::string text = knownLabel(context, each.label);
                    return text.empty() ? std::string(member) : text;
                }
            }
        }
        for (const ApiMember& each : context.api->globals) {
            if (each.label == member) {
                const std::string text = knownLabel(context, each.label);
                return text.empty() ? std::string(member) : text;
            }
        }
    }
    return {};
}

enum class RefKind : std::uint8_t { None, Var, ProfileVar, Function, Event, Dispatcher, StructDef, EnumDef, Control, Api };

struct Target {
    RefKind kind = RefKind::None;
    std::string id;
    std::string name;
};

Target resolveTarget(const Asset& asset, const Context& context, std::string_view what)
{
    const std::size_t colon = what.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 >= what.size()) {
        return {};
    }
    const std::string_view head = what.substr(0, colon);
    std::string rest(what.substr(colon + 1));
    if (head == "var") {
        if (rest.starts_with("vars.")) {
            rest = rest.substr(5);
        }
        if (const Variable* variable = findVariable(asset, rest); variable != nullptr) {
            return {RefKind::Var, variable->id, variable->name};
        }
        for (const ProfileVariable& variable : context.vars) {
            if (variable.id != rest) {
                continue;
            }
            return {RefKind::ProfileVar, rest, variable.name.empty() ? rest : variable.name};
        }
        return {};
    }
    if (head == "function") {
        const Graph* graph = findGraph(asset, rest);
        if (graph == nullptr || graph->kind != GraphKind::Function) {
            return {};
        }
        return {RefKind::Function, graph->id, graph->name.empty() ? graph->id : graph->name};
    }
    if (head == "event") {
        for (const Graph& graph : asset.graphs) {
            for (const Node& node : graph.nodes) {
                if (node.type != "event.custom") {
                    continue;
                }
                const std::string name = dataText(node.data, "name");
                if (node.id != rest && (name.empty() || name != rest)) {
                    continue;
                }
                return {RefKind::Event, node.id, name.empty() ? node.id : name};
            }
        }
        return {};
    }
    if (head == "dispatcher") {
        const Dispatcher* dispatcher = findDispatcher(asset, rest);
        if (dispatcher == nullptr) {
            return {};
        }
        return {RefKind::Dispatcher, dispatcher->id, dispatcher->name};
    }
    if (head == "struct") {
        if (const StructDef* definition = findStruct(context, asset, rest)) {
            return {RefKind::StructDef, definition->id, definition->name};
        }
        return {};
    }
    if (head == "enum") {
        if (const EnumDef* definition = findEnum(context, asset, rest)) {
            return {RefKind::EnumDef, definition->id, definition->name};
        }
        return {};
    }
    if (head == "control") {
        return {RefKind::Control, rest, controlName(context, rest)};
    }
    if (head == "api") {
        return {RefKind::Api, rest, apiName(context, rest)};
    }
    return {};
}

std::string nodeMatch(const Graph& graph, const Node& node, const Context& context, const Target& target)
{
    switch (target.kind) {
    case RefKind::None:
        return {};
    case RefKind::Var:
        if (node.type == "var.get" || node.type == "var.set") {
            if (dataText(node.data, "variable") == target.id) {
                return node.type == "var.get" ? "get" : "set";
            }
        }
        return {};
    case RefKind::ProfileVar:
        if (node.type == "var.get" || node.type == "var.set") {
            std::string profile = dataText(node.data, "profileVar");
            if (profile.starts_with("vars.")) {
                profile = profile.substr(5);
            }
            if (profile == target.id) {
                return node.type == "var.get" ? "get" : "set";
            }
        }
        return {};
    case RefKind::Function:
        if (node.type == "call.function" && dataText(node.data, "function") == target.id) {
            return "call";
        }
        if (node.type == "delegate.create" && dataText(node.data, "target") == "function:" + target.id) {
            return "create";
        }
        return {};
    case RefKind::Event:
        if (node.type == "call.event" && dataText(node.data, "event") == target.id) {
            return "call";
        }
        if (node.type == "delegate.create") {
            const std::string encoded = dataText(node.data, "target");
            if (encoded == "event:" + target.id || (!target.name.empty() && encoded == "event:" + target.name)) {
                return "create";
            }
        }
        if (node.type == "dispatcher.bind" || node.type == "dispatcher.unbind") {
            for (const Wire& wire : graph.wires) {
                if (wire.to.node != node.id || wire.to.pin != "event") {
                    continue;
                }
                if (wire.from.node == target.id) {
                    return node.type == "dispatcher.bind" ? "bind" : "unbind";
                }
            }
        }
        return {};
    case RefKind::Dispatcher:
        if (!node.type.starts_with("dispatcher.") || dataText(node.data, "dispatcher") != target.id) {
            return {};
        }
        if (node.type == "dispatcher.call") {
            return "call";
        }
        if (node.type == "dispatcher.bind") {
            return "bind";
        }
        if (node.type == "dispatcher.unbind") {
            return "unbind";
        }
        if (node.type == "dispatcher.unbindAll") {
            return "unbindAll";
        }
        return {};
    case RefKind::StructDef:
        if ((node.type == "struct.make" || node.type == "struct.break" || node.type == "struct.setMembers")
            && dataText(node.data, "struct") == target.id) {
            if (node.type == "struct.make") {
                return "structMake";
            }
            return node.type == "struct.break" ? "structBreak" : "structSet";
        }
        return {};
    case RefKind::EnumDef:
        if (node.type == "enum.value" && dataText(node.data, "enum") == target.id) {
            return "value";
        }
        if (node.type == "flow.switch" && dataText(node.data, "on") == "enum:" + target.id) {
            return "switch";
        }
        return {};
    case RefKind::Control: {
        if (node.type != "event.control" && node.type != "call.control" && node.type != "get.control"
            && node.type != "set.control") {
            return {};
        }
        const std::string control = dataText(node.data, "control");
        const std::string used = control.empty() ? context.ownControl : control;
        if (used != target.id) {
            return {};
        }
        if (node.type == "event.control") {
            return "event";
        }
        if (node.type == "call.control") {
            return "call";
        }
        return node.type == "get.control" ? "get" : "set";
    }
    case RefKind::Api: {
        if (node.type == "object.call" || node.type == "object.get" || node.type == "object.set"
            || node.type == "object.bind") {
            const std::string owner = dataText(node.data, "owner");
            const std::string member = dataText(node.data, node.type == "object.bind" ? "event" : "member");
            if (owner.empty() || member.empty() || owner + "." + member != target.id) {
                return {};
            }
            if (node.type == "object.call") {
                return "call";
            }
            if (node.type == "object.get") {
                return "get";
            }
            return node.type == "object.set" ? "set" : "bind";
        }
        if (node.type != "call.api" && node.type != "get.api" && node.type != "set.api"
            && node.type != "event.api") {
            return {};
        }
        if (dataText(node.data, "member") != target.id) {
            return {};
        }
        if (node.type == "call.api") {
            return "call";
        }
        if (node.type == "get.api") {
            return "get";
        }
        return node.type == "set.api" ? "set" : "event";
    }
    }
    return {};
}

std::string typeStringOf(RefKind kind, std::string_view id)
{
    return (kind == RefKind::StructDef ? "struct:" : "enum:") + std::string(id);
}

void addRow(Ordered& list, std::string page, std::string pageTitle, std::string node, std::string title,
            std::string detail)
{
    list.push_back({{"page", std::move(page)},
                    {"pageTitle", std::move(pageTitle)},
                    {"node", std::move(node)},
                    {"title", std::move(title)},
                    {"detail", std::move(detail)}});
}

void addFileRow(Ordered& list, const std::string& file, const std::string& page, const std::string& pageTitle,
                const std::string& node, const std::string& title, const std::string& detail)
{
    list.push_back(
        {{"file", file}, {"page", page}, {"pageTitle", pageTitle}, {"node", node}, {"title", title}, {"detail", detail}});
}

bool readFile(const std::filesystem::path& path, std::string& out)
{
    std::error_code failure;
    const std::uintmax_t size = std::filesystem::file_size(path, failure);
    if (failure || size > kMostFileBytes) {
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

bool fileText(const std::filesystem::path& folder, const std::string& file, const OpenTexts& open, std::string& out)
{
    if (const auto found = open.find(file); found != open.end()) {
        out = found->second;
        return true;
    }
    return readFile(folder / pathOf(file), out);
}

std::vector<std::string> folderFiles(const std::filesystem::path& folder)
{
    std::vector<std::string> files;
    for (const std::string_view name : {"logic.gsbp", "library.gsbp", "task.gsbp", "component.gsbp"}) {
        std::error_code failure;
        if (std::filesystem::is_regular_file(folder / std::string(name), failure)) {
            files.emplace_back(name);
        }
    }
    std::error_code failure;
    for (const std::string_view subfolder : {std::string_view("controls"), kKeyFolder, kGlobalFolder, kLibraryFolder}) {
        for (std::filesystem::directory_iterator each(folder / pathOf(subfolder), failure), last;
             !failure && each != last; each.increment(failure)) {
            std::error_code kind;
            if (each->is_regular_file(kind) && utf8Of(each->path().extension()) == kExtension) {
                files.push_back(std::string(subfolder) + "/" + utf8Of(each->path().filename()));
            }
        }
        failure.clear();
    }
    std::sort(files.begin(), files.end());
    return files;
}

}

std::vector<std::string> referenceTargets(const Asset& asset, const Node& node, const Context& context)
{
    std::vector<std::string> targets;
    const auto add = [&targets](std::string what) {
        if (!what.empty() && std::ranges::find(targets, what) == targets.end()) {
            targets.push_back(std::move(what));
        }
    };
    if (node.type == "var.get" || node.type == "var.set") {
        const std::string variable = dataText(node.data, "variable");
        if (!variable.empty()) {
            add("var:" + variable);
        }
        std::string profile = dataText(node.data, "profileVar");
        if (profile.starts_with("vars.")) {
            profile = profile.substr(5);
        }
        if (!profile.empty()) {
            add("var:" + profile);
        }
    }
    if (node.type == "call.function") {
        const std::string function = dataText(node.data, "function");
        const Graph* graph = function.empty() ? nullptr : findGraph(asset, function);
        if (graph != nullptr && graph->kind == GraphKind::Function) {
            add("function:" + function);
        }
    }
    if (node.type == "call.event") {
        const std::string event = dataText(node.data, "event");
        if (!event.empty()) {
            add("event:" + event);
        }
    }
    if (node.type == "delegate.create") {
        const std::string target = dataText(node.data, "target");
        if (target.starts_with("function:") || target.starts_with("event:")) {
            add(target);
        }
    }
    if (node.type == "event.custom") {
        const std::string name = dataText(node.data, "name");
        if (!name.empty()) {
            add("event:" + name);
        }
    }
    if (node.type.starts_with("dispatcher.")) {
        const std::string dispatcher = dataText(node.data, "dispatcher");
        if (!dispatcher.empty()) {
            add("dispatcher:" + dispatcher);
        }
    }
    if (node.type == "struct.make" || node.type == "struct.break" || node.type == "struct.setMembers") {
        const std::string definition = dataText(node.data, "struct");
        if (!definition.empty()) {
            add("struct:" + definition);
        }
    }
    if (node.type == "enum.value") {
        const std::string definition = dataText(node.data, "enum");
        if (!definition.empty()) {
            add("enum:" + definition);
        }
    }
    if (node.type == "flow.switch") {
        const std::string on = dataText(node.data, "on");
        if (on.starts_with("enum:")) {
            add(on);
        }
    }
    if (node.type == "event.control" || node.type == "call.control" || node.type == "get.control"
        || node.type == "set.control") {
        const std::string control = dataText(node.data, "control");
        const std::string used = control.empty() ? context.ownControl : control;
        if (!used.empty()) {
            add("control:" + used);
        }
    }
    if (node.type == "call.api" || node.type == "get.api" || node.type == "set.api" || node.type == "event.api") {
        const std::string member = dataText(node.data, "member");
        if (!member.empty()) {
            add("api:" + member);
        }
    }
    if (node.type == "object.call" || node.type == "object.get" || node.type == "object.set"
        || node.type == "object.bind") {
        const std::string owner = dataText(node.data, "owner");
        const std::string member = dataText(node.data, node.type == "object.bind" ? "event" : "member");
        if (!owner.empty() && !member.empty()) {
            add("api:" + owner + "." + member);
        }
    }
    return targets;
}

std::string referenceName(const Asset& asset, const Context& context, std::string_view what)
{
    const Target target = resolveTarget(asset, context, what);
    return target.name.empty() ? std::string(what) : target.name;
}

std::string pageTitleOf(const Asset& asset, const Context& context, std::string_view page)
{
    if (const Graph* graph = findGraph(asset, page); graph != nullptr) {
        return graphTitleOf(context, asset, *graph);
    }
    return std::string(page);
}

std::string referenceDetail(const Asset& asset, const Graph& graph, const Node& node, std::string_view what,
                            const Context& context)
{
    const Target target = resolveTarget(asset, context, what);
    if (target.kind == RefKind::None) {
        return {};
    }
    return detailText(context, nodeMatch(graph, node, context, target));
}

Ordered Blueprint::references(std::string_view what) const
{
    Ordered list = Ordered::array();
    const Asset& asset = *m_asset;
    const Context& context = *m_context;
    const Target target = resolveTarget(asset, context, what);
    if (target.kind == RefKind::None) {
        return list;
    }
    const std::string main = mainPage();
    std::string mainTitle;
    if (const Graph* graph = findGraph(asset, main); graph != nullptr) {
        mainTitle = graphTitleOf(context, asset, *graph);
    }
    const bool typed = target.kind == RefKind::StructDef || target.kind == RefKind::EnumDef;
    const std::string type = typed ? typeStringOf(target.kind, target.id) : std::string();
    if (typed) {
        for (const Variable& variable : asset.variables) {
            if (variable.type == type) {
                addRow(list, main, mainTitle, "", variable.name, detailText(context, "variable"));
            }
        }
        for (const StructDef& definition : asset.structs) {
            for (const Param& field : definition.fields) {
                if (field.type == type) {
                    addRow(list, main, mainTitle, "", definition.name + "." + field.name,
                           detailText(context, "field"));
                }
            }
        }
    }
    for (const Graph& graph : asset.graphs) {
        const std::string pageTitle = graphTitleOf(context, asset, graph);
        if (typed) {
            for (const Variable& local : graph.locals) {
                if (local.type == type) {
                    addRow(list, graph.id, pageTitle, "", local.name, detailText(context, "variable"));
                }
            }
            for (const Param& input : graph.inputs) {
                if (input.type == type) {
                    addRow(list, graph.id, pageTitle, "", input.name, detailText(context, "parameter"));
                }
            }
            for (const Param& output : graph.outputs) {
                if (output.type == type) {
                    addRow(list, graph.id, pageTitle, "", output.name, detailText(context, "parameter"));
                }
            }
        }
        for (const Node& node : graph.nodes) {
            if (isGhost(node)) {
                continue;
            }
            const std::string kind = nodeMatch(graph, node, context, target);
            if (kind.empty()) {
                continue;
            }
            addRow(list, graph.id, pageTitle, node.id, specOf(asset, graph, node, context).title,
                   detailText(context, kind));
        }
    }
    return list;
}

Ordered referencesInFolder(const std::filesystem::path& folder, std::string_view origin, std::string_view what,
                            std::shared_ptr<const Api> api, const Labels* labels, const OpenTexts& open)
{
    Ordered list = Ordered::array();
    if (what.empty()) {
        return list;
    }
    const std::size_t colon = what.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 >= what.size()) {
        return list;
    }
    const std::string_view head = what.substr(0, colon);
    const std::string rest(what.substr(colon + 1));
    const bool local = head == "var" || head == "function" || head == "event" || head == "dispatcher"
                    || head == "struct" || head == "enum";
    std::vector<std::string> files = folderFiles(folder);
    for (const auto& entry : open) {
        if (!std::string_view(entry.first).ends_with(kExtension)) {
            continue;
        }
        if (std::ranges::find(files, entry.first) == files.end()) {
            files.push_back(entry.first);
        }
    }
    for (const std::string& file : files) {
        if (local && (origin.empty() || file != origin)) {
            continue;
        }
        std::string text;
        if (!fileText(folder, file, open, text)) {
            continue;
        }
        ReadResult read = readAsset(text);
        if (!read.asset) {
            continue;
        }
        auto context = readContext(folder, file, api, labels);
        const Blueprint blueprint(std::make_shared<const Asset>(std::move(*read.asset)), std::move(context));
        for (const Ordered& row : blueprint.references(what)) {
            addFileRow(list, file, row.value("page", std::string()), row.value("pageTitle", std::string()),
                       row.value("node", std::string()), row.value("title", std::string()),
                       row.value("detail", std::string()));
        }
    }
    if (head != "function" || origin.empty()) {
        return list;
    }
    std::string originText;
    if (!fileText(folder, std::string(origin), open, originText)) {
        return list;
    }
    const ReadResult originRead = readAsset(originText);
    if (!originRead.asset) {
        return list;
    }
    const Graph* function = findGraph(*originRead.asset, rest);
    if (function == nullptr || function->kind != GraphKind::Function || !function->isPublic
        || function->name.empty()) {
        return list;
    }
    for (const std::string& file : files) {
        if (file == origin) {
            continue;
        }
        std::string text;
        if (!fileText(folder, file, open, text)) {
            continue;
        }
        ReadResult read = readAsset(text);
        if (!read.asset) {
            continue;
        }
        const Asset& asset = *read.asset;
        auto context = readContext(folder, file, api, labels);
        for (const Graph& graph : asset.graphs) {
            const std::string pageTitle = graphTitleOf(*context, asset, graph);
            for (const Node& node : graph.nodes) {
                if (node.type != "call.library" && node.type != "call.blueprint") {
                    continue;
                }
                if (dataText(node.data, "file") != origin || dataText(node.data, "name") != function->name) {
                    continue;
                }
                addFileRow(list, file, graph.id, pageTitle, node.id, specOf(asset, graph, node, *context).title,
                           detailText(*context, "call"));
            }
        }
    }
    return list;
}

Ordered findInFolder(const std::filesystem::path& folder, std::string_view query, std::shared_ptr<const Api> api,
                     const Labels* labels, const OpenTexts& open)
{
    Ordered list = Ordered::array();
    if (query.empty()) {
        return list;
    }
    std::vector<std::string> files = folderFiles(folder);
    {
        std::error_code failure;
        std::filesystem::directory_iterator entry(folder / "interfaces", failure);
        const std::filesystem::directory_iterator last;
        while (!failure && entry != last) {
            if (entry->is_regular_file(failure) && entry->path().extension().string() == kExtension) {
                files.push_back("interfaces/" + entry->path().filename().string());
            }
            entry.increment(failure);
        }
        std::sort(files.begin(), files.end());
    }
    for (const auto& entry : open) {
        if (!std::string_view(entry.first).ends_with(kExtension)) {
            continue;
        }
        if (std::ranges::find(files, entry.first) == files.end()) {
            files.push_back(entry.first);
        }
    }
    for (const std::string& file : files) {
        std::string text;
        if (!fileText(folder, file, open, text)) {
            continue;
        }
        ReadResult read = readAsset(text);
        if (!read.asset) {
            continue;
        }
        auto asset = std::make_shared<const Asset>(std::move(*read.asset));
        const Blueprint blueprint(asset, readContext(folder, file, api, labels));
        for (const Ordered& row : blueprint.find(query)) {
            const std::string page = row.value("page", std::string());
            std::string pageTitle;
            if (const Graph* graph = findGraph(*asset, page); graph != nullptr) {
                pageTitle = graphTitleOf(blueprint.context(), *asset, *graph);
            }
            list.push_back({{"file", file},
                            {"page", page},
                            {"pageTitle", pageTitle},
                            {"node", row.value("node", std::string())},
                            {"title", row.value("title", std::string())},
                            {"detail", row.value("text", std::string())}});
            if (list.size() >= 400) {
                return list;
            }
        }
    }
    return list;
}

}
