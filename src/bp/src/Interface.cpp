#include "gs/bp/Blueprint.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/RuleText.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

std::string labelText(const Context& context, std::string_view key)
{
    const std::string said = context.labels != nullptr ? context.labels->text(key) : std::string();
    return said.empty() ? std::string(key) : said;
}

std::string filled(std::string pattern, std::string_view first, std::string_view second = {})
{
    for (const auto& [mark, replacement] : {std::pair{"%1", first}, std::pair{"%2", second}}) {
        if (const std::size_t at = pattern.find(mark); at != std::string::npos) {
            pattern.replace(at, 2, replacement);
        }
    }
    return pattern;
}

Outcome refuse(std::string reason)
{
    Outcome out;
    out.reason = std::move(reason);
    return out;
}

Outcome refused(const Context& context, std::string_view key)
{
    return refuse(labelText(context, key));
}

Outcome changed(Asset asset, std::string key = {}, std::string page = {})
{
    Outcome out;
    out.asset = std::make_shared<const Asset>(std::move(asset));
    out.key = std::move(key);
    out.page = std::move(page);
    return out;
}

bool implemented(const Asset& asset, std::string_view name)
{
    return std::find(asset.interfaces.begin(), asset.interfaces.end(), name) != asset.interfaces.end();
}

std::string interfaceKindReason(const Context& context)
{
    return labelText(context, "reason:interfaceKind");
}

class ParamIds
{
public:
    explicit ParamIds(const Asset& asset) : m_next(largestOf(asset)) {}

    [[nodiscard]] std::string take()
    {
        std::string made = "p" + std::to_string(m_next);
        ++m_next;
        return made;
    }

private:
    [[nodiscard]] static int largestOf(const Asset& asset)
    {
        const std::string made = freshId(asset, 'p');
        if (made.size() <= 1) {
            return 1;
        }
        int value = 0;
        for (const char c : made.substr(1)) {
            if (c < '0' || c > '9') {
                return 1;
            }
            value = value * 10 + (c - '0');
        }
        return value < 1 ? 1 : value;
    }

    int m_next = 1;
};

std::vector<Param> paramsFor(const std::vector<Param>& existing, const std::vector<Param>& wanted, ParamIds& ids)
{
    std::vector<Param> made;
    made.reserve(wanted.size());
    for (const Param& param : wanted) {
        Param copy = param;
        copy.id.clear();
        for (const Param& old : existing) {
            if (old.name == param.name) {
                copy.id = old.id;
                break;
            }
        }
        if (copy.id.empty()) {
            copy.id = ids.take();
        }
        made.push_back(std::move(copy));
    }
    return made;
}

std::set<std::string, std::less<>> pinIds(const std::vector<Param>& params)
{
    std::set<std::string, std::less<>> ids;
    for (const Param& param : params) {
        ids.insert(param.id);
    }
    return ids;
}

void pruneNode(Graph& graph, std::string_view nodeId, const std::set<std::string, std::less<>>& inputs,
               const std::set<std::string, std::less<>>& outputs)
{
    const std::string id(nodeId);
    std::erase_if(graph.wires, [&id, &inputs, &outputs](const Wire& wire) {
        if (wire.from.node == id) {
            return !outputs.contains(wire.from.pin);
        }
        if (wire.to.node == id) {
            return !inputs.contains(wire.to.pin);
        }
        return false;
    });
    for (Node& node : graph.nodes) {
        if (node.id != id || !node.values.is_object()) {
            continue;
        }
        for (auto entry = node.values.begin(); entry != node.values.end();) {
            if (inputs.contains(entry.key())) {
                ++entry;
            } else {
                entry = node.values.erase(entry);
            }
        }
    }
}

}

