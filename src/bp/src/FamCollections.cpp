#include "Families.h"

#include "gs/bp/Types.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr int kArrayLeast = 1;
constexpr int kArrayMost = 16;
constexpr int kMapMost = 8;
constexpr int kSetMost = 8;

bool mine(std::string_view type)
{
    if (type == "set.api" || type == "set.control") {
        return false;
    }
    return type.starts_with("array.") || type.starts_with("map.") || type.starts_with("set.")
        || type.starts_with("list.");
}

std::string label(const Context& context, std::string_view key, std::string_view english)
{
    return nodeText(context, key, english);
}

int countOf(const Node& node, int least, int most)
{
    const int count = intData(node, "count", least);
    return count >= least && count <= most ? count : least;
}

bool countOutOfRange(const Node& node, int least, int most)
{
    if (!node.data.is_object() || !node.data.contains("count")) {
        return false;
    }
    const nlohmann::json& given = node.data.at("count");
    const int count = given.is_number() ? static_cast<int>(given.get<double>()) : least;
    return !given.is_number() || count < least || count > most;
}

std::string countRangeText(const Context& context, int least, int most)
{
    return fillTemplate(nodeText(context, "diag:countRange", "The count must be from %1 to %2"),
                        std::to_string(least), std::to_string(most));
}

bool ourNode(const Node& node)
{
    return mine(node.type);
}

std::string peerType(const Asset& asset, const Graph& graph, const Node& node, std::string_view pin,
                     const Context& context)
{
    const Wire* wire = wireTo(graph, node.id, pin);
    if (wire == nullptr) {
        return {};
    }
    const Node* source = findNode(graph, wire->from.node);
    if (source == nullptr || ourNode(*source)) {
        return {};
    }
    const NodeSpec spec = specOf(asset, graph, *source, context);
    const PinSpec* out = outputPin(spec, wire->from.pin);
    return out == nullptr ? std::string() : out->type;
}

std::string elementType(const Asset& asset, const Graph& graph, const Node& node, std::string_view pin,
                        Container wanted, const Context& context)
{
    const std::optional<Type> parsed = parseType(peerType(asset, graph, node, pin, context));
    if (!parsed || parsed->container != wanted) {
        return "any";
    }
    return formatType(elementOf(*parsed));
}

std::string firstWiredType(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                           int count, std::string_view prefix)
{
    for (int index = 0; index < count; ++index) {
        const std::string id = std::string(prefix) + std::to_string(index);
        const std::string type = peerType(asset, graph, node, id, context);
        if (type.empty() || type == "any") {
            continue;
        }
        if (const std::optional<Type> parsed = parseType(type); parsed) {
            return formatType(*parsed);
        }
    }
    return "any";
}

void addInput(NodeSpec& spec, const Asset& asset, const Context& context, std::string id, std::string text,
              std::string type, bool optional = true, std::string group = {})
{
    PinSpec pin = dataPinOf(std::move(id), std::move(text), std::move(type), optional, asset, context);
    pin.group = std::move(group);
    spec.inputs.push_back(std::move(pin));
}

void addOutput(NodeSpec& spec, const Asset& asset, const Context& context, std::string id, std::string text,
               std::string type)
{
    spec.outputs.push_back(dataPinOf(std::move(id), std::move(text), std::move(type), false, asset, context));
}

void addExecIn(NodeSpec& spec)
{
    spec.inputs.push_back(execPinOf("exec", std::string()));
}

void addExecOut(NodeSpec& spec, std::string id = "then")
{
    spec.outputs.push_back(execPinOf(std::move(id), std::string()));
}

bool arraySpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec);
bool mapSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec);
bool setSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec);

void elementsOf(NodeSpec& spec, const Asset& asset, const Context& context, int count)
{
    for (int index = 0; index < count; ++index) {
        const std::string id = std::to_string(index);
        addInput(spec, asset, context, id, id, "any", true, "item");
    }
}

