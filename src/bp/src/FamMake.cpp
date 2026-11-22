#include "Families.h"

#include "CodeTypes.h"

#include "gs/bp/Api.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

struct ShapeProp {
    std::string name;
    TypeRef type;
    bool optional = false;
};

struct Shape {
    std::vector<ShapeProp> props;
    bool known = false;
};

bool hasField(const std::vector<ShapeProp>& props, std::string_view name)
{
    return std::any_of(props.begin(), props.end(), [name](const ShapeProp& prop) { return prop.name == name; });
}

Shape shapeFor(const Context& context, std::string_view name)
{
    Shape shape;
    if (context.api == nullptr || name.empty()) {
        return shape;
    }
    std::vector<ShapeProp> props;
    const auto alias = context.api->aliases.find(name);
    if (alias != context.api->aliases.end()) {
        if (!alias->second.params.empty()) {
            return shape;
        }
        const TypeRef ref = parseTypeText(name);
        for (const TypeProp& prop : propsOf(*context.api, ref)) {
            if (prop.method || prop.type == nullptr) {
                return shape;
            }
            props.push_back(ShapeProp{.name = prop.name, .type = prop.type, .optional = prop.optional});
        }
    } else if (context.api->interfaces.contains(name)) {
        if (context.api->derives(name, "Component")) {
            return shape;
        }
        for (const ApiMember* member : context.api->members(name)) {
            if (member == nullptr || !member->property || member->type == nullptr) {
                return shape;
            }
            props.push_back(ShapeProp{.name = member->name, .type = member->type, .optional = false});
        }
    } else {
        return shape;
    }
    if (props.empty() || props.size() > 40) {
        return shape;
    }
    if (hasField(props, "x") && hasField(props, "y")) {
        return shape;
    }
    shape.props = std::move(props);
    shape.known = true;
    return shape;
}

bool isDataShape(const Context& context, std::string_view name)
{
    return shapeFor(context, name).known;
}

