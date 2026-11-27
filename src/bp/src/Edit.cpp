#include "gs/bp/Blueprint.h"

#include "CodeTypes.h"
#include "TimelineShared.h"

#include "gs/bp/Literals.h"
#include "gs/bp/RuleText.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

using Json = nlohmann::json;

constexpr double kNodeWidth = 176;
constexpr double kNodeHeight = 80;

std::string labelText(const Context& context, std::string_view key)
{
    const std::string said = context.labels != nullptr ? context.labels->text(key) : std::string();
    return said.empty() ? std::string(key) : said;
}

std::string filled(std::string pattern, std::string_view first, std::string_view second = {},
                   std::string_view third = {})
{
    for (const auto& [mark, replacement] : {std::pair{"%1", first}, std::pair{"%2", second}, std::pair{"%3", third}}) {
        if (const std::size_t at = pattern.find(mark); at != std::string::npos) {
            pattern.replace(at, 2, replacement);
        }
    }
    return pattern;
}

Outcome refuse(const std::string& reason)
{
    Outcome outcome;
    outcome.reason = reason;
    return outcome;
}

Outcome refused(const Context& context, std::string_view key)
{
    return refuse(labelText(context, key));
}

Outcome refusedRule(const Context& context, std::string_view code)
{
    return refuse(ruleText(context.labels, code, {}));
}

Outcome outcome(std::shared_ptr<const Asset> asset, std::string key = {}, std::string page = {},
                std::string notice = {})
{
    Outcome made;
    made.asset = std::move(asset);
    made.key = std::move(key);
    made.page = std::move(page);
    made.notice = std::move(notice);
    return made;
}

std::string dataText(const Node& node, std::string_view field)
{
    if (!node.data.is_object()) {
        return {};
    }
    const auto found = node.data.find(std::string(field));
    return found != node.data.end() && found->is_string() ? found->get<std::string>() : std::string();
}

double widthOf(const Sizes& sizes, const std::string& id)
{
    const auto found = sizes.find(id);
    return found != sizes.end() && found->second.width > 0 ? found->second.width : kNodeWidth;
}

double heightOf(const Sizes& sizes, const std::string& id)
{
    const auto found = sizes.find(id);
    return found != sizes.end() && found->second.height > 0 ? found->second.height : kNodeHeight;
}

double rounded(double value)
{
    return std::round(value);
}

bool graphNamed(const Asset& asset, std::string_view name)
{
    return std::ranges::any_of(asset.graphs, [name](const Graph& canvas) { return canvas.name == name; });
}

bool stateNamed(const Asset& asset, std::string_view machine, std::string_view name)
{
    return std::ranges::any_of(asset.graphs, [machine, name](const Graph& canvas) {
        return canvas.kind == GraphKind::State && canvas.machine == machine && canvas.name == name;
    });
}

bool customEventNamed(const Asset& asset, std::string_view name)
{
    for (const Graph& canvas : asset.graphs) {
        for (const Node& node : canvas.nodes) {
            if (node.type == "event.custom" && dataText(node, "name") == name) {
                return true;
            }
        }
    }
    return false;
}

std::string uniqueName(std::string base, const std::function<bool(const std::string&)>& taken)
{
    std::string name = base;
    for (int n = 2; taken(name); ++n) {
        name = base + std::to_string(n);
    }
    return name;
}

std::string nameBase(const Context& context, std::string_view key, std::string_view fallback)
{
    const std::string said = labelText(context, key);
    return said.empty() || !validName(said) ? std::string(fallback) : said;
}

const PinSpec* firstExecOutput(const NodeSpec& spec)
{
    for (const PinSpec& pin : spec.outputs) {
        if (pin.exec) {
            return &pin;
        }
    }
    return nullptr;
}

const PinSpec* firstExecInput(const NodeSpec& spec)
{
    for (const PinSpec& pin : spec.inputs) {
        if (pin.exec) {
            return &pin;
        }
    }
    return nullptr;
}

bool execPin(const Asset& asset, const Graph& canvas, const Node& node, std::string_view pin, bool input,
             const Context& context)
{
    const NodeSpec spec = specOf(asset, canvas, node, context);
    const PinSpec* found = input ? inputPin(spec, pin) : outputPin(spec, pin);
    return found != nullptr && found->exec;
}

void addWire(Graph& canvas, const PinRef& from, const PinRef& to, std::string label = {})
{
    Wire wire;
    wire.from = from;
    wire.to = to;
    wire.label = std::move(label);
    wire.extra = Json::object();
    canvas.wires.push_back(std::move(wire));
}

bool eraseWire(Graph& canvas, const Wire& target)
{
    const std::size_t before = canvas.wires.size();
    std::erase_if(canvas.wires, [&target](const Wire& wire) { return wire == target; });
    return canvas.wires.size() != before;
}

std::optional<Wire> wireFromPin(const Graph& canvas, const PinRef& from)
{
    for (const Wire& wire : canvas.wires) {
        if (wire.from == from) {
            return wire;
        }
    }
    return std::nullopt;
}

bool wireExists(const Graph& canvas, const PinRef& from, const PinRef& to)
{
    return std::ranges::any_of(canvas.wires,
                               [&from, &to](const Wire& wire) { return wire.from == from && wire.to == to; });
}

bool pinConnected(const Graph& canvas, const PinRef& pin, bool input)
{
    return std::ranges::any_of(canvas.wires, [&pin, input](const Wire& wire) {
        return input ? wire.to == pin : wire.from == pin;
    });
}

std::optional<Wire> findWireIn(const Graph& canvas, std::string_view key)
{
    for (const Wire& wire : canvas.wires) {
        if (wireKey(wire) == key) {
            return wire;
        }
    }
    return std::nullopt;
}

void unghostWired(Graph& canvas)
{
    for (Node& node : canvas.nodes) {
        if (!isGhost(node)) {
            continue;
        }
        const bool wired = std::ranges::any_of(canvas.wires, [&node](const Wire& wire) {
            return wire.from.node == node.id || wire.to.node == node.id;
        });
        if (wired) {
            clearGhost(node);
        }
    }
}

void pushOverlapping(const Asset& asset, Graph& canvas, const Sizes& sizes, const Context& context,
                     const Node& moved, const std::string& start)
{
    const double width = widthOf(sizes, moved.id);
    const double height = heightOf(sizes, moved.id);
    std::vector<std::string> queue{start};
    std::set<std::string, std::less<>> visited;
    while (!queue.empty()) {
        const std::string current = queue.front();
        queue.erase(queue.begin());
        if (!visited.insert(current).second) {
            continue;
        }
        Node* downstream = findNode(canvas, current);
        if (downstream == nullptr || downstream->id == moved.id) {
            continue;
        }
        const double targetWidth = widthOf(sizes, downstream->id);
        const double targetHeight = heightOf(sizes, downstream->id);
        if (moved.x < downstream->x + targetWidth && downstream->x < moved.x + width
            && moved.y < downstream->y + targetHeight && downstream->y < moved.y + height) {
            downstream->x = rounded(downstream->x + width + 60);
        }
        for (const Wire& candidate : canvas.wires) {
            if (candidate.from.node == current
                && execPin(asset, canvas, *downstream, candidate.from.pin, false, context)) {
                queue.push_back(candidate.to.node);
            }
        }
    }
}

bool applyConnection(Asset& asset, Graph& canvas, const Connection& connection, const Context& context,
                     std::string& notice, std::string& key, std::string& reason)
{
    if (connection.join == Join::Refused) {
        reason = connection.reason;
        return false;
    }
    if (connection.from.node.empty() || connection.to.node.empty()) {
        reason = labelText(context, "reason:notFound");
        return false;
    }
    const Node* fromNode = findNode(canvas, connection.from.node);
    const Node* toNode = findNode(canvas, connection.to.node);
    if (fromNode == nullptr || toNode == nullptr) {
        reason = labelText(context, "reason:notFound");
        return false;
    }
    const double fromX = fromNode->x;
    const double fromY = fromNode->y;
    const double toX = toNode->x;
    const double toY = toNode->y;
    const bool execTarget = execPin(asset, canvas, *toNode, connection.to.pin, true, context);

    switch (connection.join) {
    case Join::Refused:
        reason = connection.reason;
        return false;
    case Join::Plain: {
        if (connection.replaced) {
            eraseWire(canvas, *connection.replaced);
        }
        if (!execTarget) {
            std::erase_if(canvas.wires, [&connection](const Wire& wire) { return wire.to == connection.to; });
        }
        addWire(canvas, connection.from, connection.to);
        notice = connection.notice;
        if (notice.empty() && connection.replaced) {
            notice = labelText(context, "notice:replaced");
        }
        key = connection.to.node;
        return true;
    }
    case Join::Convert: {
        if (connection.replaced) {
            eraseWire(canvas, *connection.replaced);
        }
        if (!execTarget) {
            std::erase_if(canvas.wires, [&connection](const Wire& wire) { return wire.to == connection.to; });
        }
        Node convert;
        convert.id = freshId(asset, 'n');
        convert.type = "convert";
        convert.x = rounded((fromX + toX) / 2.0);
        convert.y = rounded((fromY + toY) / 2.0);
        convert.data = Json::object();
        convert.data["from"] = connection.fromType;
        convert.data["to"] = connection.toType;
        convert.extra = Json::object();
        canvas.nodes.push_back(std::move(convert));
        const std::string convertId = canvas.nodes.back().id;
        addWire(canvas, connection.from, PinRef{.node = convertId, .pin = "value"});
        addWire(canvas, PinRef{.node = convertId, .pin = "result"}, connection.to);
        notice = connection.notice;
        if (notice.empty()) {
            const std::string title = specOf(asset, canvas, canvas.nodes.back(), context).title;
            notice = filled(labelText(context, "notice:convert"),
                            typeTitle(asset, context, connection.fromType),
                            typeTitle(asset, context, connection.toType), title);
        }
        key = convertId;
        return true;
    }
    }
    reason = labelText(context, "reason:notFound");
    return false;
}

bool fitsType(const Asset& asset, const Context& context, const Type& type, const Json& value, int depth)
{
    if (depth > 8) {
        return false;
    }
    if (type.container == Container::List || type.container == Container::Set) {
        if (!value.is_array()) {
            return false;
        }
        const Type element = elementOf(type);
        for (const Json& item : value) {
            if (!fitsType(asset, context, element, item, depth + 1)) {
                return false;
            }
        }
        return true;
    }
    if (type.container == Container::Dict) {
        if (!value.is_object()) {
            return false;
        }
        const Type element = elementOf(type);
        for (const auto& item : value.items()) {
            if (!fitsType(asset, context, element, item.value(), depth + 1)) {
                return false;
            }
        }
        return true;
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
    case Base::Point:
        if (!value.is_object()) {
            return false;
        }
        if (value.contains("point")) {
            return value["point"].is_string();
        }
        return value.contains("x") && value["x"].is_number() && value.contains("y") && value["y"].is_number();
    case Base::Region:
        if (!value.is_object()) {
            return false;
        }
        if (value.contains("region")) {
            return value["region"].is_string();
        }
        return value.contains("x") && value["x"].is_number() && value.contains("y") && value["y"].is_number()
            && value.contains("width") && value["width"].is_number() && value.contains("height")
            && value["height"].is_number();
    case Base::Struct: {
        const StructDef* definition = findStruct(context, asset, type.name);
        if (definition == nullptr || !value.is_object()) {
            return false;
        }
        for (const auto& [name, field] : value.items()) {
            const auto found = std::ranges::find(definition->fields, name, &Param::name);
            if (found == definition->fields.end()) {
                return false;
            }
            const std::optional<Type> fieldType = parseType(found->type);
            if (!fieldType || !fitsType(asset, context, *fieldType, field, depth + 1)) {
                return false;
            }
        }
        return true;
    }
    case Base::Enum: {
        const EnumDef* definition = findEnum(context, asset, type.name);
        return definition != nullptr && enumHasValue(*definition, value);
    }
    case Base::Object:
        return value.is_object();
    case Base::Any:
        return true;
    }
    return false;
}

bool fitsPin(const Asset& asset, const Context& context, const PinSpec& pin, const Json& value)
{
    if (value.is_string() && !pin.choices.empty()) {
        const std::string choice = value.get<std::string>();
        if (std::ranges::none_of(pin.choices, [&choice](const Choice& option) { return option.value == choice; })) {
            return false;
        }
    }
    if (value.is_number()) {
        const double number = value.get<double>();
        if (pin.min && number < *pin.min) {
            return false;
        }
        if (pin.max && number > *pin.max) {
            return false;
        }
    }
    if (pin.type.empty() || pin.type == "any") {
        return true;
    }
    const std::optional<Type> type = parseType(pin.type);
    return type.has_value() && fitsType(asset, context, *type, value, 0);
}

}

std::string Blueprint::check(std::string_view from, std::string_view fromPin, std::string_view to,
                             std::string_view toPin) const
{
    const Graph* first = nullptr;
    const Graph* second = nullptr;
    const Node* source = findNode(asset(), from, &first);
    const Node* target = findNode(asset(), to, &second);
    if (source == nullptr || target == nullptr || first == nullptr) {
        return labelText(context(), "reason:notFound");
    }
    if (first != second) {
        return labelText(context(), "reason:noPin");
    }
    const Connection connection = checkConnection(asset(), *first, context(), PinRef{.node = std::string(from), .pin = std::string(fromPin)},
                                                  PinRef{.node = std::string(to), .pin = std::string(toPin)});
    return connection.join == Join::Refused ? connection.reason : std::string();
}