bool arraySpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (!type.starts_with("array.")) {
        return false;
    }
    const std::string element = elementType(asset, graph, node, "list", Container::List, context);
    const std::string list = "list<" + element + ">";
    spec.icon = "layers";
    if (type == "array.make") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:makeArray", "Make Array");
        if (countOutOfRange(node, kArrayLeast, kArrayMost)) {
            spec.problem = countRangeText(context, kArrayLeast, kArrayMost);
        }
        const int count = countOf(node, kArrayLeast, kArrayMost);
        elementsOf(spec, asset, context, count);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"),
                  "list<" + firstWiredType(asset, graph, node, context, count, "") + ">");
        return true;
    }
    if (type == "array.get") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arrayGet", "Get Copy");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        addOutput(spec, asset, context, "value", label(context, "pin:value", "Value"), element);
        addOutput(spec, asset, context, "valid", label(context, "pin:valid", "Valid"), "bool");
        return true;
    }
    if (type == "array.set") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:arraySet", "Set List Item");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addExecOut(spec);
        return true;
    }
    if (type == "array.length") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arrayLength", "Length");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "length", label(context, "pin:length", "Length"), "int");
        return true;
    }
    if (type == "array.lastIndex") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arrayLastIndex", "Last Index");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        return true;
    }
    if (type == "array.isValidIndex") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arrayIsValidIndex", "Is Valid Index");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        addOutput(spec, asset, context, "valid", label(context, "pin:valid", "Valid"), "bool");
        return true;
    }
    if (type == "array.contains") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arrayContains", "Contains");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), "bool");
        return true;
    }
    if (type == "array.find") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arrayFind", "Find Index");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addOutput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        return true;
    }
    if (type == "array.add" || type == "array.addUnique") {
        spec.tone = Tone::Action;
        spec.title = label(context, type == "array.add" ? "node:arrayAdd" : "node:arrayAddUnique",
                           type == "array.add" ? "Add" : "Add Unique");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addExecOut(spec);
        return true;
    }
    if (type == "array.insert") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:arrayInsert", "Insert");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addExecOut(spec);
        return true;
    }
    if (type == "array.removeAt") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:arrayRemoveAt", "Remove Index");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        addExecOut(spec);
        return true;
    }
    if (type == "array.removeItem") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:arrayRemoveItem", "Remove Item");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addExecOut(spec);
        addOutput(spec, asset, context, "removed", label(context, "pin:removed", "Removed"), "bool");
        return true;
    }
    if (type == "array.clear") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:arrayClear", "Clear");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addExecOut(spec);
        return true;
    }
    if (type == "array.append") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:arrayAppend", "Append List");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "source", label(context, "pin:source", "Source"), list);
        addExecOut(spec);
        return true;
    }
    if (type == "array.reverse" || type == "array.shuffle") {
        spec.tone = Tone::Action;
        spec.title = label(context, type == "array.reverse" ? "node:arrayReverse" : "node:arrayShuffle",
                           type == "array.reverse" ? "Reverse" : "Shuffle");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addExecOut(spec);
        return true;
    }
    if (type == "array.max" || type == "array.min") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, type == "array.max" ? "node:arrayMax" : "node:arrayMin",
                           type == "array.max" ? "Max of Array" : "Min of Array");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "value", label(context, "pin:value", "Value"), element);
        addOutput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        return true;
    }
    if (type == "array.slice") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:arraySlice", "Slice");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "start", label(context, "pin:start", "Start"), "int");
        addInput(spec, asset, context, "count", label(context, "pin:count", "Count"), "int");
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), list);
        return true;
    }
    return false;
}

