#include "Families.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

std::string resultTypeOf(Build& b, const Graph& graph, const Node& node)
{
    const PinSpec* pin = outputPin(specOfNode(b, graph, node), "result");
    return pin == nullptr ? "any" : pin->type;
}

struct ObjectMember {
    std::string name;
    std::string label;
    bool property = false;
    bool readonly = false;
    bool event = false;
    TypeRef type;
    std::vector<TypeParam> params;
    TypeRef returns;
};

struct ObjectOwner {
    std::string name;
    std::string shape;
    bool value = false;
    bool alias = false;
    std::string pin;
    std::vector<ObjectMember> members;
};

TypeRef namedType(const std::string& name)
{
    return parseTypeText(name);
}

[[nodiscard]] std::string targetTypeOf(const Api& api, const std::string& shape)
{
    return api.derives(shape, "Component") ? std::string("component") : "object:" + shape;
}

[[nodiscard]] bool selfShapeOf(const Api& api, const Asset& asset, const Context& context, std::string& shape,
                              std::string& expression)
{
    if (asset.kind == AssetKind::Component) {
        shape = baseShapeOf(context);
        expression = "__f.self";
    } else if (asset.kind == AssetKind::Control && !context.ownControl.empty()) {
        shape = "Component";
        for (const ControlInfo& control : context.controls) {
            if (control.id == context.ownControl) {
                shape = control.type;
                break;
            }
        }
        expression = "globalThis.controls[" + jsString(context.ownControl) + "]";
    } else {
        return false;
    }
    if (!api.interfaces.contains(shape)) {
        shape = "Component";
    }
    return true;
}

[[nodiscard]] bool selfFits(const Api& api, const ObjectOwner& owner, const std::string& selfShape)
{
    return !owner.value && !owner.alias && api.derives(selfShape, owner.shape);
}

[[nodiscard]] bool returnsSubscription(const Api& api, const TypeRef& returns,
                                       const std::vector<TypeParam>& params)
{
    if (!isHandleType(api, returns)) {
        return false;
    }
    return std::any_of(params.begin(), params.end(),
                       [&api](const TypeParam& param) { return isFunctionType(api, param.type); });
}

std::vector<ObjectMember> interfaceMembers(const Api& api, const std::string& shape)
{
    std::vector<ObjectMember> list;
    for (const ApiMember* member : api.members(shape)) {
        if (member->construct) {
            continue;
        }
        ObjectMember made;
        made.name = member->name;
        made.label = member->label;
        made.property = member->property;
        made.readonly = member->readonly;
        made.type = member->type;
        made.params = member->params;
        made.returns = member->returns;
        made.event = !member->property && returnsSubscription(api, member->returns, member->params);
        list.push_back(std::move(made));
    }
    return list;
}

std::vector<ObjectMember> aliasMembers(const Api& api, const std::string& shape)
{
    std::vector<ObjectMember> list;
    for (const TypeProp& prop : propsOf(api, namedType(shape))) {
        ObjectMember made;
        made.name = prop.name;
        made.label = shape + "." + prop.name;
        made.property = !prop.method;
        made.readonly = prop.readonly;
        if (prop.method && prop.type != nullptr && prop.type->kind == TypeNode::Kind::Function) {
            made.params = prop.type->params;
            made.returns = prop.type->result;
            made.event = returnsSubscription(api, made.returns, made.params);
        } else {
            made.type = prop.type;
        }
        list.push_back(std::move(made));
    }
    return list;
}