Outcome Blueprint::connect(std::string_view from, std::string_view fromPin, std::string_view to,
                           std::string_view toPin) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* first = nullptr;
    const Graph* second = nullptr;
    const Node* source = findNode(asset(), from, &first);
    const Node* target = findNode(asset(), to, &second);
    if (source == nullptr || target == nullptr || first == nullptr) {
        return refused(context(), "reason:notFound");
    }
    if (first != second) {
        return refused(context(), "reason:noPin");
    }
    const Connection connection = checkConnection(asset(), *first, context(), PinRef{.node = std::string(from), .pin = std::string(fromPin)},
                                                  PinRef{.node = std::string(to), .pin = std::string(toPin)});
    if (connection.join == Join::Refused) {
        return refuse(connection.reason);
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, first->id);
    std::string notice;
    std::string key;
    std::string reason;
    if (!applyConnection(next, *canvas, connection, context(), notice, key, reason)) {
        return refuse(reason);
    }
    unghostWired(*canvas);
    return outcome(std::make_shared<const Asset>(std::move(next)), key, canvas->id, notice);
}

Outcome Blueprint::rewire(std::string_view node, std::string_view pin, std::string_view toNode,
                          std::string_view toPin) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Graph* other = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    const Node* target = findNode(asset(), toNode, &other);
    if (item == nullptr || target == nullptr || owner == nullptr) {
        return refused(context(), "reason:notFound");
    }
    if (owner != other) {
        return refused(context(), "reason:noPin");
    }
    const NodeSpec spec = specOf(asset(), *owner, *item, context());
    const bool fromOutput = outputPin(spec, pin) != nullptr;
    const bool fromInput = inputPin(spec, pin) != nullptr;
    if (fromOutput == fromInput) {
        return refused(context(), "reason:noPin");
    }
    std::vector<Wire> moving;
    for (const Wire& wire : owner->wires) {
        const bool match = fromOutput ? (wire.from.node == node && wire.from.pin == pin)
                                      : (wire.to.node == node && wire.to.pin == pin);
        if (match) {
            moving.push_back(wire);
        }
    }
    if (moving.empty()) {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    std::string notice;
    std::string key(toNode);
    bool any = false;
    for (const Wire& wire : moving) {
        if (fromOutput && wire.to.node == toNode && wire.to.pin == toPin) {
            continue;
        }
        if (!fromOutput && wire.from.node == toNode && wire.from.pin == toPin) {
            continue;
        }
        const PinRef a = fromOutput ? PinRef{.node = std::string(toNode), .pin = std::string(toPin)} : wire.from;
        const PinRef b = fromOutput ? wire.to : PinRef{.node = std::string(toNode), .pin = std::string(toPin)};
        const Connection connection = checkConnection(next, *canvas, context(), a, b);
        if (connection.join == Join::Refused) {
            return refuse(connection.reason);
        }
        eraseWire(*canvas, wire);
        std::string appliedNotice;
        std::string appliedKey;
        std::string reason;
        if (!applyConnection(next, *canvas, connection, context(), appliedNotice, appliedKey, reason)) {
            return refuse(reason);
        }
        if (!appliedNotice.empty()) {
            notice = appliedNotice;
        }
        any = true;
    }
    unghostWired(*canvas);
    if (!any) {
        return outcome(nullptr, key, owner->id);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), key, owner->id, notice);
}

Outcome Blueprint::disconnect(std::string_view node, std::string_view pin) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    if (findNode(asset(), node, &owner) == nullptr || owner == nullptr) {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    const std::size_t before = canvas->wires.size();
    std::erase_if(canvas->wires, [node, pin](const Wire& wire) {
        return (wire.from.node == node && wire.from.pin == pin) || (wire.to.node == node && wire.to.pin == pin);
    });
    if (canvas->wires.size() == before) {
        return outcome(nullptr, std::string(node), owner->id);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(node), owner->id);
}

Outcome Blueprint::removeWire(std::string_view wire) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const std::optional<PinRef> from = wireFrom(wire);
    const std::optional<PinRef> to = wireTo(wire);
    if (!from || !to) {
        return refused(context(), "reason:notFound");
    }
    const Graph* owner = nullptr;
    if (findNode(asset(), from->node, &owner) == nullptr || owner == nullptr) {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    const std::size_t before = canvas->wires.size();
    std::erase_if(canvas->wires,
                  [&from, &to](const Wire& candidate) { return candidate.from == *from && candidate.to == *to; });
    if (canvas->wires.size() == before) {
        return refused(context(), "reason:notFound");
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), {}, owner->id);
}

Outcome Blueprint::setValue(std::string_view node, std::string_view pin, const nlohmann::json& value) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    if (item == nullptr || owner == nullptr) {
        return refused(context(), "reason:notFound");
    }
    const NodeSpec spec = specOf(asset(), *owner, *item, context());
    const PinSpec* found = inputPin(spec, pin);
    if (found == nullptr || found->exec) {
        return refused(context(), "reason:noPin");
    }
    if (pinConnected(*owner, PinRef{.node = std::string(node), .pin = std::string(pin)}, true)) {
        return refused(context(), "reason:valueConnected");
    }
    const bool empty = value.is_null()
                    || (value.is_string() && value.get<std::string>().empty() && found->editor != "text");
    if (!empty) {
        if (const std::string problem = literalProblem(asset(), context(), found->type, value); !problem.empty()) {
            return refuse(problem);
        }
        if (!fitsPin(asset(), context(), *found, value)) {
            return refused(context(), "reason:badValue");
        }
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    Node* target = findNode(*canvas, node);
    if (!target->values.is_object()) {
        target->values = Json::object();
    }
    const std::string pinId(pin);
    if (empty) {
        if (!target->values.contains(pinId)) {
            return outcome(nullptr, std::string(node), owner->id);
        }
        target->values.erase(pinId);
        return outcome(std::make_shared<const Asset>(std::move(next)), std::string(node), owner->id);
    }
    const auto current = target->values.find(pinId);
    if (current != target->values.end() && *current == value) {
        return outcome(nullptr, std::string(node), owner->id);
    }
    target->values[pinId] = value;
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(node), owner->id);
}

Outcome Blueprint::add(std::string_view page, std::string_view id, double x, double y, std::string_view fromNode,
                       std::string_view fromPin) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const std::string wanted(id);
    if (wanted.starts_with("override:")) {
        return addType("override", wanted.substr(9));
    }
    const Asset& base = asset();
    const Graph* source = findGraph(base, page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    std::optional<CatalogEntry> entry = catalogEntry(base, *source, context(), id);
    if (!entry || entry->node.type.empty()) {
        return refused(context(), "reason:noEntry");
    }
    if (base.kind == AssetKind::Interface && entry->node.type != "function.return") {
        return refused(context(), "reason:interfaceBody");
    }
    if (!fromNode.empty() && entry->pin.empty()) {
        for (const CatalogEntry& fitting : gs::bp::catalog(base, *source, context(), fromNode, fromPin, {})) {
            if (fitting.id == entry->id) {
                entry->pin = fitting.pin;
                break;
            }
        }
    }
    Node node = entry->node;
    if (node.type == "function.entry" || node.type == "state.entry" || node.type == "default.action"
        || node.type == "macro.entry" || node.type == "macro.exit" || node.type == "tunnel.entry"
        || node.type == "tunnel.exit") {
        return refused(context(), "reason:fixedBlock");
    }
    const NodeSpec spec = specOf(base, *source, node, context());
    if (spec.event && source->kind != GraphKind::Event) {
        return refused(context(), "reason:eventHere");
    }
    if (node.type == "flow.timeline" && !detail::timelineGraphAllowed(source->kind)) {
        return refusedRule(context(), "bp.timelineHere");
    }
    const bool stateBlock = node.type == "state.entry" || node.type == "state.goto"
                         || node.type == "state.finish" || node.type == "machine.state";
    if (stateBlock && node.type != "machine.state" && source->kind != GraphKind::State) {
        return refused(context(), "reason:wrongPage");
    }
    if (node.type == "machine.state" && source->kind != GraphKind::Machine) {
        return refused(context(), "reason:wrongPage");
    }
    if (node.type == "function.return" && source->kind != GraphKind::Function) {
        return refused(context(), "reason:wrongPage");
    }

    Asset next = base;
    Graph* canvas = findGraph(next, page);
    node.id = freshId(next, 'n');
    node.x = rounded(x);
    node.y = rounded(y);
    if (!node.data.is_object()) {
        node.data = Json::object();
    }
    if (!node.values.is_object()) {
        node.values = Json::object();
    }
    if (!node.extra.is_object()) {
        node.extra = Json::object();
    }
    canvas->nodes.push_back(std::move(node));
    const std::string newId = canvas->nodes.back().id;
    const std::string newType = canvas->nodes.back().type;
    if (newType == "event.custom") {
        canvas->nodes.back().data["name"] = uniqueName(nameBase(context(), "name:customEvent", "NewEvent"),
                                                      [&next](const std::string& candidate) {
                                                          return customEventNamed(next, candidate);
                                                      });
    }
    if (newType == "call.interface") {
        Node& placed = canvas->nodes.back();
        const auto target = placed.values.find("target");
        const bool given = target != placed.values.end() && target->is_string()
                        && !target->get<std::string>().empty();
        if (!given) {
            const std::string fallback = interfaceTargetsOf(next, context(), dataText(placed, "interface")).fallback;
            if (!fallback.empty()) {
                placed.values["target"] = fallback;
            }
        }
    }
    if (newType == "flow.machine" && dataText(canvas->nodes.back(), "machine").empty()) {
        const std::string machineId = freshId(next, 'm');
        Graph machine;
        machine.id = machineId;
        machine.kind = GraphKind::Machine;
        machine.owner = newId;
        machine.name = uniqueName(nameBase(context(), "name:machine", "StateMachine"),
                                  [&next](const std::string& candidate) { return graphNamed(next, candidate); });
        machine.extra = Json::object();
        next.graphs.push_back(std::move(machine));
        const std::string stateId = freshId(next, 's');
        Graph state;
        state.id = stateId;
        state.kind = GraphKind::State;
        state.machine = machineId;
        state.name = uniqueName(nameBase(context(), "name:state", "NewState"), [&next, &machineId](const std::string& candidate) {
            return stateNamed(next, machineId, candidate);
        });
        state.extra = Json::object();
        Node entryNode;
        entryNode.id = freshId(next, 'n');
        entryNode.type = "state.entry";
        entryNode.x = 40;
        entryNode.y = 60;
        entryNode.extra = Json::object();
        state.nodes.push_back(std::move(entryNode));
        next.graphs.push_back(std::move(state));
        Node stateNode;
        stateNode.id = freshId(next, 'n');
        stateNode.type = "machine.state";
        stateNode.x = rounded(x);
        stateNode.y = rounded(rounded(y) + 160);
        stateNode.data = Json::object();
        stateNode.data["state"] = stateId;
        stateNode.data["start"] = true;
        stateNode.extra = Json::object();
        Graph* machineGraph = findGraph(next, machineId);
        machineGraph->nodes.push_back(std::move(stateNode));
        findNode(next, newId)->data["machine"] = machineId;
    }
    canvas = findGraph(next, page);

    if (!fromNode.empty()) {
        Node* placed = findNode(next, newId);
        if (placed == nullptr) {
            return refused(context(), "reason:notFound");
        }
        const Node* other = findNode(next, fromNode);
        if (other == nullptr) {
            return refused(context(), "reason:notFound");
        }
        const NodeSpec otherSpec = specOf(next, *canvas, *other, context());
        const NodeSpec newSpec = specOf(next, *canvas, *placed, context());
        const PinSpec* outPin = outputPin(otherSpec, fromPin);
        const PinSpec* inPin = inputPin(otherSpec, fromPin);
        std::string reason;
        if (outPin != nullptr && inPin == nullptr) {
            const PinSpec* newIn = inputPin(newSpec, entry->pin);
            const PinSpec* newOut = firstExecOutput(newSpec);
            const std::optional<Wire> existing = wireFromPin(*canvas, PinRef{.node = std::string(fromNode), .pin = std::string(fromPin)});
            if (outPin->exec && existing && newIn != nullptr && newIn->exec && newOut != nullptr && !entry->pin.empty()) {
                const Wire old = *existing;
                eraseWire(*canvas, old);
                addWire(*canvas, PinRef{.node = std::string(fromNode), .pin = std::string(fromPin)},
                        PinRef{.node = newId, .pin = entry->pin});
                addWire(*canvas, PinRef{.node = newId, .pin = newOut->id}, old.to);
            } else if (!entry->pin.empty()) {
                const Connection connection = checkConnection(next, *canvas, context(),
                                                              PinRef{.node = std::string(fromNode), .pin = std::string(fromPin)},
                                                              PinRef{.node = newId, .pin = entry->pin});
                if (connection.join == Join::Refused) {
                    return refuse(connection.reason);
                }
                std::string notice;
                std::string key;
                if (!applyConnection(next, *canvas, connection, context(), notice, key, reason)) {
                    return refuse(reason);
                }
            }
        } else if (inPin != nullptr && outPin == nullptr && !entry->pin.empty()) {
            const Connection connection = checkConnection(next, *canvas, context(),
                                                          PinRef{.node = newId, .pin = entry->pin},
                                                          PinRef{.node = std::string(fromNode), .pin = std::string(fromPin)});
            if (connection.join == Join::Refused) {
                return refuse(connection.reason);
            }
            std::string notice;
            std::string key;
            if (!applyConnection(next, *canvas, connection, context(), notice, key, reason)) {
                return refuse(reason);
            }
        }
    }
    unghostWired(*canvas);
    return outcome(std::make_shared<const Asset>(std::move(next)), newId, std::string(page));
}