bool mapSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (!type.starts_with("map.")) {
        return false;
    }
    const std::string element = elementType(asset, graph, node, "map", Container::Dict, context);
    const std::string map = "dict<text," + element + ">";
    spec.icon = "layers";
    if (type == "map.make") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:makeMap", "Make Map");
        if (countOutOfRange(node, 0, kMapMost)) {
            spec.problem = countRangeText(context, 0, kMapMost);
        }
        const int count = countOf(node, 0, kMapMost);
        for (int index = 0; index < count; ++index) {
            const std::string at = std::to_string(index);
            addInput(spec, asset, context, "k" + at, label(context, "pin:key", "Key"), "text");
            addInput(spec, asset, context, "v" + at, label(context, "pin:value", "Value"), "any", true, "value");
        }
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"),
                  "dict<text," + firstWiredType(asset, graph, node, context, count, "v") + ">");
        return true;
    }
    if (type == "map.add") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:mapAdd", "Add");
        addExecIn(spec);
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addInput(spec, asset, context, "key", label(context, "pin:key", "Key"), "text");
        addInput(spec, asset, context, "value", label(context, "pin:value", "Value"), element);
        addExecOut(spec);
        return true;
    }
    if (type == "map.remove") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:mapRemove", "Remove");
        addExecIn(spec);
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addInput(spec, asset, context, "key", label(context, "pin:key", "Key"), "text");
        addExecOut(spec);
        addOutput(spec, asset, context, "removed", label(context, "pin:removed", "Removed"), "bool");
        return true;
    }
    if (type == "map.find") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:mapFind", "Find");
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addInput(spec, asset, context, "key", label(context, "pin:key", "Key"), "text");
        addOutput(spec, asset, context, "value", label(context, "pin:value", "Value"), element);
        addOutput(spec, asset, context, "found", label(context, "pin:found", "Found"), "bool");
        return true;
    }
    if (type == "map.contains") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:mapContains", "Contains");
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addInput(spec, asset, context, "key", label(context, "pin:key", "Key"), "text");
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), "bool");
        return true;
    }
    if (type == "map.keys") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:mapKeys", "Get All Keys");
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addOutput(spec, asset, context, "keys", label(context, "pin:keys", "Keys"), "list<text>");
        return true;
    }
    if (type == "map.values") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:mapValues", "Get All Values");
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addOutput(spec, asset, context, "values", label(context, "pin:values", "Values"), "list<" + element + ">");
        return true;
    }
    if (type == "map.length") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:mapLength", "Size");
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addOutput(spec, asset, context, "length", label(context, "pin:length", "Length"), "int");
        return true;
    }
    if (type == "map.clear") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:mapClear", "Clear");
        addExecIn(spec);
        addInput(spec, asset, context, "map", label(context, "pin:map", "Map"), map, false);
        addExecOut(spec);
        return true;
    }
    return false;
}

bool setSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (!type.starts_with("set.")) {
        return false;
    }
    const std::string element = elementType(asset, graph, node, "set", Container::Set, context);
    const std::string set = "set<" + element + ">";
    spec.icon = "circle-check";
    if (type == "set.make") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:makeSet", "Make Set");
        if (countOutOfRange(node, 0, kSetMost)) {
            spec.problem = countRangeText(context, 0, kSetMost);
        }
        const int count = countOf(node, 0, kSetMost);
        elementsOf(spec, asset, context, count);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"),
                  "set<" + firstWiredType(asset, graph, node, context, count, "") + ">");
        return true;
    }
    if (type == "set.add") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:setAdd", "Add");
        addExecIn(spec);
        addInput(spec, asset, context, "set", label(context, "pin:set", "Set"), set, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addExecOut(spec);
        return true;
    }
    if (type == "set.remove") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:setRemove", "Remove");
        addExecIn(spec);
        addInput(spec, asset, context, "set", label(context, "pin:set", "Set"), set, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addExecOut(spec);
        addOutput(spec, asset, context, "removed", label(context, "pin:removed", "Removed"), "bool");
        return true;
    }
    if (type == "set.contains") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:setContains", "Contains");
        addInput(spec, asset, context, "set", label(context, "pin:set", "Set"), set, false);
        addInput(spec, asset, context, "item", label(context, "pin:item", "Item"), element);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), "bool");
        return true;
    }
    if (type == "set.union" || type == "set.intersection" || type == "set.difference") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        const std::string key = type == "set.union"      ? "node:setUnion"
                                : type == "set.intersection" ? "node:setIntersection"
                                                             : "node:setDifference";
        const std::string text = type == "set.union"      ? "Union"
                                 : type == "set.intersection" ? "Intersection"
                                                              : "Difference";
        spec.title = label(context, key, text);
        addInput(spec, asset, context, "set", label(context, "pin:set", "Set"), set, false);
        addInput(spec, asset, context, "source", label(context, "pin:source", "Source"), set);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), set);
        return true;
    }
    if (type == "set.toArray") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:setToArray", "To List");
        addInput(spec, asset, context, "set", label(context, "pin:set", "Set"), set, false);
        addOutput(spec, asset, context, "items", label(context, "pin:items", "Items"), "list<" + element + ">");
        return true;
    }
    if (type == "set.length") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:setLength", "Length");
        addInput(spec, asset, context, "set", label(context, "pin:set", "Set"), set, false);
        addOutput(spec, asset, context, "length", label(context, "pin:length", "Length"), "int");
        return true;
    }
    return false;
}