std::vector<std::string> shapeNames(const Context& context)
{
    std::vector<std::string> names;
    if (context.api == nullptr) {
        return names;
    }
    for (const auto& [name, alias] : context.api->aliases) {
        if (alias.params.empty() && isDataShape(context, name)) {
            names.push_back(name);
        }
    }
    for (const std::string& name : context.api->interfaceOrder) {
        if (isDataShape(context, name)) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::string unquoteLiteral(std::string_view text)
{
    if (text.size() >= 2 && (text.front() == '"' || text.front() == '\'') && text.back() == text.front()) {
        return std::string(text.substr(1, text.size() - 2));
    }
    return {};
}

std::string singleLiteral(const Context& context, const TypeRef& type)
{
    if (context.api == nullptr) {
        return {};
    }
    const TypeRef resolved = context.api->resolve(withoutEmpty(type));
    if (resolved == nullptr) {
        return {};
    }
    if (resolved->kind == TypeNode::Kind::Literal) {
        return unquoteLiteral(resolved->name);
    }
    if (resolved->kind == TypeNode::Kind::Union && resolved->items.size() == 1) {
        return singleLiteral(context, resolved->items.front());
    }
    return {};
}

std::string shapedTypeOf(const Context& context, const TypeRef& type)
{
    const TypeRef plain = withoutEmpty(type);
    if (plain == nullptr) {
        return {};
    }
    if (plain->kind == TypeNode::Kind::Name && plain->items.empty() && isDataShape(context, plain->name)) {
        return "object:" + plain->name;
    }
    if ((plain->kind == TypeNode::Kind::Array || plain->kind == TypeNode::Kind::Tuple) && !plain->items.empty()) {
        const TypeRef element = withoutEmpty(plain->items.front());
        if (element != nullptr && element->kind == TypeNode::Kind::Name && element->items.empty()
            && isDataShape(context, element->name)) {
            return "list<object:" + element->name + ">";
        }
    }
    return {};
}

PinSpec propPin(const Asset& asset, const Context& context, const ShapeProp& prop,
                std::string_view owner = {})
{
    const std::string shaped = shapedTypeOf(context, prop.type);
    const std::string label = owner.empty() ? prop.name : fieldLabel(context, owner, prop.name);
    PinSpec pin;
    if (shaped.empty()) {
        pin = apiPinOf(asset, context, prop.name, label, prop.type, prop.optional);
    } else {
        pin = dataPinOf(prop.name, label, shaped, prop.optional, asset, context);
    }
    const std::string literal = singleLiteral(context, prop.type);
    if (!literal.empty()) {
        pin.defaultValue = literal;
    }
    return pin;
}

std::string propTypeOf(const Asset& asset, const Context& context, const ShapeProp& prop)
{
    return propPin(asset, context, prop).type;
}

std::string propDefault(Build& b, const ShapeProp& prop)
{
    const std::string literal = singleLiteral(b.context, prop.type);
    if (!literal.empty()) {
        return jsString(literal);
    }
    return defaultOf(b, propTypeOf(b.asset, b.context, prop));
}

std::string propExpr(Build& b, const Graph& graph, const Node& node, const ShapeProp& prop)
{
    const Wire* wire = wireTo(graph, node.id, prop.name);
    if (wire != nullptr) {
        return inExpr(b, graph, node, prop.name);
    }
    if (node.values.is_object()) {
        const auto found = node.values.find(prop.name);
        if (found != node.values.end() && !found->is_null()) {
            return literalOf(b, propTypeOf(b.asset, b.context, prop), *found);
        }
    }
    return propDefault(b, prop);
}

std::vector<std::string> exposedFields(const Node& node, const StructDef& shape)
{
    std::vector<std::string> exposed;
    if (!node.data.is_object()) {
        return exposed;
    }
    const auto found = node.data.find("expose");
    if (found == node.data.end() || !found->is_array()) {
        return exposed;
    }
    for (const Param& field : shape.fields) {
        const std::string id = field.id.empty() ? field.name : field.id;
        for (const nlohmann::json& item : *found) {
            if (item.is_string() && item.get<std::string>() == id) {
                exposed.push_back(id);
                break;
            }
        }
    }
    return exposed;
}

bool fieldExposed(const std::vector<std::string>& exposed, std::string_view id)
{
    return std::find(exposed.begin(), exposed.end(), id) != exposed.end();
}

bool valueGiven(const Graph& graph, const Node& node, std::string_view pin)
{
    if (wireTo(graph, node.id, pin) != nullptr) {
        return true;
    }
    if (!node.values.is_object()) {
        return false;
    }
    const auto found = node.values.find(std::string(pin));
    return found != node.values.end() && !found->is_null();
}

PinSpec shownPin(PinSpec pin, const Node& node)
{
    if (node.values.is_object()) {
        const auto found = node.values.find(pin.id);
        if (found != node.values.end() && !found->is_null()) {
            pin.defaultValue = *found;
        }
    }
    return pin;
}

bool dataSpec(const Asset& asset, const Node& node, const Context& context, NodeSpec& spec)
{
    const bool make = node.type == "make.object";
    const std::string name = textData(node, "type");
    const Shape shape = shapeFor(context, name);
    const std::string shown = name.empty() ? "…" : nodeText(context, "type:" + name, name);
    const std::string objectType = name.empty() ? "any" : "object:" + name;
    spec.tone = Tone::Pure;
    spec.icon = "square";
    spec.pure = true;
    spec.title = fillTemplate(nodeText(context, make ? "node:objectMake" : "node:objectBreak",
                                       make ? "Make %1" : "Break %1"),
                              shown);
    const std::string valueLabel = nodeText(context, "pin:value", "Value");
    if (make) {
        if (shape.known) {
            for (const ShapeProp& prop : shape.props) {
                spec.inputs.push_back(shownPin(propPin(asset, context, prop, name), node));
            }
        }
        spec.outputs.push_back(dataPinOf("value", valueLabel, objectType, false, asset, context));
    } else {
        spec.inputs.push_back(dataPinOf("value", shown, objectType, false, asset, context));
        if (shape.known) {
            for (const ShapeProp& prop : shape.props) {
                spec.outputs.push_back(propPin(asset, context, prop, name));
            }
        }
    }
    if (!shape.known) {
        spec.problem = name.empty()
                           ? nodeText(context, "diag:noShape", "Choose the type this block works with")
                           : fillTemplate(nodeText(context, "diag:missingType", "The type “%1” does not exist"), name);
    }
    return true;
}

bool membersSpec(const Asset& asset, const Node& node, const Context& context, NodeSpec& spec)
{
    spec.tone = Tone::Pure;
    spec.icon = "square";
    spec.pure = true;
    const std::string id = textData(node, "struct");
    const StructDef* shape = findStruct(context, asset, id);
    const std::string name = shape != nullptr ? shape->name : id;
    spec.title = fillTemplate(nodeText(context, "node:setMembers", "Set Members in %1"), name);
    const std::string type = shape != nullptr ? "struct:" + shape->id : "any";
    spec.inputs.push_back(dataPinOf("value", name, type, false, asset, context));
    if (shape != nullptr) {
        const std::vector<std::string> exposed = exposedFields(node, *shape);
        for (const Param& field : shape->fields) {
            const std::string fieldId = field.id.empty() ? field.name : field.id;
            if (fieldExposed(exposed, fieldId)) {
                spec.inputs.push_back(shownPin(paramPinOf(asset, context, field, true), node));
            }
        }
    }
    spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"), type, false, asset, context));
    if (shape == nullptr) {
        spec.problem = fillTemplate(nodeText(context, "diag:missingType", "The type “%1” does not exist"), id);
    }
    return true;
}

bool jsonSpec(const Asset& asset, const Node& node, const Context& context, NodeSpec& spec)
{
    spec.tone = Tone::Pure;
    spec.icon = "code-xml";
    spec.pure = true;
    spec.title = nodeText(context, "node:makeJson", "Make JSON");
    spec.subtitle = "Map → object, Set → array";
    const std::string valueLabel = nodeText(context, "pin:value", "Value");
    spec.inputs.push_back(shownPin(dataPinOf("value", valueLabel, "any", false, asset, context), node));
    spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"), "any", false, asset, context));
    return true;
}

bool makeSpec(const Asset& asset, const Graph&, const Node& node, const Context& context, NodeSpec& spec)
{
    if (node.type == "make.object" || node.type == "break.object") {
        return dataSpec(asset, node, context, spec);
    }
    if (node.type == "struct.setMembers") {
        return membersSpec(asset, node, context, spec);
    }
    if (node.type == "make.json") {
        return jsonSpec(asset, node, context, spec);
    }
    return false;
}

}

namespace {

void makeFields(const Asset& asset, const Graph&, const Node& node, const Context& context,
                nlohmann::ordered_json& fields, FamilyNames& named)
{
    if (node.type == "make.object" || node.type == "break.object") {
        named.insert("apiType");
        nlohmann::ordered_json choice = detailField("apiType", nodeText(context, "detail:apiType", "Type"), "choice",
                                                    textData(node, "type"));
        choice["choices"].push_back(detailChoice("", nodeText(context, "detail:chooseType", "Choose a type")));
        for (const std::string& name : shapeNames(context)) {
            choice["choices"].push_back(detailChoice(name, name));
        }
        fields.push_back(std::move(choice));
        return;
    }
    if (node.type != "struct.setMembers") {
        return;
    }
    const std::string id = textData(node, "struct");
    const StructDef* shape = findStruct(context, asset, id);
    named.insert("setStruct");
    fields.push_back(detailField("setStruct", nodeText(context, "detail:apiType", "Type"), "readonly",
                                 shape != nullptr ? shape->name : id));
    if (shape == nullptr) {
        return;
    }
    const std::vector<std::string> exposed = exposedFields(node, *shape);
    for (const Param& field : shape->fields) {
        const std::string fieldId = field.id.empty() ? field.name : field.id;
        named.insert("expose." + fieldId);
        fields.push_back(detailField("expose." + fieldId, field.name, "toggle", fieldExposed(exposed, fieldId)));
    }
}

FamilyEdit makeEdit(Asset& asset, Graph&, Node& node, const std::string& field, const nlohmann::json& value,
                    const Context& context)
{
    if (node.type == "make.object" || node.type == "break.object") {
        if (field != "apiType") {
            return {};
        }
        const std::string name = value.is_string() ? value.get<std::string>() : std::string();
        if (!name.empty() && !isDataShape(context, name)) {
            return {.handled = true,
                    .reason = fillTemplate(
                        nodeText(context, "reason:notShape", "“%1” is not a data shape of the script API"), name)};
        }
        if (!node.data.is_object()) {
            node.data = nlohmann::json::object();
        }
        if (name.empty()) {
            node.data.erase("type");
        } else {
            node.data["type"] = name;
        }
        return {.handled = true};
    }
    if (node.type != "struct.setMembers" || !field.starts_with("expose.")) {
        return {};
    }
    const std::string id = field.substr(7);
    const StructDef* shape = findStruct(context, asset, textData(node, "struct"));
    if (shape == nullptr) {
        return {.handled = true,
                .reason = fillTemplate(nodeText(context, "diag:missingType", "The type “%1” does not exist"),
                                       textData(node, "struct"))};
    }
    bool found = false;
    for (const Param& each : shape->fields) {
        const std::string fieldId = each.id.empty() ? each.name : each.id;
        found = found || fieldId == id;
    }
    if (!found) {
        return {.handled = true,
                .reason = fillTemplate(nodeText(context, "reason:noField", "“%1” has no such field"), id)};
    }
    std::vector<std::string> exposed = exposedFields(node, *shape);
    const bool on = value.is_boolean() && value.get<bool>();
    exposed.erase(std::remove(exposed.begin(), exposed.end(), id), exposed.end());
    if (!node.data.is_object()) {
        node.data = nlohmann::json::object();
    }
    nlohmann::json list = nlohmann::json::array();
    for (const Param& each : shape->fields) {
        const std::string fieldId = each.id.empty() ? each.name : each.id;
        if (fieldId == id ? on : fieldExposed(exposed, fieldId)) {
            list.push_back(fieldId);
        }
    }
    node.data["expose"] = std::move(list);
    return {.handled = true};
}

void makeCatalog(const Asset& asset, const Graph&, const Context& context, std::vector<FamilyEntry>& entries)
{
    for (const std::string& name : shapeNames(context)) {
        Node make;
        make.type = "make.object";
        make.data = {{"type", name}};
        entries.push_back(FamilyEntry{.id = "make.object:" + name,
                                      .group = "types",
                                      .node = make,
                                      .english = "Make " + name,
                                      .keywords = "make object shape " + name});
        Node broke;
        broke.type = "break.object";
        broke.data = {{"type", name}};
        entries.push_back(FamilyEntry{.id = "break.object:" + name,
                                      .group = "types",
                                      .node = broke,
                                      .english = "Break " + name,
                                      .keywords = "break split object shape " + name});
    }
    for (const StructDef& shape : asset.structs) {
        Node node;
        node.type = "struct.setMembers";
        node.data = {{"struct", shape.id}};
        entries.push_back(FamilyEntry{.id = "struct.setMembers:" + shape.id,
                                      .group = "types",
                                      .node = node,
                                      .english = "Set Members in " + shape.name,
                                      .keywords = "set members struct change keep " + shape.name});
    }
    for (const StructDef& shape : context.codeStructs) {
        Node node;
        node.type = "struct.setMembers";
        node.data = {{"struct", shape.id}};
        entries.push_back(FamilyEntry{.id = "struct.setMembers:" + shape.id,
                                      .group = "types",
                                      .node = node,
                                      .english = "Set Members in " + shape.name,
                                      .keywords = "set members struct change keep code " + shape.name});
    }
    Node json;
    json.type = "make.json";
    entries.push_back(FamilyEntry{.id = "make.json",
                                  .group = "types",
                                  .node = json,
                                  .english = "Make JSON",
                                  .keywords = "json plain object host body map set"});
}

void makeCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
               std::vector<Diagnostic>& out)
{
    const auto report = [&graph, &node, &out](std::string_view code, std::string text) {
        out.push_back(Diagnostic{.severity = Severity::Error,
                                 .code = std::string(code),
                                 .graph = graph.id,
                                 .node = node.id,
                                 .pin = std::string(),
                                 .text = std::move(text)});
    };
    if (node.type == "make.object" || node.type == "break.object") {
        const std::string name = textData(node, "type");
        if (name.empty()) {
            report("bp.noShape", nodeText(context, "diag:noShape", "Choose the type this block works with"));
        } else if (!isDataShape(context, name)) {
            report("bp.missingType",
                   fillTemplate(nodeText(context, "diag:missingType", "The type “%1” does not exist"), name));
        }
        return;
    }
    if (node.type == "struct.setMembers") {
        const std::string id = textData(node, "struct");
        if (findStruct(context, asset, id) == nullptr) {
            report("bp.missingType",
                   fillTemplate(nodeText(context, "diag:missingType", "The type “%1” does not exist"), id));
        }
    }
}

bool makePure(Build& b, const Graph& graph, const Node& node)
{
    if (node.type == "make.object") {
        const std::string name = textData(node, "type");
        const Shape shape = shapeFor(b.context, name);
        if (!shape.known) {
            errorAt(b, "bp.missingType", graph.id, node.id, "",
                    "The type “{0}” is not a data shape of this version", name);
            put(b, "return {};");
            return true;
        }
        std::string text = "{ ";
        for (const ShapeProp& prop : shape.props) {
            if (prop.optional && !valueGiven(graph, node, prop.name)) {
                continue;
            }
            text += jsString(prop.name) + ": " + propExpr(b, graph, node, prop) + ", ";
        }
        put(b, "return { value: " + text + "} };");
        return true;
    }
    if (node.type == "break.object") {
        const std::string name = textData(node, "type");
        const Shape shape = shapeFor(b.context, name);
        if (!shape.known) {
            errorAt(b, "bp.missingType", graph.id, node.id, "",
                    "The type “{0}” is not a data shape of this version", name);
            put(b, "return {};");
            return true;
        }
        put(b, "const __s = " + inExpr(b, graph, node, "value") + ";");
        std::string text = "return { ";
        for (const ShapeProp& prop : shape.props) {
            const std::string key = jsString(prop.name);
            text += key + ": __s === null || __s === undefined || __s[" + key + "] === undefined ? "
                    + propDefault(b, prop) + " : __s[" + key + "], ";
        }
        put(b, text + "};");
        return true;
    }
    if (node.type == "make.json") {
        put(b, "return { result: __bp.make.json(" + inExpr(b, graph, node, "value") + ") };");
        return true;
    }
    if (node.type != "struct.setMembers") {
        return false;
    }
    const std::string id = textData(node, "struct");
    const StructDef* shape = findStruct(b.context, b.asset, id);
    if (shape == nullptr) {
        errorAt(b, "bp.missingType", graph.id, node.id, "", "The structure “{0}” does not exist", id);
        put(b, "return {};");
        return true;
    }
    const std::vector<std::string> exposed = exposedFields(node, *shape);
    std::string defaults = "{ ";
    std::string changes = "{ ";
    for (const Param& field : shape->fields) {
        const std::string fieldId = field.id.empty() ? field.name : field.id;
        defaults += jsString(field.name) + ": " + defaultOf(b, field.type) + ", ";
        if (fieldExposed(exposed, fieldId) && valueGiven(graph, node, fieldId)) {
            changes += jsString(field.name) + ": " + inExpr(b, graph, node, fieldId) + ", ";
        }
    }
    put(b, "return { result: __bp.make.members(" + inExpr(b, graph, node, "value") + ", " + defaults + "}, "
            + changes + "}) };");
    return true;
}

}

const Family& makeFamily()
{
    static const Family family{.spec = makeSpec,
                               .catalog = makeCatalog,
                               .fields = makeFields,
                               .edit = makeEdit,
                               .pure = makePure,
                               .exec = nullptr,
                               .hidesApi = nullptr,
                               .check = makeCheck};
    return family;
}

}