Outcome Blueprint::drop(std::string_view page, const nlohmann::json& item, double x, double y, std::string_view node,
                        std::string_view pin) const
{
    if (!item.is_object()) {
        return refused(context(), "reason:noEntry");
    }
    const std::string mode = item.value("mode", std::string());
    const std::string place = item.value(mode == "set" ? "placeSet" : "place", std::string());
    if (place.empty()) {
        return refused(context(), "reason:noEntry");
    }
    return add(page, place, x, y, node, pin);
}

namespace {

std::optional<std::vector<Wire>> spliceWires(const Asset& asset, const Graph& canvas, const Node& placed,
                                             const PinRef& from, const PinRef& to, const Context& context,
                                             std::string& reason)
{
    const Node* source = findNode(canvas, from.node);
    const Node* target = findNode(canvas, to.node);
    if (source == nullptr || target == nullptr) {
        reason = labelText(context, "reason:notFound");
        return std::nullopt;
    }
    const NodeSpec sourceSpec = specOf(asset, canvas, *source, context);
    const NodeSpec targetSpec = specOf(asset, canvas, *target, context);
    const NodeSpec spec = specOf(asset, canvas, placed, context);
    const PinSpec* sourcePin = outputPin(sourceSpec, from.pin);
    const PinSpec* targetPin = inputPin(targetSpec, to.pin);
    if (sourcePin == nullptr || targetPin == nullptr || sourcePin->exec != targetPin->exec) {
        reason = labelText(context, "reason:notFound");
        return std::nullopt;
    }
    if (target->type == "default.action" && sourceSpec.event) {
        reason = labelText(context, "reason:defaultFirst");
        return std::nullopt;
    }
    const auto free = [&canvas, &placed](const PinSpec& pin, bool input) {
        return !pinConnected(canvas, PinRef{.node = placed.id, .pin = pin.id}, input);
    };
    std::vector<Wire> made;
    if (sourcePin->exec) {
        const PinSpec* inPin = firstExecInput(spec);
        const PinSpec* outPin = firstExecOutput(spec);
        if (inPin == nullptr || outPin == nullptr || !free(*inPin, true) || !free(*outPin, false)) {
            reason = labelText(context, "reason:insertShape");
            return std::nullopt;
        }
        made.push_back(Wire{.from = from, .to = PinRef{.node = placed.id, .pin = inPin->id}});
        made.push_back(Wire{.from = PinRef{.node = placed.id, .pin = outPin->id}, .to = to});
        return made;
    }
    std::string sourceType = resolvedType(asset, canvas, *source, from.pin, context);
    if (sourceType.empty()) {
        sourceType = sourcePin->type;
    }
    std::string targetType = resolvedType(asset, canvas, *target, to.pin, context);
    if (targetType.empty()) {
        targetType = targetPin->type;
    }
    for (const PinSpec& pin : spec.inputs) {
        if (pin.exec || !free(pin, true)) {
            continue;
        }
        const Fit relation = fit(sourceType, pin.type, context.api.get());
        if (relation == Fit::Same || relation == Fit::Wildcard) {
            made.push_back(Wire{.from = from, .to = PinRef{.node = placed.id, .pin = pin.id}});
            break;
        }
    }
    for (const PinSpec& pin : spec.outputs) {
        if (pin.exec || !free(pin, false)) {
            continue;
        }
        const Fit relation = fit(pin.type, targetType, context.api.get());
        if (relation == Fit::Same || relation == Fit::Wildcard) {
            made.push_back(Wire{.from = PinRef{.node = placed.id, .pin = pin.id}, .to = to});
            break;
        }
    }
    return made;
}

}

Outcome Blueprint::insertOnWire(std::string_view wire, std::string_view node) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const std::optional<PinRef> from = wireFrom(wire);
    const std::optional<PinRef> to = wireTo(wire);
    if (!from || !to) {
        return refused(context(), "reason:notFound");
    }
    const Graph* owner = nullptr;
    const Graph* other = nullptr;
    const Node* source = findNode(asset(), from->node, &owner);
    const Node* target = findNode(asset(), to->node, &other);
    if (source == nullptr || target == nullptr || owner == nullptr || owner != other) {
        return refused(context(), "reason:notFound");
    }
    const Graph* inserted = nullptr;
    const Node* item = findNode(asset(), node, &inserted);
    if (item == nullptr || inserted != owner) {
        return refused(context(), "reason:notFound");
    }
    if (!findWireIn(*owner, wire).has_value()) {
        return refused(context(), "reason:notFound");
    }
    if (item->type == "default.action") {
        return refused(context(), "reason:fixedBlock");
    }
    if (item->type == "flow.timeline") {
        return refused(context(), "reason:insertShape");
    }
    const NodeSpec sourceSpec = specOf(asset(), *owner, *source, context());
    const NodeSpec targetSpec = specOf(asset(), *owner, *target, context());
    const PinSpec* sourcePin = outputPin(sourceSpec, from->pin);
    const PinSpec* targetPin = inputPin(targetSpec, to->pin);
    if (sourcePin == nullptr || targetPin == nullptr || sourcePin->exec != targetPin->exec) {
        return refused(context(), "reason:notFound");
    }
    std::string reason;
    const std::optional<std::vector<Wire>> made =
        spliceWires(asset(), *owner, *item, *from, *to, context(), reason);
    if (!made) {
        return refuse(reason);
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    if (made->empty()) {
        return outcome(std::make_shared<const Asset>(std::move(next)), item->id, owner->id);
    }
    std::erase_if(canvas->wires, [&from, &to](const Wire& candidate) {
        return candidate.from == *from && candidate.to == *to;
    });
    for (const Wire& spliced : *made) {
        addWire(*canvas, spliced.from, spliced.to);
    }
    unghostWired(*canvas);

    const Node* moved = findNode(*canvas, item->id);
    pushOverlapping(next, *canvas, sizes(), context(), *moved, to->node);
    return outcome(std::make_shared<const Asset>(std::move(next)), item->id, owner->id);
}

Outcome Blueprint::insertBlockOnWire(std::string_view wire, std::string_view block) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const std::optional<PinRef> from = wireFrom(wire);
    const std::optional<PinRef> to = wireTo(wire);
    if (!from || !to) {
        return refused(context(), "reason:notFound");
    }
    const Graph* owner = nullptr;
    const Graph* other = nullptr;
    const Node* source = findNode(asset(), from->node, &owner);
    const Node* target = findNode(asset(), to->node, &other);
    if (source == nullptr || target == nullptr || owner == nullptr || owner != other) {
        return refused(context(), "reason:notFound");
    }
    if (!findWireIn(*owner, wire).has_value()) {
        return refused(context(), "reason:notFound");
    }
    const NodeSpec sourceSpec = specOf(asset(), *owner, *source, context());
    const NodeSpec targetSpec = specOf(asset(), *owner, *target, context());
    const PinSpec* sourcePin = outputPin(sourceSpec, from->pin);
    const PinSpec* targetPin = inputPin(targetSpec, to->pin);
    if (sourcePin == nullptr || targetPin == nullptr || sourcePin->exec != targetPin->exec) {
        return refused(context(), "reason:notFound");
    }
    const double startX = source->x + widthOf(sizes(), source->id);
    const double startY = source->y + heightOf(sizes(), source->id) / 2.0;
    const double endX = target->x;
    const double endY = target->y + heightOf(sizes(), target->id) / 2.0;
    const Outcome placed = add(owner->id, block, rounded((startX + endX) / 2.0 - kNodeWidth / 2.0),
                               rounded((startY + endY) / 2.0 - kNodeHeight / 2.0), {}, {});
    if (!placed.ok()) {
        return placed;
    }
    Asset next = *placed.asset;
    Graph* canvas = findGraph(next, owner->id);
    const Node* item = findNode(*canvas, placed.key);
    if (item == nullptr || item->id != placed.key) {
        return refused(context(), "reason:notFound");
    }
    std::string reason;
    const std::optional<std::vector<Wire>> made =
        spliceWires(next, *canvas, *item, *from, *to, context(), reason);
    if (!made) {
        return refuse(reason);
    }
    if (made->empty()) {
        return outcome(std::make_shared<const Asset>(std::move(next)), item->id, owner->id);
    }
    std::erase_if(canvas->wires,
                  [&from, &to](const Wire& candidate) { return candidate.from == *from && candidate.to == *to; });
    for (const Wire& spliced : *made) {
        addWire(*canvas, spliced.from, spliced.to);
    }
    unghostWired(*canvas);
    if (const Node* placedNode = findNode(*canvas, item->id); placedNode != nullptr) {
        pushOverlapping(next, *canvas, sizes(), context(), *placedNode, to->node);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), item->id, owner->id);
}