bool listSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string& type = node.type;
    if (!type.starts_with("list.")) {
        return false;
    }
    const std::string element = elementType(asset, graph, node, "list", Container::List, context);
    const std::string list = "list<" + element + ">";
    spec.icon = "layers";
    if (type == "list.random") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:listRandom", "Random Item");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "value", label(context, "pin:value", "Value"), element);
        addOutput(spec, asset, context, "index", label(context, "pin:index", "Index"), "int");
        return true;
    }
    if (type == "list.first" || type == "list.last") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, type == "list.first" ? "node:listFirst" : "node:listLast",
                           type == "list.first" ? "First" : "Last");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "value", label(context, "pin:value", "Value"), element);
        return true;
    }
    if (type == "list.isEmpty") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, "node:listIsEmpty", "Is Empty");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), "bool");
        return true;
    }
    if (type == "list.sum" || type == "list.average") {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.title = label(context, type == "list.sum" ? "node:listSum" : "node:listAverage",
                           type == "list.sum" ? "Sum" : "Average");
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addOutput(spec, asset, context, "result", label(context, "pin:result", "Result"), "float");
        return true;
    }
    if (type == "list.swap") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:listSwap", "Swap");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "a", label(context, "pin:a", "A"), "int");
        addInput(spec, asset, context, "b", label(context, "pin:b", "B"), "int");
        addExecOut(spec);
        return true;
    }
    if (type == "list.resize") {
        spec.tone = Tone::Action;
        spec.title = label(context, "node:listResize", "Resize");
        addExecIn(spec);
        addInput(spec, asset, context, "list", label(context, "pin:list", "List"), list, false);
        addInput(spec, asset, context, "size", label(context, "pin:size", "Size"), "int", false);
        addExecOut(spec);
        return true;
    }
    return false;
}

bool collectionSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                    NodeSpec& spec)
{
    if (!mine(node.type)) {
        return false;
    }
    return arraySpec(asset, graph, node, context, spec) || mapSpec(asset, graph, node, context, spec)
        || setSpec(asset, graph, node, context, spec) || listSpec(asset, graph, node, context, spec);
}

Node madeNode(std::string type, nlohmann::json data)
{
    Node node;
    node.type = std::move(type);
    node.data = std::move(data);
    node.values = nlohmann::json::object();
    return node;
}

void entry(std::vector<FamilyEntry>& entries, std::string id, std::string group, nlohmann::json data,
           std::string english, std::string keywords)
{
    entries.push_back(FamilyEntry{id, std::move(group), madeNode(id, std::move(data)), std::move(english),
                                  std::move(keywords)});
}

