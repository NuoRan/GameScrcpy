#include "gs/bp/Asset.h"

#include "CodeTypes.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <set>
#include <utility>

namespace gs::bp {

namespace {

using Json = nlohmann::json;

constexpr std::string_view kFormatText = "gamescrcpy.blueprint";

class Fields
{
public:
    Fields(const Json& object, std::string& error) noexcept : m_object(object), m_error(error) {}

    [[nodiscard]] bool failed() const noexcept { return !m_error.empty(); }

    [[nodiscard]] std::string text(std::string_view key, std::string fallback = {}) const
    {
        const auto found = m_object.find(std::string(key));
        if (found == m_object.end()) {
            return fallback;
        }
        if (!found->is_string()) {
            reject(key, "a string");
            return fallback;
        }
        return found->get<std::string>();
    }

    [[nodiscard]] bool boolean(std::string_view key, bool fallback) const
    {
        const auto found = m_object.find(std::string(key));
        if (found == m_object.end()) {
            return fallback;
        }
        if (!found->is_boolean()) {
            reject(key, "true or false");
            return fallback;
        }
        return found->get<bool>();
    }

    [[nodiscard]] double number(std::string_view key, double fallback) const
    {
        const auto found = m_object.find(std::string(key));
        if (found == m_object.end()) {
            return fallback;
        }
        if (!found->is_number()) {
            reject(key, "a number");
            return fallback;
        }
        return found->get<double>();
    }

    [[nodiscard]] Json value(std::string_view key) const
    {
        const auto found = m_object.find(std::string(key));
        return found == m_object.end() ? Json() : *found;
    }

    [[nodiscard]] Json object(std::string_view key) const
    {
        const auto found = m_object.find(std::string(key));
        if (found == m_object.end()) {
            return Json::object();
        }
        if (!found->is_object()) {
            reject(key, "an object");
            return Json::object();
        }
        return *found;
    }

    [[nodiscard]] std::vector<Json> list(std::string_view key) const
    {
        const auto found = m_object.find(std::string(key));
        if (found == m_object.end()) {
            return {};
        }
        if (!found->is_array()) {
            reject(key, "a list");
            return {};
        }
        std::vector<Json> items;
        items.reserve(found->size());
        for (const Json& item : *found) {
            items.push_back(item);
        }
        return items;
    }

    [[nodiscard]] Json extras(std::initializer_list<std::string_view> known) const
    {
        Json kept = Json::object();
        for (const auto& [key, value] : m_object.items()) {
            const auto match = std::find(known.begin(), known.end(), std::string_view(key));
            if (match == known.end()) {
                kept[key] = value;
            }
        }
        return kept;
    }