namespace {

struct Heal
{
    std::vector<PinRef> sources;
    std::vector<PinRef> targets;
    std::vector<std::pair<PinRef, std::string>> dataSources;
    std::vector<std::pair<PinRef, std::string>> dataTargets;
};

bool removeNodes(Asset& asset, Graph& canvas, const std::vector<std::string>& ids, const Context& context,
                 bool joinData)
{
    std::vector<Heal> heals;
    for (const std::string& id : ids) {
        const Node* item = findNode(canvas, id);
        if (item == nullptr) {
            continue;
        }
        const NodeSpec spec = specOf(asset, canvas, *item, context);
        Heal heal;
        if (item->type == "reroute") {
            for (const Wire& wire : canvas.wires) {
                if (wire.to.node == id && wire.to.pin == "in") {
                    heal.sources.push_back(wire.from);
                }
                if (wire.from.node == id && wire.from.pin == "out") {
                    heal.targets.push_back(wire.to);
                }
            }
        } else {
            const auto execOutputs = std::count_if(spec.outputs.begin(), spec.outputs.end(),
                                                   [](const PinSpec& pin) { return pin.exec; });
            if (execOutputs == 1) {
                const std::string inputName = item->type == "flow.gate" ? "enter" : "exec";
                const PinSpec* input = inputPin(spec, inputName);
                const PinSpec* output = firstExecOutput(spec);
                if (input != nullptr && input->exec && output != nullptr) {
                    for (const Wire& wire : canvas.wires) {
                        if (wire.to.node == id && wire.to.pin == inputName) {
                            heal.sources.push_back(wire.from);
                        }
                    }
                    if (const std::optional<Wire> leaving = wireFromPin(canvas, PinRef{.node = id, .pin = output->id});
                        leaving.has_value()) {
                        heal.targets.push_back(leaving->to);
                    }
                }
            }
            if (joinData) {
                for (const Wire& wire : canvas.wires) {
                    if (wire.to.node != id) {
                        continue;
                    }
                    const PinSpec* pin = inputPin(spec, wire.to.pin);
                    if (pin == nullptr || pin->exec) {
                        continue;
                    }
                    const Node* upstream = findNode(canvas, wire.from.node);
                    if (upstream == nullptr) {
                        continue;
                    }
                    std::string type = resolvedType(asset, canvas, *upstream, wire.from.pin, context);
                    if (type.empty()) {
                        const NodeSpec upstreamSpec = specOf(asset, canvas, *upstream, context);
                        if (const PinSpec* out = outputPin(upstreamSpec, wire.from.pin); out != nullptr) {
                            type = out->type;
                        }
                    }
                    heal.dataSources.push_back({wire.from, std::move(type)});
                }
                for (const Wire& wire : canvas.wires) {
                    if (wire.from.node != id) {
                        continue;
                    }
                    const PinSpec* pin = outputPin(spec, wire.from.pin);
                    if (pin == nullptr || pin->exec) {
                        continue;
                    }
                    const Node* downstream = findNode(canvas, wire.to.node);
                    if (downstream == nullptr) {
                        continue;
                    }
                    std::string type = resolvedType(asset, canvas, *downstream, wire.to.pin, context);
                    if (type.empty()) {
                        const NodeSpec downstreamSpec = specOf(asset, canvas, *downstream, context);
                        if (const PinSpec* in = inputPin(downstreamSpec, wire.to.pin); in != nullptr) {
                            type = in->type;
                        }
                    }
                    heal.dataTargets.push_back({wire.to, std::move(type)});
                }
            }
        }
        heals.push_back(std::move(heal));
    }
    const std::set<std::string, std::less<>> chosen(ids.begin(), ids.end());
    const std::size_t nodesBefore = canvas.nodes.size();
    std::erase_if(canvas.nodes, [&chosen](const Node& node) { return chosen.contains(node.id); });
    std::erase_if(canvas.wires, [&chosen](const Wire& wire) {
        return chosen.contains(wire.from.node) || chosen.contains(wire.to.node);
    });
    if (canvas.nodes.size() == nodesBefore) {
        return false;
    }
    for (const Heal& heal : heals) {
        for (const PinRef& source : heal.sources) {
            const Node* sourceNode = findNode(canvas, source.node);
            if (sourceNode == nullptr) {
                continue;
            }
            const NodeSpec sourceSpec = specOf(asset, canvas, *sourceNode, context);
            const PinSpec* sourcePin = outputPin(sourceSpec, source.pin);
            if (sourcePin == nullptr) {
                continue;
            }
            for (const PinRef& target : heal.targets) {
                const Node* targetNode = findNode(canvas, target.node);
                if (targetNode == nullptr) {
                    continue;
                }
                const NodeSpec targetSpec = specOf(asset, canvas, *targetNode, context);
                const PinSpec* targetPin = inputPin(targetSpec, target.pin);
                if (targetPin == nullptr || targetPin->exec != sourcePin->exec) {
                    continue;
                }
                if (sourcePin->exec && pinConnected(canvas, source, false)) {
                    continue;
                }
                if (wireExists(canvas, source, target)) {
                    continue;
                }
                addWire(canvas, source, target);
            }
        }
        for (const auto& [source, sourceType] : heal.dataSources) {
            const Node* sourceNode = findNode(canvas, source.node);
            if (sourceNode == nullptr) {
                continue;
            }
            const NodeSpec sourceSpec = specOf(asset, canvas, *sourceNode, context);
            if (outputPin(sourceSpec, source.pin) == nullptr) {
                continue;
            }
            for (const auto& [target, targetType] : heal.dataTargets) {
                const Node* targetNode = findNode(canvas, target.node);
                if (targetNode == nullptr || pinConnected(canvas, target, true)) {
                    continue;
                }
                const NodeSpec targetSpec = specOf(asset, canvas, *targetNode, context);
                const PinSpec* targetPin = inputPin(targetSpec, target.pin);
                if (targetPin == nullptr || targetPin->exec) {
                    continue;
                }
                const Fit relation = fit(sourceType, targetType, context.api.get());
                if (relation != Fit::Same && relation != Fit::Wildcard) {
                    continue;
                }
                if (wireExists(canvas, source, target)) {
                    continue;
                }
                addWire(canvas, source, target);
                break;
            }
        }
    }
    return true;
}

struct Selection {
    std::vector<std::string> nodes;
    std::vector<std::string> comments;
    std::vector<Wire> wires;
    bool entry = false;
};

Selection readSelection(const Graph& canvas, const std::vector<std::string>& keys)
{
    Selection picked;
    for (const std::string& key : keys) {
        if (const Node* node = findNode(canvas, key); node != nullptr) {
            if (node->type == "function.entry" || node->type == "state.entry") {
                picked.entry = true;
            } else {
                picked.nodes.push_back(key);
            }
            continue;
        }
        if (std::ranges::find(canvas.comments, key, &Comment::id) != canvas.comments.end()) {
            picked.comments.push_back(key);
            continue;
        }
        if (const std::optional<Wire> wire = findWireIn(canvas, key); wire.has_value()) {
            picked.wires.push_back(*wire);
        }
    }
    return picked;
}

Outcome removeSelection(const Asset& base, const Context& context, std::string_view page,
                        const std::vector<std::string>& keys, bool joinData)
{
    const Graph* source = findGraph(base, page);
    if (source == nullptr) {
        return refused(context, "reason:notFound");
    }
    const Selection picked = readSelection(*source, keys);
    if (picked.nodes.empty() && picked.comments.empty() && picked.wires.empty()) {
        return picked.entry ? refused(context, "reason:entryFixed") : outcome(nullptr, {}, std::string(page));
    }
    std::vector<std::string> nestedIds;
    for (const std::string& id : picked.nodes) {
        const Node* node = findNode(*source, id);
        if (node != nullptr && node->type == "graph.collapsed") {
            const std::string nested = dataText(*node, "graph");
            if (!nested.empty()) {
                nestedIds.push_back(nested);
            }
        }
    }
    Asset next = base;
    Graph* canvas = findGraph(next, page);
    std::erase_if(canvas->wires, [&picked](const Wire& wire) {
        return std::ranges::any_of(picked.wires, [&wire](const Wire& chosen) { return wire == chosen; });
    });
    std::erase_if(canvas->comments, [&picked](const Comment& comment) {
        return std::ranges::any_of(picked.comments, [&comment](const std::string& id) { return comment.id == id; });
    });
    removeNodes(next, *canvas, picked.nodes, context, joinData);
    for (const std::string& nested : nestedIds) {
        std::erase_if(next.graphs, [&nested](const Graph& graph) { return graph.id == nested; });
    }
    const std::string notice = picked.entry ? labelText(context, "notice:entryKept") : std::string();
    return outcome(std::make_shared<const Asset>(std::move(next)), {}, std::string(page), notice);
}

}

Outcome Blueprint::remove(std::string_view page, const std::vector<std::string>& selection) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    return removeSelection(asset(), context(), page, selection, false);
}

Outcome Blueprint::removeAndReconnect(std::string_view page, const std::vector<std::string>& selection) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    return removeSelection(asset(), context(), page, selection, true);
}

Outcome Blueprint::paste(std::string_view page, std::string_view text, double x, double y) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Json root = Json::parse(text, nullptr, false);
    if (root.is_discarded() || !root.is_object() || root.value("format", std::string()) != "gamescrcpy.blueprint.nodes"
        || root.value("version", 0) != 1) {
        return refused(context(), "reason:clipboard");
    }
    if (asset().kind == AssetKind::Interface) {
        return refused(context(), "reason:interfaceBody");
    }
    const auto nodesAt = root.find("nodes");
    if (nodesAt == root.end() || !nodesAt->is_array() || nodesAt->empty()) {
        return refused(context(), "reason:clipboard");
    }
    const Graph* source = findGraph(asset(), page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    std::vector<Node> incoming;
    for (const Json& item : *nodesAt) {
        if (!item.is_object()) {
            return refused(context(), "reason:clipboard");
        }
        Node node;
        node.id = item.value("id", std::string());
        node.type = item.value("type", std::string());
        if (node.id.empty() || node.type.empty()) {
            return refused(context(), "reason:clipboard");
        }
        node.x = item.value("x", 0.0);
        node.y = item.value("y", 0.0);
        if (const auto data = item.find("data"); data != item.end()) {
            node.data = *data;
        }
        if (const auto values = item.find("values"); values != item.end()) {
            node.values = *values;
        }
        node.comment = item.value("comment", std::string());
        node.extra = Json::object();
        for (const auto& [name, value] : item.items()) {
            if (name != "id" && name != "type" && name != "x" && name != "y" && name != "data" && name != "values"
                && name != "comment") {
                node.extra[name] = value;
            }
        }
        incoming.push_back(std::move(node));
    }
    for (const Node& node : incoming) {
        if (node.type == "function.entry" || node.type == "state.entry" || node.type == "default.action"
            || node.type == "macro.entry" || node.type == "macro.exit" || node.type == "tunnel.entry"
            || node.type == "tunnel.exit") {
            return refused(context(), "reason:fixedBlock");
        }
        if (node.type == "graph.collapsed") {
            return refused(context(), "reason:collapsedCopy");
        }
        const NodeSpec spec = specOf(asset(), *source, node, context());
        if (spec.event && source->kind != GraphKind::Event) {
            return refused(context(), "reason:eventHere");
        }
        if (node.type == "flow.timeline" && !detail::timelineGraphAllowed(source->kind)) {
            return refusedRule(context(), "bp.timelineHere");
        }
        if (node.type == "machine.state" && source->kind != GraphKind::Machine) {
            return refused(context(), "reason:wrongPage");
        }
        if ((node.type == "state.entry" || node.type == "state.goto" || node.type == "state.finish")
            && source->kind != GraphKind::State) {
            return refused(context(), "reason:wrongPage");
        }
        if (node.type == "function.return" && source->kind != GraphKind::Function) {
            return refused(context(), "reason:wrongPage");
        }
    }
    const auto refsAt = root.find("refs");
    const auto recordedName = [&root, &refsAt](const std::string& what) -> std::string {
        if (refsAt == root.end() || !refsAt->is_object()) {
            return {};
        }
        const auto found = refsAt->find(what);
        return found != refsAt->end() && found->is_string() ? found->get<std::string>() : std::string();
    };
    const auto memberName = [this](std::string_view kind, const std::string& id) -> std::optional<std::string> {
        const Asset& base = asset();
        if (kind == "var") {
            const Variable* variable = findVariable(base, id);
            if (variable == nullptr) {
                return std::nullopt;
            }
            return variable->name.empty() ? variable->id : variable->name;
        }
        if (kind == "function") {
            const Graph* graph = findGraph(base, id);
            if (graph == nullptr || graph->kind != GraphKind::Function) {
                return std::nullopt;
            }
            return graph->name.empty() ? graph->id : graph->name;
        }
        if (kind == "event") {
            for (const Graph& graph : base.graphs) {
                for (const Node& node : graph.nodes) {
                    if (node.type != "event.custom") {
                        continue;
                    }
                    const std::string name = dataText(node, "name");
                    if (node.id == id || (!name.empty() && name == id)) {
                        return name.empty() ? node.id : name;
                    }
                }
            }
            return std::nullopt;
        }
        if (kind == "dispatcher") {
            const Dispatcher* dispatcher = findDispatcher(base, id);
            if (dispatcher == nullptr) {
                return std::nullopt;
            }
            return dispatcher->name.empty() ? dispatcher->id : dispatcher->name;
        }
        if (kind == "control") {
            for (const ControlInfo& control : context().controls) {
                if (control.id == id) {
                    return control.name.empty() ? control.id : control.name;
                }
            }
            return std::nullopt;
        }
        return std::nullopt;
    };
    int broken = 0;
    const std::pair<std::string_view, std::string_view> references[] = {
        {"variable", "var"}, {"function", "function"}, {"event", "event"}, {"dispatcher", "dispatcher"},
        {"control", "control"}};
    for (Node& node : incoming) {
        for (const auto& [field, kind] : references) {
            const std::string value = dataText(node, field);
            if (value.empty()) {
                continue;
            }
            const std::optional<std::string> there = memberName(kind, value);
            const std::string recorded = recordedName(std::string(kind) + ":" + value);
            if (there.has_value() && (recorded.empty() || *there == recorded)) {
                continue;
            }
            ++broken;
            if (recorded.empty() || recorded == value) {
                continue;
            }
            if (!node.data.is_object()) {
                node.data = Json::object();
            }
            node.data[std::string(field)] = recorded;
        }
    }
    double left = incoming.front().x;
    double top = incoming.front().y;
    for (const Node& node : incoming) {
        left = std::min(left, node.x);
        top = std::min(top, node.y);
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, page);
    std::map<std::string, std::string, std::less<>> renamed;
    std::string first;
    for (const Node& node : incoming) {
        Node pasted = node;
        pasted.id = freshId(next, 'n');
        pasted.x = rounded(x + (node.x - left));
        pasted.y = rounded(y + (node.y - top));
        if (!pasted.extra.is_object()) {
            pasted.extra = Json::object();
        }
        if (pasted.type == "flow.timeline") {
            pasted.data["name"] = detail::nextTimelineName(next);
        }
        renamed.emplace(node.id, pasted.id);
        if (first.empty()) {
            first = pasted.id;
        }
        canvas->nodes.push_back(std::move(pasted));
    }
    if (const auto wires = root.find("wires"); wires != root.end() && wires->is_array()) {
        for (const Json& item : *wires) {
            if (!item.is_object()) {
                continue;
            }
            const auto from = item.find("from");
            const auto to = item.find("to");
            if (from == item.end() || to == item.end() || !from->is_array() || !to->is_array() || from->size() != 2
                || to->size() != 2) {
                continue;
            }
            const auto fromNode = renamed.find(from->at(0).get<std::string>());
            const auto toEnd = renamed.find(to->at(0).get<std::string>());
            if (fromNode == renamed.end() || toEnd == renamed.end()) {
                continue;
            }
            Wire wire;
            wire.from = PinRef{.node = fromNode->second, .pin = from->at(1).get<std::string>()};
            wire.to = PinRef{.node = toEnd->second, .pin = to->at(1).get<std::string>()};
            wire.label = item.value("label", std::string());
            wire.extra = Json::object();
            canvas->wires.push_back(std::move(wire));
        }
    }
    const std::string notice =
        broken > 0 ? filled(labelText(context(), "notice:pasteMissing"), std::to_string(broken)) : std::string();
    return outcome(std::make_shared<const Asset>(std::move(next)), first, std::string(page), notice);
}

Outcome Blueprint::duplicate(std::string_view page, const std::vector<std::string>& selection) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* source = findGraph(asset(), page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    double left = 0;
    double top = 0;
    bool found = false;
    for (const std::string& key : selection) {
        const Node* node = findNode(*source, key);
        if (node == nullptr) {
            continue;
        }
        left = found ? std::min(left, node->x) : node->x;
        top = found ? std::min(top, node->y) : node->y;
        found = true;
    }
    if (!found) {
        return refused(context(), "reason:notFound");
    }
    const std::string text = copy(selection);
    return paste(page, text, left + 30, top + 30);
}