[[nodiscard]] bool aliasHasMethod(const Api& api, const std::string& name)
{
    for (const TypeProp& prop : propsOf(api, namedType(name))) {
        if (prop.method) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool skippedOwner(const Api& api, const std::string& name)
{
    if (name == "ComponentClass" || name == "TaskClass") {
        return true;
    }
    if (name.ends_with("Overrides") || name.ends_with("Names")) {
        return true;
    }
    if (name == "Controls" || name == "Vars" || name == "Keys") {
        return true;
    }
    return name != "Component" && api.derives(name, "Component");
}

[[nodiscard]] bool fillOwner(const Api& api, const std::string& name, ObjectOwner& owner)
{
    if (name.empty()) {
        return false;
    }
    owner.name = name;
    if (api.interfaces.contains(name)) {
        owner.shape = name;
        owner.pin = targetTypeOf(api, name);
        owner.members = interfaceMembers(api, name);
        return true;
    }
    const auto value = api.values.find(name);
    if (value != api.values.end()) {
        const TypeRef& type = value->second;
        if (type == nullptr || type->kind != TypeNode::Kind::Name || !api.interfaces.contains(type->name)) {
            return false;
        }
        owner.shape = type->name;
        owner.value = true;
        owner.members = interfaceMembers(api, owner.shape);
        return !owner.members.empty();
    }
    const auto alias = api.aliases.find(name);
    if (alias != api.aliases.end() && aliasHasMethod(api, name)) {
        owner.shape = name;
        owner.alias = true;
        owner.pin = "object:" + name;
        owner.members = aliasMembers(api, name);
        return true;
    }
    return false;
}

[[nodiscard]] bool isValueShape(const Api& api, const std::string& name)
{
    for (const auto& entry : api.values) {
        const TypeRef& type = entry.second;
        if (type != nullptr && type->kind == TypeNode::Kind::Name && type->name == name) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] std::vector<ObjectOwner> catalogOwners(const Api& api)
{
    std::vector<ObjectOwner> list;
    for (const std::string& name : api.interfaceOrder) {
        if (skippedOwner(api, name) || isValueShape(api, name)) {
            continue;
        }
        ObjectOwner owner;
        owner.name = name;
        owner.shape = name;
        owner.pin = targetTypeOf(api, name);
        owner.members = interfaceMembers(api, name);
        if (!owner.members.empty()) {
            list.push_back(std::move(owner));
        }
    }
    for (const auto& entry : api.aliases) {
        const std::string& name = entry.first;
        if (!aliasHasMethod(api, name)) {
            continue;
        }
        ObjectOwner owner;
        owner.shape = name;
        owner.alias = true;
        owner.pin = "object:" + name;
        owner.members = aliasMembers(api, name);
        owner.name = name;
        list.push_back(std::move(owner));
    }
    for (const auto& [name, type] : api.values) {
        if (type == nullptr || type->kind != TypeNode::Kind::Name) {
            continue;
        }
        ObjectOwner owner;
        if (!fillOwner(api, name, owner) || !owner.value) {
            continue;
        }
        list.push_back(std::move(owner));
    }
    return list;
}

[[nodiscard]] const ObjectMember* findMember(const ObjectOwner& owner, std::string_view name)
{
    const auto found = std::find_if(owner.members.begin(), owner.members.end(),
                                    [name](const ObjectMember& member) { return member.name == name; });
    return found == owner.members.end() ? nullptr : &*found;
}

[[nodiscard]] bool skippedObjectMember(const ObjectOwner& owner, const ObjectMember& member)
{
    return owner.name == "Component" && (member.name == "setup" || member.name == "child");
}

[[nodiscard]] const TypeParam* paramNamed(const ObjectMember& member, std::string_view name)
{
    const auto found = std::find_if(member.params.begin(), member.params.end(),
                                    [name](const TypeParam& param) { return param.name == name; });
    return found == member.params.end() ? nullptr : &*found;
}

[[nodiscard]] std::string aliasPinType(const Api& api, const TypeRef& type)
{
    const TypeRef current = withoutEmpty(type);
    if (current == nullptr) {
        return "any";
    }
    switch (current->kind) {
    case TypeNode::Kind::Name: {
        const std::string& name = current->name;
        if (name == "number") {
            return "float";
        }
        if (name == "string") {
            return "text";
        }
        if (name == "boolean") {
            return "bool";
        }
        if (name == "void") {
            return "void";
        }
        if (name == "InputName") {
            return "key";
        }
        if (name == "PicturePoint" || name == "Point" || name == "Found") {
            return "point";
        }
        if (name == "Region" || name == "RegionName") {
            return "region";
        }
        if (name == "TemplateName" || name == "ImagePath") {
            return "image";
        }
        if (name == "ColorName" || name == "HexColor" || name == "Rgb") {
            return "color";
        }
        if (api.interfaces.contains(name)) {
            return targetTypeOf(api, name);
        }
        if (name == "Array" || name == "ReadonlyArray") {
            return "list<any>";
        }
        return "any";
    }
    case TypeNode::Kind::Literal:
        return current->name.size() >= 2 && (current->name.front() == '"' || current->name.front() == '\'') ? "text"
                                                                                                          : "float";
    case TypeNode::Kind::Array:
    case TypeNode::Kind::Tuple:
        return "list<any>";
    case TypeNode::Kind::Union:
    case TypeNode::Kind::Intersection:
    case TypeNode::Kind::Object:
    case TypeNode::Kind::Function:
    case TypeNode::Kind::Template:
    case TypeNode::Kind::Keyof:
    case TypeNode::Kind::Unknown:
        return "any";
    }
    return "any";
}

void applyValue(const Node& node, PinSpec& pin)
{
    if (!node.values.is_object()) {
        return;
    }
    const auto found = node.values.find(pin.id);
    if (found != node.values.end() && !found->is_null()) {
        pin.defaultValue = *found;
    }
}

struct MemberPins {
    std::vector<PinSpec> inputs;
    std::vector<PinSpec> outputs;
};

[[nodiscard]] MemberPins memberPins(const Asset& asset, const Graph& graph, const Context& context,
                                    const ObjectOwner& owner, const ObjectMember& member, const Node& node,
                                    std::string_view synthType, bool bind)
{
    MemberPins pins;
    if (owner.alias) {
        const Api& api = *context.api;
        if (!bind) {
            for (const TypeParam& param : member.params) {
                const std::string label = fieldLabel(context, member.label, param.name);
                if (isFunctionType(api, param.type)) {
                    PinSpec made = dataPinOf(param.name, label, "object:Delegate", true, asset, context);
                    applyValue(node, made);
                    pins.inputs.push_back(std::move(made));
                    continue;
                }
                PinSpec made =
                    dataPinOf(param.name, label, aliasPinType(api, param.type), param.optional, asset, context);
                if (param.rest) {
                    made.type = "list<any>";
                    made.editor.clear();
                }
                applyValue(node, made);
                pins.inputs.push_back(std::move(made));
            }
        }
        if (member.property) {
            pins.outputs.push_back(dataPinOf("result", nodeText(context, "pin:value", "Value"),
                                             aliasPinType(api, member.type), false, asset, context));
        } else if (!bind) {
            const TypeRef bare = withoutEmpty(awaited(member.returns));
            if (bare != nullptr && !isName(bare, "void") && !isName(member.returns, "Subscription")) {
                pins.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"),
                                                 aliasPinType(api, bare), false, asset, context));
            }
        }
        return pins;
    }
    Node synth;
    synth.id = node.id;
    synth.type = std::string(synthType);
    synth.data = nlohmann::json::object();
    synth.data["member"] = owner.shape + "." + member.name;
    synth.values = node.values;
    const NodeSpec inner = specOf(asset, graph, synth, context);
    const bool call = synthType == "call.api";
    for (const PinSpec& pin : inner.inputs) {
        if (pin.exec || pin.id == "object") {
            continue;
        }
        const TypeParam* param = paramNamed(member, pin.id);
        const bool function = param != nullptr && isFunctionType(*context.api, param->type);
        if (bind && function) {
            continue;
        }
        PinSpec made = pin;
        if (call && function) {
            made.type = "object:Delegate";
            made.editor.clear();
        }
        pins.inputs.push_back(std::move(made));
    }
    if (bind) {
        return pins;
    }
    for (const PinSpec& pin : inner.outputs) {
        if (pin.exec) {
            continue;
        }
        if (!call && pin.id == "value") {
            PinSpec made = pin;
            made.id = "result";
            pins.outputs.push_back(std::move(made));
            continue;
        }
        pins.outputs.push_back(pin);
    }
    return pins;
}

[[nodiscard]] std::string objectArgs(Build& b, const Graph& graph, const Node& node, const ObjectMember& member,
                                     std::string_view delegatePin)
{
    const Api& api = *b.context.api;
    const NodeSpec& spec = specOfNode(b, graph, node);
    std::vector<std::string> parts;
    bool delegated = false;
    for (const TypeParam& param : member.params) {
        if (isFunctionType(api, param.type)) {
            if (!delegated && !delegatePin.empty()) {
                parts.push_back("__bp.objects.callable(" + inExpr(b, graph, node, delegatePin) + ")");
                delegated = true;
            } else {
                parts.emplace_back();
            }
            continue;
        }
        const PinSpec* pin = inputPin(spec, param.name);
        if (pin == nullptr) {
            parts.emplace_back();
            continue;
        }
        const bool given = wireTo(graph, node.id, param.name) != nullptr || node.values.contains(param.name);
        if (!given && pin->optional) {
            parts.emplace_back();
            continue;
        }
        std::string value = inExpr(b, graph, node, param.name);
        if (param.rest) {
            value = "..." + value;
        }
        parts.push_back(std::move(value));
    }
    while (!parts.empty() && parts.back().empty()) {
        parts.pop_back();
    }
    std::string text;
    for (const std::string& part : parts) {
        if (!text.empty()) {
            text += ", ";
        }
        text += part.empty() ? std::string("undefined") : part;
    }
    return text;
}

bool selfSpec(const Asset& asset, const Node& node, const Context& context, NodeSpec& spec)
{
    if (node.type != "self") {
        return false;
    }
    const Api* api = context.api.get();
    spec.tone = Tone::Pure;
    spec.icon = "cursor-arrow";
    spec.pure = true;
    spec.title = nodeText(context, "node:self", "Self");
    std::string shape;
    std::string expression;
    if (api == nullptr || !selfShapeOf(*api, asset, context, shape, expression)) {
        spec.problem =
            nodeText(context, "reason:selfHere", "Self only exists inside a component or control blueprint");
        spec.outputs.push_back(
            dataPinOf("self", nodeText(context, "pin:self", "Self"), "component", false, asset, context));
        return true;
    }
    spec.subtitle = shape;
    spec.outputs.push_back(
        dataPinOf("self", nodeText(context, "pin:self", "Self"), targetTypeOf(*api, shape), false, asset, context));
    return true;
}

bool objectSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    const bool call = node.type == "object.call";
    const bool get = node.type == "object.get";
    const bool set = node.type == "object.set";
    const bool bind = node.type == "object.bind";
    if (!call && !get && !set && !bind) {
        return false;
    }
    const Api* api = context.api.get();
    std::string selfShape;
    std::string selfExpression;
    const bool selfHere = api != nullptr && selfShapeOf(*api, asset, context, selfShape, selfExpression);
    const std::string ownerName = textData(node, "owner");
    const std::string memberName = textData(node, bind ? "event" : "member");
    spec.tone = get ? Tone::Pure : Tone::Action;
    spec.icon = bind ? "plug" : (get ? "circle-check" : (set ? "square" : "zap"));
    spec.pure = get;
    ObjectOwner owner;
    const bool ownerFound = api != nullptr && fillOwner(*api, ownerName, owner);
    const ObjectMember* member = ownerFound ? findMember(owner, memberName) : nullptr;
    const std::string typeShown =
        ownerName.empty() ? std::string() : nodeText(context, "type:" + ownerName, ownerName);
    std::string memberShown;
    if (!memberName.empty()) {
        memberShown = nodeText(context, member != nullptr ? member->label : memberName, memberName);
    }
    std::string pair = typeShown;
    if (!memberShown.empty()) {
        pair = pair.empty() ? memberShown : pair + " · " + memberShown;
    }
    if (pair.empty()) {
        spec.title.clear();
    } else if (get) {
        spec.title = fillTemplate(nodeText(context, "node:objectGet", "Get %1"), pair);
    } else if (set) {
        spec.title = fillTemplate(nodeText(context, "node:objectSet", "Set %1"), pair);
    } else {
        spec.title = pair;
    }
    spec.subtitle = typeShown;
    if (!ownerFound) {
        spec.problem = ownerName.empty()
                           ? nodeText(context, "reason:noOwner", "Choose the object type this block works on")
                           : fillTemplate(nodeText(context, "reason:unknownTarget", "“%1” does not exist"), ownerName);
    } else if (member == nullptr) {
        spec.problem = fillTemplate(nodeText(context, "reason:noMember", "“%1” has no such member"), memberName);
    }
    if (member == nullptr) {
        if (get) {
            spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:value", "Value"), "any", false, asset,
                                             context));
            return true;
        }
        spec.inputs.push_back(execPinOf("exec", ""));
        if (!ownerFound || !owner.value) {
            const std::string pinType = ownerFound ? owner.pin : std::string("any");
            const bool bySelf = ownerFound && selfHere && selfFits(*api, owner, selfShape);
            spec.inputs.push_back(dataPinOf("target", nodeText(context, "pin:target", "Target"), pinType, bySelf,
                                            asset, context));
        }
        if (bind) {
            spec.inputs.push_back(dataPinOf("delegate", nodeText(context, "pin:delegate", "Delegate"),
                                            "object:Delegate", false, asset, context));
        }
        spec.outputs.push_back(execPinOf("then", ""));
        if (bind) {
            spec.outputs.push_back(dataPinOf("subscription", nodeText(context, "pin:subscription", "Subscription"),
                                             "object:Subscription", false, asset, context));
        } else if (call) {
            spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"), "any", false, asset,
                                             context));
        }
        return true;
    }
    if (call || set || bind) {
        spec.inputs.push_back(execPinOf("exec", ""));
    }
    if (!owner.value) {
        const bool bySelf = selfHere && selfFits(*api, owner, selfShape);
        spec.inputs.push_back(
            dataPinOf("target", nodeText(context, "pin:target", "Target"), owner.pin, bySelf, asset, context));
    }
    const std::string synthType = bind ? "call.api" : (get ? "get.api" : (set ? "set.api" : "call.api"));
    MemberPins pins = memberPins(asset, graph, context, owner, *member, node, synthType, bind);
    for (PinSpec& pin : pins.inputs) {
        spec.inputs.push_back(std::move(pin));
    }
    if (bind) {
        spec.inputs.push_back(dataPinOf("delegate", nodeText(context, "pin:delegate", "Delegate"), "object:Delegate",
                                        false, asset, context));
    }
    if (call || set || bind) {
        spec.outputs.push_back(execPinOf("then", ""));
    }
    for (PinSpec& pin : pins.outputs) {
        spec.outputs.push_back(std::move(pin));
    }
    if (bind) {
        spec.outputs.push_back(dataPinOf("subscription", nodeText(context, "pin:subscription", "Subscription"),
                                         "object:Subscription", false, asset, context));
    }
    spec.latent = !get && !set && awaitable(member->returns);
    if (get && !member->property) {
        spec.problem = fillTemplate(nodeText(context, "reason:notProperty", "“%1” is not a value that can be read"),
                                    member->label);
    }
    if (set && !member->property) {
        spec.problem = fillTemplate(nodeText(context, "reason:notProperty", "“%1” is not a value that can be read"),
                                    member->label);
    } else if (set && member->readonly) {
        spec.problem = fillTemplate(nodeText(context, "reason:readOnlyMember", "“%1” cannot be changed"),
                                    member->label);
    }
    if (call && member->property) {
        spec.problem = fillTemplate(nodeText(context, "reason:notMethod", "“%1” is a value, not a function"),
                                    member->label);
    }
    if (bind && !member->event) {
        spec.problem = fillTemplate(nodeText(context, "reason:notEvent", "“%1” is not an event"), member->label);
    }
    return true;
}

