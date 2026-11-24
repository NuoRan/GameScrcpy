#include "Families.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kFunctionTarget = "function:";
constexpr std::string_view kLibraryTarget = "library:";
constexpr std::string_view kEventTarget = "event:";

enum class TargetKind : std::uint8_t { None, Function, Library, Event };

struct Target {
    TargetKind kind = TargetKind::None;
    std::string encoded;
    std::string node;
    std::string file;
    std::string name;
};

[[nodiscard]] std::string shownText(const Context& context, std::string_view key, std::string_view english)
{
    if (context.labels != nullptr) {
        std::string made = context.labels->text(key);
        if (!made.empty() && std::string_view(made) != key) {
            return made;
        }
        made = context.labels->english(key);
        if (!made.empty() && std::string_view(made) != key) {
            return made;
        }
    }
    return std::string(english);
}

[[nodiscard]] bool codeFile(std::string_view file)
{
    return file.ends_with(".ts") || file.ends_with(".js");
}

[[nodiscard]] bool libraryFile(std::string_view file)
{
    return file == kCodeLibrary || file == kBlueprintLibrary;
}

[[nodiscard]] const Node* customEventOf(const Asset& asset, std::string_view id)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom" && std::string_view(node.id) == id) {
                return &node;
            }
        }
    }
    return nullptr;
}

[[nodiscard]] const Node* customEventNamed(const Asset& asset, std::string_view name)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom" && std::string_view(textData(node, "name")) == name) {
                return &node;
            }
        }
    }
    return nullptr;
}

[[nodiscard]] Target resolveTarget(const Asset& asset, const Context& context, std::string_view encoded)
{
    Target made;
    made.encoded = std::string(encoded);
    if (encoded.empty()) {
        return made;
    }
    if (encoded.starts_with(kFunctionTarget)) {
        const Graph* graph = findGraph(asset, encoded.substr(kFunctionTarget.size()));
        if (graph == nullptr || graph->kind != GraphKind::Function || graph->name.empty()) {
            return made;
        }
        made.kind = TargetKind::Function;
        made.node = graph->id;
        made.name = graph->name;
        return made;
    }
    if (encoded.starts_with(kEventTarget)) {
        const std::string_view rest = encoded.substr(kEventTarget.size());
        const Node* node = customEventOf(asset, rest);
        if (node == nullptr) {
            node = customEventNamed(asset, rest);
        }
        if (node == nullptr || textData(*node, "name").empty()) {
            return made;
        }
        made.kind = TargetKind::Event;
        made.node = node->id;
        made.name = textData(*node, "name");
        return made;
    }
    if (encoded.starts_with(kLibraryTarget)) {
        const std::string_view rest = encoded.substr(kLibraryTarget.size());
        const std::size_t colon = rest.rfind(':');
        if (colon == std::string_view::npos || colon == 0 || colon + 1 >= rest.size()) {
            return made;
        }
        const std::string_view file = rest.substr(0, colon);
        const std::string_view name = rest.substr(colon + 1);
        if (!libraryFile(file) || file == std::string_view(context.fileName)) {
            return made;
        }
        for (const External& external : context.external) {
            if (external.kind != ExternalKind::Function || std::string_view(external.file) != file
                || std::string_view(external.name) != name) {
                continue;
            }
            made.kind = TargetKind::Library;
            made.file = external.file;
            made.name = external.name;
            return made;
        }
        return made;
    }
    return made;
}

void collectTargets(const Asset& asset, const Context& context, std::vector<Target>& out)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Function || graph.name.empty()) {
            continue;
        }
        Target made;
        made.kind = TargetKind::Function;
        made.encoded = std::string(kFunctionTarget) + graph.id;
        made.node = graph.id;
        made.name = graph.name;
        out.push_back(std::move(made));
    }
    for (const Graph& graph : asset.graphs) {
        if (graph.kind != GraphKind::Event) {
            continue;
        }
        for (const Node& node : graph.nodes) {
            const std::string name = node.type == "event.custom" ? textData(node, "name") : std::string();
            if (name.empty()) {
                continue;
            }
            Target made;
            made.kind = TargetKind::Event;
            made.encoded = std::string(kEventTarget) + node.id;
            made.node = node.id;
            made.name = name;
            out.push_back(std::move(made));
        }
    }
    for (const External& external : context.external) {
        if (external.kind != ExternalKind::Function || external.name.empty() || !libraryFile(external.file)
            || external.file == context.fileName) {
            continue;
        }
        Target made;
        made.kind = TargetKind::Library;
        made.encoded = std::string(kLibraryTarget) + external.file + ":" + external.name;
        made.file = external.file;
        made.name = external.name;
        out.push_back(std::move(made));
    }
}

