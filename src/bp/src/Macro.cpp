#include "MacroShared.h"

#include "CompileShared.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace gs::bp::detail {

namespace {

struct Sub {
    std::map<std::string, std::vector<PinRef>, std::less<>> entryTargets;
    std::map<std::string, std::vector<PinRef>, std::less<>> exitSources;
};

std::string filled(std::string text, std::string_view first)
{
    const std::size_t at = text.find("%1");
    if (at != std::string::npos) {
        text.replace(at, 2, first);
    }
    return text;
}

std::string said(const Context& context, std::string_view key, std::string_view english, std::string_view first)
{
    std::string text;
    if (context.labels != nullptr) {
        text = context.labels->text(key);
    }
    if (text.empty() || text == key) {
        text = std::string(english);
    }
    return filled(std::move(text), first);
}

struct Expander {
    const Asset& asset;
    const Context& context;
    std::vector<Diagnostic>& problems;
    std::set<std::string, std::less<>> visiting;
    std::set<std::string, std::less<>> touched;

    [[nodiscard]] bool added(const Graph& out, const PinRef& from, const PinRef& to) const
    {
        return std::ranges::any_of(out.wires, [&from, &to](const Wire& wire) {
            return wire.from == from && wire.to == to;
        });
    }

    void wire(Graph& out, const PinRef& from, const PinRef& to) const
    {
        if (added(out, from, to)) {
            return;
        }
        Wire made;
        made.from = from;
        made.to = to;
        made.extra = nlohmann::json::object();
        out.wires.push_back(std::move(made));
    }

    void body(const Graph& graph, const std::string& prefix, Graph& out, Sub& sub, int depth)
    {
        const std::string_view entryType = entryTypeOf(graph.kind);
        const std::string_view exitType = exitTypeOf(graph.kind);
        const Node* entry = nullptr;
        const Node* exit = nullptr;
        for (const Node& node : graph.nodes) {
            if (entry == nullptr && node.type == entryType) {
                entry = &node;
            } else if (exit == nullptr && node.type == exitType) {
                exit = &node;
            }
        }

        std::map<std::string, std::string, std::less<>> copied;
        std::map<std::string, Sub, std::less<>> nested;
        for (const Node& node : graph.nodes) {
            if (&node == entry || &node == exit) {
                continue;
            }
            if (node.type == "call.macro" || node.type == "graph.collapsed") {
                const Graph* target = nestedGraphOf(asset, context, node);
                if (target == nullptr) {
                    Node kept = node;
                    kept.id = prefix + node.id;
                    out.nodes.push_back(std::move(kept));
                    copied.emplace(node.id, prefix + node.id);
                    continue;
                }
                const std::string file = node.type == "call.macro" ? textData(node, "file") : std::string();
                const std::string key = file + "#" + target->id;
                if (depth >= 32 || visiting.contains(key)) {
                    Diagnostic made;
                    made.severity = Severity::Error;
                    made.code = "bp.macroRecursion";
                    made.graph = graph.id;
                    made.node = node.id;
                    made.text = said(context, "diag:macroRecursion",
                                     "“%1” uses itself, directly or through another macro", target->name);
                    problems.push_back(std::move(made));
                    continue;
                }
                visiting.insert(key);
                touched.insert(target->id);
                Sub inner;
                body(*target, prefix + node.id + ".", out, inner, depth + 1);
                visiting.erase(key);
                nested.emplace(node.id, std::move(inner));
                continue;
            }
            Node copiedNode = node;
            copiedNode.id = prefix + node.id;
            out.nodes.push_back(std::move(copiedNode));
            copied.emplace(node.id, prefix + node.id);
        }

        int passes = 0;
        const auto resolvedSources = [&](const PinRef& ref) {
            std::vector<PinRef> found;
            if (entry != nullptr && ref.node == entry->id) {
                return found;
            }
            const auto inner = nested.find(ref.node);
            if (inner != nested.end()) {
                const auto at = inner->second.exitSources.find(ref.pin);
                if (at != inner->second.exitSources.end()) {
                    found = at->second;
                }
                return found;
            }
            const auto at = copied.find(ref.node);
            if (at != copied.end()) {
                found.push_back(PinRef{.node = at->second, .pin = ref.pin});
            }
            return found;
        };
        const auto resolvedTargets = [&](const PinRef& ref) {
            std::vector<PinRef> found;
            if (exit != nullptr && ref.node == exit->id) {
                return found;
            }
            const auto inner = nested.find(ref.node);
            if (inner != nested.end()) {
                const auto at = inner->second.entryTargets.find(ref.pin);
                if (at != inner->second.entryTargets.end()) {
                    found = at->second;
                }
                return found;
            }
            const auto at = copied.find(ref.node);
            if (at != copied.end()) {
                found.push_back(PinRef{.node = at->second, .pin = ref.pin});
            }
            return found;
        };

        for (const Wire& link : graph.wires) {
            const bool fromEntry = entry != nullptr && link.from.node == entry->id;
            const bool toExit = exit != nullptr && link.to.node == exit->id;
            if (fromEntry && toExit) {
                Node pass;
                pass.id = prefix + "pass" + std::to_string(++passes);
                pass.type = "reroute";
                pass.data = nlohmann::json::object();
                pass.values = nlohmann::json::object();
                pass.extra = nlohmann::json::object();
                pass.x = entry->x + 200;
                pass.y = entry->y;
                const std::string passId = pass.id;
                out.nodes.push_back(std::move(pass));
                sub.entryTargets[link.from.pin].push_back(PinRef{.node = passId, .pin = "in"});
                sub.exitSources[link.to.pin].push_back(PinRef{.node = passId, .pin = "out"});
                continue;
            }
            if (fromEntry) {
                for (const PinRef& target : resolvedTargets(link.to)) {
                    sub.entryTargets[link.from.pin].push_back(target);
                }
                continue;
            }
            if (toExit) {
                for (const PinRef& source : resolvedSources(link.from)) {
                    sub.exitSources[link.to.pin].push_back(source);
                }
                continue;
            }
            const std::vector<PinRef> sources = resolvedSources(link.from);
            if (sources.empty()) {
                continue;
            }
            const std::vector<PinRef> targets = resolvedTargets(link.to);
            for (const PinRef& source : sources) {
                for (const PinRef& target : targets) {
                    wire(out, source, target);
                }
            }
        }
        for (const Node& node : graph.nodes) {
            if (!node.values.is_object()) {
                continue;
            }
            const auto inner = nested.find(node.id);
            if (inner == nested.end()) {
                continue;
            }
            for (const auto& [pin, value] : node.values.items()) {
                const auto found = inner->second.entryTargets.find(pin);
                if (found == inner->second.entryTargets.end()) {
                    continue;
                }
                for (const PinRef& target : found->second) {
                    for (Node& expanded : out.nodes) {
                        if (expanded.id != target.node) {
                            continue;
                        }
                        if (!expanded.values.is_object()) {
                            expanded.values = nlohmann::json::object();
                        }
                        expanded.values[target.pin] = value;
                        break;
                    }
                }
            }
        }
    }
};

}