bool objectsSpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    if (node.type == "self") {
        return selfSpec(asset, node, context, spec);
    }
    return objectSpec(asset, graph, node, context, spec);
}

[[nodiscard]] std::string memberTarget(Build& b, const Graph& graph, const Node& node, const ObjectOwner& owner)
{
    if (owner.value) {
        return "globalThis." + owner.name;
    }
    if (wireTo(graph, node.id, "target") == nullptr && !node.values.contains("target") && b.context.api != nullptr) {
        std::string selfShape;
        std::string selfExpression;
        if (selfShapeOf(*b.context.api, b.asset, b.context, selfShape, selfExpression)
            && selfFits(*b.context.api, owner, selfShape)) {
            return selfExpression;
        }
    }
    return inExpr(b, graph, node, "target");
}

void putGuardEnd(Build& b)
{
    --b.depth;
    put(b, "}");
}

void emitObjectCall(Build& b, const Graph& graph, const Node& node, const ObjectOwner& owner,
                    const ObjectMember& member, const std::string& leave)
{
    const NodeSpec& spec = specOfNode(b, graph, node);
    const bool latent = spec.latent && b.awaiting;
    const bool result = outputPin(spec, "result") != nullptr;
    const std::string call =
        "__bp.objects.invoke(__ot, " + jsString(member.name) + ", [" + objectArgs(b, graph, node, member, "") + "])";
    put(b, "const __ot = " + memberTarget(b, graph, node, owner) + ";");
    if (result) {
        put(b, "let __ov = " + defaultOf(b, resultTypeOf(b, graph, node)) + ";");
    }
    put(b, "if (__ot !== null && __ot !== undefined) {");
    ++b.depth;
    if (latent) {
        put(b, "__bp.wait(__r);");
    }
    std::string statement = result ? "__ov = " : "";
    statement += latent ? "await " : "";
    statement += call + ";";
    put(b, statement);
    if (latent) {
        put(b, "if (__bp.stopped(__r)) " + leave);
    }
    putGuardEnd(b);
    if (result) {
        std::string text = "__f.out[" + jsString(node.id) + "] = { result: __ov";
        for (const PinSpec& pin : spec.outputs) {
            if (pin.exec || pin.id == "result") {
                continue;
            }
            text += ", " + jsString(pin.id) + ": __ov === null || __ov === undefined ? " + defaultOf(b, pin.type)
                  + " : __ov[" + jsString(pin.id) + "]";
        }
        put(b, text + " };");
    }
    emitNext(b, graph, node, "then");
}