Outcome Blueprint::replaceControl(std::string_view node, std::string_view from, std::string_view to) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    if (item == nullptr || owner == nullptr) {
        return refused(context(), "reason:notFound");
    }
    const bool known = std::ranges::any_of(context().controls, [to](const ControlInfo& control) {
        return !to.empty() && control.id == to;
    });
    if (!known) {
        return refuse(filled(labelText(context(), "reason:noControl"), to));
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    Node* target = findNode(*canvas, node);
    if (!target->data.is_object()) {
        target->data = Json::object();
    }
    bool any = false;
    if (const auto control = target->data.find("control");
        control != target->data.end() && control->is_string() && control->get<std::string>() == from) {
        *control = std::string(to);
        any = true;
    }
    if (const auto member = target->data.find("member"); member != target->data.end() && member->is_string()) {
        const std::string prefix = "controls." + std::string(from) + ".";
        const std::string current = member->get<std::string>();
        if (current.starts_with(prefix)) {
            *member = "controls." + std::string(to) + "." + current.substr(prefix.size());
            any = true;
        }
    }
    if (!any) {
        return refuse(filled(labelText(context(), "reason:noControl"), from));
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(node), owner->id);
}

Outcome Blueprint::promoteToVariable(std::string_view page, std::string_view node, std::string_view pin) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    if (item == nullptr || owner == nullptr) {
        return refused(context(), "reason:notFound");
    }
    const NodeSpec spec = specOf(asset(), *owner, *item, context());
    const PinSpec* input = inputPin(spec, pin);
    const PinSpec* output = outputPin(spec, pin);
    if ((input == nullptr) == (output == nullptr)) {
        return refused(context(), "reason:noPin");
    }
    const PinSpec* chosen = input != nullptr ? input : output;
    if (chosen->exec) {
        return refused(context(), "reason:variableType");
    }
    if (input != nullptr && pinConnected(*owner, PinRef{.node = std::string(node), .pin = std::string(pin)}, true)) {
        return refused(context(), "reason:connected");
    }
    if (chosen->type.empty() || chosen->type == "any") {
        return refused(context(), "reason:variableType");
    }
    if (output != nullptr && outputPin(spec, "then") == nullptr) {
        return refused(context(), "reason:promoteNoThen");
    }
    const double nodeX = item->x;
    const double nodeY = item->y;
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    Node* target = findNode(*canvas, node);
    const bool local = canvas->kind == GraphKind::Function;
    const std::string base = chosen->label.empty() || !validName(chosen->label)
                               ? nameBase(context(), "name:value", "value")
                               : chosen->label;
    const std::string name = uniqueName(base, [&next, local, canvas](const std::string& candidate) {
        for (const Variable& existing : next.variables) {
            if (existing.name == candidate) {
                return true;
            }
        }
        if (local) {
            for (const Variable& existing : canvas->locals) {
                if (existing.name == candidate) {
                    return true;
                }
            }
        }
        return false;
    });
    Json start;
    if (input != nullptr && target->values.is_object()) {
        const auto current = target->values.find(std::string(pin));
        if (current != target->values.end()) {
            start = *current;
        }
    }
    if (start.is_null() && !chosen->defaultValue.is_null()) {
        start = chosen->defaultValue;
    }
    if (start.is_null()) {
        start = defaultValue(next, chosen->type, &context());
    }
    Variable created;
    created.id = freshId(next, 'v');
    created.name = name;
    created.type = chosen->type;
    created.defaultValue = start;
    created.extra = Json::object();
    const std::string variableId = created.id;
    if (local) {
        canvas->locals.push_back(std::move(created));
    } else {
        next.variables.push_back(std::move(created));
    }
    std::string accessor;
    if (input != nullptr) {
        Node get;
        get.id = freshId(next, 'n');
        get.type = "var.get";
        get.x = rounded(std::max(0.0, nodeX - 220));
        get.y = rounded(nodeY);
        get.data = Json::object();
        get.data["variable"] = variableId;
        get.extra = Json::object();
        accessor = get.id;
        canvas->nodes.push_back(std::move(get));
        target = findNode(*canvas, node);
        addWire(*canvas, PinRef{.node = accessor, .pin = "value"},
                PinRef{.node = std::string(node), .pin = std::string(pin)});
        if (target->values.is_object()) {
            target->values.erase(std::string(pin));
        }
    } else {
        Node set;
        set.id = freshId(next, 'n');
        set.type = "var.set";
        set.x = rounded(nodeX + widthOf(sizes(), item->id) + 60);
        set.y = rounded(nodeY);
        set.data = Json::object();
        set.data["variable"] = variableId;
        set.extra = Json::object();
        accessor = set.id;
        canvas->nodes.push_back(std::move(set));
        const PinRef then{.node = std::string(node), .pin = "then"};
        const std::optional<Wire> leaving = wireFromPin(*canvas, then);
        if (leaving) {
            eraseWire(*canvas, *leaving);
        }
        addWire(*canvas, then, PinRef{.node = accessor, .pin = "exec"});
        if (leaving) {
            addWire(*canvas, PinRef{.node = accessor, .pin = "then"}, leaving->to);
        }
        addWire(*canvas, PinRef{.node = std::string(node), .pin = std::string(pin)},
                PinRef{.node = accessor, .pin = "value"});
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), accessor, std::string(page));
}

Outcome Blueprint::collapse(std::string_view page, const std::vector<std::string>& selection) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Asset& base = asset();
    const Graph* source = findGraph(base, page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    std::vector<std::string> ids;
    const std::set<std::string, std::less<>> chosen(selection.begin(), selection.end());
    for (const Node& node : source->nodes) {
        if (chosen.contains(node.id)) {
            ids.push_back(node.id);
        }
    }
    if (ids.empty()) {
        return refused(context(), "reason:notFound");
    }
    std::map<std::string, NodeSpec, std::less<>> specs;
    const auto specFor = [&](const std::string& id) -> const NodeSpec& {
        const auto found = specs.find(id);
        if (found != specs.end()) {
            return found->second;
        }
        const Node* node = findNode(*source, id);
        NodeSpec made;
        if (node != nullptr) {
            made = specOf(base, *source, *node, context());
        } else {
            made.known = false;
        }
        return specs.emplace(id, std::move(made)).first->second;
    };
    const auto pinExec = [&](const std::string& id, const std::string& pin, bool input) {
        const NodeSpec& spec = specFor(id);
        const PinSpec* found = input ? inputPin(spec, pin) : outputPin(spec, pin);
        return found != nullptr && found->exec;
    };
    for (const std::string& id : ids) {
        const Node* node = findNode(*source, id);
        const NodeSpec& spec = specFor(id);
        if (spec.event || node->type == "function.entry" || node->type == "state.entry"
            || node->type == "default.action" || node->type == "macro.entry" || node->type == "tunnel.entry") {
            return refused(context(), "reason:collapseEvent");
        }
        if (node->type == "flow.timeline") {
            return refused(context(), "reason:collapseTimeline");
        }
        if (node->type == "function.return" || node->type == "macro.exit" || node->type == "tunnel.exit") {
            return refused(context(), "reason:collapseShape");
        }
    }
    std::vector<Wire> entries;
    std::vector<Wire> exits;
    std::vector<Wire> dataIn;
    std::vector<Wire> dataOut;
    std::vector<Wire> internal;
    for (const Wire& wire : source->wires) {
        if (findNode(*source, wire.from.node) == nullptr || findNode(*source, wire.to.node) == nullptr) {
            continue;
        }
        const bool fromIn = chosen.contains(wire.from.node);
        const bool toIn = chosen.contains(wire.to.node);
        if (fromIn && toIn) {
            internal.push_back(wire);
            continue;
        }
        if (fromIn) {
            if (pinExec(wire.from.node, wire.from.pin, false)) {
                exits.push_back(wire);
            } else {
                dataOut.push_back(wire);
            }
        } else if (toIn) {
            if (pinExec(wire.to.node, wire.to.pin, true)) {
                entries.push_back(wire);
            } else {
                dataIn.push_back(wire);
            }
        }
    }
    if (entries.size() != 1 || exits.size() > 1) {
        return refused(context(), "reason:collapseShape");
    }
    struct Group
    {
        PinRef source;
        std::string id;
        std::string type;
        std::vector<PinRef> consumers;
    };
    std::vector<Group> inputs;
    std::vector<Group> outputs;
    const auto groupOf = [](std::vector<Group>& groups, const PinRef& source) -> Group& {
        for (Group& group : groups) {
            if (group.source == source) {
                return group;
            }
        }
        groups.push_back(Group{.source = source, .id = {}, .type = {}, .consumers = {}});
        return groups.back();
    };
    for (const Wire& wire : dataIn) {
        groupOf(inputs, wire.from).consumers.push_back(wire.to);
    }
    for (const Wire& wire : dataOut) {
        groupOf(outputs, wire.from).consumers.push_back(wire.to);
    }
    double left = 0;
    double top = 0;
    double right = 0;
    double bottom = 0;
    bool bounds = false;
    for (const std::string& id : ids) {
        const Node* node = findNode(*source, id);
        left = bounds ? std::min(left, node->x) : node->x;
        top = bounds ? std::min(top, node->y) : node->y;
        right = bounds ? std::max(right, node->x + widthOf(sizes(), id)) : node->x + widthOf(sizes(), id);
        bottom = bounds ? std::max(bottom, node->y + heightOf(sizes(), id)) : node->y + heightOf(sizes(), id);
        bounds = true;
    }
    Asset next = base;
    Graph function;
    function.id = freshId(next, 'f');
    function.kind = GraphKind::Function;
    function.name = uniqueName(nameBase(context(), "name:function", "NewFunction"),
                               [&next](const std::string& candidate) { return graphNamed(next, candidate); });
    function.extra = Json::object();
    const std::string functionId = function.id;
    next.graphs.push_back(std::move(function));
    Graph* canvas = findGraph(next, page);
    Graph* target = findGraph(next, functionId);
    for (Group& group : inputs) {
        const Node* node = findNode(*source, group.source.node);
        const NodeSpec& spec = specFor(group.source.node);
        const PinSpec* pin = outputPin(spec, group.source.pin);
        std::string type = node != nullptr ? resolvedType(base, *source, *node, group.source.pin, context()) : std::string();
        if (type.empty()) {
            type = "any";
        }
        const std::string label = pin != nullptr ? pin->label : std::string();
        const std::string baseName = validName(label) ? label : nameBase(context(), "name:param", "argument");
        Param param;
        param.id = freshId(next, 'p');
        param.name = uniqueName(baseName, [&target](const std::string& candidate) {
            return std::ranges::any_of(target->inputs, [&candidate](const Param& other) {
                return other.name == candidate;
            });
        });
        param.type = type;
        param.extra = Json::object();
        group.id = param.id;
        target->inputs.push_back(std::move(param));
    }
    for (Group& group : outputs) {
        const Node* node = findNode(*source, group.source.node);
        const NodeSpec& spec = specFor(group.source.node);
        const PinSpec* pin = outputPin(spec, group.source.pin);
        std::string type = node != nullptr ? resolvedType(base, *source, *node, group.source.pin, context()) : std::string();
        if (type.empty()) {
            type = "any";
        }
        const std::string label = pin != nullptr ? pin->label : std::string();
        const std::string baseName = validName(label) ? label : nameBase(context(), "name:value", "value");
        Param param;
        param.id = freshId(next, 'p');
        param.name = uniqueName(baseName, [&target](const std::string& candidate) {
            return std::ranges::any_of(target->outputs, [&candidate](const Param& other) {
                return other.name == candidate;
            });
        });
        param.type = type;
        param.extra = Json::object();
        group.id = param.id;
        target->outputs.push_back(std::move(param));
    }
    for (const std::string& id : ids) {
        const auto found = std::ranges::find_if(canvas->nodes, [&id](const Node& node) { return node.id == id; });
        if (found == canvas->nodes.end()) {
            continue;
        }
        Node moved = std::move(*found);
        canvas->nodes.erase(found);
        target->nodes.push_back(std::move(moved));
    }
    std::erase_if(canvas->wires, [&chosen](const Wire& wire) {
        return chosen.contains(wire.from.node) || chosen.contains(wire.to.node);
    });
    for (const Wire& wire : internal) {
        addWire(*target, wire.from, wire.to);
    }
    Node entry;
    entry.id = freshId(next, 'n');
    entry.type = "function.entry";
    entry.x = rounded(left - 300);
    entry.y = rounded(top);
    entry.extra = Json::object();
    const std::string entryId = entry.id;
    target->nodes.push_back(std::move(entry));
    std::string returnId;
    if (!outputs.empty()) {
        Node ret;
        ret.id = freshId(next, 'n');
        ret.type = "function.return";
        ret.x = rounded(right + 240);
        ret.y = rounded(bottom - 40);
        ret.extra = Json::object();
        returnId = ret.id;
        target->nodes.push_back(std::move(ret));
    }
    addWire(*target, PinRef{.node = entryId, .pin = "then"}, entries.front().to);
    for (const Group& group : inputs) {
        for (const PinRef& consumer : group.consumers) {
            addWire(*target, PinRef{.node = entryId, .pin = group.id}, consumer);
        }
    }
    if (!returnId.empty()) {
        if (!exits.empty()) {
            addWire(*target, exits.front().from, PinRef{.node = returnId, .pin = "exec"});
        }
        for (const Group& group : outputs) {
            addWire(*target, group.source, PinRef{.node = returnId, .pin = group.id});
        }
    }
    Node call;
    call.id = freshId(next, 'n');
    call.type = "call.function";
    call.x = rounded(left);
    call.y = rounded(top);
    call.data = Json::object();
    call.data["function"] = functionId;
    call.extra = Json::object();
    const std::string callId = call.id;
    canvas->nodes.push_back(std::move(call));
    addWire(*canvas, entries.front().from, PinRef{.node = callId, .pin = "exec"});
    if (!exits.empty()) {
        addWire(*canvas, PinRef{.node = callId, .pin = "then"}, exits.front().to);
    }
    for (const Group& group : inputs) {
        addWire(*canvas, group.source, PinRef{.node = callId, .pin = group.id});
    }
    for (const Group& group : outputs) {
        for (const PinRef& consumer : group.consumers) {
            addWire(*canvas, PinRef{.node = callId, .pin = group.id}, consumer);
        }
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), callId, std::string(page));
}