bool execType(std::string_view type)
{
    return type == "exec";
}

bool nestedKind(GraphKind kind) noexcept
{
    return kind == GraphKind::Macro || kind == GraphKind::Collapsed;
}

std::string_view entryTypeOf(GraphKind kind) noexcept
{
    return kind == GraphKind::Collapsed ? "tunnel.entry" : "macro.entry";
}

std::string_view exitTypeOf(GraphKind kind) noexcept
{
    return kind == GraphKind::Collapsed ? "tunnel.exit" : "macro.exit";
}

const Graph* nestedGraphOf(const Asset& asset, const Context& context, const Node& node)
{
    if (node.type == "graph.collapsed") {
        const Graph* found = findGraph(asset, textData(node, "graph"));
        return found != nullptr && found->kind == GraphKind::Collapsed ? found : nullptr;
    }
    if (node.type != "call.macro") {
        return nullptr;
    }
    const std::string id = textData(node, "macro");
    if (id.empty()) {
        return nullptr;
    }
    const std::string file = textData(node, "file");
    if (file.empty() || file == context.fileName) {
        const Graph* own = findGraph(asset, id);
        if (own != nullptr && own->kind == GraphKind::Macro) {
            return own;
        }
        if (file == context.fileName) {
            return nullptr;
        }
    }
    for (const Macro& macro : context.macros) {
        if (macro.graph.id == id && (file.empty() || macro.file == file)) {
            return &macro.graph;
        }
    }
    return nullptr;
}

Asset expandNested(const Asset& asset, const Context& context, std::vector<Diagnostic>& problems)
{
    Asset out = asset;
    Expander expander{asset, context, problems, {}, {}};
    for (Graph& graph : out.graphs) {
        if (nestedKind(graph.kind)) {
            continue;
        }
        Graph made = graph;
        made.nodes.clear();
        made.wires.clear();
        Sub unused;
        expander.body(graph, "", made, unused, 0);
        graph = std::move(made);
    }
    for (const Graph& graph : asset.graphs) {
        if (!nestedKind(graph.kind) || expander.touched.contains(graph.id)) {
            continue;
        }
        Graph scratch = graph;
        scratch.nodes.clear();
        scratch.wires.clear();
        Sub unused;
        expander.visiting.insert("#" + graph.id);
        expander.body(graph, "", scratch, unused, 0);
        expander.visiting.clear();
    }
    return out;
}

}