void emitObjectSet(Build& b, const Graph& graph, const Node& node, const ObjectOwner& owner,
                   const ObjectMember& member)
{
    put(b, "const __ot = " + memberTarget(b, graph, node, owner) + ";");
    put(b, "if (__ot !== null && __ot !== undefined) {");
    ++b.depth;
    put(b, "__bp.objects.write(__ot, " + jsString(member.name) + ", " + inExpr(b, graph, node, "value") + ");");
    putGuardEnd(b);
    emitNext(b, graph, node, "then");
}

void emitObjectBind(Build& b, const Graph& graph, const Node& node, const ObjectOwner& owner,
                    const ObjectMember& member, const std::string& leave)
{
    const NodeSpec& spec = specOfNode(b, graph, node);
    const bool latent = spec.latent && b.awaiting;
    const std::string args = objectArgs(b, graph, node, member, "delegate");
    put(b, "const __ot = " + memberTarget(b, graph, node, owner) + ";");
    put(b, "let __os = null;");
    put(b, "if (__ot !== null && __ot !== undefined) {");
    ++b.depth;
    if (latent) {
        put(b, "__bp.wait(__r);");
    }
    std::string statement = "__os = ";
    statement += latent ? "await " : "";
    statement += "__bp.objects.bind(__ot, " + jsString(member.name) + ", [" + args + "]);";
    put(b, statement);
    if (latent) {
        put(b, "if (__bp.stopped(__r)) " + leave);
    }
    putGuardEnd(b);
    put(b, "__f.out[" + jsString(node.id) + "] = { subscription: __os };");
    emitNext(b, graph, node, "then");
}