[[nodiscard]] std::string choiceText(const Context& context, const Target& target)
{
    switch (target.kind) {
    case TargetKind::Function:
        return target.name;
    case TargetKind::Event:
        return nodeText(context, "node:customEvent", "On Custom Event") + " · " + target.name;
    case TargetKind::Library:
        return target.name + " · " + target.file;
    case TargetKind::None:
        break;
    }
    return target.name;
}

[[nodiscard]] std::string pinOf(const std::vector<Param>& outputs)
{
    if (outputs.empty()) {
        return "\"\"";
    }
    if (outputs.size() == 1) {
        return jsString(outputs.front().id);
    }
    return {};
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

[[nodiscard]] bool createSpec(const Asset& asset, const Graph&, const Node& node, const Context& context,
                             NodeSpec& spec)
{
    if (node.type != "delegate.create") {
        return false;
    }
    const std::string encoded = textData(node, "target");
    const Target target = resolveTarget(asset, context, encoded);
    std::string shown = target.name;
    if (shown.empty()) {
        shown = encoded.empty() ? shownText(context, "detail:delegateNone", "None") : encoded;
    }
    spec.known = true;
    spec.pure = true;
    spec.tone = Tone::Pure;
    spec.icon = "zap";
    spec.title = fillTemplate(nodeText(context, "node:createEvent", "Create Event %1"), shown);
    switch (target.kind) {
    case TargetKind::Function:
        break;
    case TargetKind::Event:
        spec.subtitle = nodeText(context, "node:customEvent", "On Custom Event");
        break;
    case TargetKind::Library:
        spec.subtitle = target.file;
        break;
    case TargetKind::None:
        spec.problem = encoded.empty()
                           ? shownText(context, "diag:delegateTarget", "Choose the function or custom event the delegate calls")
                           : fillTemplate(shownText(context, "diag:delegateMissing", "“%1” does not exist any more"),
                                          encoded);
        break;
    }
    spec.outputs.push_back(dataPinOf("delegate", nodeText(context, "pin:delegate", "Delegate"), "object:Delegate",
                                     false, asset, context));
    return true;
}

void createCatalog(const Asset& asset, const Graph&, const Context& context, std::vector<FamilyEntry>& entries)
{
    std::vector<Target> targets;
    collectTargets(asset, context, targets);
    for (const Target& target : targets) {
        FamilyEntry entry;
        entry.id = "delegate.create:" + target.encoded;
        entry.group = target.kind == TargetKind::Event ? "events" : "functions";
        entry.node.type = "delegate.create";
        entry.node.data = nlohmann::json{{"target", target.encoded}};
        entry.english = "Create Event " + target.name;
        entry.keywords = "create event delegate function reference callback " + target.name;
        if (!target.file.empty()) {
            entry.keywords += " " + target.file;
        }
        entries.push_back(std::move(entry));
    }
}

void createFields(const Asset& asset, const Graph&, const Node& node, const Context& context,
                  nlohmann::ordered_json& fields, FamilyNames& named)
{
    if (node.type != "delegate.create") {
        return;
    }
    named.insert("target");
    nlohmann::ordered_json which =
        detailField("target", nodeText(context, "detail:delegateTarget", "Function or Event"), "choice",
                    textData(node, "target"));
    which["choices"].push_back(detailChoice("", nodeText(context, "detail:delegateNone", "None")));
    std::vector<Target> targets;
    collectTargets(asset, context, targets);
    for (const Target& target : targets) {
        which["choices"].push_back(detailChoice(target.encoded, choiceText(context, target)));
    }
    fields.push_back(std::move(which));
}

FamilyEdit createEdit(Asset& asset, Graph&, Node& node, const std::string& field, const nlohmann::json& value,
                      const Context& context)
{
    FamilyEdit result;
    if (node.type != "delegate.create" || field != "target") {
        return result;
    }
    result.handled = true;
    const std::string encoded = value.is_string() ? value.get<std::string>() : std::string();
    if (!encoded.empty() && resolveTarget(asset, context, encoded).kind == TargetKind::None) {
        result.reason = fillTemplate(shownText(context, "diag:delegateMissing", "“%1” does not exist any more"),
                                     encoded);
        return result;
    }
    if (!node.data.is_object()) {
        node.data = nlohmann::json::object();
    }
    node.data["target"] = encoded;
    return result;
}

bool createPure(Build& b, const Graph& graph, const Node& node)
{
    if (node.type != "delegate.create") {
        return false;
    }
    const std::string encoded = textData(node, "target");
    const Target target = resolveTarget(b.asset, b.context, encoded);
    if (target.kind == TargetKind::None) {
        if (encoded.empty()) {
            errorAt(b, "bp.delegateTarget", graph.id, node.id, "",
                    "Choose the function or custom event the delegate calls");
        } else {
            errorAt(b, "bp.delegateMissing", graph.id, node.id, "",
                    "“%1” does not exist any more, or it is not something this blueprint can see", encoded);
        }
        put(b, "return { delegate: null };");
        return true;
    }
    if (target.kind == TargetKind::Event) {
        const std::string reference = b.instance ? "__f.self." + eventName(target.node) : eventName(target.node);
        put(b, "return { delegate: " + reference + " };");
        return true;
    }
    std::string callee;
    std::string pin;
    if (target.kind == TargetKind::Function) {
        const Graph* owner = findGraph(b.asset, target.node);
        if (owner == nullptr) {
            errorAt(b, "bp.delegateMissing", graph.id, node.id, "", "“%1” does not exist any more", encoded);
            put(b, "return { delegate: null };");
            return true;
        }
        callee = functionName(owner->id);
        pin = pinOf(owner->outputs);
    } else {
        const auto found = b.imports.find(target.file);
        if (found == b.imports.end()) {
            errorAt(b, "bp.missingMember", graph.id, node.id, "", "“%1” cannot be imported", target.file);
            put(b, "return { delegate: null };");
            return true;
        }
        callee = found->second + "[" + jsString(target.name) + "]";
        if (!codeFile(target.file)) {
            for (const External& external : b.context.external) {
                if (external.kind == ExternalKind::Function && external.file == target.file
                    && external.name == target.name) {
                    pin = pinOf(external.signature.outputs);
                    break;
                }
            }
        }
    }
    const bool framed = target.kind == TargetKind::Function;
    const std::string expr = "__bp.delegates.of((...__a) => __bp.delegates.value(" + callee + "("
                             + (framed ? "__bp.delegates.frame(__f), " : "") + "...__a)"
                             + (pin.empty() ? std::string() : ", " + pin) + "))";
    put(b, "return { delegate: " + expr + " };");
    return true;
}

void createCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                 std::vector<Diagnostic>& out)
{
    if (node.type != "delegate.create") {
        return;
    }
    const std::string encoded = textData(node, "target");
    if (encoded.empty()) {
        addDiagnostic(out, "bp.delegateTarget", graph.id, node.id,
                      shownText(context, "diag:delegateTarget", "Choose the function or custom event the delegate calls"));
        return;
    }
    if (resolveTarget(asset, context, encoded).kind == TargetKind::None) {
        addDiagnostic(out, "bp.delegateMissing", graph.id, node.id,
                      fillTemplate(shownText(context, "diag:delegateMissing", "“%1” does not exist any more"), encoded));
    }
}

}

const Family& delegatesFamily()
{
    static const Family family{
        .spec = &createSpec,
        .catalog = &createCatalog,
        .fields = &createFields,
        .edit = &createEdit,
        .pure = &createPure,
        .check = &createCheck,
    };
    return family;
}

}