namespace {

struct NestPin {
    PinRef source;
    std::string id;
    std::string type = "any";
    bool exec = false;
    std::vector<PinRef> consumers;
};

Outcome nestSelection(const Blueprint& blueprint, std::string_view page, const std::vector<std::string>& selection,
                      GraphKind kind)
{
    const Context& context = blueprint.context();
    if (context.readOnly) {
        return refused(context, "reason:readOnly");
    }
    const Asset& base = blueprint.asset();
    const Graph* source = findGraph(base, page);
    if (source == nullptr) {
        return refused(context, "reason:notFound");
    }
    if (source->kind == GraphKind::Machine || source->kind == GraphKind::State) {
        return refused(context, "reason:collapseHere");
    }
    std::vector<std::string> ids;
    const std::set<std::string, std::less<>> chosen(selection.begin(), selection.end());
    for (const Node& node : source->nodes) {
        if (chosen.contains(node.id)) {
            ids.push_back(node.id);
        }
    }
    if (ids.empty()) {
        return refused(context, "reason:notFound");
    }
    std::map<std::string, NodeSpec, std::less<>> specs;
    const auto specFor = [&](const std::string& id) -> const NodeSpec& {
        const auto found = specs.find(id);
        if (found != specs.end()) {
            return found->second;
        }
        const Node* node = findNode(*source, id);
        NodeSpec made;
        if (node != nullptr) {
            made = specOf(base, *source, *node, context);
        } else {
            made.known = false;
        }
        return specs.emplace(id, std::move(made)).first->second;
    };
    const auto pinExec = [&](const std::string& id, const std::string& pin, bool input) {
        const NodeSpec& spec = specFor(id);
        const PinSpec* found = input ? inputPin(spec, pin) : outputPin(spec, pin);
        return found != nullptr && found->exec;
    };
    for (const std::string& id : ids) {
        const Node* node = findNode(*source, id);
        const NodeSpec& spec = specFor(id);
        if (spec.event || node->type == "function.entry" || node->type == "state.entry"
            || node->type == "default.action" || node->type == "macro.entry" || node->type == "tunnel.entry") {
            return refused(context, "reason:collapseEvent");
        }
        if (node->type == "function.return" || node->type == "macro.exit" || node->type == "tunnel.exit"
            || node->type == "state.goto" || node->type == "state.finish" || node->type == "machine.state") {
            return refused(context, "reason:collapseShape");
        }
    }
    std::vector<Wire> internal;
    std::vector<Wire> entries;
    std::vector<Wire> exits;
    std::vector<Wire> dataIn;
    std::vector<Wire> dataOut;
    for (const Wire& wire : source->wires) {
        if (findNode(*source, wire.from.node) == nullptr || findNode(*source, wire.to.node) == nullptr) {
            continue;
        }
        const bool fromIn = chosen.contains(wire.from.node);
        const bool toIn = chosen.contains(wire.to.node);
        if (fromIn && toIn) {
            internal.push_back(wire);
            continue;
        }
        if (fromIn) {
            if (pinExec(wire.from.node, wire.from.pin, false)) {
                exits.push_back(wire);
            } else {
                dataOut.push_back(wire);
            }
        } else if (toIn) {
            if (pinExec(wire.to.node, wire.to.pin, true)) {
                entries.push_back(wire);
            } else {
                dataIn.push_back(wire);
            }
        }
    }
    std::vector<NestPin> inputs;
    std::vector<NestPin> outputs;
    const auto groupOf = [](std::vector<NestPin>& groups, const PinRef& from, bool exec) -> NestPin& {
        for (NestPin& group : groups) {
            if (group.source == from) {
                return group;
            }
        }
        NestPin made;
        made.source = from;
        made.exec = exec;
        made.type = exec ? "exec" : "any";
        groups.push_back(std::move(made));
        return groups.back();
    };
    for (const Wire& wire : entries) {
        groupOf(inputs, wire.from, true).consumers.push_back(wire.to);
    }
    for (const Wire& wire : dataIn) {
        groupOf(inputs, wire.from, false).consumers.push_back(wire.to);
    }
    for (const Wire& wire : exits) {
        groupOf(outputs, wire.from, true).consumers.push_back(wire.to);
    }
    for (const Wire& wire : dataOut) {
        groupOf(outputs, wire.from, false).consumers.push_back(wire.to);
    }
    const auto execCount = [](const std::vector<NestPin>& groups) {
        return static_cast<std::size_t>(
            std::count_if(groups.begin(), groups.end(), [](const NestPin& group) { return group.exec; }));
    };
    if (kind == GraphKind::Macro) {
        if (execCount(inputs) == 0 || execCount(outputs) == 0) {
            return refused(context, "reason:macroShape");
        }
    } else if (execCount(inputs) == 0) {
        return refused(context, "reason:collapseShape");
    }
    double left = 0;
    double top = 0;
    double right = 0;
    double bottom = 0;
    bool bounds = false;
    for (const std::string& id : ids) {
        const Node* node = findNode(*source, id);
        left = bounds ? std::min(left, node->x) : node->x;
        top = bounds ? std::min(top, node->y) : node->y;
        right = bounds ? std::max(right, node->x + widthOf(blueprint.sizes(), id)) : node->x + widthOf(blueprint.sizes(), id);
        bottom = bounds ? std::max(bottom, node->y + heightOf(blueprint.sizes(), id))
                        : node->y + heightOf(blueprint.sizes(), id);
        bounds = true;
    }
    Asset next = base;
    Node placed;
    placed.id = freshId(next, 'n');
    placed.type = kind == GraphKind::Macro ? "call.macro" : "graph.collapsed";
    placed.x = rounded(left);
    placed.y = rounded(top);
    placed.data = Json::object();
    placed.values = Json::object();
    placed.extra = Json::object();
    const std::string placedId = placed.id;
    Graph nested;
    nested.id = freshId(next, kind == GraphKind::Macro ? 'x' : 'y');
    nested.kind = kind;
    nested.owner = kind == GraphKind::Macro ? std::string() : placedId;
    nested.name = uniqueName(nameBase(context, kind == GraphKind::Macro ? "name:macro" : "name:collapsed",
                                      kind == GraphKind::Macro ? "NewMacro" : "Collapsed"),
                             [&next](const std::string& candidate) { return graphNamed(next, candidate); });
    nested.extra = Json::object();
    if (kind == GraphKind::Macro) {
        placed.data["macro"] = nested.id;
    } else {
        placed.data["graph"] = nested.id;
    }
    const std::string nestedId = nested.id;
    next.graphs.push_back(std::move(nested));
    Graph* target = findGraph(next, nestedId);
    const auto paramName = [target](std::string baseName) {
        return uniqueName(std::move(baseName), [target](const std::string& candidate) {
            return std::ranges::any_of(target->inputs, [&candidate](const Param& other) { return other.name == candidate; })
                || std::ranges::any_of(target->outputs, [&candidate](const Param& other) { return other.name == candidate; });
        });
    };
    const auto fillParams = [&](std::vector<NestPin>& groups, bool input) {
        for (NestPin& group : groups) {
            const Node* node = findNode(*source, group.source.node);
            const NodeSpec& spec = specFor(group.source.node);
            const PinSpec* pin = outputPin(spec, group.source.pin);
            std::string type = group.type;
            if (!group.exec) {
                const std::string made =
                    node != nullptr ? resolvedType(base, *source, *node, group.source.pin, context) : std::string();
                type = made.empty() ? "any" : made;
                group.type = type;
            }
            Param param;
            param.id = freshId(next, 'p');
            const std::string baseName =
                group.exec
                    ? nameBase(context, input ? "name:exec" : "name:completed", input ? "Exec" : "Completed")
                    : (pin != nullptr && validName(pin->label) ? pin->label : nameBase(context, "name:param", "argument"));
            param.name = paramName(baseName);
            param.type = type;
            if (!group.exec) {
                param.defaultValue = defaultValue(next, type, &context);
            }
            param.extra = Json::object();
            group.id = param.id;
            if (input) {
                target->inputs.push_back(std::move(param));
            } else {
                target->outputs.push_back(std::move(param));
            }
        }
    };
    fillParams(inputs, true);
    fillParams(outputs, false);
    Graph* canvas = findGraph(next, page);
    for (const std::string& id : ids) {
        const auto found = std::ranges::find_if(canvas->nodes, [&id](const Node& node) { return node.id == id; });
        if (found == canvas->nodes.end()) {
            continue;
        }
        Node moved = std::move(*found);
        canvas->nodes.erase(found);
        target->nodes.push_back(std::move(moved));
    }
    std::erase_if(canvas->wires, [&chosen](const Wire& wire) {
        return chosen.contains(wire.from.node) || chosen.contains(wire.to.node);
    });
    for (const Wire& wire : internal) {
        addWire(*target, wire.from, wire.to);
    }
    Node entryNode;
    entryNode.id = freshId(next, 'n');
    entryNode.type = kind == GraphKind::Macro ? "macro.entry" : "tunnel.entry";
    entryNode.x = rounded(left - 300);
    entryNode.y = rounded(top);
    entryNode.data = Json::object();
    entryNode.values = Json::object();
    entryNode.extra = Json::object();
    const std::string entryId = entryNode.id;
    target->nodes.push_back(std::move(entryNode));
    Node exitNode;
    exitNode.id = freshId(next, 'n');
    exitNode.type = kind == GraphKind::Macro ? "macro.exit" : "tunnel.exit";
    exitNode.x = rounded(right + 200);
    exitNode.y = rounded(bottom - 40);
    exitNode.data = Json::object();
    exitNode.values = Json::object();
    exitNode.extra = Json::object();
    const std::string exitId = exitNode.id;
    target->nodes.push_back(std::move(exitNode));
    for (const NestPin& group : inputs) {
        for (const PinRef& consumer : group.consumers) {
            addWire(*target, PinRef{.node = entryId, .pin = group.id}, consumer);
        }
    }
    for (const NestPin& group : outputs) {
        addWire(*target, group.source, PinRef{.node = exitId, .pin = group.id});
    }
    canvas = findGraph(next, page);
    canvas->nodes.push_back(std::move(placed));
    for (const NestPin& group : inputs) {
        addWire(*canvas, group.source, PinRef{.node = placedId, .pin = group.id});
    }
    for (const NestPin& group : outputs) {
        for (const PinRef& consumer : group.consumers) {
            addWire(*canvas, PinRef{.node = placedId, .pin = group.id}, consumer);
        }
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), placedId, std::string(page));
}

}

Outcome Blueprint::collapseNodes(std::string_view page, const std::vector<std::string>& selection) const
{
    return nestSelection(*this, page, selection, GraphKind::Collapsed);
}

Outcome Blueprint::collapseToMacro(std::string_view page, const std::vector<std::string>& selection) const
{
    return nestSelection(*this, page, selection, GraphKind::Macro);
}

Outcome Blueprint::expandNode(std::string_view node) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refused(context, "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    if (item == nullptr || owner == nullptr) {
        return refused(context, "reason:notFound");
    }
    if (item->type != "graph.collapsed") {
        return refused(context, "reason:notCollapsed");
    }
    const std::string ownerId = owner->id;
    const std::string nestedId = dataText(*item, "graph");
    const Graph* nested = findGraph(asset(), nestedId);
    if (nested == nullptr || nested->kind != GraphKind::Collapsed) {
        return refused(context, "reason:notCollapsed");
    }
    const Node* entry = nullptr;
    const Node* exit = nullptr;
    for (const Node& each : nested->nodes) {
        if (entry == nullptr && each.type == "tunnel.entry") {
            entry = &each;
        } else if (exit == nullptr && each.type == "tunnel.exit") {
            exit = &each;
        }
    }
    std::map<std::string, std::vector<PinRef>, std::less<>> entryTargets;
    std::map<std::string, std::vector<PinRef>, std::less<>> exitSources;
    std::vector<Wire> internal;
    for (const Wire& wire : nested->wires) {
        if (entry != nullptr && wire.from.node == entry->id) {
            entryTargets[wire.from.pin].push_back(wire.to);
            continue;
        }
        if (exit != nullptr && wire.to.node == exit->id) {
            exitSources[wire.to.pin].push_back(wire.from);
            continue;
        }
        if (entry != nullptr && wire.to.node == entry->id) {
            continue;
        }
        if (exit != nullptr && wire.from.node == exit->id) {
            continue;
        }
        internal.push_back(wire);
    }
    std::vector<Node> moved;
    std::set<std::string, std::less<>> movedIds;
    for (const Node& each : nested->nodes) {
        if (each.type == "tunnel.entry" || each.type == "tunnel.exit") {
            continue;
        }
        movedIds.insert(each.id);
        moved.push_back(each);
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, ownerId);
    std::vector<Wire> incoming;
    std::vector<Wire> outgoing;
    for (const Wire& wire : canvas->wires) {
        if (wire.to.node == node) {
            incoming.push_back(wire);
        } else if (wire.from.node == node) {
            outgoing.push_back(wire);
        }
    }
    std::erase_if(canvas->nodes, [node](const Node& each) { return each.id == node; });
    std::erase_if(canvas->wires, [node](const Wire& wire) {
        return wire.from.node == node || wire.to.node == node;
    });
    for (const Node& each : moved) {
        canvas->nodes.push_back(each);
    }
    for (const Wire& wire : internal) {
        addWire(*canvas, wire.from, wire.to);
    }
    for (const Wire& wire : incoming) {
        const auto found = entryTargets.find(wire.to.pin);
        if (found == entryTargets.end()) {
            continue;
        }
        for (const PinRef& target : found->second) {
            if (movedIds.contains(target.node)) {
                addWire(*canvas, wire.from, target);
            }
        }
    }
    for (const Wire& wire : outgoing) {
        const auto found = exitSources.find(wire.from.pin);
        if (found == exitSources.end()) {
            continue;
        }
        for (const PinRef& source : found->second) {
            if (movedIds.contains(source.node)) {
                addWire(*canvas, source, wire.to);
            }
        }
    }
    std::erase_if(next.graphs, [&nestedId](const Graph& graph) { return graph.id == nestedId; });
    return outcome(std::make_shared<const Asset>(std::move(next)), {}, ownerId);
}