void collectionsCatalog(const Asset&, const Graph&, const Context&, std::vector<FamilyEntry>& entries)
{
    const nlohmann::json arrayData = {{"count", 2}};
    const nlohmann::json mapData = {{"count", 1}};
    const nlohmann::json setData = {{"count", 1}};
    entry(entries, "array.make", "list", arrayData, "Make Array", "make array list literal 数组 列表 新建");
    entry(entries, "array.get", "list", nlohmann::json::object(), "Get (a copy)", "get index item at 取 读取");
    entry(entries, "array.find", "list", nlohmann::json::object(), "Find Index", "find index of item 查找 位置");
    entry(entries, "array.contains", "list", nlohmann::json::object(), "Contains", "contains has item 包含");
    entry(entries, "array.length", "list", nlohmann::json::object(), "Length", "length size count 长度");
    entry(entries, "array.lastIndex", "list", nlohmann::json::object(), "Last Index", "last index end 最后");
    entry(entries, "array.isValidIndex", "list", nlohmann::json::object(), "Is Valid Index",
          "is valid index range 有效 下标");
    entry(entries, "array.slice", "list", nlohmann::json::object(), "Slice", "slice subset part range 截取");
    entry(entries, "array.max", "list", nlohmann::json::object(), "Max of Array", "max largest biggest 最大");
    entry(entries, "array.min", "list", nlohmann::json::object(), "Min of Array", "min smallest least 最小");
    entry(entries, "array.add", "list", nlohmann::json::object(), "Add", "add append push 添加 加");
    entry(entries, "array.addUnique", "list", nlohmann::json::object(), "Add Unique", "add unique once 唯一");
    entry(entries, "array.insert", "list", nlohmann::json::object(), "Insert", "insert at index 插入");
    entry(entries, "array.set", "list", nlohmann::json::object(), "Set Array Element", "set element replace 设置");
    entry(entries, "array.removeAt", "list", nlohmann::json::object(), "Remove Index", "remove index delete 删除");
    entry(entries, "array.removeItem", "list", nlohmann::json::object(), "Remove Item", "remove item delete 删除");
    entry(entries, "array.clear", "list", nlohmann::json::object(), "Clear", "clear empty 清空");
    entry(entries, "array.append", "list", nlohmann::json::object(), "Append Array", "append join merge 合并");
    entry(entries, "array.reverse", "list", nlohmann::json::object(), "Reverse", "reverse flip 反转");
    entry(entries, "array.shuffle", "list", nlohmann::json::object(), "Shuffle", "shuffle random mix 打乱");
    entry(entries, "map.make", "dict", mapData, "Make Map", "make map dictionary 字典 新建");
    entry(entries, "map.find", "dict", nlohmann::json::object(), "Find", "find get value key 查找");
    entry(entries, "map.contains", "dict", nlohmann::json::object(), "Contains", "contains has key 包含");
    entry(entries, "map.keys", "dict", nlohmann::json::object(), "Keys", "keys names 键");
    entry(entries, "map.values", "dict", nlohmann::json::object(), "Values", "values 值");
    entry(entries, "map.length", "dict", nlohmann::json::object(), "Length", "length size count 长度");
    entry(entries, "map.add", "dict", nlohmann::json::object(), "Add", "add set put 添加");
    entry(entries, "map.remove", "dict", nlohmann::json::object(), "Remove", "remove delete 删除");
    entry(entries, "map.clear", "dict", nlohmann::json::object(), "Clear", "clear empty 清空");
    entry(entries, "set.make", "set", setData, "Make Set", "make set 集合 新建");
    entry(entries, "set.contains", "set", nlohmann::json::object(), "Contains", "contains has 包含");
    entry(entries, "set.union", "set", nlohmann::json::object(), "Union", "union combine 并集");
    entry(entries, "set.intersection", "set", nlohmann::json::object(), "Intersection", "intersection common 交集");
    entry(entries, "set.difference", "set", nlohmann::json::object(), "Difference", "difference without 差集");
    entry(entries, "set.toArray", "set", nlohmann::json::object(), "To Array", "to array list 转列表");
    entry(entries, "set.length", "set", nlohmann::json::object(), "Length", "length size count 长度");
    entry(entries, "set.add", "set", nlohmann::json::object(), "Add", "add 添加");
    entry(entries, "set.remove", "set", nlohmann::json::object(), "Remove", "remove delete 删除");
    entry(entries, "list.random", "list", nlohmann::json::object(), "Random Item",
          "random pick item index 随机 一项");
    entry(entries, "list.first", "list", nlohmann::json::object(), "First", "first head start 第一项");
    entry(entries, "list.last", "list", nlohmann::json::object(), "Last", "last tail end 最后一项");
    entry(entries, "list.isEmpty", "list", nlohmann::json::object(), "Is Empty", "empty blank nothing 空");
    entry(entries, "list.sum", "list", nlohmann::json::object(), "Sum", "sum total add numbers 求和");
    entry(entries, "list.average", "list", nlohmann::json::object(), "Average", "average mean numbers 平均值");
    entry(entries, "list.swap", "list", nlohmann::json::object(), "Swap", "swap exchange two 交换");
    entry(entries, "list.resize", "list", nlohmann::json::object(), "Resize", "resize grow shrink length 调整大小");
}

bool countRange(std::string_view type, int& least, int& most)
{
    if (type == "array.make") {
        least = kArrayLeast;
        most = kArrayMost;
        return true;
    }
    if (type == "map.make") {
        least = 0;
        most = kMapMost;
        return true;
    }
    if (type == "set.make") {
        least = 0;
        most = kSetMost;
        return true;
    }
    return false;
}

void collectionsFields(const Asset&, const Graph&, const Node& node, const Context& context,
                       nlohmann::ordered_json& fields, FamilyNames& named)
{
    int least = 0;
    int most = 0;
    if (!countRange(node.type, least, most)) {
        return;
    }
    nlohmann::ordered_json count =
        detailField("count", label(context, "param:count", "Count"), "number", countOf(node, least, most));
    count["min"] = least;
    count["max"] = most;
    count["step"] = 1;
    fields.push_back(std::move(count));
    named.insert("count");
}