bool objectExec(Build& b, const Graph& graph, const Node& node, std::string_view)
{
    const std::string& type = node.type;
    if (type != "object.call" && type != "object.set" && type != "object.bind") {
        return false;
    }
    const Api* api = b.context.api.get();
    ObjectOwner owner;
    if (api == nullptr || !fillOwner(*api, textData(node, "owner"), owner)) {
        emitEnd(b);
        return true;
    }
    const bool bind = type == "object.bind";
    const ObjectMember* member = findMember(owner, textData(node, bind ? "event" : "member"));
    if (member == nullptr) {
        emitEnd(b);
        return true;
    }
    const std::string leave = graph.kind == GraphKind::Function ? "return __ret;" : "return;";
    if (type == "object.call") {
        emitObjectCall(b, graph, node, owner, *member, leave);
        return true;
    }
    if (type == "object.set") {
        emitObjectSet(b, graph, node, owner, *member);
        return true;
    }
    emitObjectBind(b, graph, node, owner, *member, leave);
    return true;
}

bool objectPure(Build& b, const Graph& graph, const Node& node)
{
    if (node.type == "self") {
        const Api* api = b.context.api.get();
        std::string shape;
        std::string expression;
        if (api != nullptr && selfShapeOf(*api, b.asset, b.context, shape, expression)) {
            put(b, "return { self: " + expression + " };");
        } else {
            put(b, "return { self: null };");
        }
        return true;
    }
    if (node.type != "object.get") {
        return false;
    }
    const std::string fallback = "return { result: " + defaultOf(b, resultTypeOf(b, graph, node)) + " };";
    const Api* api = b.context.api.get();
    ObjectOwner owner;
    if (api == nullptr || !fillOwner(*api, textData(node, "owner"), owner)) {
        put(b, fallback);
        return true;
    }
    const ObjectMember* member = findMember(owner, textData(node, "member"));
    if (member == nullptr || !member->property) {
        put(b, fallback);
        return true;
    }
    put(b, "const __ot = " + memberTarget(b, graph, node, owner) + ";");
    put(b, "return { result: __ot === null || __ot === undefined ? " + defaultOf(b, resultTypeOf(b, graph, node))
                + " : __bp.objects.read(__ot, " + jsString(member->name) + ") };");
    return true;
}