Outcome Blueprint::move(std::string_view page, const std::vector<std::string>& selection, double dx, double dy) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    if (findGraph(asset(), page) == nullptr) {
        return refused(context(), "reason:notFound");
    }
    const double stepX = rounded(dx);
    const double stepY = rounded(dy);
    if (stepX == 0 && stepY == 0) {
        return outcome(nullptr, {}, std::string(page));
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, page);
    bool any = false;
    for (const std::string& key : selection) {
        if (Node* node = findNode(*canvas, key); node != nullptr) {
            node->x = rounded(node->x + stepX);
            node->y = rounded(node->y + stepY);
            any = true;
            continue;
        }
        for (Comment& comment : canvas->comments) {
            if (comment.id == key) {
                comment.x = rounded(comment.x + stepX);
                comment.y = rounded(comment.y + stepY);
                any = true;
            }
        }
    }
    if (!any) {
        return outcome(nullptr, {}, std::string(page));
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), {}, std::string(page));
}

Outcome Blueprint::addComment(std::string_view page, const std::vector<std::string>& selection) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* source = findGraph(asset(), page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    double left = 0;
    double top = 0;
    double right = 0;
    double bottom = 0;
    bool bounds = false;
    for (const std::string& key : selection) {
        const Node* node = findNode(*source, key);
        if (node == nullptr) {
            continue;
        }
        const double width = widthOf(sizes(), node->id);
        const double height = heightOf(sizes(), node->id);
        left = bounds ? std::min(left, node->x) : node->x;
        top = bounds ? std::min(top, node->y) : node->y;
        right = bounds ? std::max(right, node->x + width) : node->x + width;
        bottom = bounds ? std::max(bottom, node->y + height) : node->y + height;
        bounds = true;
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, page);
    Comment comment;
    comment.id = freshId(next, 'c');
    if (bounds) {
        comment.x = rounded(left - 24);
        comment.y = rounded(top - 24 - 30);
        comment.width = rounded(right - left + 48);
        comment.height = rounded(bottom - top + 48 + 30);
    } else {
        comment.x = 40;
        comment.y = 40;
        comment.width = 320;
        comment.height = 200;
    }
    comment.title = nameBase(context(), "title:comment", "Comment");
    comment.color = "neutral";
    comment.extra = Json::object();
    const std::string id = comment.id;
    canvas->comments.push_back(std::move(comment));
    return outcome(std::make_shared<const Asset>(std::move(next)), id, std::string(page));
}

Outcome Blueprint::editComment(std::string_view page, std::string_view key, const nlohmann::json& changes) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* source = findGraph(asset(), page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    bool exists = false;
    for (const Comment& comment : source->comments) {
        if (comment.id == key) {
            exists = true;
        }
    }
    if (!exists) {
        return refused(context(), "reason:notFound");
    }
    if (!changes.is_object()) {
        return outcome(nullptr, std::string(key), std::string(page));
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, page);
    Comment* comment = nullptr;
    for (Comment& candidate : canvas->comments) {
        if (candidate.id == key) {
            comment = &candidate;
        }
    }
    if (comment == nullptr) {
        return refused(context(), "reason:notFound");
    }
    if (const auto title = changes.find("title"); title != changes.end() && title->is_string()) {
        comment->title = title->get<std::string>();
        if (comment->extra.is_object()) {
            comment->extra.erase("titleKey");
            comment->extra.erase("titleName");
        }
    }
    if (const auto color = changes.find("color"); color != changes.end() && color->is_string()) {
        comment->color = color->get<std::string>();
    }
    for (const auto& [name, field] : {std::pair{"x", &comment->x}, std::pair{"y", &comment->y},
                                      std::pair{"width", &comment->width}, std::pair{"height", &comment->height}}) {
        if (const auto value = changes.find(name); value != changes.end() && value->is_number()) {
            *field = rounded(value->get<double>());
        }
    }
    comment->width = std::max(comment->width, 80.0);
    comment->height = std::max(comment->height, 60.0);
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(key), std::string(page));
}

Outcome Blueprint::addReroute(std::string_view page, std::string_view wire, double x, double y) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* source = findGraph(asset(), page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    const std::optional<Wire> found = findWireIn(*source, wire);
    if (!found) {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, page);
    Node reroute;
    reroute.id = freshId(next, 'n');
    reroute.type = "reroute";
    reroute.x = rounded(x);
    reroute.y = rounded(y);
    reroute.extra = Json::object();
    const std::string id = reroute.id;
    canvas->nodes.push_back(std::move(reroute));
    eraseWire(*canvas, *found);
    addWire(*canvas, found->from, PinRef{.node = id, .pin = "in"});
    addWire(*canvas, PinRef{.node = id, .pin = "out"}, found->to);
    return outcome(std::make_shared<const Asset>(std::move(next)), id, std::string(page));
}

Outcome Blueprint::align(std::string_view page, const std::vector<std::string>& keys, std::string_view mode) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* source = findGraph(asset(), page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    std::vector<const Node*> chosen;
    for (const std::string& key : keys) {
        if (const Node* node = findNode(*source, key); node != nullptr) {
            chosen.push_back(node);
        }
    }
    if (chosen.size() < 2) {
        return outcome(nullptr, {}, std::string(page));
    }
    const Sizes& measured = sizes();
    Asset next = asset();
    Graph* canvas = findGraph(next, page);
    if (mode == "distributeH" || mode == "distributeV") {
        const bool horizontal = mode == "distributeH";
        std::ranges::stable_sort(chosen, [horizontal](const Node* left, const Node* right) {
            if (horizontal) {
                return left->x != right->x ? left->x < right->x : left->y < right->y;
            }
            return left->y != right->y ? left->y < right->y : left->x < right->x;
        });
        const double start = horizontal ? chosen.front()->x : chosen.front()->y;
        const double end = horizontal ? chosen.back()->x + widthOf(measured, chosen.back()->id)
                                      : chosen.back()->y + heightOf(measured, chosen.back()->id);
        double total = 0;
        for (const Node* node : chosen) {
            total += horizontal ? widthOf(measured, node->id) : heightOf(measured, node->id);
        }
        const double gap = (end - start - total) / static_cast<double>(chosen.size() - 1);
        double at = start;
        for (const Node* node : chosen) {
            Node* target = findNode(*canvas, node->id);
            const double size = horizontal ? widthOf(measured, node->id) : heightOf(measured, node->id);
            if (horizontal) {
                target->x = rounded(at);
            } else {
                target->y = rounded(at);
            }
            at += size + gap;
        }
        return outcome(std::make_shared<const Asset>(std::move(next)), {}, std::string(page));
    }
    double edge = 0;
    bool first = true;
    for (const Node* node : chosen) {
        double value = 0;
        if (mode == "left") {
            value = node->x;
        } else if (mode == "right") {
            value = node->x + widthOf(measured, node->id);
        } else if (mode == "top") {
            value = node->y;
        } else if (mode == "bottom") {
            value = node->y + heightOf(measured, node->id);
        } else {
            return refused(context(), "reason:notFound");
        }
        edge = first ? value : (mode == "right" || mode == "bottom" ? std::max(edge, value) : std::min(edge, value));
        first = false;
    }
    for (const Node* node : chosen) {
        Node* target = findNode(*canvas, node->id);
        if (mode == "left") {
            target->x = rounded(edge);
        } else if (mode == "right") {
            target->x = rounded(edge - widthOf(measured, node->id));
        } else if (mode == "top") {
            target->y = rounded(edge);
        } else {
            target->y = rounded(edge - heightOf(measured, node->id));
        }
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), {}, std::string(page));
}