FamilyEdit collectionsEdit(Asset& asset, Graph& graph, Node& node, const std::string& field,
                           const nlohmann::json& value, const Context& context)
{
    int least = 0;
    int most = 0;
    if (field != "count" || !countRange(node.type, least, most)) {
        return FamilyEdit{};
    }
    if (!value.is_number()) {
        return FamilyEdit{true, label(context, "reason:collectionNumber", "That value must be a number")};
    }
    const double asked = value.get<double>();
    if (asked < static_cast<double>(least) || asked > static_cast<double>(most)) {
        return FamilyEdit{true, fillTemplate(label(context, "reason:collectionCount",
                                                   "The count must be from %1 to %2"),
                                             std::to_string(least), std::to_string(most))};
    }
    node.data["count"] = static_cast<int>(asked);
    const NodeSpec pruned = specOf(asset, graph, node, context);
    std::set<std::string, std::less<>> inputs;
    std::set<std::string, std::less<>> outputs;
    for (const PinSpec& pin : pruned.inputs) {
        inputs.insert(pin.id);
    }
    for (const PinSpec& pin : pruned.outputs) {
        outputs.insert(pin.id);
    }
    const std::string id = node.id;
    std::erase_if(graph.wires, [&id, &inputs, &outputs](const Wire& wire) {
        if (wire.from.node == id) {
            return !outputs.contains(wire.from.pin);
        }
        if (wire.to.node == id) {
            return !inputs.contains(wire.to.pin);
        }
        return false;
    });
    if (node.values.is_object()) {
        for (auto at = node.values.begin(); at != node.values.end();) {
            if (inputs.contains(at.key())) {
                ++at;
            } else {
                at = node.values.erase(at);
            }
        }
    }
    return FamilyEdit{true, std::string()};
}

void collectionsCheck(const Asset&, const Graph& graph, const Node& node, const Context& context,
                      std::vector<Diagnostic>& out)
{
    if (!mine(node.type)) {
        return;
    }
    int least = 0;
    int most = 0;
    if (countRange(node.type, least, most) && countOutOfRange(node, least, most)) {
        Diagnostic range;
        range.severity = Severity::Error;
        range.code = "bp.countRange";
        range.graph = graph.id;
        range.node = node.id;
        range.text = countRangeText(context, least, most);
        out.push_back(std::move(range));
        return;
    }
    std::string pin;
    if (node.type == "array.get" || node.type == "array.set" || node.type == "array.insert"
        || node.type == "array.removeAt" || node.type == "array.isValidIndex") {
        pin = "index";
    } else if (node.type == "array.slice") {
        pin = "start";
    } else {
        return;
    }
    if (!node.values.is_object()) {
        return;
    }
    const auto at = node.values.find(pin);
    if (at == node.values.end() || !at->is_number() || at->get<double>() >= 0) {
        return;
    }
    Diagnostic made;
    made.severity = Severity::Error;
    made.code = "bp.collectionIndex";
    made.graph = graph.id;
    made.node = node.id;
    made.pin = pin;
    made.text = label(context, "diag:collectionIndex", "The index must be 0 or more");
    out.push_back(std::move(made));
}

bool collectionsHides(std::string_view member)
{
    static constexpr std::string_view kReplaced[] = {
        "list.add",   "list.at",     "list.clear",  "list.has",   "list.indexOf", "list.insert",
        "list.remove", "list.removeAt", "list.setAt", "list.shuffle", "list.size",
        "dict.make",  "dict.set",    "dict.get",    "dict.has",   "dict.remove",  "dict.keys",
        "dict.values", "dict.size",  "dict.clear",
        "set.make",   "set.add",     "set.has",     "set.remove", "set.values",   "set.size",
    };
    return std::find(std::begin(kReplaced), std::end(kReplaced), member) != std::end(kReplaced);
}