    void reject(std::string_view key, std::string_view wanted) const
    {
        if (m_error.empty()) {
            m_error = "member \"" + std::string(key) + "\" must be " + std::string(wanted);
        }
    }

private:
    const Json& m_object;
    std::string& m_error;
};

class Ids
{
public:
    void add(std::string_view id, std::string& error)
    {
        if (id.empty()) {
            if (error.empty()) {
                error = "an id is empty";
            }
            return;
        }
        if (!m_seen.insert(std::string(id)).second && error.empty()) {
            error = "duplicate id \"" + std::string(id) + "\"";
        }
    }

private:
    std::set<std::string, std::less<>> m_seen;
};

bool readParam(const Json& item, Param& param, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a parameter must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    param.id = fields.text("id");
    param.name = fields.text("name");
    param.type = fields.text("type");
    param.defaultValue = fields.value("default");
    param.extra = fields.extras({"id", "name", "type", "default"});
    return !fields.failed();
}

bool readVariable(const Json& item, Variable& variable, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a variable must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    variable.id = fields.text("id");
    variable.name = fields.text("name");
    variable.type = fields.text("type");
    variable.defaultValue = fields.value("default");
    variable.category = fields.text("category");
    variable.description = fields.text("description");
    variable.keep = fields.boolean("keep", false);
    variable.editable = fields.boolean("editable", false);
    variable.isPublic = fields.boolean("public", false);
    variable.extra = fields.extras(
        {"id", "name", "type", "default", "category", "description", "keep", "editable", "public"});
    return !fields.failed();
}

bool readStruct(const Json& item, StructDef& shape, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a struct must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    shape.id = fields.text("id");
    shape.name = fields.text("name");
    for (const Json& field : fields.list("fields")) {
        Param made;
        if (readParam(field, made, error)) {
            shape.fields.push_back(std::move(made));
        }
    }
    shape.extra = fields.extras({"id", "name", "fields"});
    return !fields.failed();
}

bool readEnum(const Json& item, EnumDef& choices, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "an enum must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    choices.id = fields.text("id");
    choices.name = fields.text("name");
    const auto found = item.find("options");
    if (found != item.end()) {
        if (!found->is_array()) {
            fields.reject("options", "a list of texts");
        } else {
            for (const Json& option : *found) {
                if (!option.is_string()) {
                    fields.reject("options", "a list of texts");
                    break;
                }
                choices.options.push_back(option.get<std::string>());
            }
        }
    }
    choices.extra = fields.extras({"id", "name", "options"});
    return !fields.failed();
}

bool readDispatcher(const Json& item, Dispatcher& dispatcher, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "an event dispatcher must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    dispatcher.id = fields.text("id");
    dispatcher.name = fields.text("name");
    for (const Json& param : fields.list("params")) {
        Param made;
        if (readParam(param, made, error)) {
            dispatcher.params.push_back(std::move(made));
        }
    }
    dispatcher.isPublic = fields.boolean("public", false);
    dispatcher.extra = fields.extras({"id", "name", "params", "public"});
    return !fields.failed();
}

bool readPinRef(const Json& item, PinRef& ref, std::string& error)
{
    if (!item.is_array() || item.size() != 2 || !item[0].is_string() || !item[1].is_string()) {
        if (error.empty()) {
            error = "a wire end must be a list of a node and a pin";
        }
        return false;
    }
    ref.node = item[0].get<std::string>();
    ref.pin = item[1].get<std::string>();
    return true;
}

bool readNode(const Json& item, Node& node, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a node must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    node.id = fields.text("id");
    node.type = fields.text("type");
    node.x = fields.number("x", 0);
    node.y = fields.number("y", 0);
    node.data = fields.object("data");
    node.values = fields.object("values");
    node.comment = fields.text("comment");
    node.extra = fields.extras({"id", "type", "x", "y", "data", "values", "comment"});
    return !fields.failed();
}

bool readWire(const Json& item, Wire& wire, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a wire must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    const auto from = item.find("from");
    if (from != item.end()) {
        readPinRef(*from, wire.from, error);
    } else if (error.empty()) {
        error = "a wire needs \"from\"";
    }
    const auto to = item.find("to");
    if (to != item.end()) {
        readPinRef(*to, wire.to, error);
    } else if (error.empty()) {
        error = "a wire needs \"to\"";
    }
    wire.label = fields.text("label");
    wire.extra = fields.extras({"from", "to", "label"});
    return !fields.failed();
}

bool readComment(const Json& item, Comment& box, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a comment must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    box.id = fields.text("id");
    box.x = fields.number("x", 0);
    box.y = fields.number("y", 0);
    box.width = fields.number("width", 0);
    box.height = fields.number("height", 0);
    box.title = fields.text("title");
    box.color = fields.text("color", "neutral");
    box.extra = fields.extras({"id", "x", "y", "width", "height", "title", "color"});
    return !fields.failed();
}

bool readGraph(const Json& item, Graph& graph, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "a graph must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    graph.id = fields.text("id");
    const std::string kindText = fields.text("kind", "event");
    const std::optional<GraphKind> kind = graphKindNamed(kindText);
    if (!kind) {
        if (error.empty()) {
            error = "graph \"" + graph.id + "\" has the unknown kind \"" + kindText + "\"";
        }
        return false;
    }
    graph.kind = *kind;
    graph.name = fields.text("name");
    graph.owner = fields.text("owner");
    graph.machine = fields.text("machine");
    graph.interfaceName = fields.text("interface");
    graph.isPublic = fields.boolean("public", false);
    graph.pure = fields.boolean("pure", false);
    graph.category = fields.text("category");
    graph.description = fields.text("description");
    for (const Json& param : fields.list("inputs")) {
        Param made;
        if (readParam(param, made, error)) {
            graph.inputs.push_back(std::move(made));
        }
    }
    for (const Json& param : fields.list("outputs")) {
        Param made;
        if (readParam(param, made, error)) {
            graph.outputs.push_back(std::move(made));
        }
    }
    for (const Json& local : fields.list("locals")) {
        Variable made;
        if (readVariable(local, made, error)) {
            graph.locals.push_back(std::move(made));
        }
    }
    for (const Json& node : fields.list("nodes")) {
        Node made;
        if (readNode(node, made, error)) {
            graph.nodes.push_back(std::move(made));
        }
    }
    for (const Json& wire : fields.list("wires")) {
        Wire made;
        if (readWire(wire, made, error)) {
            graph.wires.push_back(std::move(made));
        }
    }
    for (const Json& box : fields.list("comments")) {
        Comment made;
        if (readComment(box, made, error)) {
            graph.comments.push_back(std::move(made));
        }
    }
    graph.extra =
        fields.extras({"id", "kind", "name", "owner", "machine", "interface", "public", "pure", "category",
                       "description", "inputs", "outputs", "locals", "nodes", "wires", "comments"});
    return !fields.failed();
}

bool readComponent(const Json& item, ComponentInfo& info, std::string& error)
{
    if (!item.is_object()) {
        if (error.empty()) {
            error = "component must be an object";
        }
        return false;
    }
    const Fields fields(item, error);
    info.name = fields.text("name");
    info.description = fields.text("description");
    info.icon = fields.text("icon");
    info.category = fields.text("category");
    info.base = fields.text("base");
    info.extra = fields.extras({"name", "description", "icon", "category", "base"});
    return !fields.failed();
}

void collectAssetIds(const Asset& asset, Ids& ids, std::string& error)
{
    for (const Variable& variable : asset.variables) {
        ids.add(variable.id, error);
    }
    for (const StructDef& shape : asset.structs) {
        ids.add(shape.id, error);
        for (const Param& field : shape.fields) {
            ids.add(field.id, error);
        }
    }
    for (const EnumDef& choices : asset.enums) {
        ids.add(choices.id, error);
    }
    for (const Dispatcher& dispatcher : asset.dispatchers) {
        ids.add(dispatcher.id, error);
        for (const Param& param : dispatcher.params) {
            ids.add(param.id, error);
        }
    }
    for (const Graph& graph : asset.graphs) {
        ids.add(graph.id, error);
        for (const Param& param : graph.inputs) {
            ids.add(param.id, error);
        }
        for (const Param& param : graph.outputs) {
            ids.add(param.id, error);
        }
        for (const Variable& local : graph.locals) {
            ids.add(local.id, error);
        }
        for (const Node& node : graph.nodes) {
            ids.add(node.id, error);
        }
        for (const Comment& box : graph.comments) {
            ids.add(box.id, error);
        }
    }
}

using Ordered = nlohmann::ordered_json;

Ordered converted(const Json& value)
{
    switch (value.type()) {
    case Json::value_t::object: {
        Ordered made = Ordered::object();
        for (const auto& [key, item] : value.items()) {
            made[key] = converted(item);
        }
        return made;
    }
    case Json::value_t::array: {
        Ordered made = Ordered::array();
        for (const Json& item : value) {
            made.push_back(converted(item));
        }
        return made;
    }
    case Json::value_t::null:
        return Ordered();
    case Json::value_t::boolean:
        return Ordered(value.get<bool>());
    case Json::value_t::number_integer:
        return Ordered(value.get<std::int64_t>());
    case Json::value_t::number_unsigned:
        return Ordered(value.get<std::uint64_t>());
    case Json::value_t::number_float:
        return Ordered(value.get<double>());
    case Json::value_t::string:
        return Ordered(value.get<std::string>());
    case Json::value_t::binary:
    case Json::value_t::discarded:
        break;
    }
    return Ordered();
}

std::int64_t pixel(double value) noexcept
{
    if (!std::isfinite(value)) {
        return 0;
    }
    return static_cast<std::int64_t>(std::llround(value));
}

Ordered paramOut(const Param& param)
{
    Ordered item = Ordered::object();
    item["id"] = param.id;
    item["name"] = param.name;
    item["type"] = param.type;
    if (!param.defaultValue.is_null()) {
        item["default"] = converted(param.defaultValue);
    }
    for (const auto& [key, value] : param.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Ordered variableOut(const Variable& variable)
{
    Ordered item = Ordered::object();
    item["id"] = variable.id;
    item["name"] = variable.name;
    item["type"] = variable.type;
    if (!variable.defaultValue.is_null()) {
        item["default"] = converted(variable.defaultValue);
    }
    item["category"] = variable.category;
    item["description"] = variable.description;
    item["keep"] = variable.keep;
    item["editable"] = variable.editable;
    item["public"] = variable.isPublic;
    for (const auto& [key, value] : variable.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Ordered componentOut(const ComponentInfo& info)
{
    Ordered item = Ordered::object();
    item["name"] = info.name;
    item["description"] = info.description;
    item["icon"] = info.icon;
    item["category"] = info.category;
    item["base"] = info.base;
    for (const auto& [key, value] : info.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Ordered nodeOut(const Node& node)
{
    Ordered item = Ordered::object();
    item["id"] = node.id;
    item["type"] = node.type;
    item["x"] = pixel(node.x);
    item["y"] = pixel(node.y);
    item["data"] = converted(node.data);
    item["values"] = converted(node.values);
    item["comment"] = node.comment;
    for (const auto& [key, value] : node.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Ordered wireOut(const Wire& wire)
{
    Ordered item = Ordered::object();
    item["from"] = Ordered::array({wire.from.node, wire.from.pin});
    item["to"] = Ordered::array({wire.to.node, wire.to.pin});
    if (!wire.label.empty()) {
        item["label"] = wire.label;
    }
    for (const auto& [key, value] : wire.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Ordered commentOut(const Comment& box)
{
    Ordered item = Ordered::object();
    item["id"] = box.id;
    item["x"] = pixel(box.x);
    item["y"] = pixel(box.y);
    item["width"] = pixel(box.width);
    item["height"] = pixel(box.height);
    item["title"] = box.title;
    item["color"] = box.color;
    for (const auto& [key, value] : box.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Ordered graphOut(const Graph& graph)
{
    Ordered item = Ordered::object();
    item["id"] = graph.id;
    item["kind"] = std::string(graphKindName(graph.kind));
    if (!graph.name.empty()) {
        item["name"] = graph.name;
    }
    if (!graph.owner.empty()) {
        item["owner"] = graph.owner;
    }
    if (!graph.machine.empty()) {
        item["machine"] = graph.machine;
    }
    if (!graph.interfaceName.empty()) {
        item["interface"] = graph.interfaceName;
    }
    if (graph.kind == GraphKind::Function || graph.isPublic) {
        item["public"] = graph.isPublic;
    }
    if (graph.kind == GraphKind::Function) {
        item["pure"] = graph.pure;
    }
    if (!graph.category.empty()) {
        item["category"] = graph.category;
    }
    if (!graph.description.empty()) {
        item["description"] = graph.description;
    }
    if (graph.kind == GraphKind::Function || !graph.inputs.empty()) {
        Ordered list = Ordered::array();
        for (const Param& param : graph.inputs) {
            list.push_back(paramOut(param));
        }
        item["inputs"] = std::move(list);
    }
    if (graph.kind == GraphKind::Function || !graph.outputs.empty()) {
        Ordered list = Ordered::array();
        for (const Param& param : graph.outputs) {
            list.push_back(paramOut(param));
        }
        item["outputs"] = std::move(list);
    }
    if (graph.kind == GraphKind::Function || !graph.locals.empty()) {
        Ordered list = Ordered::array();
        for (const Variable& local : graph.locals) {
            list.push_back(variableOut(local));
        }
        item["locals"] = std::move(list);
    }
    Ordered nodes = Ordered::array();
    for (const Node& node : graph.nodes) {
        nodes.push_back(nodeOut(node));
    }
    item["nodes"] = std::move(nodes);
    Ordered wires = Ordered::array();
    for (const Wire& wire : graph.wires) {
        wires.push_back(wireOut(wire));
    }
    item["wires"] = std::move(wires);
    Ordered comments = Ordered::array();
    for (const Comment& box : graph.comments) {
        comments.push_back(commentOut(box));
    }
    item["comments"] = std::move(comments);
    for (const auto& [key, value] : graph.extra.items()) {
        item[key] = converted(value);
    }
    return item;
}

Json defaultOf(const Asset& asset, const Type& type, int depth, const Context* context);

const StructDef* typeStruct(const Asset& asset, const Context* context, std::string_view id) noexcept
{
    return context != nullptr ? findStruct(*context, asset, id) : findStruct(asset, id);
}

const EnumDef* typeEnum(const Asset& asset, const Context* context, std::string_view id) noexcept
{
    return context != nullptr ? findEnum(*context, asset, id) : findEnum(asset, id);
}

Json structDefault(const Asset& asset, const StructDef& shape, int depth, const Context* context)
{
    Json made = Json::object();
    for (const Param& field : shape.fields) {
        if (!field.defaultValue.is_null()) {
            made[field.name] = field.defaultValue;
            continue;
        }
        const std::optional<Type> fieldType = parseType(field.type);
        made[field.name] = fieldType ? defaultOf(asset, *fieldType, depth + 1, context) : Json(nullptr);
    }
    return made;
}

Json defaultOf(const Asset& asset, const Type& type, int depth, const Context* context)
{
    if (depth > 8) {
        return nullptr;
    }
    switch (type.container) {
    case Container::List:
    case Container::Set:
        return Json::array();
    case Container::Dict:
        return Json::object();
    case Container::None:
        break;
    }
    switch (type.base) {
    case Base::Bool:
        return false;
    case Base::Int:
    case Base::Duration:
        return 0;
    case Base::Float:
        return 0.0;
    case Base::Text:
    case Base::Image:
    case Base::Key:
        return "";
    case Base::Point:
        return Json{{"x", 0.5}, {"y", 0.5}};
    case Base::Region:
        return Json{{"x", 0}, {"y", 0}, {"width", 1}, {"height", 1}};
    case Base::Color:
        return "#000000";
    case Base::Component:
    case Base::Any:
    case Base::Object:
        return nullptr;
    case Base::Struct: {
        const StructDef* shape = typeStruct(asset, context, type.name);
        return shape == nullptr ? Json(nullptr) : structDefault(asset, *shape, depth, context);
    }
    case Base::Enum: {
        const EnumDef* choices = typeEnum(asset, context, type.name);
        return choices == nullptr || choices->options.empty() ? Json(nullptr) : Json(choices->options.front());
    }
    }
    return nullptr;
}

bool usableDefault(const Asset& asset, const Type& type, int depth, const Context* context)
{
    if (depth > 8) {
        return false;
    }
    switch (type.container) {
    case Container::List:
    case Container::Set:
    case Container::Dict:
        return true;
    case Container::None:
        break;
    }
    switch (type.base) {
    case Base::Bool:
    case Base::Int:
    case Base::Float:
    case Base::Duration:
    case Base::Text:
    case Base::Color:
    case Base::Point:
        return true;
    case Base::Enum: {
        const EnumDef* choices = typeEnum(asset, context, type.name);
        return choices != nullptr && !choices->options.empty();
    }
    case Base::Struct: {
        const StructDef* shape = typeStruct(asset, context, type.name);
        if (shape == nullptr) {
            return false;
        }
        for (const Param& field : shape->fields) {
            if (!field.defaultValue.is_null()) {
                continue;
            }
            const std::optional<Type> fieldType = parseType(field.type);
            if (!fieldType || !usableDefault(asset, *fieldType, depth + 1, context)) {
                return false;
            }
        }
        return true;
    }
    case Base::Image:
    case Base::Region:
    case Base::Key:
    case Base::Component:
    case Base::Any:
    case Base::Object:
        return false;
    }
    return false;
}

}

namespace {

std::string readProblemCode(const std::string& error)
{
    if (error == "The blueprint file is not a JSON object") {
        return "blueprint.not-object";
    }
    if (error == "The file is not a GameScrcpy blueprint") {
        return "blueprint.not-blueprint";
    }
    if (error.starts_with("The blueprint was written by a newer GameScrcpy")) {
        return "blueprint.version-newer";
    }
    if (error.starts_with("member \"version\"")) {
        return "blueprint.version-invalid";
    }
    if (error.starts_with("the unknown blueprint kind")) {
        return "blueprint.kind-unknown";
    }
    if (error.starts_with("member \"")) {
        return "blueprint.member";
    }
    return "blueprint.invalid";
}

}

ReadResult readAsset(std::string_view json)
{
    ReadResult result;
    const Json root = Json::parse(json.begin(), json.end(), nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        result.error = "The blueprint file is not a JSON object";
        result.code = "blueprint.not-object";
        return result;
    }
    std::string error;
    const Fields fields(root, error);
    if (fields.text("format") != kFormatText) {
        result.error = "The file is not a GameScrcpy blueprint";
        result.code = "blueprint.not-blueprint";
        return result;
    }
    const double version = fields.number("version", 0);
    if (error.empty() && std::floor(version) != version) {
        error = "member \"version\" must be a whole number";
    }
    if (error.empty() && version > static_cast<double>(kVersion)) {
        result.error = "The blueprint was written by a newer GameScrcpy (file version "
                     + std::to_string(static_cast<long long>(version)) + ", this version reads "
                     + std::to_string(kVersion) + ")";
        result.code = "blueprint.version-newer";
        return result;
    }
    if (error.empty() && version < 1) {
        error = "member \"version\" must be 1 or more";
    }
    Asset asset;
    asset.version = static_cast<int>(version);
    const bool wasOld = asset.version < kVersion;
    const std::string kindText = fields.text("kind");
    const std::optional<AssetKind> kind = kindNamed(kindText);
    if (error.empty() && !kind) {
        error = "the unknown blueprint kind \"" + kindText + "\"";
    }
    if (error.empty()) {
        asset.kind = *kind;
        asset.control = asset.kind == AssetKind::Control ? fields.text("control") : std::string();
        const std::string scopeText = fields.text("scope");
        if (!scopeText.empty()) {
            const std::optional<Scope> made = scopeNamed(scopeText);
            if (!made) {
                error = "the unknown blueprint scope \"" + scopeText + "\"";
            } else {
                asset.scope = *made;
            }
        }
        if (asset.kind == AssetKind::Component && root.contains("component")) {
            readComponent(root.at("component"), asset.component, error);
        }
        for (const Json& variable : fields.list("variables")) {
            Variable made;
            if (readVariable(variable, made, error)) {
                asset.variables.push_back(std::move(made));
            }
        }
        for (const Json& shape : fields.list("structs")) {
            StructDef made;
            if (readStruct(shape, made, error)) {
                asset.structs.push_back(std::move(made));
            }
        }
        for (const Json& choices : fields.list("enums")) {
            EnumDef made;
            if (readEnum(choices, made, error)) {
                asset.enums.push_back(std::move(made));
            }
        }
        for (const Json& dispatcher : fields.list("dispatchers")) {
            Dispatcher made;
            if (readDispatcher(dispatcher, made, error)) {
                asset.dispatchers.push_back(std::move(made));
            }
        }
        const auto implemented = root.find("implements");
        if (implemented != root.end()) {
            if (!implemented->is_array()) {
                if (error.empty()) {
                    error = "member \"implements\" must be a list of interface names";
                }
            } else {
                for (const Json& name : *implemented) {
                    if (!name.is_string()) {
                        if (error.empty()) {
                            error = "member \"implements\" must be a list of interface names";
                        }
                        break;
                    }
                    asset.interfaces.push_back(name.get<std::string>());
                }
            }
        }
        for (const Json& graph : fields.list("graphs")) {
            Graph made;
            if (readGraph(graph, made, error)) {
                asset.graphs.push_back(std::move(made));
            }
        }
        asset.extra = fields.extras(
            {"format", "version", "kind", "scope", "control", "component", "variables", "structs", "enums",
             "dispatchers", "implements", "graphs"});
    }
    if (error.empty() && wasOld) {
        asset.version = kVersion;
        asset.upgraded = true;
    }
    if (error.empty()) {
        Ids ids;
        collectAssetIds(asset, ids, error);
    }
    if (!error.empty()) {
        result.error = error;
        result.code = readProblemCode(error);
        return result;
    }
    result.asset = std::move(asset);
    return result;
}

std::string writeAsset(const Asset& asset)
{
    Ordered root = Ordered::object();
    root["format"] = std::string(kFormatText);
    root["version"] = kVersion;
    root["kind"] = std::string(kindName(asset.kind));
    if (asset.scope == Scope::Global) {
        root["scope"] = std::string(scopeName(asset.scope));
    }
    if (asset.kind == AssetKind::Control && !asset.control.empty()) {
        root["control"] = asset.control;
    }
    if (asset.kind == AssetKind::Component) {
        root["component"] = componentOut(asset.component);
    }
    Ordered variables = Ordered::array();
    for (const Variable& variable : asset.variables) {
        variables.push_back(variableOut(variable));
    }
    root["variables"] = std::move(variables);
    Ordered structs = Ordered::array();
    for (const StructDef& shape : asset.structs) {
        Ordered item = Ordered::object();
        item["id"] = shape.id;
        item["name"] = shape.name;
        Ordered fieldList = Ordered::array();
        for (const Param& field : shape.fields) {
            fieldList.push_back(paramOut(field));
        }
        item["fields"] = std::move(fieldList);
        for (const auto& [key, value] : shape.extra.items()) {
            item[key] = converted(value);
        }
        structs.push_back(std::move(item));
    }
    root["structs"] = std::move(structs);
    Ordered enums = Ordered::array();
    for (const EnumDef& choices : asset.enums) {
        Ordered item = Ordered::object();
        item["id"] = choices.id;
        item["name"] = choices.name;
        Ordered options = Ordered::array();
        for (const std::string& option : choices.options) {
            options.push_back(option);
        }
        item["options"] = std::move(options);
        for (const auto& [key, value] : choices.extra.items()) {
            item[key] = converted(value);
        }
        enums.push_back(std::move(item));
    }
    root["enums"] = std::move(enums);
    Ordered dispatchers = Ordered::array();
    for (const Dispatcher& dispatcher : asset.dispatchers) {
        Ordered item = Ordered::object();
        item["id"] = dispatcher.id;
        item["name"] = dispatcher.name;
        Ordered params = Ordered::array();
        for (const Param& param : dispatcher.params) {
            params.push_back(paramOut(param));
        }
        item["params"] = std::move(params);
        item["public"] = dispatcher.isPublic;
        for (const auto& [key, value] : dispatcher.extra.items()) {
            item[key] = converted(value);
        }
        dispatchers.push_back(std::move(item));
    }
    root["dispatchers"] = std::move(dispatchers);
    if (!asset.interfaces.empty()) {
        Ordered interfaces = Ordered::array();
        for (const std::string& name : asset.interfaces) {
            interfaces.push_back(name);
        }
        root["implements"] = std::move(interfaces);
    }
    Ordered graphs = Ordered::array();
    for (const Graph& graph : asset.graphs) {
        graphs.push_back(graphOut(graph));
    }
    root["graphs"] = std::move(graphs);
    for (const auto& [key, value] : asset.extra.items()) {
        root[key] = converted(value);
    }
    return root.dump(2, ' ', false) + "\n";
}


std::string_view kindName(AssetKind kind) noexcept
{
    switch (kind) {
    case AssetKind::Profile:
        return "profile";
    case AssetKind::Control:
        return "control";
    case AssetKind::Library:
        return "library";
    case AssetKind::Task:
        return "task";
    case AssetKind::Component:
        return "component";
    case AssetKind::Interface:
        return "interface";
    }
    return "profile";
}

std::optional<AssetKind> kindNamed(std::string_view name) noexcept
{
    if (name == "profile") {
        return AssetKind::Profile;
    }
    if (name == "control") {
        return AssetKind::Control;
    }
    if (name == "library") {
        return AssetKind::Library;
    }
    if (name == "task") {
        return AssetKind::Task;
    }
    if (name == "component") {
        return AssetKind::Component;
    }
    if (name == "interface") {
        return AssetKind::Interface;
    }
    return std::nullopt;
}

std::string_view scopeName(Scope scope) noexcept
{
    return scope == Scope::Global ? "global" : "local";
}

std::optional<Scope> scopeNamed(std::string_view name) noexcept
{
    if (name == "global") {
        return Scope::Global;
    }
    if (name == "local") {
        return Scope::Local;
    }
    return std::nullopt;
}

std::string_view graphKindName(GraphKind kind) noexcept
{
    switch (kind) {
    case GraphKind::Event:
        return "event";
    case GraphKind::Function:
        return "function";
    case GraphKind::Machine:
        return "machine";
    case GraphKind::State:
        return "state";
    case GraphKind::Macro:
        return "macro";
    case GraphKind::Collapsed:
        return "collapsed";
    }
    return "event";
}

std::optional<GraphKind> graphKindNamed(std::string_view name) noexcept
{
    if (name == "event") {
        return GraphKind::Event;
    }
    if (name == "function") {
        return GraphKind::Function;
    }
    if (name == "machine") {
        return GraphKind::Machine;
    }
    if (name == "state") {
        return GraphKind::State;
    }
    if (name == "macro") {
        return GraphKind::Macro;
    }
    if (name == "collapsed") {
        return GraphKind::Collapsed;
    }
    return std::nullopt;
}

std::string freshId(const Asset& asset, char prefix)
{
    std::uint64_t largest = 0;
    const auto bump = [prefix, &largest](std::string_view id) {
        if (id.size() < 2 || id.front() != prefix) {
            return;
        }
        std::uint64_t number = 0;
        const char* begin = id.data() + 1;
        const char* end = id.data() + id.size();
        const auto [stop, failure] = std::from_chars(begin, end, number);
        if (failure != std::errc{} || stop != end) {
            return;
        }
        largest = std::max(largest, number);
    };
    for (const Variable& variable : asset.variables) {
        bump(variable.id);
    }
    for (const StructDef& shape : asset.structs) {
        bump(shape.id);
        for (const Param& field : shape.fields) {
            bump(field.id);
        }
    }
    for (const EnumDef& choices : asset.enums) {
        bump(choices.id);
    }
    for (const Dispatcher& dispatcher : asset.dispatchers) {
        bump(dispatcher.id);
        for (const Param& param : dispatcher.params) {
            bump(param.id);
        }
    }
    for (const Graph& graph : asset.graphs) {
        bump(graph.id);
        for (const Param& param : graph.inputs) {
            bump(param.id);
        }
        for (const Param& param : graph.outputs) {
            bump(param.id);
        }
        for (const Variable& local : graph.locals) {
            bump(local.id);
        }
        for (const Node& node : graph.nodes) {
            bump(node.id);
        }
        for (const Comment& box : graph.comments) {
            bump(box.id);
        }
    }
    return std::string(1, prefix) + std::to_string(largest + 1);
}

bool validName(std::string_view name)
{
    if (name.empty()) {
        return false;
    }
    const auto start = static_cast<unsigned char>(name.front());
    const bool letter = (start >= 'a' && start <= 'z') || (start >= 'A' && start <= 'Z') || start == '_' || start == '$'
                     || start >= 0x80;
    if (!letter) {
        return false;
    }
    for (const char c : name) {
        const auto value = static_cast<unsigned char>(c);
        const bool part = (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9')
                       || value == '_' || value == '$' || value >= 0x80;
        if (!part) {
            return false;
        }
    }
    constexpr std::array<std::string_view, 48> kReservedWords{
        "arguments", "await",      "break",     "case",  "catch",    "class",  "const",      "continue",
        "debugger",  "default",    "delete",    "do",    "else",     "enum",   "eval",       "export",
        "extends",   "false",      "finally",   "for",   "function", "if",     "implements", "import",
        "in",        "instanceof", "interface", "let",   "new",      "null",   "package",    "private",
        "protected", "public",     "return",    "static", "super",   "switch", "this",       "throw",
        "true",      "try",        "typeof",    "var",   "void",     "while",  "with",       "yield"};
    return std::find(kReservedWords.begin(), kReservedWords.end(), name) == kReservedWords.end();
}

const Graph* findGraph(const Asset& asset, std::string_view id) noexcept
{
    const auto found = std::find_if(asset.graphs.begin(), asset.graphs.end(),
                                    [id](const Graph& graph) { return graph.id == id; });
    return found == asset.graphs.end() ? nullptr : &*found;
}

Graph* findGraph(Asset& asset, std::string_view id) noexcept
{
    const auto found = std::find_if(asset.graphs.begin(), asset.graphs.end(),
                                    [id](const Graph& graph) { return graph.id == id; });
    return found == asset.graphs.end() ? nullptr : &*found;
}

const Node* findNode(const Asset& asset, std::string_view id, const Graph** owner) noexcept
{
    for (const Graph& graph : asset.graphs) {
        const Node* found = findNode(graph, id);
        if (found != nullptr) {
            if (owner != nullptr) {
                *owner = &graph;
            }
            return found;
        }
    }
    return nullptr;
}

Node* findNode(Asset& asset, std::string_view id, Graph** owner) noexcept
{
    for (Graph& graph : asset.graphs) {
        Node* found = findNode(graph, id);
        if (found != nullptr) {
            if (owner != nullptr) {
                *owner = &graph;
            }
            return found;
        }
    }
    return nullptr;
}

const Node* findNode(const Graph& graph, std::string_view id) noexcept
{
    const auto found = std::find_if(graph.nodes.begin(), graph.nodes.end(),
                                    [id](const Node& node) { return node.id == id; });
    return found == graph.nodes.end() ? nullptr : &*found;
}

Node* findNode(Graph& graph, std::string_view id) noexcept
{
    const auto found = std::find_if(graph.nodes.begin(), graph.nodes.end(),
                                    [id](const Node& node) { return node.id == id; });
    return found == graph.nodes.end() ? nullptr : &*found;
}

bool isGhost(const Node& node) noexcept
{
    if (!node.data.is_object()) {
        return false;
    }
    const auto found = node.data.find("ghost");
    return found != node.data.end() && found->is_boolean() && found->get<bool>();
}

void clearGhost(Node& node)
{
    if (node.data.is_object()) {
        node.data.erase("ghost");
    }
}

bool hasGhosts(const Asset& asset) noexcept
{
    return std::ranges::any_of(asset.graphs, [](const Graph& graph) {
        return std::ranges::any_of(graph.nodes, [](const Node& node) { return isGhost(node); });
    });
}

Asset withoutGhosts(const Asset& asset)
{
    Asset copy = asset;
    for (Graph& graph : copy.graphs) {
        std::erase_if(graph.nodes, [](const Node& node) { return isGhost(node); });
    }
    return copy;
}

const Variable* findVariable(const Asset& asset, std::string_view id, const Graph** function) noexcept
{
    const auto found = std::find_if(asset.variables.begin(), asset.variables.end(),
                                    [id](const Variable& variable) { return variable.id == id; });
    if (found != asset.variables.end()) {
        if (function != nullptr) {
            *function = nullptr;
        }
        return &*found;
    }
    for (const Graph& graph : asset.graphs) {
        const auto local = std::find_if(graph.locals.begin(), graph.locals.end(),
                                        [id](const Variable& variable) { return variable.id == id; });
        if (local != graph.locals.end()) {
            if (function != nullptr) {
                *function = &graph;
            }
            return &*local;
        }
    }
    return nullptr;
}

const StructDef* findStruct(const Asset& asset, std::string_view id) noexcept
{
    const auto found = std::find_if(asset.structs.begin(), asset.structs.end(),
                                    [id](const StructDef& shape) { return shape.id == id || shape.name == id; });
    return found == asset.structs.end() ? nullptr : &*found;
}

const EnumDef* findEnum(const Asset& asset, std::string_view id) noexcept
{
    const auto found = std::find_if(asset.enums.begin(), asset.enums.end(),
                                    [id](const EnumDef& choices) { return choices.id == id || choices.name == id; });
    return found == asset.enums.end() ? nullptr : &*found;
}

const Dispatcher* findDispatcher(const Asset& asset, std::string_view id) noexcept
{
    const auto found = std::find_if(asset.dispatchers.begin(), asset.dispatchers.end(),
                                    [id](const Dispatcher& dispatcher) { return dispatcher.id == id; });
    return found == asset.dispatchers.end() ? nullptr : &*found;
}

nlohmann::json defaultValue(const Asset& asset, std::string_view type, const Context* context)
{
    const std::optional<Type> parsed = parseType(type);
    return parsed ? defaultOf(asset, *parsed, 0, context) : nlohmann::json(nullptr);
}

bool typeHasDefault(const Asset& asset, std::string_view type, const Context* context)
{
    const std::optional<Type> parsed = parseType(type);
    return parsed && usableDefault(asset, *parsed, 0, context);
}

}