Outcome Blueprint::arrange(std::string_view page) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Asset& base = asset();
    const Graph* source = findGraph(base, page);
    if (source == nullptr) {
        return refused(context(), "reason:notFound");
    }
    if (source->nodes.empty()) {
        return outcome(nullptr, {}, std::string(page));
    }
    Asset next = base;
    Graph* canvas = findGraph(next, page);
    std::map<std::string, NodeSpec, std::less<>> specs;
    const auto specFor = [&](const std::string& id) -> const NodeSpec& {
        const auto found = specs.find(id);
        if (found != specs.end()) {
            return found->second;
        }
        const Node* node = findNode(*source, id);
        NodeSpec made;
        if (node != nullptr) {
            made = specOf(base, *source, *node, context());
        } else {
            made.known = false;
        }
        return specs.emplace(id, std::move(made)).first->second;
    };
    constexpr double kGap = 80;
    constexpr double kStackGap = 40;
    constexpr double kRowGap = 120;
    constexpr double kBandGap = 30;
    if (canvas->kind == GraphKind::Machine) {
        double widest = 0;
        double tallest = 0;
        for (const Node& node : canvas->nodes) {
            if (node.type != "machine.state") {
                continue;
            }
            widest = std::max(widest, widthOf(sizes(), node.id));
            tallest = std::max(tallest, heightOf(sizes(), node.id));
        }
        int column = 0;
        int row = 0;
        for (Node& node : canvas->nodes) {
            if (node.type != "machine.state") {
                continue;
            }
            node.x = 40 + static_cast<double>(column) * (widest + kGap);
            node.y = 40 + static_cast<double>(row) * (tallest + kGap);
            if (++column == 4) {
                column = 0;
                ++row;
            }
        }
    } else {
        std::map<std::string, std::vector<std::string>, std::less<>> following;
        std::map<std::string, std::vector<std::string>, std::less<>> consumers;
        for (const Wire& wire : source->wires) {
            if (findNode(*source, wire.from.node) == nullptr || findNode(*source, wire.to.node) == nullptr) {
                continue;
            }
            const NodeSpec& fromSpec = specFor(wire.from.node);
            const NodeSpec& toSpec = specFor(wire.to.node);
            const PinSpec* outPin = outputPin(fromSpec, wire.from.pin);
            const PinSpec* inPin = inputPin(toSpec, wire.to.pin);
            if (outPin != nullptr && inPin != nullptr && outPin->exec && inPin->exec) {
                following[wire.from.node].push_back(wire.to.node);
            }
            if (wire.from.node != wire.to.node) {
                consumers[wire.from.node].push_back(wire.to.node);
            }
        }
        struct Spot {
            std::size_t row = 0;
            int column = 0;
            int layer = 0;
        };
        std::map<std::string, Spot, std::less<>> spots;
        std::map<std::string, std::string, std::less<>> pureConsumer;
        using Columns = std::map<int, std::vector<std::string>, std::less<>>;
        std::vector<Columns> rows;
        for (const Node& root : source->nodes) {
            const bool eventRoot = root.type == "event.load" || root.type == "event.key" || root.type == "event.control"
                                || root.type == "event.api" || root.type == "event.custom" || root.type == "event.task"
                                || root.type == "event.codeDispatcher" || root.type == "event.ready"
                                || root.type == "event.override" || root.type == "function.entry"
                                || root.type == "state.entry";
            if (!eventRoot || spots.contains(root.id)) {
                continue;
            }
            std::map<std::string, int, std::less<>> depth;
            std::vector<std::string> queue{root.id};
            depth[root.id] = 0;
            std::set<std::string, std::less<>> seen{root.id};
            for (std::size_t at = 0; at < queue.size(); ++at) {
                const std::string current = queue[at];
                const auto nexts = following.find(current);
                if (nexts == following.end()) {
                    continue;
                }
                for (const std::string& follower : nexts->second) {
                    const int step = depth[current] + 1;
                    const auto known = depth.find(follower);
                    if (known == depth.end() || known->second < step) {
                        depth[follower] = step;
                    }
                    if (seen.insert(follower).second) {
                        queue.push_back(follower);
                    }
                }
            }
            Columns columns;
            const std::size_t row = rows.size();
            for (const Node& node : source->nodes) {
                const auto at = depth.find(node.id);
                if (at == depth.end() || spots.contains(node.id)) {
                    continue;
                }
                spots[node.id] = Spot{.row = row, .column = at->second, .layer = 0};
                columns[at->second].push_back(node.id);
            }
            rows.push_back(std::move(columns));
        }
        bool grew = true;
        while (grew) {
            grew = false;
            for (const Node& node : source->nodes) {
                if (spots.contains(node.id) || !specFor(node.id).pure) {
                    continue;
                }
                const auto list = consumers.find(node.id);
                if (list == consumers.end()) {
                    continue;
                }
                for (const std::string& consumer : list->second) {
                    const auto owner = spots.find(consumer);
                    if (owner == spots.end()) {
                        continue;
                    }
                    spots[node.id] = Spot{.row = owner->second.row, .column = owner->second.column,
                                          .layer = owner->second.layer + 1};
                    pureConsumer[node.id] = consumer;
                    grew = true;
                    break;
                }
            }
        }
        std::vector<std::map<int, Columns, std::less<>>> bands(rows.size());
        for (const Node& node : source->nodes) {
            const auto at = spots.find(node.id);
            if (at == spots.end() || at->second.layer == 0) {
                continue;
            }
            bands[at->second.row][at->second.layer][at->second.column].push_back(node.id);
        }
        double rowTop = 40;
        double widestRow = 0;
        for (std::size_t index = 0; index < rows.size(); ++index) {
            std::map<int, double, std::less<>> columnWidth;
            std::map<int, std::map<int, double, std::less<>>, std::less<>> bandWidth;
            int lastColumn = 0;
            for (const auto& [column, ids] : rows[index]) {
                lastColumn = std::max(lastColumn, column);
                for (const std::string& id : ids) {
                    columnWidth[column] = std::max(columnWidth[column], widthOf(sizes(), id));
                }
            }
            for (const auto& [layer, byColumn] : bands[index]) {
                for (const auto& [column, ids] : byColumn) {
                    lastColumn = std::max(lastColumn, column);
                    for (const std::string& id : ids) {
                        bandWidth[layer][column] = std::max(bandWidth[layer][column], widthOf(sizes(), id));
                    }
                }
            }
            std::map<int, double, std::less<>> columnLeft;
            std::map<int, std::map<int, double, std::less<>>, std::less<>> bandLeft;
            double cursor = 40;
            for (int column = 0; column <= lastColumn; ++column) {
                for (auto layer = bandWidth.rbegin(); layer != bandWidth.rend(); ++layer) {
                    const auto found = layer->second.find(column);
                    if (found == layer->second.end()) {
                        continue;
                    }
                    bandLeft[layer->first][column] = cursor;
                    cursor += found->second + kGap;
                }
                columnLeft[column] = cursor;
                cursor += columnWidth[column] + kGap;
            }
            double bottom = rowTop;
            for (const auto& [column, ids] : rows[index]) {
                double top = rowTop;
                for (const std::string& id : ids) {
                    const double height = heightOf(sizes(), id);
                    Node* node = findNode(*canvas, id);
                    node->x = rounded(columnLeft[column]);
                    node->y = rounded(top);
                    bottom = std::max(bottom, top + height);
                    top += height + kStackGap;
                }
            }
            for (const auto& [layer, byColumn] : bands[index]) {
                for (const auto& [column, ids] : byColumn) {
                    std::vector<std::string> order = ids;
                    std::ranges::stable_sort(order, [&](const std::string& left, const std::string& right) {
                        return findNode(*canvas, pureConsumer[left])->y < findNode(*canvas, pureConsumer[right])->y;
                    });
                    double top = rowTop;
                    for (const std::string& id : order) {
                        const Node* consumer = findNode(*canvas, pureConsumer[id]);
                        const double height = heightOf(sizes(), id);
                        const double at = std::max(consumer->y, top);
                        Node* node = findNode(*canvas, id);
                        node->x = rounded(bandLeft[layer][column]);
                        node->y = rounded(at);
                        bottom = std::max(bottom, at + height);
                        top = at + height + kBandGap;
                    }
                }
            }
            double right = 0;
            for (const Node& node : source->nodes) {
                const auto at = spots.find(node.id);
                if (at == spots.end() || at->second.row != index) {
                    continue;
                }
                right = std::max(right, findNode(*canvas, node.id)->x + widthOf(sizes(), node.id));
            }
            widestRow = std::max(widestRow, right - 40);
            rowTop = rounded(bottom + kRowGap);
        }
        const double limit = std::max(1600.0, widestRow);
        double left = 40;
        double top = rowTop;
        double tallest = 0;
        bool filled = false;
        for (const Node& node : source->nodes) {
            if (spots.contains(node.id)) {
                continue;
            }
            const double width = widthOf(sizes(), node.id);
            const double height = heightOf(sizes(), node.id);
            if (filled && left + width - 40 > limit) {
                left = 40;
                top = rounded(top + tallest + kGap);
                tallest = 0;
                filled = false;
            }
            Node* moved = findNode(*canvas, node.id);
            moved->x = rounded(left);
            moved->y = rounded(top);
            left += width + kGap;
            tallest = std::max(tallest, height);
            filled = true;
        }
    }
    for (Comment& comment : canvas->comments) {
        double left = 0;
        double top = 0;
        double right = 0;
        double bottom = 0;
        bool first = true;
        for (const Node& node : source->nodes) {
            if (node.x + widthOf(sizes(), node.id) < comment.x || node.x > comment.x + comment.width
                || node.y + heightOf(sizes(), node.id) < comment.y || node.y > comment.y + comment.height) {
                continue;
            }
            const Node* moved = findNode(*canvas, node.id);
            left = first ? moved->x : std::min(left, moved->x);
            top = first ? moved->y : std::min(top, moved->y);
            right = first ? moved->x + widthOf(sizes(), node.id) : std::max(right, moved->x + widthOf(sizes(), node.id));
            bottom = first ? moved->y + heightOf(sizes(), node.id) : std::max(bottom, moved->y + heightOf(sizes(), node.id));
            first = false;
        }
        if (first) {
            continue;
        }
        comment.x = rounded(left - 24);
        comment.y = rounded(top - 24 - 30);
        comment.width = rounded(right - left + 48);
        comment.height = rounded(bottom - top + 48 + 30);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), {}, std::string(page));
}

Outcome Blueprint::addState(std::string_view page, double x, double y) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* machine = findGraph(asset(), page);
    if (machine == nullptr || machine->kind != GraphKind::Machine) {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    const std::string machineId = machine->id;
    std::string stateName = uniqueName(nameBase(context(), "name:state", "NewState"), [&next, &machineId](const std::string& candidate) {
        return stateNamed(next, machineId, candidate);
    });
    Graph state;
    state.id = freshId(next, 's');
    state.kind = GraphKind::State;
    state.machine = machineId;
    state.name = std::move(stateName);
    state.extra = Json::object();
    Node entry;
    entry.id = freshId(next, 'n');
    entry.type = "state.entry";
    entry.x = 40;
    entry.y = 60;
    entry.extra = Json::object();
    state.nodes.push_back(std::move(entry));
    const std::string stateId = state.id;
    next.graphs.push_back(std::move(state));
    Graph* canvas = findGraph(next, machineId);
    bool startTaken = false;
    for (const Node& node : canvas->nodes) {
        if (node.type == "machine.state" && node.data.is_object() && node.data.value("start", false)) {
            startTaken = true;
        }
    }
    Node stateNode;
    stateNode.id = freshId(next, 'n');
    stateNode.type = "machine.state";
    stateNode.x = rounded(x);
    stateNode.y = rounded(y);
    stateNode.data = Json::object();
    stateNode.data["state"] = stateId;
    stateNode.data["start"] = !startTaken;
    stateNode.extra = Json::object();
    const std::string id = stateNode.id;
    canvas->nodes.push_back(std::move(stateNode));
    return outcome(std::make_shared<const Asset>(std::move(next)), id, machineId);
}

Outcome Blueprint::connectStates(std::string_view from, std::string_view to) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Graph* other = nullptr;
    const Node* first = findNode(asset(), from, &owner);
    const Node* second = findNode(asset(), to, &other);
    if (first == nullptr || second == nullptr || owner == nullptr || owner != other
        || owner->kind != GraphKind::Machine) {
        return refused(context(), "reason:notFound");
    }
    if (first->type != "machine.state" || second->type != "machine.state") {
        return refused(context(), "reason:notFound");
    }
    if (wireExists(*owner, PinRef{.node = std::string(from), .pin = "out"},
                   PinRef{.node = std::string(to), .pin = "in"})) {
        return refused(context(), "reason:transitionExists");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    addWire(*canvas, PinRef{.node = std::string(from), .pin = "out"}, PinRef{.node = std::string(to), .pin = "in"});
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(to), owner->id);
}

Outcome Blueprint::setTransitionLabel(std::string_view wire, std::string_view text) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const std::optional<PinRef> from = wireFrom(wire);
    const std::optional<PinRef> to = wireTo(wire);
    if (!from || !to) {
        return refused(context(), "reason:notFound");
    }
    const Graph* owner = nullptr;
    const Node* source = findNode(asset(), from->node, &owner);
    const Node* target = findNode(asset(), to->node, nullptr);
    if (source == nullptr || target == nullptr || owner == nullptr || source->type != "machine.state"
        || target->type != "machine.state") {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    for (Wire& candidate : canvas->wires) {
        if (candidate.from == *from && candidate.to == *to) {
            if (candidate.label == text) {
                return outcome(nullptr, {}, owner->id);
            }
            candidate.label = std::string(text);
            return outcome(std::make_shared<const Asset>(std::move(next)), {}, owner->id);
        }
    }
    return refused(context(), "reason:notFound");
}

Outcome Blueprint::renameState(std::string_view node, std::string_view name) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    if (item == nullptr || owner == nullptr || item->type != "machine.state") {
        return refused(context(), "reason:notFound");
    }
    if (!validName(name)) {
        return refuse(filled(labelText(context(), "reason:stateName"), name));
    }
    const std::string stateId = dataText(*item, "state");
    const Graph* state = findGraph(asset(), stateId);
    if (state == nullptr) {
        return refused(context(), "reason:notFound");
    }
    if (state->name == name) {
        return outcome(nullptr, std::string(node), owner->id);
    }
    if (stateNamed(asset(), owner->id, name)) {
        return refuse(filled(labelText(context(), "reason:stateTaken"), name));
    }
    Asset next = asset();
    Graph* renamed = findGraph(next, stateId);
    renamed->name = std::string(name);
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(node), owner->id);
}

Outcome Blueprint::setStart(std::string_view node) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    const Graph* owner = nullptr;
    const Node* item = findNode(asset(), node, &owner);
    if (item == nullptr || owner == nullptr || owner->kind != GraphKind::Machine
        || item->type != "machine.state") {
        return refused(context(), "reason:notFound");
    }
    Asset next = asset();
    Graph* canvas = findGraph(next, owner->id);
    bool any = false;
    for (Node& candidate : canvas->nodes) {
        if (candidate.type != "machine.state") {
            continue;
        }
        if (!candidate.data.is_object()) {
            candidate.data = Json::object();
        }
        const bool wanted = candidate.id == node;
        const bool current = candidate.data.value("start", false);
        if (current != wanted) {
            candidate.data["start"] = wanted;
            any = true;
        }
    }
    if (!any) {
        return outcome(nullptr, std::string(node), owner->id);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)), std::string(node), owner->id);
}

Outcome Blueprint::renameControl(std::string_view from, std::string_view to) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    if (from.empty() || to.empty() || from == to) {
        return outcome(nullptr);
    }
    Asset next = asset();
    const std::string prefix = "controls." + std::string(from) + ".";
    bool any = false;
    if (next.control == from) {
        next.control = std::string(to);
        any = true;
    }
    for (Graph& canvas : next.graphs) {
        for (Node& node : canvas.nodes) {
            if (!node.data.is_object()) {
                continue;
            }
            if (const auto control = node.data.find("control");
                control != node.data.end() && control->is_string() && control->get<std::string>() == from) {
                *control = std::string(to);
                any = true;
            }
            if (const auto member = node.data.find("member"); member != node.data.end() && member->is_string()) {
                const std::string current = member->get<std::string>();
                if (current.starts_with(prefix)) {
                    *member = "controls." + std::string(to) + "." + current.substr(prefix.size());
                    any = true;
                }
            }
        }
    }
    if (!any) {
        return outcome(nullptr);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)));
}

Outcome Blueprint::removeControlUses(std::string_view control) const
{
    if (context().readOnly) {
        return refused(context(), "reason:readOnly");
    }
    if (control.empty()) {
        return outcome(nullptr);
    }
    const std::string prefix = "controls." + std::string(control) + ".";
    Asset next = asset();
    bool any = false;
    for (Graph& canvas : next.graphs) {
        std::vector<std::string> ids;
        for (const Node& node : canvas.nodes) {
            if (!node.data.is_object()) {
                continue;
            }
            bool uses = false;
            if (const auto found = node.data.find("control");
                found != node.data.end() && found->is_string() && found->get<std::string>() == control) {
                uses = true;
            }
            if (const auto member = node.data.find("member"); member != node.data.end() && member->is_string()
                && member->get<std::string>().starts_with(prefix)) {
                uses = true;
            }
            if (uses) {
                ids.push_back(node.id);
            }
        }
        if (!ids.empty()) {
            removeNodes(next, canvas, ids, context(), false);
            any = true;
        }
    }
    if (!any) {
        return outcome(nullptr);
    }
    return outcome(std::make_shared<const Asset>(std::move(next)));
}

}