bool collectionsPure(Build& b, const Graph& graph, const Node& node)
{
    const std::string& type = node.type;
    if (!mine(type)) {
        return false;
    }
    const Asset& asset = b.asset;
    const Context& context = b.context;
    if (type == "array.make") {
        std::string text = "return { result: [";
        const int count = countOf(node, kArrayLeast, kArrayMost);
        for (int index = 0; index < count; ++index) {
            if (index > 0) {
                text += ", ";
            }
            text += inExpr(b, graph, node, std::to_string(index));
        }
        put(b, text + "] };");
        return true;
    }
    if (type == "array.get") {
        const std::string element = elementType(asset, graph, node, "list", Container::List, context);
        put(b, "const __c = __bp.collections.listAt(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "index") + ");");
        put(b, "return { value: __c.valid ? __c.value : " + defaultOf(b, element) + ", valid: __c.valid };");
        return true;
    }
    if (type == "array.length") {
        put(b, "return { length: __bp.collections.listLength(" + inExpr(b, graph, node, "list") + ") };");
        return true;
    }
    if (type == "array.lastIndex") {
        put(b, "return { index: __bp.collections.listLastIndex(" + inExpr(b, graph, node, "list") + ") };");
        return true;
    }
    if (type == "array.isValidIndex") {
        put(b, "return { valid: __bp.collections.listIsValidIndex(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "index") + ") };");
        return true;
    }
    if (type == "array.contains") {
        put(b, "return { result: __bp.collections.listContains(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "item") + ") };");
        return true;
    }
    if (type == "array.find") {
        put(b, "return { index: __bp.collections.listIndexOf(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "item") + ") };");
        return true;
    }
    if (type == "array.max" || type == "array.min") {
        put(b, "const __c = __bp.collections.listMost(" + inExpr(b, graph, node, "list") + ", "
                + (type == "array.max" ? "true" : "false") + ");");
        put(b, "return { value: __c.value, index: __c.index };");
        return true;
    }
    if (type == "array.slice") {
        put(b, "return { result: __bp.collections.listSlice(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "start") + ", " + inExpr(b, graph, node, "count") + ") };");
        return true;
    }
    if (type == "map.make") {
        std::string text = "return { result: new Map([";
        const int count = countOf(node, 0, kMapMost);
        for (int index = 0; index < count; ++index) {
            if (index > 0) {
                text += ", ";
            }
            const std::string at = std::to_string(index);
            text += "[" + inExpr(b, graph, node, "k" + at) + ", " + inExpr(b, graph, node, "v" + at) + "]";
        }
        put(b, text + "]) };");
        return true;
    }
    if (type == "map.find") {
        const std::string element = elementType(asset, graph, node, "map", Container::Dict, context);
        put(b, "const __c = __bp.collections.mapFind(" + inExpr(b, graph, node, "map") + ", "
                + inExpr(b, graph, node, "key") + ");");
        put(b, "return { value: __c.found ? __c.value : " + defaultOf(b, element) + ", found: __c.found };");
        return true;
    }
    if (type == "map.contains") {
        put(b, "return { result: __bp.collections.mapContains(" + inExpr(b, graph, node, "map") + ", "
                + inExpr(b, graph, node, "key") + ") };");
        return true;
    }
    if (type == "map.keys") {
        put(b, "return { keys: __bp.collections.mapKeys(" + inExpr(b, graph, node, "map") + ") };");
        return true;
    }
    if (type == "map.values") {
        put(b, "return { values: __bp.collections.mapValues(" + inExpr(b, graph, node, "map") + ") };");
        return true;
    }
    if (type == "map.length") {
        put(b, "return { length: __bp.collections.mapLength(" + inExpr(b, graph, node, "map") + ") };");
        return true;
    }
    if (type == "set.make") {
        std::string text = "return { result: new Set([";
        const int count = countOf(node, 0, kSetMost);
        for (int index = 0; index < count; ++index) {
            if (index > 0) {
                text += ", ";
            }
            text += inExpr(b, graph, node, std::to_string(index));
        }
        put(b, text + "]) };");
        return true;
    }
    if (type == "set.contains") {
        put(b, "return { result: __bp.collections.setContains(" + inExpr(b, graph, node, "set") + ", "
                + inExpr(b, graph, node, "item") + ") };");
        return true;
    }
    if (type == "set.union" || type == "set.intersection" || type == "set.difference") {
        const std::string call = type == "set.union"      ? "setUnion"
                                 : type == "set.intersection" ? "setIntersection"
                                                              : "setDifference";
        put(b, "return { result: __bp.collections." + call + "(" + inExpr(b, graph, node, "set") + ", "
                + inExpr(b, graph, node, "source") + ") };");
        return true;
    }
    if (type == "set.toArray") {
        put(b, "return { items: __bp.collections.setToArray(" + inExpr(b, graph, node, "set") + ") };");
        return true;
    }
    if (type == "set.length") {
        put(b, "return { length: __bp.collections.setLength(" + inExpr(b, graph, node, "set") + ") };");
        return true;
    }
    if (type == "list.random") {
        const std::string element = elementType(asset, graph, node, "list", Container::List, context);
        put(b, "const __c = __bp.collections.listRandom(" + inExpr(b, graph, node, "list") + ");");
        put(b, "return { value: __c.valid ? __c.value : " + defaultOf(b, element) + ", index: __c.index };");
        return true;
    }
    if (type == "list.first" || type == "list.last") {
        const std::string element = elementType(asset, graph, node, "list", Container::List, context);
        const std::string call = type == "list.first" ? "listFirst" : "listLast";
        put(b, "const __c = __bp.collections." + call + "(" + inExpr(b, graph, node, "list") + ");");
        put(b, "return { value: __c.valid ? __c.value : " + defaultOf(b, element) + " };");
        return true;
    }
    if (type == "list.isEmpty") {
        put(b, "return { result: __bp.collections.listIsEmpty(" + inExpr(b, graph, node, "list") + ") };");
        return true;
    }
    if (type == "list.sum" || type == "list.average") {
        const std::string call = type == "list.sum" ? "listSum" : "listAverage";
        put(b, "return { result: __bp.collections." + call + "(" + inExpr(b, graph, node, "list") + ") };");
        return true;
    }
    return false;
}