void objectsCatalog(const Asset& asset, const Graph&, const Context& context, std::vector<FamilyEntry>& entries)
{
    const Api* api = context.api.get();
    if (api == nullptr) {
        return;
    }
    std::string selfShape;
    std::string selfExpression;
    if (selfShapeOf(*api, asset, context, selfShape, selfExpression)) {
        Node node;
        node.values = nlohmann::json::object();
        node.data = nlohmann::json::object();
        node.type = "self";
        entries.push_back(FamilyEntry{.id = "self", .group = "objects", .node = node, .english = "Self",
                                      .keywords = "self this own component 自己 自身"});
    }
    for (const ObjectOwner& owner : catalogOwners(*api)) {
        for (const ObjectMember& member : owner.members) {
            if (skippedObjectMember(owner, member)) {
                continue;
            }
            const std::string typeShown = nodeText(context, "type:" + owner.name, owner.name);
            const std::string memberShown = nodeText(context, member.label, member.name);
            const std::string pair = typeShown + " · " + memberShown;
            const std::string getTitle = fillTemplate(nodeText(context, "node:objectGet", "Get %1"), pair);
            const std::string setTitle = fillTemplate(nodeText(context, "node:objectSet", "Set %1"), pair);
            const std::string words = owner.name + "." + member.name + " object member";
            const std::string prefix = owner.name + ":" + member.name;
            Node node;
            node.values = nlohmann::json::object();
            node.data = nlohmann::json::object();
            node.data["owner"] = owner.name;
            if (member.event) {
                node.type = "object.bind";
                node.data["event"] = member.name;
                entries.push_back(FamilyEntry{.id = "object.bind:" + prefix, .group = "objects", .node = node,
                                              .english = pair, .keywords = "bind listen event " + words});
                continue;
            }
            if (member.property) {
                node.type = "object.get";
                node.data["member"] = member.name;
                entries.push_back(FamilyEntry{.id = "object.get:" + prefix, .group = "objects", .node = node,
                                              .english = getTitle, .keywords = "get read state " + words});
                if (member.readonly) {
                    continue;
                }
                node.type = "object.set";
                entries.push_back(FamilyEntry{.id = "object.set:" + prefix, .group = "objects", .node = node,
                                              .english = setTitle, .keywords = "set write " + words});
                continue;
            }
            node.type = "object.call";
            node.data["member"] = member.name;
            entries.push_back(FamilyEntry{.id = "object.call:" + prefix, .group = "objects", .node = node,
                                          .english = pair, .keywords = "call function " + words});
        }
    }
}

void objectsCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                  std::vector<Diagnostic>& out)
{
    const bool call = node.type == "object.call";
    const bool get = node.type == "object.get";
    const bool set = node.type == "object.set";
    const bool bind = node.type == "object.bind";
    const Api* api = context.api.get();
    if (node.type == "self") {
        std::string selfShape;
        std::string selfExpression;
        if (api == nullptr || !selfShapeOf(*api, asset, context, selfShape, selfExpression)) {
            out.push_back(Diagnostic{Severity::Error, "bp.selfHere", graph.id, node.id, {},
                                     nodeText(context, "diag:selfHere",
                                              "Self only exists inside a component or control blueprint")});
        }
        return;
    }
    if (!call && !get && !set && !bind) {
        return;
    }
    if (api == nullptr) {
        out.push_back(Diagnostic{Severity::Error, "bp.noApi", graph.id, node.id, {},
                                 nodeText(context, "diag:noApi",
                                          "This blueprint cannot be compiled without the script API")});
        return;
    }
    const std::string ownerName = textData(node, "owner");
    const std::string memberName = textData(node, bind ? "event" : "member");
    const auto report = [&](std::string code, std::string key, std::string english, const std::string& name) {
        out.push_back(Diagnostic{Severity::Error, std::move(code), graph.id, node.id, {},
                                 fillTemplate(nodeText(context, key, english), name)});
    };
    ObjectOwner owner;
    if (!fillOwner(*api, ownerName, owner)) {
        report("bp.missingMember", "diag:unknownMember", "“%1” does not exist", ownerName);
        return;
    }
    const ObjectMember* member = findMember(owner, memberName);
    if (member == nullptr) {
        report("bp.missingMember", "diag:unknownMember", "“%1” does not exist", memberName);
        return;
    }
    if ((get || set) && !member->property) {
        report("bp.notProperty", "diag:notProperty", "“%1” is a function, not a value", member->label);
        return;
    }
    if (set && member->readonly) {
        report("bp.readOnlyMember", "diag:readOnlyMember", "“%1” cannot be changed", member->label);
        return;
    }
    if (call && member->property) {
        report("bp.notMethod", "diag:notMethod", "“%1” is a value, not a function", member->label);
        return;
    }
    if (bind && !member->event) {
        report("bp.notEvent", "diag:notEvent", "“%1” is not an event", member->label);
    }
}

}

const Family& objectsFamily()
{
    static const Family family{&objectsSpec, &objectsCatalog, nullptr, nullptr, &objectPure, &objectExec, nullptr,
                               &objectsCheck};
    return family;
}

}