Asset syncInterfaces(const Asset& asset, const Context& context, std::vector<Diagnostic>* problems)
{
    Asset next = asset;
    for (Graph& graph : next.graphs) {
        if (graph.interfaceName.empty() || graph.kind != GraphKind::Function) {
            continue;
        }
        const InterfaceInfo* info = findInterface(context, graph.interfaceName);
        if (info == nullptr) {
            continue;
        }
        const InterfaceFunction* function = findInterfaceFunction(*info, graph.name);
        if (function == nullptr) {
            graph.interfaceName.clear();
            graph.isPublic = false;
            if (problems != nullptr) {
                Diagnostic made = ruleProblem(Severity::Warning, "bp.interfaceFunctionGone", graph.id, {}, {},
                                              {info->name, graph.name});
                made.text = ruleText(context.labels, "bp.interfaceFunctionGone", made.args);
                problems->push_back(std::move(made));
            }
            continue;
        }
        ParamIds ids(next);
        graph.inputs = paramsFor(graph.inputs, function->inputs, ids);
        graph.outputs = paramsFor(graph.outputs, function->outputs, ids);
        graph.category = function->category;
        graph.description = function->description;
        graph.pure = false;
        graph.isPublic = false;
        std::set<std::string, std::less<>> entryOutputs = pinIds(graph.inputs);
        entryOutputs.insert("then");
        std::set<std::string, std::less<>> returnInputs = pinIds(graph.outputs);
        returnInputs.insert("exec");
        std::vector<std::string> entries;
        std::vector<std::string> returns;
        for (const Node& node : graph.nodes) {
            if (node.type == "function.entry") {
                entries.push_back(node.id);
            } else if (node.type == "function.return") {
                returns.push_back(node.id);
            }
        }
        for (const std::string& id : entries) {
            pruneNode(graph, id, {}, entryOutputs);
        }
        for (const std::string& id : returns) {
            pruneNode(graph, id, returnInputs, {});
        }
    }
    return next;
}

Outcome Blueprint::addInterface(std::string_view name) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refused(context, "reason:readOnly");
    }
    const Asset& base = *m_asset;
    if (base.kind != AssetKind::Control && base.kind != AssetKind::Component) {
        return refuse(interfaceKindReason(context));
    }
    const std::string wanted(name);
    if (!validName(wanted)) {
        return refuse(filled(labelText(context, "reason:typeName"), wanted));
    }
    if (implemented(base, wanted)) {
        return refuse(filled(labelText(context, "reason:interfaceTwice"), wanted));
    }
    const InterfaceInfo* info = findInterface(context, wanted);
    if (info == nullptr) {
        return refuse(filled(labelText(context, "reason:missingInterface"), wanted));
    }
    Asset next = base;
    next.interfaces.push_back(wanted);
    ParamIds ids(next);
    std::string first;
    for (const InterfaceFunction& function : info->functions) {
        Graph graph;
        graph.id = freshId(next, 'f');
        graph.kind = GraphKind::Function;
        graph.name = function.name;
        graph.interfaceName = wanted;
        graph.category = function.category;
        graph.description = function.description;
        graph.inputs = paramsFor({}, function.inputs, ids);
        graph.outputs = paramsFor({}, function.outputs, ids);
        graph.extra = nlohmann::json::object();
        Node entry;
        entry.id = freshId(next, 'n');
        entry.type = "function.entry";
        entry.x = 40;
        entry.y = 60;
        entry.extra = nlohmann::json::object();
        graph.nodes.push_back(std::move(entry));
        if (first.empty()) {
            first = graph.id;
        }
        next.graphs.push_back(std::move(graph));
    }
    return changed(std::move(next), first, first);
}

Outcome Blueprint::removeInterface(std::string_view name) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refused(context, "reason:readOnly");
    }
    Asset next = *m_asset;
    const std::string wanted(name);
    const auto found = std::find(next.interfaces.begin(), next.interfaces.end(), wanted);
    if (found == next.interfaces.end()) {
        return refused(context, "reason:notFound");
    }
    next.interfaces.erase(found);
    std::erase_if(next.graphs, [&wanted](const Graph& graph) {
        return graph.kind == GraphKind::Function && graph.interfaceName == wanted;
    });
    return changed(std::move(next));
}

InterfaceTargets interfaceTargetsOf(const Asset& asset, const Context& context, std::string_view interfaceName)
{
    InterfaceTargets made;
    if (implemented(asset, interfaceName) && !context.ownControl.empty()) {
        made.implementers.push_back(context.ownControl);
    }
    if (const InterfaceInfo* info = findInterface(context, interfaceName); info != nullptr) {
        for (const std::string& control : info->implementers) {
            if (std::find(made.implementers.begin(), made.implementers.end(), control) == made.implementers.end()) {
                made.implementers.push_back(control);
            }
        }
    }
    if (!context.ownControl.empty()) {
        made.fallback = context.ownControl;
    } else if (!made.implementers.empty()) {
        made.fallback = made.implementers.front();
    }
    return made;
}

}