bool collectionsExec(Build& b, const Graph& graph, const Node& node, std::string_view)
{
    const std::string& type = node.type;
    if (!mine(type)) {
        return false;
    }
    const std::string id = jsString(node.id);
    if (type == "array.set") {
        put(b, "__bp.collections.listSet(" + inExpr(b, graph, node, "list") + ", " + inExpr(b, graph, node, "index")
                + ", " + inExpr(b, graph, node, "item") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.add" || type == "array.addUnique") {
        const std::string call = type == "array.add" ? "listAdd" : "listAddUnique";
        put(b, "__bp.collections." + call + "(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "item") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.insert") {
        put(b, "__bp.collections.listInsert(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "index") + ", " + inExpr(b, graph, node, "item") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.removeAt") {
        put(b, "__bp.collections.listRemoveAt(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "index") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.removeItem") {
        put(b, "__f.out[" + id + "] = { removed: __bp.collections.listRemoveItem(" + inExpr(b, graph, node, "list")
                + ", " + inExpr(b, graph, node, "item") + ") };");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.clear") {
        put(b, "__bp.collections.listClear(" + inExpr(b, graph, node, "list") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.append") {
        put(b, "__bp.collections.listAppend(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "source") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "array.reverse" || type == "array.shuffle") {
        const std::string call = type == "array.reverse" ? "listReverse" : "listShuffle";
        put(b, "__bp.collections." + call + "(" + inExpr(b, graph, node, "list") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "map.add") {
        put(b, "__bp.collections.mapSet(" + inExpr(b, graph, node, "map") + ", " + inExpr(b, graph, node, "key")
                + ", " + inExpr(b, graph, node, "value") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "map.remove") {
        put(b, "__f.out[" + id + "] = { removed: __bp.collections.mapRemove(" + inExpr(b, graph, node, "map") + ", "
                + inExpr(b, graph, node, "key") + ") };");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "map.clear") {
        put(b, "__bp.collections.mapClear(" + inExpr(b, graph, node, "map") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "set.add") {
        put(b, "__bp.collections.setAdd(" + inExpr(b, graph, node, "set") + ", " + inExpr(b, graph, node, "item")
                + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "set.remove") {
        put(b, "__f.out[" + id + "] = { removed: __bp.collections.setRemove(" + inExpr(b, graph, node, "set") + ", "
                + inExpr(b, graph, node, "item") + ") };");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "list.swap") {
        put(b, "__bp.collections.listSwap(" + inExpr(b, graph, node, "list") + ", " + inExpr(b, graph, node, "a")
                + ", " + inExpr(b, graph, node, "b") + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type == "list.resize") {
        const std::string element = elementType(b.asset, graph, node, "list", Container::List, b.context);
        put(b, "__bp.collections.listResize(" + inExpr(b, graph, node, "list") + ", "
                + inExpr(b, graph, node, "size") + ", " + defaultOf(b, element) + ");");
        emitNext(b, graph, node, "then");
        return true;
    }
    return false;
}

}

const Family& collectionsFamily()
{
    static const Family family{&collectionSpec,  &collectionsCatalog, &collectionsFields, &collectionsEdit,
                               &collectionsPure, &collectionsExec,    &collectionsHides,  &collectionsCheck};
    return family;
}

}
