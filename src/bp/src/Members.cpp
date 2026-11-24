#include "gs/bp/Blueprint.h"

#include "CodeTypes.h"
#include "Families.h"
#include "TimelineShared.h"

#include "gs/bp/Api.h"
#include "gs/bp/Context.h"
#include "gs/bp/Literals.h"
#include "gs/bp/Nodes.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

using Json = nlohmann::ordered_json;

std::string say(const Context& context, std::string_view key)
{
    return context.labels != nullptr ? context.labels->text(key) : std::string();
}

std::string fill(std::string text, const std::vector<std::string>& values)
{
    for (std::size_t index = 0; index < values.size(); ++index) {
        const std::string token = "%" + std::to_string(index + 1);
        std::string result;
        std::size_t at = 0;
        while (true) {
            const std::size_t found = text.find(token, at);
            if (found == std::string::npos) {
                break;
            }
            result.append(text, at, found - at);
            result += values[index];
            at = found + token.size();
        }
        result.append(text, at, std::string::npos);
        text = std::move(result);
    }
    return text;
}

Json field(std::string name, std::string label, std::string kind, Json value)
{
    Json made = Json::object();
    made["name"] = std::move(name);
    made["label"] = std::move(label);
    made["kind"] = std::move(kind);
    made["value"] = std::move(value);
    made["caption"] = "";
    made["info"] = "";
    made["unit"] = "";
    made["choices"] = Json::array();
    made["items"] = Json::array();
    made["entries"] = Json::array();
    return made;
}

Json choiceOf(std::string value, std::string text)
{
    Json made = Json::object();
    made["value"] = std::move(value);
    made["text"] = std::move(text);
    return made;
}

Json itemOf(std::string icon, std::string text, std::string badge, std::string tone)
{
    Json made = Json::object();
    made["icon"] = std::move(icon);
    made["text"] = std::move(text);
    made["badge"] = std::move(badge);
    made["tone"] = std::move(tone);
    return made;
}

Json emptyDetails()
{
    Json made = Json::object();
    made["icon"] = "";
    made["tone"] = "";
    made["title"] = "";
    made["subtitle"] = "";
    made["groups"] = Json::array();
    made["code"] = "";
    made["codeLine"] = 0;
    return made;
}

Json detailsOf(std::string icon, std::string tone, std::string title, std::string subtitle, Json groups)
{
    Json made = emptyDetails();
    made["icon"] = std::move(icon);
    made["tone"] = std::move(tone);
    made["title"] = std::move(title);
    made["subtitle"] = std::move(subtitle);
    made["groups"] = std::move(groups);
    return made;
}

std::string textMember(const nlohmann::json& object, std::string_view key, std::string fallback = {})
{
    if (!object.is_object()) {
        return fallback;
    }
    const auto found = object.find(std::string(key));
    if (found == object.end() || !found->is_string()) {
        return fallback;
    }
    return found->get<std::string>();
}

double numberMember(const nlohmann::json& object, std::string_view key, double fallback)
{
    if (!object.is_object()) {
        return fallback;
    }
    const auto found = object.find(std::string(key));
    if (found == object.end() || !found->is_number()) {
        return fallback;
    }
    return found->get<double>();
}

bool boolMember(const nlohmann::json& object, std::string_view key, bool fallback)
{
    if (!object.is_object()) {
        return fallback;
    }
    const auto found = object.find(std::string(key));
    if (found == object.end() || !found->is_boolean()) {
        return fallback;
    }
    return found->get<bool>();
}

std::string containerName(const Type& type)
{
    switch (type.container) {
    case Container::None:
        return {};
    case Container::List:
        return "list";
    case Container::Set:
        return "set";
    case Container::Dict:
        return "dict";
    }
    return {};
}

std::string editorKindOf(const PinSpec& pin)
{
    if (pin.exec) {
        return "readonly";
    }
    if (pin.editor == "number" || pin.editor == "duration" || pin.editor == "text" || pin.editor == "toggle"
        || pin.editor == "choice" || pin.editor == "key") {
        return pin.editor;
    }
    if (pin.editor == "component") {
        return "choice";
    }
    if (!pin.editor.empty()) {
        return pin.editor;
    }
    const std::optional<Type> type = parseType(pin.type);
    if (!type.has_value()) {
        return "readonly";
    }
    if (type->container != Container::None) {
        return "json";
    }
    switch (type->base) {
    case Base::Bool:
        return "toggle";
    case Base::Int:
    case Base::Float:
        return "number";
    case Base::Duration:
        return "number";
    case Base::Text:
        return "text";
    case Base::Key:
        return "key";
    case Base::Component:
    case Base::Enum:
        return "choice";
    case Base::Struct:
    case Base::Object:
    case Base::Any:
        return "json";
    case Base::Point:
    case Base::Region:
    case Base::Image:
    case Base::Color:
        return "readonly";
    }
    return "readonly";
}

double holdMsOf(const Node& node)
{
    if (node.data.is_object()) {
        const auto direct = node.data.find("holdMs");
        if (direct != node.data.end() && direct->is_number()) {
            return direct->get<double>();
        }
        const auto options = node.data.find("triggerOptions");
        if (options != node.data.end() && options->is_object()) {
            const auto value = options->find("holdMs");
            if (value != options->end() && value->is_number()) {
                return value->get<double>();
            }
        }
    }
    if (node.values.is_object()) {
        const auto value = node.values.find("holdMs");
        if (value != node.values.end() && value->is_number()) {
            return value->get<double>();
        }
    }
    return 500;
}

bool pressesFirst(const Graph& graph, const Node& node)
{
    for (const Wire& wire : graph.wires) {
        if (wire.from.node != node.id || wire.from.pin != "then") {
            continue;
        }
        const Node* next = findNode(graph, wire.to.node);
        if (next != nullptr && next->type == "default.action") {
            return true;
        }
    }
    return false;
}

std::string casesText(const nlohmann::json& data)
{
    std::string text;
    if (!data.is_object()) {
        return text;
    }
    const auto found = data.find("cases");
    if (found == data.end() || !found->is_array()) {
        return text;
    }
    for (const nlohmann::json& entry : *found) {
        if (!text.empty()) {
            text += ", ";
        }
        if (entry.is_string()) {
            text += entry.get<std::string>();
        } else if (entry.is_number_integer()) {
            text += std::to_string(entry.get<long long>());
        } else if (entry.is_number()) {
            text += std::to_string(entry.get<double>());
        }
    }
    return text;
}

std::string variableRef(const nlohmann::json& data)
{
    const std::string local = textMember(data, "variable");
    if (!local.empty()) {
        return local;
    }
    const std::string shared = textMember(data, "blueprintVar");
    if (!shared.empty()) {
        return "bpvar." + shared;
    }
    const std::string profile = textMember(data, "profileVar");
    if (!profile.empty()) {
        return "vars." + profile;
    }
    const std::string global = textMember(data, "globalVar");
    if (!global.empty()) {
        return "globals." + global;
    }
    return {};
}

std::string overloadText(const nlohmann::json& data)
{
    if (!data.is_object()) {
        return {};
    }
    const auto found = data.find("overload");
    if (found == data.end()) {
        return {};
    }
    if (found->is_number_integer()) {
        return std::to_string(found->get<long long>());
    }
    if (found->is_number_unsigned()) {
        return std::to_string(found->get<unsigned long long>());
    }
    if (found->is_string()) {
        return found->get<std::string>();
    }
    return {};
}

const ApiMember* apiMemberOf(const Context& context, std::string_view path)
{
    if (context.api == nullptr || path.empty()) {
        return nullptr;
    }
    const std::size_t dot = path.find('.');
    if (dot == std::string_view::npos) {
        return context.api->find(path);
    }
    return context.api->function(path.substr(0, dot), path.substr(dot + 1));
}

Json eventChoicesOf(const Context& context, const ControlInfo* control, const std::string& current)
{
    Json choices = Json::array();
    if (context.api != nullptr && control != nullptr) {
        for (const ApiMember* member : context.api->members(control->type)) {
            if (member == nullptr || !isEventMember(*context.api, *member)) {
                continue;
            }
            const std::string label = member->label.empty() ? member->name : member->label;
            const std::string translated = say(context, label);
            choices.push_back(choiceOf(member->name, translated.empty() ? label : translated));
        }
    }
    bool found = false;
    for (const Json& choice : choices) {
        if (choice.value("value", std::string()) == current) {
            found = true;
        }
    }
    if (!found && !current.empty()) {
        choices.push_back(choiceOf(current, current));
    }
    return choices;
}

std::string paramNameBase(const Context& context)
{
    const std::string text = say(context, "name:newParam");
    return validName(text) ? text : std::string("NewParam");
}

Json typeChoices(const Asset& asset, const Context& context, bool allowExec)
{
    Json choices = Json::array();
    for (const char* base : {"bool", "int", "float", "text", "point", "region", "image", "color", "key", "duration",
                             "component", "any"}) {
        const std::string_view name(base);
        std::string text = typeTitle(asset, context, base);
        std::string_view pickedKey;
        if (name == "int") {
            pickedKey = "variable:type:integer";
        } else if (name == "float") {
            pickedKey = "variable:type:decimal";
        }
        if (!pickedKey.empty()) {
            const std::string picked = say(context, pickedKey);
            if (!picked.empty()) {
                text = picked;
            }
        }
        choices.push_back(choiceOf(base, std::move(text)));
    }
    for (const StructDef& def : asset.structs) {
        const std::string type = "struct:" + def.id;
        choices.push_back(choiceOf(type, def.name.empty() ? typeTitle(asset, context, type) : def.name));
    }
    for (const EnumDef& def : asset.enums) {
        const std::string type = "enum:" + def.id;
        choices.push_back(choiceOf(type, def.name.empty() ? typeTitle(asset, context, type) : def.name));
    }
    for (const StructDef& def : context.codeStructs) {
        const std::string type = "struct:" + def.id;
        choices.push_back(choiceOf(type, def.name.empty() ? typeTitle(asset, context, type) : def.name));
    }
    for (const EnumDef& def : context.codeEnums) {
        const std::string type = "enum:" + def.id;
        choices.push_back(choiceOf(type, def.name.empty() ? typeTitle(asset, context, type) : def.name));
    }
    if (allowExec) {
        const std::string text = say(context, "type:exec");
        choices.push_back(choiceOf("exec", text.empty() ? std::string("exec") : text));
    }
    return choices;
}

Json containerChoices(const Context& context)
{
    Json choices = Json::array();
    choices.push_back(choiceOf("", say(context, "variable:single")));
    choices.push_back(choiceOf("list", say(context, "variable:list")));
    choices.push_back(choiceOf("set", say(context, "variable:set")));
    choices.push_back(choiceOf("dict", say(context, "variable:dict")));
    return choices;
}

std::vector<Param> paramsOfLocals(const std::vector<Variable>& locals)
{
    std::vector<Param> params;
    params.reserve(locals.size());
    for (const Variable& local : locals) {
        Param param;
        param.id = local.id;
        param.name = local.name;
        param.type = local.type;
        param.defaultValue = local.defaultValue;
        params.push_back(std::move(param));
    }
    return params;
}

std::vector<Param> paramsOfData(const nlohmann::json& data)
{
    std::vector<Param> params;
    if (!data.is_object()) {
        return params;
    }
    const auto found = data.find("params");
    if (found == data.end() || !found->is_array()) {
        return params;
    }
    for (const nlohmann::json& entry : *found) {
        Param param;
        param.id = textMember(entry, "id");
        param.name = textMember(entry, "name");
        param.type = textMember(entry, "type", "any");
        if (entry.is_object() && entry.contains("default")) {
            param.defaultValue = entry["default"];
        }
        params.push_back(std::move(param));
    }
    return params;
}

Json paramsField(const Asset& asset, const Context& context, std::string name, std::string label,
                 const std::vector<Param>& params, bool defaults, bool allowExec)
{
    Json rows = Json::array();
    Json items = Json::array();
    for (const Param& param : params) {
        std::string base = param.type;
        std::string container;
        if (const std::optional<Type> parsed = parseType(param.type)) {
            base = formatType(elementOf(*parsed));
            container = containerName(*parsed);
        }
        Json entry = Json::object();
        entry["id"] = param.id;
        entry["name"] = param.name;
        entry["type"] = param.type;
        entry["base"] = std::move(base);
        entry["container"] = std::move(container);
        if (defaults) {
            entry["default"] = param.defaultValue;
        }
        rows.push_back(std::move(entry));
        items.push_back(itemOf("", param.name, typeTitle(asset, context, param.type), ""));
    }
    Json made = field(std::move(name), std::move(label), "params", std::move(rows));
    made["items"] = std::move(items);
    made["types"] = typeChoices(asset, context, allowExec);
    made["containers"] = containerChoices(context);
    made["defaults"] = defaults;
    made["allowExec"] = allowExec;
    made["newName"] = paramNameBase(context);
    return made;
}

bool execAllowed(const Graph& graph)
{
    switch (graph.kind) {
    case GraphKind::Event:
    case GraphKind::Function:
    case GraphKind::Machine:
    case GraphKind::State:
        return false;
    case GraphKind::Macro:
    case GraphKind::Collapsed:
        return true;
    }
    return false;
}

Json countField(const Context& context, const Node& node)
{
    Json count = field("count", say(context, "param:count"), "number", numberMember(node.data, "count", 2));
    count["min"] = 2;
    count["max"] = 16;
    count["step"] = 1;
    return count;
}

Json valueFieldOf(const Node& node, const PinSpec& pin, const Context& context)
{
    Json value = pin.defaultValue;
    bool given = false;
    if (node.values.is_object()) {
        const auto found = node.values.find(pin.id);
        if (found != node.values.end()) {
            value = *found;
            given = true;
        }
    }
    const std::string kind = editorKindOf(pin);
    Json made = field(pin.id, pin.label.empty() ? pin.id : pin.label, kind, value);
    if (kind == "json") {
        made["type"] = pin.type;
        made["info"] = say(context, "detail:jsonValue");
    }
    if (kind == "toggle" && !value.is_boolean()) {
        made["value"] = boolMember(node.values, pin.id, false);
    }
    if (!given) {
        made["isDefault"] = true;
    }
    if (pin.min.has_value()) {
        made["min"] = *pin.min;
    }
    if (pin.max.has_value()) {
        made["max"] = *pin.max;
    }
    if (pin.step.has_value()) {
        made["step"] = *pin.step;
    }
    if (!pin.unit.empty()) {
        made["unit"] = pin.unit;
    }
    for (const Choice& choice : pin.choices) {
        made["choices"].push_back(choiceOf(choice.value, choice.text));
    }
    return made;
}

std::string convertSourceOf(const Asset& asset, const Graph& graph, const Node& node, std::string_view declared,
                            const Context& context)
{
    if (declared != "any") {
        return std::string(declared);
    }
    for (const Wire& wire : graph.wires) {
        if (wire.to.node != node.id || wire.to.pin != "value") {
            continue;
        }
        const Node* source = findNode(graph, wire.from.node);
        if (source == nullptr) {
            return std::string(declared);
        }
        const std::string type = resolvedType(asset, graph, *source, wire.from.pin, context);
        return type.empty() ? std::string(declared) : type;
    }
    return std::string(declared);
}

std::vector<std::string> convertTargets(const Asset& asset, const Context& context, std::string_view from)
{
    std::vector<std::string> targets;
    for (const char* candidate : {"int", "float", "text", "point", "region", "duration", "bool", "key", "image",
                                  "color", "component"}) {
        if (explicitConvert(from, candidate)) {
            targets.emplace_back(candidate);
        }
    }
    for (const EnumDef& choices : asset.enums) {
        const std::string name = "enum:" + choices.id;
        if (explicitConvert(from, name)) {
            targets.push_back(name);
        }
    }
    for (const EnumDef& choices : context.codeEnums) {
        const std::string name = "enum:" + choices.id;
        if (explicitConvert(from, name)) {
            targets.push_back(name);
        }
    }
    return targets;
}

std::string convertChoiceLabel(const Asset& asset, const Context& context, std::string_view type)
{
    const std::optional<Type> parsed = parseType(type);
    if (parsed && parsed->container == Container::None && (parsed->base == Base::Int || parsed->base == Base::Float)) {
        return std::string(type);
    }
    const std::string title = typeTitle(asset, context, type);
    return title.empty() ? std::string(type) : title;
}

Json nodeFields(const Asset& asset, const Graph& graph, const Node& node, const Context& context)
{
    Json fields = Json::array();
    std::set<std::string, std::less<>> named;
    const std::string& type = node.type;
    detail::familyFields(asset, graph, node, context, fields, named);
    if (type == "struct.break" || type == "struct.setMembers" || type == "break.object") {
        named.insert("hideUnconnected");
        fields.push_back(field("hideUnconnected", say(context, "detail:hideUnconnected"), "toggle",
                               boolMember(node.data, "hideUnconnected", false)));
    }
    if (type == "event.key") {
        named.insert("key");
        fields.push_back(field("key", say(context, "detail:key"), "key", textMember(node.data, "key")));
        named.insert("keyVariable");
        Json source = field("keyVariable", say(context, "detail:keyVariable"), "choice",
                            textMember(node.data, "keyVariable"));
        source["choices"].push_back(choiceOf("", say(context, "detail:keyTyped")));
        for (const Variable& each : asset.variables) {
            if (each.type == "key") {
                source["choices"].push_back(choiceOf(each.id, each.name));
            }
        }
        fields.push_back(std::move(source));
        named.insert("trigger");
        Json when = field("trigger", say(context, "detail:when"), "choice", textMember(node.data, "trigger", "onTap"));
        for (const std::string_view method : {"onPress", "onRelease", "whileHeld", "onTap", "onLongPress",
                                              "onDoubleTap"}) {
            when["choices"].push_back(choiceOf(std::string(method), say(context, "when:" + std::string(method))));
        }
        fields.push_back(std::move(when));
        if (textMember(node.data, "trigger", "onTap") == "onLongPress") {
            named.insert("holdMs");
            Json hold = field("holdMs", say(context, "detail:holdFor"), "duration", holdMsOf(node));
            hold["unit"] = say(context, "unit:s");
            hold["min"] = 100;
            hold["max"] = 10000;
            hold["step"] = 100;
            fields.push_back(std::move(hold));
        }
    } else if (type == "event.control") {
        named.insert("control");
        const std::string current = textMember(node.data, "control");
        Json control = field("control", say(context, "detail:control"), "choice", current);
        if (!context.ownControl.empty() || asset.kind == AssetKind::Component) {
            control["choices"].push_back(choiceOf("", say(context, "detail:ownControl")));
        }
        for (const ControlInfo& info : context.controls) {
            control["choices"].push_back(choiceOf(info.id, info.name));
        }
        fields.push_back(std::move(control));
        const ControlInfo own{.id = "",
                              .name = say(context, "detail:ownControl"),
                              .type = baseShapeOf(context),
                              .key = {}};
        const ControlInfo* info = nullptr;
        if (current.empty() && asset.kind == AssetKind::Component) {
            info = &own;
        }
        for (const ControlInfo& candidate : context.controls) {
            if (candidate.id == (current.empty() ? context.ownControl : current)) {
                info = &candidate;
            }
        }
        named.insert("event");
        Json event = field("event", say(context, "detail:event"), "choice", textMember(node.data, "event"));
        event["choices"] = eventChoicesOf(context, info, textMember(node.data, "event"));
        fields.push_back(std::move(event));
        named.insert("consume");
        const bool keyed = info != nullptr && !info->key.empty();
        Json consume = field("consume", say(context, keyed ? "detail:consume" : "detail:consumeScreen"), "choice",
                             pressesFirst(graph, node) ? "both" : "logic");
        consume["choices"].push_back(choiceOf("logic", say(context, "consume:logic")));
        consume["choices"].push_back(choiceOf("both", say(context, "consume:both")));
        consume["caption"] = say(context, "detail:consumeCaption");
        fields.push_back(std::move(consume));
    } else if (type == "event.custom") {
        named.insert("name");
        fields.push_back(field("name", say(context, "detail:name"), "text", textMember(node.data, "name")));
        named.insert("params");
        fields.push_back(paramsField(asset, context, "params", say(context, "field:params"), paramsOfData(node.data), true,
                                     false));
        named.insert("public");
        fields.push_back(field("public", say(context, "detail:public"), "toggle",
                               boolMember(node.data, "public", false)));
    } else if (type == "event.override") {
        named.insert("event");
        const std::string current = textMember(node.data, "event");
        Json event = field("event", say(context, "detail:event"), "choice", current);
        bool found = false;
        for (const OverrideChoice& choice : overridableMembers(context)) {
            if (choice.returns) {
                continue;
            }
            event["choices"].push_back(choiceOf(choice.name, choice.title));
            found = found || choice.name == current;
        }
        if (!found && !current.empty()) {
            event["choices"].push_back(choiceOf(current, current));
        }
        fields.push_back(std::move(event));
    } else if (type == "call.super") {
        named.insert("method");
        const std::string current = textMember(node.data, "method");
        Json method = field("method", say(context, "detail:method"), "choice", current);
        bool found = false;
        for (const CodeMethod& choice : context.codeMethods) {
            if (!choice.hasDefault) {
                continue;
            }
            method["choices"].push_back(choiceOf(choice.name, choice.name));
            found = found || choice.name == current;
        }
        if (!found && !current.empty()) {
            method["choices"].push_back(choiceOf(current, current));
        }
        fields.push_back(std::move(method));
    } else if (type == "flow.sequence") {
        named.insert("count");
        fields.push_back(countField(context, node));
    } else if (type == "flow.multiGate") {
        named.insert("count");
        fields.push_back(countField(context, node));
        named.insert("random");
        fields.push_back(field("random", say(context, "detail:random"), "toggle",
                               boolMember(node.data, "random", false)));
        named.insert("loop");
        fields.push_back(field("loop", say(context, "detail:loop"), "toggle", boolMember(node.data, "loop", false)));
        named.insert("startIndex");
        Json start = field("startIndex", say(context, "detail:startIndex"), "number",
                           numberMember(node.data, "startIndex", 0));
        start["min"] = 0;
        start["max"] = 15;
        start["step"] = 1;
        fields.push_back(std::move(start));
    } else if (type == "flow.gate" || type == "flow.doOnce") {
        named.insert("startClosed");
        fields.push_back(field("startClosed", say(context, "detail:startClosed"), "toggle",
                               boolMember(node.data, "startClosed", false)));
    } else if (type == "enum.value") {
        named.insert("option");
        Json option = field("option", say(context, "detail:option"), "choice", textMember(node.data, "option"));
        if (const EnumDef* defined = findEnum(context, asset, textMember(node.data, "enum"))) {
            for (const std::string& each : defined->options) {
                option["choices"].push_back(choiceOf(each, each));
            }
        }
        fields.push_back(std::move(option));
    } else if (type == "flow.switch") {
        named.insert("on");
        Json on = field("on", say(context, "detail:switchOn"), "choice", textMember(node.data, "on", "int"));
        on["choices"].push_back(choiceOf("int", typeTitle(asset, context, "int")));
        on["choices"].push_back(choiceOf("text", typeTitle(asset, context, "text")));
        for (const EnumDef& def : asset.enums) {
            on["choices"].push_back(choiceOf("enum:" + def.id, def.name));
        }
        for (const EnumDef& def : context.codeEnums) {
            on["choices"].push_back(choiceOf("enum:" + def.id, def.name));
        }
        fields.push_back(std::move(on));
        named.insert("cases");
        const std::string key = textMember(node.data, "on", "int");
        if (key.starts_with("enum:")) {
            Json cases = field("cases", say(context, "detail:cases"), "list", Json::array());
            if (const EnumDef* def = findEnum(context, asset, key.substr(5))) {
                for (const std::string& option : def->options) {
                    cases["items"].push_back(itemOf("", option, "", ""));
                }
            }
            fields.push_back(std::move(cases));
        } else {
            Json cases = field("cases", say(context, "detail:cases"), "text", casesText(node.data));
            cases["caption"] = say(context, "detail:casesCaption");
            fields.push_back(std::move(cases));
        }
    } else if (type == "flow.timeline") {
        const TimelineSpec timeline = detail::timelineOf(node.data);
        named.insert("name");
        fields.push_back(field("name", say(context, "detail:name"), "text", timeline.name));
        named.insert("length");
        Json length = field("length", say(context, "detail:length"), "number", timeline.length);
        length["min"] = 0.01;
        length["step"] = 0.1;
        length["unit"] = say(context, "unit:s");
        fields.push_back(std::move(length));
        named.insert("loop");
        fields.push_back(field("loop", say(context, "detail:loop"), "toggle", timeline.loop));
        named.insert("autoPlay");
        fields.push_back(field("autoPlay", say(context, "detail:autoPlay"), "toggle", timeline.autoPlay));
        named.insert("editTimeline");
        fields.push_back(field("editTimeline", say(context, "detail:editTimeline"), "action", ""));
    } else if (type == "math.expression") {
        named.insert("expression");
        fields.push_back(field("expression", say(context, "detail:expression"), "text",
                               textMember(node.data, "expression")));
    } else if (type == "var.get" || type == "var.set") {
        named.insert("variable");
        Json variable = field("variable", say(context, "detail:variable"), "choice", variableRef(node.data));
        for (const Variable& each : asset.variables) {
            variable["choices"].push_back(choiceOf(each.id, each.name));
        }
        if (graph.kind == GraphKind::Function) {
            for (const Variable& each : graph.locals) {
                variable["choices"].push_back(choiceOf(each.id, each.name));
            }
        }
        for (const ProfileVariable& each : context.vars) {
            variable["choices"].push_back(
                choiceOf("vars." + each.id, each.name + " · " + say(context, "badge:global")));
        }
        for (const BlueprintVariable& each : context.blueprintVars) {
            variable["choices"].push_back(choiceOf("bpvar." + blueprintVariableRef(each.file, each.id),
                                                  each.name + " · " + say(context, "badge:shared")));
        }
        fields.push_back(std::move(variable));
    } else if (type == "machine.state") {
        named.insert("name");
        const Graph* state = findGraph(asset, textMember(node.data, "state"));
        fields.push_back(field("name", say(context, "detail:name"), "text",
                               state != nullptr ? state->name : std::string()));
        named.insert("start");
        fields.push_back(field("start", say(context, "detail:start"), "toggle",
                               boolMember(node.data, "start", false)));
    } else if (type == "convert") {
        const std::string from = convertSourceOf(asset, graph, node, textMember(node.data, "from", "any"), context);
        named.insert("from");
        fields.push_back(field("from", say(context, "detail:from"), "readonly", from));
        named.insert("to");
        Json to = field("to", say(context, "detail:to"), "choice", textMember(node.data, "to", "any"));
        std::vector<std::string> targets = convertTargets(asset, context, from);
        const std::string current = textMember(node.data, "to", "any");
        if (std::find(targets.begin(), targets.end(), current) == targets.end()) {
            targets.push_back(current);
        }
        for (const std::string& target : targets) {
            to["choices"].push_back(choiceOf(target, convertChoiceLabel(asset, context, target)));
        }
        fields.push_back(std::move(to));
    } else if (type == "call.api") {
        const ApiMember* member = apiMemberOf(context, textMember(node.data, "member"));
        if (member != nullptr && member->overloads.size() > 1) {
            named.insert("overload");
            Json overload = field("overload", say(context, "detail:overload"), "choice", overloadText(node.data));
            const auto formText = [&context](const std::vector<TypeParam>& params) {
                std::string text;
                for (const TypeParam& param : params) {
                    if (!text.empty()) {
                        text += ", ";
                    }
                    text += param.name + ": " + typeText(param.type);
                }
                return text.empty() ? say(context, "detail:noArguments") : text;
            };
            overload["choices"].push_back(choiceOf("", formText(member->params)));
            for (std::size_t index = 0; index < member->overloads.size(); ++index) {
                overload["choices"].push_back(choiceOf(std::to_string(index), formText(member->overloads[index])));
            }
            fields.push_back(std::move(overload));
        }
    } else if (type == "get.control") {
        named.insert("prop");
        Json choices = Json::array();
        const std::string current = textMember(node.data, "prop");
        const std::string control = textMember(node.data, "control", context.ownControl);
        const bool own = control.empty() && asset.kind == AssetKind::Component;
        if (own) {
            for (const Variable& variable : asset.variables) {
                if (!variable.editable || !validName(variable.name)) {
                    continue;
                }
                const std::string kind = detail::settingKindOf(variable.type);
                if (!detail::readableSetting(kind)) {
                    continue;
                }
                std::string label = variable.name;
                if (variable.extra.is_object()) {
                    const auto shown = variable.extra.find("label");
                    if (shown != variable.extra.end() && shown->is_string() && !shown->get<std::string>().empty()) {
                        label = shown->get<std::string>();
                    }
                }
                choices.push_back(choiceOf(variable.name, label));
            }
        } else {
            for (const ControlInfo& info : context.controls) {
                if (info.id != control) {
                    continue;
                }
                for (const ControlSetting& setting : info.settings) {
                    if (detail::readableSetting(setting.kind)) {
                        choices.push_back(choiceOf(setting.name, setting.label.empty() ? setting.name
                                                                                     : setting.label));
                    }
                }
            }
        }
        if (!choices.empty() || !current.empty()) {
            bool found = false;
            for (const Json& choice : choices) {
                if (choice.value("value", std::string()) == current) {
                    found = true;
                }
            }
            if (!found && !current.empty()) {
                choices.push_back(choiceOf(current, current));
            }
            Json prop = field("prop", say(context, "detail:prop"), "choice", current);
            prop["choices"] = std::move(choices);
            fields.push_back(std::move(prop));
        }
    }
    const NodeSpec spec = specOf(asset, graph, node, context);
    for (const PinSpec& pin : spec.inputs) {
        if (pin.exec || named.contains(pin.id)) {
            continue;
        }
        named.insert(pin.id);
        fields.push_back(valueFieldOf(node, pin, context));
    }
    return fields;
}

Json nodeDetails(const Asset& asset, const Graph& graph, const Node& node, const Context& context)
{
    const NodeSpec spec = specOf(asset, graph, node, context);
    Json groups = Json::array();
    Json fields = nodeFields(asset, graph, node, context);
    if (!spec.problem.empty()) {
        fields.push_back(field("problem", std::string(), "readonly", spec.problem));
    }
    if (!fields.empty()) {
        Json group = Json::object();
        group["title"] = "";
        group["fields"] = std::move(fields);
        groups.push_back(std::move(group));
    }
    if (!spec.pure && node.type != "function.entry" && node.type != "state.entry") {
        Json noteFields = Json::array();
        noteFields.push_back(field("note", say(context, "detail:note"), "text", node.comment));
        Json group = Json::object();
        group["title"] = "";
        group["fields"] = std::move(noteFields);
        groups.push_back(std::move(group));
    }
    std::string subtitle = graph.name;
    if (!spec.badge.empty()) {
        subtitle += " · " + spec.badge;
    }
    const std::string title = spec.title.empty() ? node.type : spec.title;
    return detailsOf(spec.icon, toneName(spec.tone), title, subtitle, std::move(groups));
}

Json commentDetails(const Comment& comment, const Context& context)
{
    Json color = field("color", say(context, "detail:color"), "choice", comment.color);
    for (const std::string_view name : {"neutral", "blue", "green", "amber", "red", "purple"}) {
        color["choices"].push_back(choiceOf(std::string(name), say(context, "color:" + std::string(name))));
    }
    Json fields = Json::array();
    fields.push_back(field("title", say(context, "detail:title"), "text", comment.title));
    fields.push_back(std::move(color));
    Json groups = Json::array();
    Json group = Json::object();
    group["title"] = "";
    group["fields"] = std::move(fields);
    groups.push_back(std::move(group));
    return detailsOf("square", "neutral", comment.title.empty() ? say(context, "node:comment") : comment.title,
                     say(context, "node:comment"), std::move(groups));
}

Json macroDetails(const Asset& asset, const Graph& graph, const Context& context)
{
    Json fields = Json::array();
    fields.push_back(field("name", say(context, "detail:name"), "text", graph.name));
    fields.push_back(paramsField(asset, context, "inputs", say(context, "detail:inputs"), graph.inputs, true, true));
    fields.push_back(paramsField(asset, context, "outputs", say(context, "detail:outputs"), graph.outputs, false, true));
    Json groups = Json::array();
    Json group = Json::object();
    group["title"] = "";
    group["fields"] = std::move(fields);
    groups.push_back(std::move(group));
    return detailsOf("layout-grid", "custom", graph.name, say(context, "type:macro"), std::move(groups));
}

Json functionDetails(const Asset& asset, const Graph& graph, const Context& context)
{
    const bool exec = execAllowed(graph);
    Json fields = Json::array();
    fields.push_back(field("name", say(context, "detail:name"), "text", graph.name));
    fields.push_back(field("public", say(context, "detail:public"), "toggle", graph.isPublic));
    fields.push_back(field("pure", say(context, "detail:pure"), "toggle", graph.pure));
    fields.push_back(field("category", say(context, "detail:category"), "text", graph.category));
    fields.push_back(field("description", say(context, "detail:description"), "text", graph.description));
    fields.push_back(paramsField(asset, context, "inputs", say(context, "detail:inputs"), graph.inputs, true, exec));
    fields.push_back(paramsField(asset, context, "outputs", say(context, "detail:outputs"), graph.outputs, false, exec));
    fields.push_back(
        paramsField(asset, context, "locals", say(context, "detail:locals"), paramsOfLocals(graph.locals), true, false));
    Json groups = Json::array();
    Json group = Json::object();
    group["title"] = "";
    group["fields"] = std::move(fields);
    groups.push_back(std::move(group));
    return detailsOf("workflow", "custom", graph.name, say(context, "type:function"), std::move(groups));
}

Json signatureText(const Graph& graph, const Asset& asset, const Context& context)
{
    std::string text;
    for (const Param& param : graph.inputs) {
        if (!text.empty()) {
            text += ", ";
        }
        text += param.name + ": " + typeTitle(asset, context, param.type);
    }
    text += " → ";
    if (graph.outputs.empty()) {
        text += "-";
    }
    bool first = true;
    for (const Param& param : graph.outputs) {
        if (!first) {
            text += ", ";
        }
        first = false;
        text += param.name + ": " + typeTitle(asset, context, param.type);
    }
    return text;
}

Json interfaceFunctionDetails(const Asset& asset, const Graph& graph, const Context& context)
{
    Json fields = Json::array();
    fields.push_back(field("name", say(context, "detail:name"), "text", graph.name));
    fields.push_back(field("category", say(context, "detail:category"), "text", graph.category));
    fields.push_back(field("description", say(context, "detail:description"), "text", graph.description));
    fields.push_back(paramsField(asset, context, "inputs", say(context, "detail:inputs"), graph.inputs, true, false));
    fields.push_back(paramsField(asset, context, "outputs", say(context, "detail:outputs"), graph.outputs, false, false));
    Json groups = Json::array();
    Json group = Json::object();
    group["title"] = "";
    group["fields"] = std::move(fields);
    groups.push_back(std::move(group));
    return detailsOf("plug", "custom", graph.name, say(context, "type:interfaceFunction"), std::move(groups));
}

Json implementationDetails(const Asset& asset, const Graph& graph, const Context& context)
{
    Json fields = Json::array();
    fields.push_back(field("interface", say(context, "detail:interface"), "value",
                           graph.interfaceName.empty() ? std::string() : graph.interfaceName));
    fields.push_back(field("signature", say(context, "detail:signature"), "value",
                           signatureText(graph, asset, context)));
    Json groups = Json::array();
    Json group = Json::object();
    group["title"] = "";
    group["fields"] = std::move(fields);
    groups.push_back(std::move(group));
    return detailsOf("plug", "custom", graph.name, say(context, "type:implementation"), std::move(groups));
}

Json graphNameDetails(const Graph& graph, const Context& context)
{
    Json fields = Json::array();
    fields.push_back(field("name", say(context, "detail:name"), "text", graph.name));
    Json groups = Json::array();
    Json group = Json::object();
    group["title"] = "";
    group["fields"] = std::move(fields);
    groups.push_back(std::move(group));
    std::string subtitle;
    switch (graph.kind) {
    case GraphKind::Machine:
        subtitle = say(context, "type:machine");
        break;
    case GraphKind::State:
        subtitle = say(context, "type:state");
        break;
    case GraphKind::Macro:
        subtitle = say(context, "type:macro");
        break;
    case GraphKind::Collapsed:
        subtitle = say(context, "type:collapsed");
        break;
    case GraphKind::Event:
    case GraphKind::Function:
        subtitle = "";
        break;
    }
    return detailsOf("workflow", "custom", graph.name, subtitle, std::move(groups));
}

Outcome refuse(std::string reason)
{
    Outcome out;
    out.reason = std::move(reason);
    return out;
}

Outcome changed(Asset asset, std::string key = {}, std::string page = {})
{
    Outcome out;
    out.asset = std::make_shared<const Asset>(std::move(asset));
    out.key = std::move(key);
    out.page = std::move(page);
    return out;
}

std::string reasonNotFound(const Context& context)
{
    return say(context, "reason:notFound");
}

std::string reasonNoField(const Context& context, std::string_view name)
{
    return fill(say(context, "reason:noField"), {std::string(name)});
}

void prunePins(Asset& asset, Graph& graph, std::string_view nodeId, const Context& context)
{
    Node* node = findNode(graph, nodeId);
    if (node == nullptr) {
        return;
    }
    const NodeSpec spec = specOf(asset, graph, *node, context);
    std::set<std::string, std::less<>> inputs;
    std::set<std::string, std::less<>> outputs;
    for (const PinSpec& pin : spec.inputs) {
        inputs.insert(pin.id);
    }
    for (const PinSpec& pin : spec.outputs) {
        outputs.insert(pin.id);
    }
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
    if (node->values.is_object()) {
        for (auto entry = node->values.begin(); entry != node->values.end();) {
            if (inputs.contains(entry.key())) {
                ++entry;
            } else {
                entry = node->values.erase(entry);
            }
        }
    }
}

void pruneFunctionCalls(Asset& asset, const std::string& functionId, const Context& context)
{
    const Graph* function = findGraph(asset, functionId);
    if (function == nullptr) {
        return;
    }
    std::vector<std::pair<std::string, std::string>> targets;
    for (const Node& node : function->nodes) {
        if (node.type == "function.entry" || node.type == "function.return") {
            targets.emplace_back(functionId, node.id);
        }
    }
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "call.function" && textMember(node.data, "function") == functionId) {
                targets.emplace_back(graph.id, node.id);
            }
        }
    }
    for (const auto& [graphId, nodeId] : targets) {
        if (Graph* graph = findGraph(asset, graphId)) {
            prunePins(asset, *graph, nodeId, context);
        }
    }
}

void pruneMacroCalls(Asset& asset, const std::string& macroId, std::string_view file, const Context& context)
{
    std::vector<std::pair<std::string, std::string>> targets;
    if (Graph* macro = findGraph(asset, macroId); macro != nullptr) {
        for (const Node& node : macro->nodes) {
            if (node.type == "macro.entry" || node.type == "macro.exit") {
                targets.emplace_back(macroId, node.id);
            }
        }
    }
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type != "call.macro" || textMember(node.data, "macro") != macroId) {
                continue;
            }
            const std::string used = textMember(node.data, "file");
            if (!used.empty() && used != file) {
                continue;
            }
            targets.emplace_back(graph.id, node.id);
        }
    }
    for (const auto& [graphId, nodeId] : targets) {
        if (Graph* graph = findGraph(asset, graphId)) {
            prunePins(asset, *graph, nodeId, context);
        }
    }
}

bool nameUsedByType(const Asset& asset, std::string_view name)
{
    for (const StructDef& def : asset.structs) {
        if (def.name == name) {
            return true;
        }
    }
    for (const EnumDef& def : asset.enums) {
        if (def.name == name) {
            return true;
        }
    }
    for (const Dispatcher& def : asset.dispatchers) {
        if (def.name == name) {
            return true;
        }
    }
    for (const Graph& graph : asset.graphs) {
        if (graph.kind == GraphKind::Function && graph.name == name) {
            return true;
        }
    }
    return false;
}

bool eventNameUsed(const Asset& asset, std::string_view name, std::string_view exceptNode)
{
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "event.custom" && node.id != exceptNode && textMember(node.data, "name") == name) {
                return true;
            }
        }
    }
    return false;
}

std::string nextId(const Asset& asset, char prefix, std::set<std::string, std::less<>>& used)
{
    std::string id = freshId(asset, prefix);
    while (used.contains(id)) {
        const std::size_t digits = id.find_first_of("0123456789");
        if (digits == std::string::npos) {
            break;
        }
        const long long number = std::stoll(id.substr(digits)) + 1;
        id = id.substr(0, digits) + std::to_string(number);
    }
    used.insert(id);
    return id;
}

bool defaultFromText(const Asset& asset, std::string_view type, std::string_view text, const Context& context,
                     nlohmann::json& value, std::string& reason);

void normalizeIntegerDefault(std::string_view type, nlohmann::json& value)
{
    const std::optional<Type> parsed = parseType(type);
    if (!parsed.has_value() || parsed->container != Container::None || parsed->base != Base::Int) {
        return;
    }
    if (value.is_number()) {
        value = static_cast<long long>(std::llround(value.get<double>()));
    }
}

bool normalizeParams(const Asset& asset, const nlohmann::json& value, const std::vector<Param>& existing,
                     const Context& context, std::vector<Param>& result, std::string& reason, bool allowExec = false)
{
    if (!value.is_array()) {
        reason = reasonNotFound(context);
        return false;
    }
    std::set<std::string, std::less<>> names;
    std::set<std::string, std::less<>> ids;
    for (const nlohmann::json& entry : value) {
        Param param;
        bool hasDefault = false;
        bool hasText = false;
        std::string defaultText;
        if (entry.is_string()) {
            param.name = entry.get<std::string>();
            param.type = "any";
        } else if (entry.is_object()) {
            param.name = textMember(entry, "name");
            param.type = textMember(entry, "type", "any");
            param.id = textMember(entry, "id");
            if (entry.contains("default")) {
                param.defaultValue = entry["default"];
                hasDefault = true;
            }
            if (entry.contains("defaultText") && entry["defaultText"].is_string()) {
                defaultText = entry["defaultText"].get<std::string>();
                hasText = true;
            }
        } else {
            reason = reasonNotFound(context);
            return false;
        }
        if (!validName(param.name)) {
            reason = fill(say(context, "reason:typeName"), {param.name});
            return false;
        }
        if (!names.insert(param.name).second) {
            reason = fill(say(context, "reason:typeTaken"), {param.name});
            return false;
        }
        if (!parseType(param.type).has_value() && !(allowExec && param.type == "exec")) {
            param.type = "any";
        }
        if (param.id.empty() || ids.contains(param.id)) {
            for (const Param& old : existing) {
                if (old.name == param.name) {
                    param.id = old.id;
                    break;
                }
            }
        }
        if (param.id.empty() || ids.contains(param.id)) {
            param.id = nextId(asset, 'p', ids);
        }
        ids.insert(param.id);
        const Param* old = nullptr;
        for (const Param& each : existing) {
            if (each.id == param.id) {
                old = &each;
                break;
            }
        }
        if (hasText) {
            nlohmann::json made;
            if (!defaultFromText(asset, param.type, defaultText, context, made, reason)) {
                return false;
            }
            param.defaultValue = std::move(made);
        } else if (!hasDefault) {
            param.defaultValue = old != nullptr && old->type == param.type ? old->defaultValue
                                                                          : defaultValue(asset, param.type, &context);
        }
        normalizeIntegerDefault(param.type, param.defaultValue);
        result.push_back(std::move(param));
    }
    return true;
}

bool addDefaultAction(Asset& asset, Graph& graph, std::string_view eventId)
{
    const Node* event = findNode(graph, eventId);
    if (event == nullptr) {
        return false;
    }
    std::size_t index = graph.wires.size();
    for (std::size_t at = 0; at < graph.wires.size(); ++at) {
        const Wire& wire = graph.wires[at];
        if (wire.from.node != eventId || wire.from.pin != "then") {
            continue;
        }
        const Node* next = findNode(graph, wire.to.node);
        if (next != nullptr && next->type == "default.action") {
            return false;
        }
        index = at;
        break;
    }
    const double eventX = event->x;
    const double eventY = event->y;
    Node action;
    action.id = freshId(asset, 'n');
    action.type = "default.action";
    action.data = nlohmann::json::object();
    action.values = nlohmann::json::object();
    action.x = eventX + 240;
    action.y = eventY;
    Wire old;
    const bool hasOld = index < graph.wires.size();
    if (hasOld) {
        old = graph.wires[index];
        if (const Node* next = findNode(graph, old.to.node)) {
            action.x = (eventX + next->x) / 2;
            action.y = (eventY + next->y) / 2;
        }
    }
    const std::string id = action.id;
    graph.nodes.push_back(std::move(action));
    if (!hasOld) {
        Wire first;
        first.from = PinRef{std::string(eventId), "then"};
        first.to = PinRef{id, "exec"};
        graph.wires.push_back(std::move(first));
        return true;
    }
    Wire first;
    first.from = PinRef{std::string(eventId), "then"};
    first.to = PinRef{id, "exec"};
    graph.wires[index] = std::move(first);
    Wire second;
    second.from = PinRef{id, "then"};
    second.to = old.to;
    graph.wires.push_back(std::move(second));
    return true;
}

bool removeDefaultAction(Graph& graph, std::string_view eventId)
{
    std::string actionId;
    for (const Wire& wire : graph.wires) {
        if (wire.from.node != eventId || wire.from.pin != "then") {
            continue;
        }
        const Node* next = findNode(graph, wire.to.node);
        if (next != nullptr && next->type == "default.action") {
            actionId = next->id;
            break;
        }
    }
    if (actionId.empty()) {
        return false;
    }
    std::optional<PinRef> next;
    for (const Wire& wire : graph.wires) {
        if (wire.from.node == actionId && wire.from.pin == "then") {
            next = wire.to;
            break;
        }
    }
    std::erase_if(graph.wires, [&actionId](const Wire& wire) {
        return wire.from.node == actionId || wire.to.node == actionId;
    });
    std::erase_if(graph.nodes, [&actionId](const Node& node) { return node.id == actionId; });
    if (next.has_value()) {
        Wire joined;
        joined.from = PinRef{std::string(eventId), "then"};
        joined.to = *next;
        graph.wires.push_back(std::move(joined));
    }
    return true;
}

struct FieldResult {
    bool handled = false;
    std::string reason;
    bool changed = false;
};

FieldResult handled()
{
    FieldResult result;
    result.handled = true;
    result.changed = true;
    return result;
}

FieldResult failed(std::string reason)
{
    FieldResult result;
    result.handled = true;
    result.reason = std::move(reason);
    return result;
}

FieldResult editEventField(Asset& asset, Graph& graph, std::string_view nodeId, const std::string& name,
                           const nlohmann::json& value, const Context& context)
{
    Node* node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    const std::string& type = node->type;
    const auto text = [&value] { return value.is_string() ? value.get<std::string>() : std::string(); };
    if (type == "event.key") {
        if (name == "key") {
            node->data["key"] = text();
            return handled();
        }
        if (name == "keyVariable") {
            if (text().empty()) {
                node->data.erase("keyVariable");
                return handled();
            }
            const Variable* found = findVariable(asset, text(), nullptr);
            if (found == nullptr || found->type != "key") {
                return failed(say(context, "reason:keyVariable"));
            }
            node->data["keyVariable"] = text();
            return handled();
        }
        if (name == "trigger") {
            if (!value.is_string()) {
                return failed(reasonNotFound(context));
            }
            node->data["trigger"] = text();
            if (text() == "onLongPress" && !node->data.contains("holdMs")) {
                node->data["holdMs"] = 500;
            }
            return handled();
        }
        if (name == "holdMs") {
            if (!value.is_number()) {
                return failed(reasonNotFound(context));
            }
            const double ms = value.get<double>();
            if (!(ms >= 100.0 && ms <= 10000.0)) {
                return failed(fill(say(context, "reason:range"), {"100", "10000"}));
            }
            const auto options = node->data.find("triggerOptions");
            if (options != node->data.end() && options->is_object()) {
                (*options)["holdMs"] = ms;
            } else {
                node->data["holdMs"] = ms;
            }
            if (node->values.is_object() && node->values.contains("holdMs")) {
                node->values["holdMs"] = ms;
            }
            return handled();
        }
    } else if (type == "event.control") {
        if (name == "control") {
            if (text().empty()) {
                node->data.erase("control");
            } else {
                node->data["control"] = text();
            }
            return handled();
        }
        if (name == "event") {
            node->data["event"] = text();
            return handled();
        }
        if (name == "consume") {
            if (text() == "both") {
                addDefaultAction(asset, graph, nodeId);
            } else {
                removeDefaultAction(graph, nodeId);
            }
            return handled();
        }
    } else if (type == "event.custom") {
        if (name == "name") {
            if (!validName(text())) {
                return failed(fill(say(context, "reason:typeName"), {text()}));
            }
            if (eventNameUsed(asset, text(), nodeId)) {
                return failed(fill(say(context, "reason:typeTaken"), {text()}));
            }
            node->data["name"] = text();
            return handled();
        }
        if (name == "params") {
            std::vector<Param> existing;
            if (node->data.is_object()) {
                const auto found = node->data.find("params");
                if (found != node->data.end() && found->is_array()) {
                    for (const nlohmann::json& entry : *found) {
                        Param param;
                        param.id = textMember(entry, "id");
                        param.name = textMember(entry, "name");
                        param.type = textMember(entry, "type", "any");
                        if (entry.contains("default")) {
                            param.defaultValue = entry["default"];
                        }
                        existing.push_back(std::move(param));
                    }
                }
            }
            std::vector<Param> params;
            std::string reason;
            if (!normalizeParams(asset, value, existing, context, params, reason)) {
                return failed(std::move(reason));
            }
            Json list = Json::array();
            for (const Param& param : params) {
                Json entry = Json::object();
                entry["id"] = param.id;
                entry["name"] = param.name;
                entry["type"] = param.type;
                entry["default"] = param.defaultValue;
                list.push_back(std::move(entry));
            }
            node->data["params"] = list;
            for (Graph& other : asset.graphs) {
                std::vector<std::string> targets;
                for (const Node& candidate : other.nodes) {
                    if (candidate.type == "call.event" && textMember(candidate.data, "event") == nodeId) {
                        targets.push_back(candidate.id);
                    }
                }
                for (const std::string& target : targets) {
                    prunePins(asset, other, target, context);
                }
            }
            return handled();
        }
        if (name == "public") {
            node->data["public"] = value.is_boolean() && value.get<bool>();
            return handled();
        }
    } else if (type == "event.override") {
        if (name == "event") {
            if (text().empty()) {
                node->data.erase("event");
            } else {
                node->data["event"] = text();
            }
            return handled();
        }
    }
    return FieldResult{};
}

std::string trim(std::string_view text)
{
    std::size_t first = 0;
    std::size_t last = text.size();
    const auto space = [](char character) {
        return character == ' ' || character == '\t' || character == '\r' || character == '\n';
    };
    while (first < last && space(text[first])) {
        ++first;
    }
    while (last > first && space(text[last - 1])) {
        --last;
    }
    return std::string(text.substr(first, last - first));
}

void splitCases(std::string_view text, std::vector<std::string>& result)
{
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t comma = text.find(',', at);
        const std::size_t end = comma == std::string_view::npos ? text.size() : comma;
        std::string piece = trim(text.substr(at, end - at));
        if (!piece.empty()) {
            result.push_back(std::move(piece));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        at = comma + 1;
    }
}

std::string caseKey(const nlohmann::json& value)
{
    if (value.is_number_integer()) {
        return "i:" + std::to_string(value.get<long long>());
    }
    if (value.is_number()) {
        return "i:" + std::to_string(static_cast<long long>(std::llround(value.get<double>())));
    }
    if (value.is_string()) {
        return "s:" + value.get<std::string>();
    }
    return {};
}

std::vector<std::string> caseKeys(const nlohmann::json& cases)
{
    std::vector<std::string> keys;
    if (!cases.is_array()) {
        return keys;
    }
    for (const nlohmann::json& value : cases) {
        const std::string key = caseKey(value);
        if (!key.empty()) {
            keys.push_back(key);
        }
    }
    return keys;
}

void remapCaseWires(Graph& graph, std::string_view nodeId, const std::vector<std::string>& before,
                    const std::vector<std::string>& after)
{
    std::vector<Wire> kept;
    kept.reserve(graph.wires.size());
    for (Wire& wire : graph.wires) {
        int index = -1;
        bool valid = false;
        if (wire.from.node == nodeId && wire.from.pin.size() > 1 && wire.from.pin.front() == 'c') {
            const char* first = wire.from.pin.data() + 1;
            const char* last = wire.from.pin.data() + wire.from.pin.size();
            const auto parsed = std::from_chars(first, last, index);
            valid = parsed.ec == std::errc() && parsed.ptr == last && index >= 0;
        }
        if (!valid || static_cast<std::size_t>(index) >= before.size()) {
            kept.push_back(std::move(wire));
            continue;
        }
        const std::string& key = before[static_cast<std::size_t>(index)];
        const auto found = std::find(after.begin(), after.end(), key);
        if (found == after.end()) {
            continue;
        }
        wire.from.pin = "c" + std::to_string(static_cast<long long>(found - after.begin()));
        kept.push_back(std::move(wire));
    }
    graph.wires = std::move(kept);
}

FieldResult editFlowField(Asset& asset, Graph& graph, std::string_view nodeId, const std::string& name,
                          const nlohmann::json& value, const Context& context)
{
    Node* node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    const std::string& type = node->type;
    if (type == "flow.timeline") {
        std::string reason;
        if (detail::editTimelineData(asset, graph, *node, name, value, context, reason)) {
            return handled();
        }
        if (!reason.empty()) {
            return failed(std::move(reason));
        }
    }
    const bool counted = type == "flow.sequence" || type == "flow.multiGate";
    if (counted && name == "count") {
        if (!value.is_number()) {
            return failed(reasonNotFound(context));
        }
        const double count = value.get<double>();
        if (count < 2 || count > 16) {
            return failed(fill(say(context, "reason:count"), {"2", "16"}));
        }
        node->data["count"] = static_cast<int>(count);
        prunePins(asset, graph, nodeId, context);
        return handled();
    }
    if (type == "flow.multiGate") {
        if (name == "random" || name == "loop") {
            node->data[name] = value.is_boolean() && value.get<bool>();
            return handled();
        }
        if (name == "startIndex") {
            if (!value.is_number()) {
                return failed(reasonNotFound(context));
            }
            const double index = value.get<double>();
            if (!(index >= 0.0 && index <= 15.0)) {
                return failed(fill(say(context, "reason:range"), {"0", "15"}));
            }
            node->data["startIndex"] = static_cast<int>(index);
            return handled();
        }
    }
    if ((type == "flow.gate" || type == "flow.doOnce") && name == "startClosed") {
        node->data["startClosed"] = value.is_boolean() && value.get<bool>();
        return handled();
    }
    if (type == "flow.switch" && name == "on") {
        if (!value.is_string()) {
            return failed(reasonNotFound(context));
        }
        const std::string on = value.get<std::string>();
        const bool enums = on.starts_with("enum:") && findEnum(context, asset, on.substr(5)) != nullptr;
        if (on != "int" && on != "text" && !enums) {
            return failed(fill(say(context, "reason:typeTaken"), {on}));
        }
        const std::string previous = textMember(node->data, "on", "int");
        std::vector<std::string> before;
        if (previous.starts_with("enum:")) {
            if (const EnumDef* old = findEnum(context, asset, previous.substr(5))) {
                for (const std::string& option : old->options) {
                    before.push_back("s:" + option);
                }
            }
        } else if (node->data.is_object()) {
            const auto found = node->data.find("cases");
            if (found != node->data.end()) {
                before = caseKeys(*found);
            }
        }
        node->data["on"] = on;
        if (enums || previous != on) {
            node->data.erase("cases");
        } else if (!node->data.contains("cases")) {
            node->data["cases"] = Json::array();
        }
        std::vector<std::string> after;
        if (enums) {
            if (const EnumDef* table = findEnum(context, asset, on.substr(5))) {
                for (const std::string& option : table->options) {
                    after.push_back("s:" + option);
                }
            }
        }
        remapCaseWires(graph, nodeId, before, after);
        prunePins(asset, graph, nodeId, context);
        return handled();
    }
    if (type == "flow.switch" && name == "cases") {
        const std::string on = textMember(node->data, "on", "int");
        nlohmann::json previous = nlohmann::json::array();
        if (on.starts_with("enum:")) {
            return failed(reasonNoField(context, name));
        }
        if (node->data.is_object()) {
            const auto found = node->data.find("cases");
            if (found != node->data.end()) {
                previous = *found;
            }
        }
        std::vector<std::string> pieces;
        if (value.is_string()) {
            splitCases(value.get<std::string>(), pieces);
        } else if (value.is_array()) {
            for (const nlohmann::json& entry : value) {
                if (entry.is_string()) {
                    pieces.push_back(trim(entry.get<std::string>()));
                } else if (entry.is_number_integer()) {
                    pieces.push_back(std::to_string(entry.get<long long>()));
                } else {
                    return failed(reasonNotFound(context));
                }
            }
        } else {
            return failed(reasonNotFound(context));
        }
        Json cases = Json::array();
        std::set<std::string, std::less<>> seen;
        for (const std::string& piece : pieces) {
            if (piece.empty()) {
                continue;
            }
            if (!seen.insert(piece).second) {
                return failed(fill(say(context, "reason:caseTwice"), {piece}));
            }
            if (on == "int") {
                int number = 0;
                const auto parsed = std::from_chars(piece.data(), piece.data() + piece.size(), number);
                if (parsed.ec != std::errc() || parsed.ptr != piece.data() + piece.size()) {
                    return failed(fill(say(context, "reason:caseNumber"), {piece}));
                }
                cases.push_back(number);
            } else {
                cases.push_back(piece);
            }
        }
        node->data["cases"] = cases;
        const std::vector<std::string> before = caseKeys(previous);
        const std::vector<std::string> after = caseKeys(cases);
        remapCaseWires(graph, nodeId, before, after);
        prunePins(asset, graph, nodeId, context);
        return handled();
    }
    if (type == "math.expression" && name == "expression") {
        node->data["expression"] = value.is_string() ? value.get<std::string>() : std::string();
        return handled();
    }
    return FieldResult{};
}

FieldResult editDataField(Asset& asset, Graph& graph, std::string_view nodeId, const std::string& name,
                          const nlohmann::json& value, const Context& context)
{
    Node* node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    const std::string& type = node->type;
    if (type == "call.super" && name == "method") {
        const std::string text = value.is_string() ? value.get<std::string>() : std::string();
        if (text.empty()) {
            node->data.erase("method");
        } else {
            node->data["method"] = text;
        }
        return handled();
    }
    if ((type == "var.get" || type == "var.set") && name == "variable") {
        const std::string text = value.is_string() ? value.get<std::string>() : std::string();
        node->data.erase("variable");
        node->data.erase("blueprintVar");
        node->data.erase("profileVar");
        node->data.erase("globalVar");
        if (text.starts_with("bpvar.")) {
            node->data["blueprintVar"] = text.substr(6);
        } else if (text.starts_with("vars.")) {
            node->data["profileVar"] = text.substr(5);
        } else if (text.starts_with("globals.")) {
            node->data["globalVar"] = text.substr(8);
        } else if (!text.empty()) {
            if (findVariable(asset, text) == nullptr) {
                return failed(reasonNotFound(context));
            }
            node->data["variable"] = text;
        }
        return handled();
    }
    if (type == "machine.state" && name == "name") {
        Graph* state = findGraph(asset, textMember(node->data, "state"));
        if (state == nullptr) {
            return failed(reasonNotFound(context));
        }
        const std::string given = value.is_string() ? value.get<std::string>() : std::string();
        if (!validName(given)) {
            return failed(fill(say(context, "reason:typeName"), {given}));
        }
        for (const Graph& other : asset.graphs) {
            if (other.kind == GraphKind::State && other.id != state->id && other.name == given) {
                return failed(fill(say(context, "reason:typeTaken"), {given}));
            }
        }
        state->name = given;
        return handled();
    }
    if (type == "machine.state" && name == "start") {
        const bool on = value.is_boolean() && value.get<bool>();
        if (on) {
            for (Node& other : graph.nodes) {
                if (other.type == "machine.state" && other.id != nodeId) {
                    other.data["start"] = false;
                }
            }
        }
        node->data["start"] = on;
        return handled();
    }
    if (type == "convert" && name == "from") {
        return failed(say(context, "reason:readOnly"));
    }
    if (type == "enum.value" && name == "option") {
        if (!value.is_string()) {
            return failed(reasonNotFound(context));
        }
        const std::string option = value.get<std::string>();
        const EnumDef* defined = findEnum(context, asset, textMember(node->data, "enum"));
        if (defined == nullptr) {
            return failed(reasonNotFound(context));
        }
        if (std::find(defined->options.begin(), defined->options.end(), option) == defined->options.end()) {
            return failed(fill(say(context, "reason:paramOption"), {option, defined->name}));
        }
        if (!node->data.is_object()) {
            node->data = nlohmann::json::object();
        }
        node->data["option"] = option;
        return handled();
    }
    if (type == "convert" && name == "to") {
        const std::string given = value.is_string() ? value.get<std::string>() : std::string();
        const std::string from = convertSourceOf(asset, graph, *node, textMember(node->data, "from", "any"), context);
        if (from == "any") {
            return failed(say(context, "reason:convertNeedsValue"));
        }
        if (!explicitConvert(from, given)) {
            return failed(fill(say(context, "reason:badConvert"),
                               {typeTitle(asset, context, from), typeTitle(asset, context, given)}));
        }
        if (!node->data.is_object()) {
            node->data = nlohmann::json::object();
        }
        node->data["from"] = from;
        node->data["to"] = given;
        return handled();
    }
    if (type == "get.control" && name == "prop") {
        const std::string chosen = value.is_string() ? value.get<std::string>() : std::string();
        if (!node->data.is_object()) {
            node->data = nlohmann::json::object();
        }
        if (chosen.empty()) {
            node->data.erase("prop");
        } else {
            node->data["prop"] = chosen;
        }
        prunePins(asset, graph, nodeId, context);
        return handled();
    }
    if (type == "call.api" && name == "overload") {
        if (value.is_null() || (value.is_string() && value.get<std::string>().empty())) {
            if (node->data.is_object()) {
                node->data.erase("overload");
            }
            return handled();
        }
        int index = -1;
        if (value.is_number()) {
            index = static_cast<int>(value.get<double>());
        } else if (value.is_string()) {
            const std::string text = value.get<std::string>();
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), index);
            if (parsed.ec != std::errc() || parsed.ptr != text.data() + text.size()) {
                index = -1;
            }
        }
        if (index < 0) {
            return failed(reasonNotFound(context));
        }
        node->data["overload"] = index;
        return handled();
    }
    return FieldResult{};
}

FieldResult editNodeField(Asset& asset, Graph& graph, std::string_view nodeId, const std::string& name,
                          const nlohmann::json& value, const Context& context)
{
    Node* node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    if (name == "note") {
        node->comment = value.is_string() ? value.get<std::string>() : std::string();
        return handled();
    }
    if (name == "hideUnconnected"
        && (node->type == "struct.break" || node->type == "struct.setMembers" || node->type == "break.object")) {
        if (!node->data.is_object()) {
            node->data = nlohmann::json::object();
        }
        if (value.is_boolean() && value.get<bool>()) {
            node->data["hideUnconnected"] = true;
        } else {
            node->data.erase("hideUnconnected");
        }
        return handled();
    }
    if (const detail::FamilyEdit edited = detail::familyEdit(asset, graph, *node, name, value, context);
        edited.handled) {
        return edited.reason.empty() ? handled() : failed(edited.reason);
    }
    node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    if (node->type.starts_with("event.")) {
        const FieldResult result = editEventField(asset, graph, nodeId, name, value, context);
        if (result.handled) {
            return result;
        }
    }
    node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    if (node->type.starts_with("flow.") || node->type == "math.expression") {
        const FieldResult result = editFlowField(asset, graph, nodeId, name, value, context);
        if (result.handled) {
            return result;
        }
    }
    node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    const FieldResult result = editDataField(asset, graph, nodeId, name, value, context);
    if (result.handled) {
        return result;
    }
    node = findNode(graph, nodeId);
    if (node == nullptr) {
        return FieldResult{};
    }
    const NodeSpec spec = specOf(asset, graph, *node, context);
    for (const PinSpec& pin : spec.inputs) {
        if (pin.exec || pin.id != name) {
            continue;
        }
        if (value.is_null()) {
            node->values.erase(name);
            return handled();
        }
        if (const std::string problem = literalProblem(asset, context, pin.type, value); !problem.empty()) {
            return failed(problem);
        }
        node->values[name] = value;
        return handled();
    }
    return FieldResult{};
}

}

Json Blueprint::details(std::string_view page, std::string_view key) const
{
    const Context& context = *m_context;
    const Graph* graph = findGraph(*m_asset, page);
    if (graph == nullptr) {
        return emptyDetails();
    }
    if (!key.empty()) {
        if (const Node* node = findNode(*graph, key)) {
            return nodeDetails(*m_asset, *graph, *node, context);
        }
        for (const Comment& comment : graph->comments) {
            if (comment.id == key) {
                return commentDetails(comment, context);
            }
        }
        return emptyDetails();
    }
    if (graph->kind == GraphKind::Function) {
        if (!graph->interfaceName.empty()) {
            return implementationDetails(*m_asset, *graph, context);
        }
        if (m_asset->kind == AssetKind::Interface) {
            return interfaceFunctionDetails(*m_asset, *graph, context);
        }
        return functionDetails(*m_asset, *graph, context);
    }
    if (graph->kind == GraphKind::Macro) {
        return macroDetails(*m_asset, *graph, context);
    }
    if (graph->kind == GraphKind::Machine || graph->kind == GraphKind::State
        || graph->kind == GraphKind::Collapsed) {
        return graphNameDetails(*graph, context);
    }
    return emptyDetails();
}

nlohmann::ordered_json detail::detailField(std::string name, std::string label, std::string kind,
                                           nlohmann::ordered_json value)
{
    return bp::field(std::move(name), std::move(label), std::move(kind), std::move(value));
}

nlohmann::ordered_json detail::detailChoice(std::string value, std::string text)
{
    return bp::choiceOf(std::move(value), std::move(text));
}

namespace {

bool graphNameUsed(const Asset& asset, std::string_view name, std::string_view exceptGraph);

}

Outcome Blueprint::editDetail(std::string_view page, std::string_view key, std::string_view name,
                              const nlohmann::json& value) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refuse(say(context, "reason:readOnly"));
    }
    Asset next = *m_asset;
    Graph* graph = findGraph(next, page);
    if (graph == nullptr) {
        return refuse(reasonNotFound(context));
    }
    const std::string field(name);
    if (!key.empty()) {
        for (Comment& comment : graph->comments) {
            if (comment.id != key) {
                continue;
            }
            if (field == "title" && value.is_string()) {
                comment.title = value.get<std::string>();
                return changed(std::move(next));
            }
            if (field == "color" && value.is_string()) {
                comment.color = value.get<std::string>();
                return changed(std::move(next));
            }
            return refuse(reasonNoField(context, field));
        }
        if (findNode(*graph, key) != nullptr) {
            const FieldResult result = editNodeField(next, *graph, key, field, value, context);
            if (!result.handled) {
                return refuse(reasonNoField(context, field));
            }
            if (!result.reason.empty()) {
                return refuse(result.reason);
            }
            return changed(std::move(next));
        }
        if (key != graph->id
            || (graph->kind != GraphKind::Function && graph->kind != GraphKind::Macro
                && graph->kind != GraphKind::Collapsed)) {
            return refuse(reasonNotFound(context));
        }
    }
    if (graph->kind == GraphKind::Function && !graph->interfaceName.empty()) {
        return refuse(fill(say(context, "reason:interfaceSignature"), {graph->interfaceName}));
    }
    if (field == "name") {
        const std::string given = value.is_string() ? value.get<std::string>() : std::string();
        if (!validName(given)) {
            return refuse(fill(say(context, "reason:typeName"), {given}));
        }
        if (given != graph->name
            && (nameUsedByType(next, given) || graphNameUsed(next, given, graph->id))) {
            return refuse(fill(say(context, "reason:typeTaken"), {given}));
        }
        graph->name = given;
        return changed(std::move(next));
    }
    if (graph->kind == GraphKind::Macro || graph->kind == GraphKind::Collapsed) {
        if (graph->kind != GraphKind::Macro || (field != "inputs" && field != "outputs")) {
            return refuse(reasonNoField(context, field));
        }
        const std::vector<Param>& existing = field == "inputs" ? graph->inputs : graph->outputs;
        std::vector<Param> params;
        std::string reason;
        if (!normalizeParams(next, value, existing, context, params, reason, true)) {
            return refuse(std::move(reason));
        }
        if (field == "inputs") {
            graph->inputs = std::move(params);
        } else {
            graph->outputs = std::move(params);
        }
        pruneMacroCalls(next, graph->id, context.fileName, context);
        return changed(std::move(next));
    }
    if (graph->kind != GraphKind::Function) {
        return refuse(reasonNoField(context, field));
    }
    if (m_asset->kind == AssetKind::Interface && (field == "public" || field == "pure" || field == "locals")) {
        return refuse(reasonNoField(context, field));
    }
    if (field == "public") {
        graph->isPublic = value.is_boolean() && value.get<bool>();
        return changed(std::move(next));
    }
    if (field == "pure") {
        graph->pure = value.is_boolean() && value.get<bool>();
        return changed(std::move(next));
    }
    if (field == "category") {
        graph->category = value.is_string() ? value.get<std::string>() : std::string();
        return changed(std::move(next));
    }
    if (field == "description") {
        graph->description = value.is_string() ? value.get<std::string>() : std::string();
        return changed(std::move(next));
    }
    if (field == "inputs" || field == "outputs") {
        const std::vector<Param>& existing = field == "inputs" ? graph->inputs : graph->outputs;
        std::vector<Param> params;
        std::string reason;
        if (!normalizeParams(next, value, existing, context, params, reason, execAllowed(*graph))) {
            return refuse(std::move(reason));
        }
        if (field == "inputs") {
            graph->inputs = std::move(params);
        } else {
            graph->outputs = std::move(params);
        }
        pruneFunctionCalls(next, graph->id, context);
        return changed(std::move(next));
    }
    if (field == "locals") {
        if (!value.is_array()) {
            return refuse(reasonNotFound(context));
        }
        std::vector<Variable> locals;
        std::set<std::string, std::less<>> names;
        std::set<std::string, std::less<>> ids;
        for (const nlohmann::json& entry : value) {
            if (!entry.is_object()) {
                return refuse(reasonNotFound(context));
            }
            Variable variable;
            variable.id = textMember(entry, "id");
            variable.name = textMember(entry, "name");
            variable.type = textMember(entry, "type", "any");
            const bool hasDefault = entry.contains("default");
            const bool hasText = entry.contains("defaultText") && entry["defaultText"].is_string();
            if (!validName(variable.name)) {
                return refuse(fill(say(context, "reason:variableName"), {variable.name}));
            }
            if (!names.insert(variable.name).second) {
                return refuse(fill(say(context, "reason:variableExists"), {variable.name}));
            }
            if (!parseType(variable.type).has_value()) {
                variable.type = "any";
            }
            if (variable.id.empty() || ids.contains(variable.id)) {
                for (const Variable& old : graph->locals) {
                    if (old.name == variable.name) {
                        variable.id = old.id;
                        break;
                    }
                }
            }
            if (variable.id.empty() || ids.contains(variable.id)) {
                variable.id = nextId(next, 'v', ids);
            }
            ids.insert(variable.id);
            if (hasText) {
                nlohmann::json made;
                std::string reason;
                if (!defaultFromText(next, variable.type, entry["defaultText"].get<std::string>(), context, made,
                                     reason)) {
                    return refuse(std::move(reason));
                }
                variable.defaultValue = std::move(made);
            } else if (hasDefault) {
                variable.defaultValue = entry["default"];
            } else if (const Variable* old = findVariable(next, variable.id);
                       old != nullptr && old->type == variable.type) {
                variable.defaultValue = old->defaultValue;
            } else {
                variable.defaultValue = defaultValue(next, variable.type, &context);
            }
            normalizeIntegerDefault(variable.type, variable.defaultValue);
            locals.push_back(std::move(variable));
        }
        std::size_t missing = 0;
        std::string missingName;
        for (const Variable& old : graph->locals) {
            bool kept = false;
            for (const Variable& each : locals) {
                if (each.id == old.id) {
                    kept = true;
                }
            }
            if (kept) {
                continue;
            }
            for (const Graph& other : next.graphs) {
                for (const Node& node : other.nodes) {
                    if ((node.type == "var.get" || node.type == "var.set")
                        && textMember(node.data, "variable") == old.id) {
                        ++missing;
                        missingName = old.name;
                    }
                }
            }
        }
        if (missing > 0) {
            return refuse(fill(say(context, "reason:variableUsed"), {missingName, std::to_string(missing)}));
        }
        graph->locals = std::move(locals);
        return changed(std::move(next));
    }
    return refuse(reasonNoField(context, field));
}

namespace {

std::string baseTypeOfLegacy(std::string_view kind)
{
    if (kind == "toggle" || kind == "bool") {
        return "bool";
    }
    if (kind == "integer" || kind == "int") {
        return "int";
    }
    if (kind == "decimal" || kind == "float" || kind == "number") {
        return "float";
    }
    if (kind == "text" || kind == "point" || kind == "region" || kind == "color" || kind == "image"
        || kind == "key" || kind == "duration" || kind == "component") {
        return std::string(kind);
    }
    return "any";
}

std::string typeOfSpec(const nlohmann::json& spec)
{
    std::string base = textMember(spec, "type");
    if (base.empty()) {
        const std::string kind = textMember(spec, "kind");
        base = kind.find(':') != std::string::npos || kind.find('<') != std::string::npos ? kind
                                                                                           : baseTypeOfLegacy(kind);
    }
    if (base.empty()) {
        base = "bool";
    }
    if (base.find('<') != std::string::npos) {
        return base;
    }
    const std::string container = textMember(spec, "container");
    if (container == "list") {
        return "list<" + base + ">";
    }
    if (container == "set") {
        return "set<" + base + ">";
    }
    if (container == "dict") {
        return "dict<text," + base + ">";
    }
    return base;
}

bool numberFromText(const std::string& text, double& value)
{
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    value = std::strtod(text.c_str(), &end);
    return end != nullptr && *end == '\0' && end != text.c_str();
}

bool defaultOfSpec(const Asset& asset, const std::string& type, const nlohmann::json& spec, const Context& context,
                   nlohmann::json& result, std::string& reason)
{
    const std::optional<Type> parsed = parseType(type);
    const Base base = parsed.has_value() ? parsed->base : Base::Any;
    const bool bare = !parsed.has_value() || parsed->container == Container::None;
    const bool textual = bare && (base == Base::Text || base == Base::Image || base == Base::Color
                                  || base == Base::Key || base == Base::Component || base == Base::Enum
                                  || base == Base::Any);
    bool given = false;
    nlohmann::json value;
    if (spec.is_object()) {
        const auto direct = spec.find("default");
        const auto legacy = spec.find("value");
        if (direct != spec.end()) {
            value = *direct;
            given = true;
        } else if (legacy != spec.end()) {
            if (legacy->is_string() && !textual) {
                const std::string text = legacy->get<std::string>();
                if (text.empty()) {
                    result = defaultValue(asset, type, &context);
                    return true;
                }
                const nlohmann::json parsedText = nlohmann::json::parse(text, nullptr, false);
                if (parsedText.is_discarded()) {
                    reason = say(context, "reason:variableValue");
                    return false;
                }
                value = parsedText;
            } else {
                value = *legacy;
            }
            given = true;
        }
    }
    if (!given) {
        result = defaultValue(asset, type, &context);
        return true;
    }
    if (!bare) {
        if (value.is_string()) {
            const std::string text = value.get<std::string>();
            if (!text.empty()) {
                const nlohmann::json parsedText = nlohmann::json::parse(text, nullptr, false);
                if (parsedText.is_discarded()) {
                    reason = say(context, "reason:variableValue");
                    return false;
                }
                value = parsedText;
            }
        }
        result = value;
        return true;
    }
    switch (base) {
    case Base::Bool:
        if (value.is_string()) {
            const std::string text = value.get<std::string>();
            value = text == "true" || text == "1";
        }
        value = value.is_boolean() ? value.get<bool>() : value.is_number() && value.get<double>() != 0;
        break;
    case Base::Int:
        if (value.is_string()) {
            double number = 0;
            if (!numberFromText(value.get<std::string>(), number)) {
                reason = say(context, "reason:variableValue");
                return false;
            }
            value = std::llround(number);
        }
        if (!value.is_number()) {
            reason = say(context, "reason:variableValue");
            return false;
        }
        break;
    case Base::Float:
    case Base::Duration:
        if (value.is_string()) {
            double number = 0;
            if (!numberFromText(value.get<std::string>(), number)) {
                reason = say(context, "reason:variableValue");
                return false;
            }
            value = number;
        }
        if (!value.is_number()) {
            reason = say(context, "reason:variableValue");
            return false;
        }
        break;
    default:
        break;
    }
    result = value;
    return true;
}

std::vector<double> numbersOfText(std::string_view text)
{
    std::vector<double> values;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t comma = text.find(',', at);
        const std::size_t end = comma == std::string_view::npos ? text.size() : comma;
        const std::string piece = trim(text.substr(at, end - at));
        if (!piece.empty()) {
            double number = 0;
            if (!numberFromText(piece, number)) {
                return {};
            }
            values.push_back(number);
        }
        if (comma == std::string_view::npos) {
            break;
        }
        at = comma + 1;
    }
    return values;
}

bool defaultFromText(const Asset& asset, std::string_view type, std::string_view text, const Context& context,
                     nlohmann::json& value, std::string& reason)
{
    const auto refuse = [&context, &reason](const std::string& shown) {
        reason = fill(say(context, "reason:paramDefault"), {shown});
        return false;
    };
    const std::optional<Type> parsed = parseType(type);
    if (!parsed.has_value()) {
        return refuse(std::string(type));
    }
    const std::string given = trim(text);
    if (given.empty()) {
        value = defaultValue(asset, type, &context);
        return true;
    }
    if (parsed->container != Container::None) {
        const nlohmann::json made = nlohmann::json::parse(given, nullptr, false);
        const bool fits = parsed->container == Container::Dict ? made.is_object() : made.is_array();
        if (made.is_discarded() || !fits) {
            return refuse(typeTitle(asset, context, type));
        }
        value = made;
        return true;
    }
    switch (parsed->base) {
    case Base::Bool:
        if (given == "true" || given == "1") {
            value = true;
            return true;
        }
        if (given == "false" || given == "0") {
            value = false;
            return true;
        }
        return refuse(typeTitle(asset, context, type));
    case Base::Int: {
        double number = 0;
        if (!numberFromText(given, number)) {
            return refuse(typeTitle(asset, context, type));
        }
        value = static_cast<long long>(std::llround(number));
        return true;
    }
    case Base::Float:
    case Base::Duration: {
        double number = 0;
        if (!numberFromText(given, number)) {
            return refuse(typeTitle(asset, context, type));
        }
        value = number;
        return true;
    }
    case Base::Point: {
        const nlohmann::json made = nlohmann::json::parse(given, nullptr, false);
        if (made.is_object()) {
            const bool saved = made.contains("point") && made["point"].is_string();
            const bool placed = made.contains("x") && made["x"].is_number() && made.contains("y")
                             && made["y"].is_number();
            if (!saved && !placed) {
                return refuse(typeTitle(asset, context, type));
            }
            value = made;
            return true;
        }
        const std::vector<double> numbers = numbersOfText(given);
        if (numbers.size() != 2) {
            return refuse(typeTitle(asset, context, type));
        }
        value = nlohmann::json{{"x", numbers[0]}, {"y", numbers[1]}};
        return true;
    }
    case Base::Region: {
        const nlohmann::json made = nlohmann::json::parse(given, nullptr, false);
        if (made.is_object()) {
            const bool saved = made.contains("region") && made["region"].is_string();
            const bool placed = made.contains("x") && made["x"].is_number() && made.contains("y")
                             && made["y"].is_number() && made.contains("width") && made["width"].is_number()
                             && made.contains("height") && made["height"].is_number();
            if (!saved && !placed) {
                return refuse(typeTitle(asset, context, type));
            }
            value = made;
            return true;
        }
        const std::vector<double> numbers = numbersOfText(given);
        if (numbers.size() != 4) {
            return refuse(typeTitle(asset, context, type));
        }
        value = nlohmann::json{{"x", numbers[0]}, {"y", numbers[1]}, {"width", numbers[2]}, {"height", numbers[3]}};
        return true;
    }
    case Base::Text:
    case Base::Image:
    case Base::Color:
    case Base::Key:
    case Base::Component:
        value = given;
        return true;
    case Base::Enum:
        if (const EnumDef* def = findEnum(context, asset, parsed->name)) {
            if (std::find(def->options.begin(), def->options.end(), given) == def->options.end()) {
                reason = fill(say(context, "reason:paramOption"), {given, def->name});
                return false;
            }
        }
        value = given;
        return true;
    case Base::Struct: {
        const nlohmann::json made = nlohmann::json::parse(given, nullptr, false);
        if (!made.is_object()) {
            return refuse(typeTitle(asset, context, type));
        }
        value = made;
        return true;
    }
    case Base::Any: {
        const nlohmann::json made = nlohmann::json::parse(given, nullptr, false);
        value = made.is_discarded() ? nlohmann::json(given) : made;
        return true;
    }
    case Base::Object:
        return refuse(typeTitle(asset, context, type));
    }
    return refuse(typeTitle(asset, context, type));
}

bool kindEditable(const Type& type)
{
    switch (type.base) {
    case Base::Bool:
    case Base::Int:
    case Base::Float:
    case Base::Text:
    case Base::Point:
    case Base::Key:
    case Base::Duration:
    case Base::Component:
    case Base::Image:
        return true;
    case Base::Region:
    case Base::Color:
    case Base::Any:
    case Base::Struct:
    case Base::Enum:
    case Base::Object:
        return false;
    }
    return false;
}

bool acceptsEditable(AssetKind kind) noexcept
{
    return kind == AssetKind::Component || kind == AssetKind::Task;
}

std::string editorTextOf(const nlohmann::json& value)
{
    if (value.is_null()) {
        return {};
    }
    if (value.is_string()) {
        return value.get<std::string>();
    }
    if (value.is_boolean()) {
        return value.get<bool>() ? "true" : "false";
    }
    if (value.is_number_integer()) {
        return std::to_string(value.get<long long>());
    }
    if (value.is_number_unsigned()) {
        return std::to_string(value.get<unsigned long long>());
    }
    if (value.is_number_float()) {
        const double number = value.get<double>();
        if (std::floor(number) == number && std::fabs(number) < 1e15) {
            return std::to_string(static_cast<long long>(number));
        }
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, "%.6g", number);
        return buffer;
    }
    return value.dump();
}

Json variableJson(const Asset& asset, const Variable& variable, bool local, std::string_view page)
{
    const std::optional<Type> parsed = parseType(variable.type);
    Json made = Json::object();
    made["key"] = variable.id;
    made["name"] = variable.name;
    made["kind"] = parsed.has_value() ? formatType(elementOf(*parsed)) : "any";
    made["type"] = variable.type;
    made["container"] = parsed.has_value() ? containerName(*parsed) : "";
    made["keyKind"] = "text";
    made["value"] = editorTextOf(variable.defaultValue);
    made["default"] = variable.defaultValue;
    made["category"] = variable.category;
    made["description"] = variable.description;
    made["keep"] = variable.keep;
    made["editable"] = variable.editable;
    made["public"] = variable.isPublic;
    made["constant"] = false;
    made["scope"] = local ? "local" : (asset.kind == AssetKind::Component ? "class" : "file");
    made["local"] = local;
    made["inClass"] = !local && asset.kind == AssetKind::Component;
    made["page"] = std::string(page);
    made["canBeEditable"] = acceptsEditable(asset.kind);
    made["kindEditable"] = parsed.has_value() && kindEditable(*parsed);
    return made;
}

}

Json Blueprint::variable(std::string_view page, std::string_view key) const
{
    const Graph* owner = nullptr;
    const Variable* found = findVariable(*m_asset, key, &owner);
    if (found == nullptr) {
        return Json::object();
    }
    return variableJson(*m_asset, *found, owner != nullptr, page);
}

Json Blueprint::newVariable(std::string_view page) const
{
    const Graph* graph = findGraph(*m_asset, page);
    const bool local = graph != nullptr && graph->kind == GraphKind::Function;
    Json made = Json::object();
    made["key"] = "";
    made["name"] = "";
    made["kind"] = "bool";
    made["type"] = "bool";
    made["container"] = "";
    made["keyKind"] = "text";
    made["value"] = "false";
    made["default"] = false;
    made["category"] = "";
    made["description"] = "";
    made["keep"] = false;
    made["editable"] = false;
    made["public"] = false;
    made["constant"] = false;
    made["scope"] = local ? "local" : (m_asset->kind == AssetKind::Component ? "class" : "file");
    made["local"] = local;
    made["inClass"] = !local && m_asset->kind == AssetKind::Component;
    made["page"] = std::string(page);
    made["canBeEditable"] = acceptsEditable(m_asset->kind);
    made["kindEditable"] = true;
    return made;
}

Outcome Blueprint::createVariable(std::string_view page, const nlohmann::json& spec) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refuse(say(context, "reason:readOnly"));
    }
    Asset next = *m_asset;
    Graph* target = findGraph(next, page);
    if (target != nullptr && target->kind != GraphKind::Function) {
        target = nullptr;
    }
    const std::string name = textMember(spec, "name");
    if (!validName(name)) {
        return refuse(fill(say(context, "reason:variableName"), {name}));
    }
    const std::string type = typeOfSpec(spec);
    if (!parseType(type).has_value()) {
        return refuse(fill(say(context, "reason:typeName"), {type}));
    }
    const std::string scope = textMember(spec, "scope");
    bool local = scope == "local" || boolMember(spec, "local", false);
    if (scope.empty() && !spec.contains("local") && target != nullptr) {
        local = true;
    }
    if (local && target == nullptr) {
        return refuse(reasonNotFound(context));
    }
    if (local) {
        for (const Variable& each : target->locals) {
            if (each.name == name) {
                return refuse(fill(say(context, "reason:variableExists"), {name}));
            }
        }
    } else {
        for (const Variable& each : next.variables) {
            if (each.name == name) {
                return refuse(fill(say(context, "reason:variableExists"), {name}));
            }
        }
    }
    Variable variable;
    variable.id = freshId(next, 'v');
    variable.name = name;
    variable.type = type;
    std::string reason;
    if (!defaultOfSpec(next, type, spec, context, variable.defaultValue, reason)) {
        return refuse(std::move(reason));
    }
    variable.category = textMember(spec, "category");
    variable.description = textMember(spec, "description");
    variable.keep = boolMember(spec, "keep", false);
    variable.editable = boolMember(spec, "editable", false) && acceptsEditable(next.kind) && !local;
    variable.isPublic = boolMember(spec, "public", false);
    const std::string id = variable.id;
    if (local) {
        target->locals.push_back(std::move(variable));
    } else {
        next.variables.push_back(std::move(variable));
    }
    return changed(std::move(next), id);
}

Outcome Blueprint::saveVariable(std::string_view, std::string_view key, const nlohmann::json& spec) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refuse(say(context, "reason:readOnly"));
    }
    Asset next = *m_asset;
    const Graph* owner = nullptr;
    const Variable* found = findVariable(next, key, &owner);
    if (found == nullptr) {
        return refuse(reasonNotFound(context));
    }
    Variable* target = nullptr;
    if (owner != nullptr) {
        Graph* function = findGraph(next, owner->id);
        if (function == nullptr) {
            return refuse(reasonNotFound(context));
        }
        for (Variable& each : function->locals) {
            if (each.id == key) {
                target = &each;
            }
        }
    } else {
        for (Variable& each : next.variables) {
            if (each.id == key) {
                target = &each;
            }
        }
    }
    if (target == nullptr) {
        return refuse(reasonNotFound(context));
    }
    const std::string given = textMember(spec, "name");
    const std::string name = given.empty() ? target->name : given;
    if (!validName(name)) {
        return refuse(fill(say(context, "reason:variableName"), {name}));
    }
    if (name != target->name) {
        if (owner != nullptr) {
            for (const Variable& each : owner->locals) {
                if (each.id != target->id && each.name == name) {
                    return refuse(fill(say(context, "reason:variableExists"), {name}));
                }
            }
        } else {
            for (const Variable& each : next.variables) {
                if (each.id != target->id && each.name == name) {
                    return refuse(fill(say(context, "reason:variableExists"), {name}));
                }
            }
        }
    }
    const bool hasType = spec.is_object() && (spec.contains("type") || spec.contains("kind"));
    const std::string type = hasType ? typeOfSpec(spec) : target->type;
    if (!parseType(type).has_value()) {
        return refuse(fill(say(context, "reason:typeName"), {type}));
    }
    nlohmann::json value = target->defaultValue;
    const bool hasDefault = spec.is_object() && (spec.contains("default") || spec.contains("value"));
    std::string reason;
    if (hasDefault) {
        if (!defaultOfSpec(next, type, spec, context, value, reason)) {
            return refuse(std::move(reason));
        }
    } else if (type != target->type) {
        value = defaultValue(next, type, &context);
    }
    target->name = name;
    target->type = type;
    target->defaultValue = value;
    target->category = textMember(spec, "category", target->category);
    target->description = textMember(spec, "description", target->description);
    target->keep = boolMember(spec, "keep", target->keep);
    target->isPublic = boolMember(spec, "public", target->isPublic);
    const std::optional<Type> parsed = parseType(type);
    const bool editable = boolMember(spec, "editable", target->editable);
    target->editable = owner == nullptr && acceptsEditable(next.kind) && editable && parsed.has_value()
                    && kindEditable(*parsed);
    return changed(std::move(next), std::string(key));
}

Outcome Blueprint::deleteVariable(std::string_view, std::string_view key) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refuse(say(context, "reason:readOnly"));
    }
    Asset next = *m_asset;
    const Graph* owner = nullptr;
    const Variable* found = findVariable(next, key, &owner);
    if (found == nullptr) {
        return refuse(reasonNotFound(context));
    }
    std::size_t uses = 0;
    for (const Graph& graph : next.graphs) {
        for (const Node& node : graph.nodes) {
            if ((node.type == "var.get" || node.type == "var.set") && textMember(node.data, "variable") == key) {
                ++uses;
            }
        }
    }
    if (uses > 0) {
        return refuse(fill(say(context, "reason:variableUsed"), {found->name, std::to_string(uses)}));
    }
    const std::string id(key);
    if (owner != nullptr) {
        Graph* function = findGraph(next, owner->id);
        if (function == nullptr) {
            return refuse(reasonNotFound(context));
        }
        std::erase_if(function->locals, [&id](const Variable& each) { return each.id == id; });
    } else {
        std::erase_if(next.variables, [&id](const Variable& each) { return each.id == id; });
    }
    return changed(std::move(next));
}

namespace {

const StructDef* structOf(const Asset& asset, std::string_view name)
{
    for (const StructDef& def : asset.structs) {
        if (def.name == name) {
            return &def;
        }
    }
    for (const StructDef& def : asset.structs) {
        if (def.id == name) {
            return &def;
        }
    }
    return nullptr;
}

const EnumDef* enumOf(const Asset& asset, std::string_view name)
{
    for (const EnumDef& def : asset.enums) {
        if (def.name == name) {
            return &def;
        }
    }
    for (const EnumDef& def : asset.enums) {
        if (def.id == name) {
            return &def;
        }
    }
    return nullptr;
}

const Dispatcher* dispatcherOf(const Asset& asset, std::string_view name)
{
    for (const Dispatcher& def : asset.dispatchers) {
        if (def.name == name) {
            return &def;
        }
    }
    for (const Dispatcher& def : asset.dispatchers) {
        if (def.id == name) {
            return &def;
        }
    }
    return nullptr;
}

Graph* graphOf(Asset& asset, std::string_view name)
{
    for (Graph& graph : asset.graphs) {
        if (graph.name == name) {
            return &graph;
        }
    }
    for (Graph& graph : asset.graphs) {
        if (graph.id == name) {
            return &graph;
        }
    }
    return nullptr;
}

const Graph* graphOf(const Asset& asset, std::string_view name)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.name == name) {
            return &graph;
        }
    }
    for (const Graph& graph : asset.graphs) {
        if (graph.id == name) {
            return &graph;
        }
    }
    return nullptr;
}

Json paramsJson(const std::vector<Param>& params)
{
    Json list = Json::array();
    for (const Param& param : params) {
        Json entry = Json::object();
        entry["id"] = param.id;
        entry["name"] = param.name;
        entry["type"] = param.type;
        entry["default"] = param.defaultValue;
        entry["optional"] = false;
        list.push_back(std::move(entry));
    }
    return list;
}

std::string graphKindText(GraphKind kind)
{
    switch (kind) {
    case GraphKind::Event:
        return "graph";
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
    return "graph";
}

bool graphNameUsed(const Asset& asset, std::string_view name, std::string_view exceptGraph)
{
    for (const Graph& graph : asset.graphs) {
        if (graph.id != exceptGraph && graph.name == name) {
            return true;
        }
    }
    return false;
}

std::string defaultName(const Context& context, std::string_view kind, std::string_view fallback)
{
    const std::string text = say(context, "name:" + std::string(kind));
    return validName(text) ? text : std::string(fallback);
}

}

Json Blueprint::typeInfo(std::string_view name) const
{
    Json made = Json::object();
    made["name"] = std::string(name);
    made["id"] = "";
    made["kind"] = "";
    made["fields"] = Json::array();
    made["options"] = Json::array();
    made["members"] = Json::array();
    made["params"] = Json::array();
    made["bases"] = Json::array();
    made["inputs"] = Json::array();
    made["outputs"] = Json::array();
    made["public"] = false;
    made["pure"] = false;
    made["category"] = "";
    made["description"] = "";
    made["readOnly"] = false;
    made["types"] = typeChoices(*m_asset, *m_context, false);
    made["containers"] = containerChoices(*m_context);
    if (const StructDef* def = findStruct(*m_context, *m_asset, name)) {
        made["name"] = def->name;
        made["id"] = def->id;
        made["kind"] = "struct";
        made["readOnly"] = isCodeType(def->id);
        Json fields = Json::array();
        for (const Param& field : def->fields) {
            Json entry = Json::object();
            entry["id"] = field.id;
            entry["name"] = field.name;
            entry["type"] = field.type;
            if (const std::optional<Type> parsed = parseType(field.type)) {
                entry["base"] = formatType(elementOf(*parsed));
                entry["container"] = containerName(*parsed);
            } else {
                entry["base"] = "any";
                entry["container"] = "";
            }
            entry["default"] = field.defaultValue;
            entry["optional"] = false;
            fields.push_back(std::move(entry));
        }
        made["fields"] = std::move(fields);
        return made;
    }
    if (const EnumDef* def = findEnum(*m_context, *m_asset, name)) {
        made["name"] = def->name;
        made["id"] = def->id;
        made["kind"] = "enum";
        made["readOnly"] = isCodeType(def->id);
        Json options = Json::array();
        for (const std::string& option : def->options) {
            options.push_back(option);
        }
        made["options"] = std::move(options);
        return made;
    }
    if (const Dispatcher* def = dispatcherOf(*m_asset, name)) {
        made["name"] = def->name;
        made["id"] = def->id;
        made["kind"] = "dispatcher";
        made["params"] = paramsJson(def->params);
        made["paramField"] =
            paramsField(*m_asset, *m_context, "params", say(*m_context, "field:params"), def->params, false, false);
        made["public"] = def->isPublic;
        return made;
    }
    if (const Graph* graph = graphOf(*m_asset, name)) {
        made["name"] = graph->name;
        made["id"] = graph->id;
        made["kind"] = graphKindText(graph->kind);
        made["params"] = paramsJson(graph->inputs);
        made["inputs"] = paramsJson(graph->inputs);
        made["outputs"] = paramsJson(graph->outputs);
        made["public"] = graph->isPublic;
        made["pure"] = graph->pure;
        made["category"] = graph->category;
        made["description"] = graph->description;
        return made;
    }
    return made;
}

Outcome Blueprint::addType(std::string_view kind, std::string_view given) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refuse(say(context, "reason:readOnly"));
    }
    Asset next = *m_asset;
    if (next.kind == AssetKind::Interface && kind != "function") {
        return refuse(say(context, "reason:interfaceBody"));
    }
    if (kind == "graph" && given.empty()) {
        Graph graph;
        graph.id = freshId(next, 'g');
        graph.kind = GraphKind::Event;
        const std::string id = graph.id;
        next.graphs.push_back(std::move(graph));
        return changed(std::move(next), id, id);
    }
    std::string base(given);
    if (base.empty()) {
        if (kind == "struct") {
            base = defaultName(context, kind, "NewStruct");
        } else if (kind == "enum") {
            base = defaultName(context, kind, "NewEnum");
        } else if (kind == "dispatcher") {
            base = defaultName(context, kind, "newEventDispatcher");
        } else if (kind == "function") {
            base = defaultName(context, kind, "newFunction");
        } else if (kind == "event") {
            base = defaultName(context, kind, "fired");
        } else if (kind == "machine") {
            base = defaultName(context, kind, "NewMachine");
        } else if (kind == "macro") {
            base = defaultName(context, kind, "NewMacro");
        } else {
            return refuse(reasonNotFound(context));
        }
    }
    if (!validName(base)) {
        return refuse(fill(say(context, "reason:typeName"), {base}));
    }
    const bool types = kind == "struct" || kind == "enum" || kind == "dispatcher" || kind == "function";
    const bool events = kind == "event";
    if (types && nameUsedByType(next, base)) {
        return refuse(fill(say(context, "reason:typeTaken"), {base}));
    }
    if (events && eventNameUsed(next, base, {})) {
        return refuse(fill(say(context, "reason:typeTaken"), {base}));
    }
    if ((kind == "graph" || kind == "machine" || kind == "state" || kind == "macro") && graphNameUsed(next, base, {})) {
        return refuse(fill(say(context, "reason:typeTaken"), {base}));
    }
    if (kind == "struct") {
        StructDef def;
        def.id = freshId(next, 't');
        def.name = base;
        Param field;
        field.id = freshId(next, 'p');
        field.name = defaultName(context, "field", "field");
        field.type = "float";
        field.defaultValue = defaultValue(next, field.type, &context);
        def.fields.push_back(std::move(field));
        const std::string id = def.id;
        next.structs.push_back(std::move(def));
        return changed(std::move(next), id);
    }
    if (kind == "enum") {
        EnumDef def;
        def.id = freshId(next, 't');
        def.name = base;
        def.options.push_back(defaultName(context, "option", "Option"));
        const std::string id = def.id;
        next.enums.push_back(std::move(def));
        return changed(std::move(next), id);
    }
    if (kind == "dispatcher") {
        Dispatcher def;
        def.id = freshId(next, 'd');
        def.name = base;
        def.isPublic = true;
        const std::string id = def.id;
        next.dispatchers.push_back(std::move(def));
        return changed(std::move(next), id);
    }
    if (kind == "macro") {
        Graph macro;
        macro.id = freshId(next, 'x');
        macro.kind = GraphKind::Macro;
        macro.name = base;
        const std::string id = macro.id;
        next.graphs.push_back(std::move(macro));
        Graph& created = *findGraph(next, id);
        Param input;
        input.id = freshId(next, 'p');
        input.name = defaultName(context, "exec", "Exec");
        input.type = "exec";
        created.inputs.push_back(std::move(input));
        Param output;
        output.id = freshId(next, 'p');
        output.name = defaultName(context, "completed", "Completed");
        output.type = "exec";
        created.outputs.push_back(std::move(output));
        Node entry;
        entry.id = freshId(next, 'n');
        entry.type = "macro.entry";
        entry.x = 40;
        entry.y = 60;
        entry.data = nlohmann::json::object();
        entry.values = nlohmann::json::object();
        created.nodes.push_back(std::move(entry));
        Node finished;
        finished.id = freshId(next, 'n');
        finished.type = "macro.exit";
        finished.x = 420;
        finished.y = 60;
        finished.data = nlohmann::json::object();
        finished.values = nlohmann::json::object();
        created.nodes.push_back(std::move(finished));
        return changed(std::move(next), id, id);
    }
    if (kind == "override") {
        if (next.kind != AssetKind::Component) {
            return refuse(say(context, "reason:overrideKind"));
        }
        const CodeMethod* method = findCodeMethod(context, base);
        if (method == nullptr) {
            return refuse(fill(say(context, "reason:notOverridable"), {base}));
        }
        if (method->returnType.empty()) {
            return refuse(fill(say(context, "reason:overrideEvent"), {base}));
        }
        for (const Graph& graph : next.graphs) {
            if (graph.kind == GraphKind::Function && graph.name == base) {
                return refuse(fill(say(context, "reason:typeTaken"), {base}));
            }
        }
        Graph function;
        function.id = freshId(next, 'f');
        function.kind = GraphKind::Function;
        function.name = base;
        function.extra = nlohmann::json::object();
        function.extra["override"] = base;
        const std::string id = function.id;
        next.graphs.push_back(std::move(function));
        Graph& created = *findGraph(next, id);
        for (const Param& wanted : method->params) {
            Param param = wanted;
            param.id = freshId(next, 'p');
            param.defaultValue = nlohmann::json();
            param.extra = nlohmann::json::object();
            created.inputs.push_back(std::move(param));
        }
        Param result;
        result.id = freshId(next, 'p');
        result.name = "result";
        result.type = method->returnType;
        result.defaultValue = nlohmann::json();
        result.extra = nlohmann::json::object();
        created.outputs.push_back(std::move(result));
        Node entry;
        entry.id = freshId(next, 'n');
        entry.type = "function.entry";
        entry.x = 40;
        entry.y = 60;
        entry.data = nlohmann::json::object();
        entry.values = nlohmann::json::object();
        created.nodes.push_back(std::move(entry));
        Node back;
        back.id = freshId(next, 'n');
        back.type = "function.return";
        back.x = 360;
        back.y = 60;
        back.data = nlohmann::json::object();
        back.values = nlohmann::json::object();
        created.nodes.push_back(std::move(back));
        return changed(std::move(next), id, id);
    }
    if (kind == "function") {
        Graph function;
        function.id = freshId(next, 'f');
        function.kind = GraphKind::Function;
        function.name = base;
        const std::string id = function.id;
        next.graphs.push_back(std::move(function));
        Graph& created = *findGraph(next, id);
        Node entry;
        entry.id = freshId(next, 'n');
        entry.type = "function.entry";
        entry.x = 40;
        entry.y = 60;
        entry.data = nlohmann::json::object();
        entry.values = nlohmann::json::object();
        created.nodes.push_back(std::move(entry));
        Node result;
        result.id = freshId(next, 'n');
        result.type = "function.return";
        result.x = 360;
        result.y = 60;
        result.data = nlohmann::json::object();
        result.values = nlohmann::json::object();
        created.nodes.push_back(std::move(result));
        return changed(std::move(next), id, id);
    }
    if (kind == "event") {
        Graph* main = nullptr;
        for (Graph& graph : next.graphs) {
            if (graph.kind == GraphKind::Event) {
                main = &graph;
                break;
            }
        }
        if (main == nullptr) {
            Graph graph;
            graph.id = freshId(next, 'g');
            graph.kind = GraphKind::Event;
            const std::string graphId = graph.id;
            next.graphs.push_back(std::move(graph));
            main = findGraph(next, graphId);
        }
        Node node;
        node.id = freshId(next, 'n');
        node.type = "event.custom";
        node.data = nlohmann::json{{"name", base}, {"params", nlohmann::json::array()}, {"public", false}};
        node.values = nlohmann::json::object();
        double bottom = 60;
        for (const Node& each : main->nodes) {
            bottom = std::max(bottom, each.y + 160);
        }
        for (const Comment& box : main->comments) {
            bottom = std::max(bottom, box.y + box.height + 40);
        }
        node.x = 40;
        node.y = bottom;
        const std::string page = main->id;
        const std::string id = node.id;
        main->nodes.push_back(std::move(node));
        return changed(std::move(next), id, page);
    }
    if (kind == "graph") {
        Graph graph;
        graph.id = freshId(next, 'g');
        graph.kind = GraphKind::Event;
        graph.name = base;
        const std::string id = graph.id;
        next.graphs.push_back(std::move(graph));
        return changed(std::move(next), id, id);
    }
    if (kind == "machine") {
        Graph machine;
        machine.id = freshId(next, 'm');
        machine.kind = GraphKind::Machine;
        machine.name = base;
        const std::string machineId = machine.id;
        next.graphs.push_back(std::move(machine));
        Graph state;
        state.id = freshId(next, 's');
        state.kind = GraphKind::State;
        std::string stateName = defaultName(context, "state", "newState");
        int suffix = 2;
        while (graphNameUsed(next, stateName, {})) {
            stateName = defaultName(context, "state", "newState") + std::to_string(suffix);
            ++suffix;
        }
        state.name = stateName;
        state.machine = machineId;
        const std::string stateId = state.id;
        next.graphs.push_back(std::move(state));
        Graph& machineGraph = *findGraph(next, machineId);
        Graph& stateGraph = *findGraph(next, stateId);
        Node start;
        start.id = freshId(next, 'n');
        start.type = "machine.state";
        start.x = 40;
        start.y = 60;
        start.data = nlohmann::json{{"state", stateId}, {"start", true}};
        start.values = nlohmann::json::object();
        machineGraph.nodes.push_back(std::move(start));
        Node entry;
        entry.id = freshId(next, 'n');
        entry.type = "state.entry";
        entry.x = 40;
        entry.y = 60;
        entry.data = nlohmann::json::object();
        entry.values = nlohmann::json::object();
        stateGraph.nodes.push_back(std::move(entry));
        return changed(std::move(next), machineId, machineId);
    }
    return refuse(reasonNotFound(context));
}

namespace {

void renameEnumOption(Asset& asset, const std::string& enumId, const std::string& from, const std::string& to,
                      const Context& context)
{
    const std::string type = "enum:" + enumId;
    for (Graph& graph : asset.graphs) {
        for (Node& node : graph.nodes) {
            if (node.type == "enum.value" && textMember(node.data, "enum") == enumId
                && textMember(node.data, "option") == from) {
                node.data["option"] = to;
            }
            if (!node.values.is_object()) {
                continue;
            }
            const NodeSpec spec = specOf(asset, graph, node, context);
            for (const PinSpec& pin : spec.inputs) {
                if (pin.type != type) {
                    continue;
                }
                const auto found = node.values.find(pin.id);
                if (found != node.values.end() && found->is_string() && found->get<std::string>() == from) {
                    *found = to;
                }
            }
        }
    }
    const auto rename = [&type, &from, &to](const std::string& held, nlohmann::json& value) {
        if (held == type && value.is_string() && value.get<std::string>() == from) {
            value = to;
        }
    };
    for (Variable& variable : asset.variables) {
        rename(variable.type, variable.defaultValue);
    }
    for (StructDef& def : asset.structs) {
        for (Param& field : def.fields) {
            rename(field.type, field.defaultValue);
        }
    }
    for (Dispatcher& dispatcher : asset.dispatchers) {
        for (Param& param : dispatcher.params) {
            rename(param.type, param.defaultValue);
        }
    }
    for (Graph& graph : asset.graphs) {
        for (Param& param : graph.inputs) {
            rename(param.type, param.defaultValue);
        }
        for (Param& param : graph.outputs) {
            rename(param.type, param.defaultValue);
        }
        for (Variable& local : graph.locals) {
            rename(local.type, local.defaultValue);
        }
    }
}

std::size_t countOptionUses(const Asset& asset, const std::string& enumId, const std::string& option,
                            const Context& context)
{
    std::size_t uses = 0;
    const std::string type = "enum:" + enumId;
    for (const Graph& graph : asset.graphs) {
        for (const Node& node : graph.nodes) {
            if (node.type == "enum.value" && textMember(node.data, "enum") == enumId
                && textMember(node.data, "option") == option) {
                ++uses;
            }
            if (!node.values.is_object()) {
                continue;
            }
            const NodeSpec spec = specOf(asset, graph, node, context);
            for (const PinSpec& pin : spec.inputs) {
                if (pin.type != type) {
                    continue;
                }
                const auto found = node.values.find(pin.id);
                if (found != node.values.end() && found->is_string() && found->get<std::string>() == option) {
                    ++uses;
                }
            }
        }
    }
    const auto count = [&type, &option, &uses](const std::string& held, const nlohmann::json& value) {
        if (held == type && value.is_string() && value.get<std::string>() == option) {
            ++uses;
        }
    };
    for (const Variable& variable : asset.variables) {
        count(variable.type, variable.defaultValue);
    }
    for (const StructDef& def : asset.structs) {
        for (const Param& field : def.fields) {
            count(field.type, field.defaultValue);
        }
    }
    for (const Dispatcher& dispatcher : asset.dispatchers) {
        for (const Param& param : dispatcher.params) {
            count(param.type, param.defaultValue);
        }
    }
    for (const Graph& graph : asset.graphs) {
        for (const Param& param : graph.inputs) {
            count(param.type, param.defaultValue);
        }
        for (const Param& param : graph.outputs) {
            count(param.type, param.defaultValue);
        }
        for (const Variable& local : graph.locals) {
            count(local.type, local.defaultValue);
        }
    }
    return uses;
}

void remapEnumSwitches(Asset& asset, const std::string& enumId, const std::vector<std::string>& before,
                       const std::vector<std::string>& after)
{
    const std::string type = "enum:" + enumId;
    for (Graph& graph : asset.graphs) {
        std::vector<std::string> targets;
        for (const Node& node : graph.nodes) {
            if (node.type == "flow.switch" && textMember(node.data, "on") == type) {
                targets.push_back(node.id);
            }
        }
        for (const std::string& node : targets) {
            remapCaseWires(graph, node, before, after);
        }
    }
}

void renameStructField(Asset& asset, const std::string& structId, const std::string& from, const std::string& to)
{
    const std::string type = "struct:" + structId;
    const auto rename = [&type, &from, &to](const std::string& held, nlohmann::json& value) {
        if (held != type || !value.is_object()) {
            return;
        }
        const auto found = value.find(from);
        if (found == value.end()) {
            return;
        }
        nlohmann::json copy = *found;
        value.erase(found);
        value[to] = std::move(copy);
    };
    for (Variable& variable : asset.variables) {
        rename(variable.type, variable.defaultValue);
    }
    for (StructDef& def : asset.structs) {
        for (Param& field : def.fields) {
            rename(field.type, field.defaultValue);
        }
    }
    for (Dispatcher& dispatcher : asset.dispatchers) {
        for (Param& param : dispatcher.params) {
            rename(param.type, param.defaultValue);
        }
    }
    for (Graph& graph : asset.graphs) {
        for (Param& param : graph.inputs) {
            rename(param.type, param.defaultValue);
        }
        for (Param& param : graph.outputs) {
            rename(param.type, param.defaultValue);
        }
        for (Variable& local : graph.locals) {
            rename(local.type, local.defaultValue);
        }
    }
}

void resetStructFieldValues(Asset& asset, const std::string& structId, const Param& field,
                            const Context& context)
{
    const std::string& name = field.name;
    if (name.empty()) {
        return;
    }
    const std::string type = "struct:" + structId;
    const nlohmann::json made = defaultValue(asset, field.type, &context);
    const auto reset = [&type, &name, &made](const std::string& held, nlohmann::json& value) {
        if (held != type || !value.is_object()) {
            return;
        }
        const auto found = value.find(name);
        if (found != value.end()) {
            *found = made;
        }
    };
    for (Variable& variable : asset.variables) {
        reset(variable.type, variable.defaultValue);
    }
    for (StructDef& def : asset.structs) {
        for (Param& each : def.fields) {
            reset(each.type, each.defaultValue);
        }
    }
    for (Dispatcher& dispatcher : asset.dispatchers) {
        for (Param& param : dispatcher.params) {
            reset(param.type, param.defaultValue);
        }
    }
    const std::string pin = field.id.empty() ? field.name : field.id;
    for (Graph& graph : asset.graphs) {
        for (Param& param : graph.inputs) {
            reset(param.type, param.defaultValue);
        }
        for (Param& param : graph.outputs) {
            reset(param.type, param.defaultValue);
        }
        for (Variable& local : graph.locals) {
            reset(local.type, local.defaultValue);
        }
        for (Node& node : graph.nodes) {
            if (node.type != "struct.make" && node.type != "struct.setMembers") {
                continue;
            }
            if (textMember(node.data, "struct") != structId || !node.values.is_object()) {
                continue;
            }
            const auto found = node.values.find(pin);
            if (found != node.values.end()) {
                *found = made;
            }
        }
    }
}

}

Outcome Blueprint::editType(std::string_view name, std::string_view field, const nlohmann::json& value) const
{
    const Context& context = *m_context;
    if (context.readOnly) {
        return refuse(say(context, "reason:readOnly"));
    }
    Asset next = *m_asset;
    const std::string given(field);
    const std::string text = value.is_string() ? value.get<std::string>() : std::string();
    if (const StructDef* found = structOf(next, name)) {
        const std::string id = found->id;
        if (given == "delete") {
            std::erase_if(next.structs, [&id](const StructDef& def) { return def.id == id; });
            return changed(std::move(next));
        }
        StructDef* def = nullptr;
        for (StructDef& candidate : next.structs) {
            if (candidate.id == id) {
                def = &candidate;
            }
        }
        if (def == nullptr) {
            return refuse(reasonNotFound(context));
        }
        if (given == "name") {
            if (!validName(text)) {
                return refuse(fill(say(context, "reason:typeName"), {text}));
            }
            if (text != def->name && nameUsedByType(next, text)) {
                return refuse(fill(say(context, "reason:typeTaken"), {text}));
            }
            def->name = text;
            return changed(std::move(next), id);
        }
        if (given == "addField") {
            Param fieldValue;
            std::set<std::string, std::less<>> used;
            fieldValue.id = nextId(next, 'p', used);
            fieldValue.name = defaultName(context, "field", "field");
            int suffix = 2;
            const std::string base = fieldValue.name;
            while (std::find_if(def->fields.begin(), def->fields.end(),
                                [&fieldValue](const Param& each) { return each.name == fieldValue.name; })
                   != def->fields.end()) {
                fieldValue.name = base + std::to_string(suffix);
                ++suffix;
            }
            fieldValue.type = "float";
            fieldValue.defaultValue = defaultValue(next, fieldValue.type, &context);
            def->fields.push_back(std::move(fieldValue));
            return changed(std::move(next), id);
        }
        if (given.starts_with("removeField.")) {
            const std::string key = given.substr(12);
            if (def->fields.size() <= 1) {
                return refuse(say(context, "reason:lastField"));
            }
            const auto foundField = std::find_if(def->fields.begin(), def->fields.end(), [&key](const Param& param) {
                return param.id == key || param.name == key;
            });
            if (foundField == def->fields.end()) {
                return refuse(reasonNoField(context, key));
            }
            def->fields.erase(foundField);
            return changed(std::move(next), id);
        }
        if (given.starts_with("field.")) {
            const std::string rest = given.substr(6);
            const std::size_t dot = rest.rfind('.');
            if (dot == std::string::npos) {
                return refuse(reasonNoField(context, given));
            }
            const std::string key = rest.substr(0, dot);
            const std::string property = rest.substr(dot + 1);
            Param* param = nullptr;
            for (Param& candidate : def->fields) {
                if (candidate.id == key || candidate.name == key) {
                    param = &candidate;
                }
            }
            if (param == nullptr) {
                return refuse(reasonNoField(context, key));
            }
            if (property == "name") {
                if (!validName(text)) {
                    return refuse(fill(say(context, "reason:typeName"), {text}));
                }
                for (const Param& other : def->fields) {
                    if (other.id != param->id && other.name == text) {
                        return refuse(fill(say(context, "reason:typeTaken"), {text}));
                    }
                }
                const std::string previous = param->name;
                param->name = text;
                if (previous != text) {
                    renameStructField(next, id, previous, text);
                }
                return changed(std::move(next), id);
            }
            if (property == "type") {
                const std::optional<Type> parsed = parseType(text);
                if (!parsed.has_value()) {
                    return refuse(fill(say(context, "reason:typeName"), {text}));
                }
                const std::optional<Type> previous = parseType(param->type);
                if (!previous.has_value() || *previous != *parsed) {
                    param->type = text;
                    param->defaultValue = defaultValue(next, text, &context);
                    resetStructFieldValues(next, id, *param, context);
                }
                return changed(std::move(next), id);
            }
            if (property == "default") {
                param->defaultValue = value;
                return changed(std::move(next), id);
            }
            return refuse(reasonNoField(context, given));
        }
        return refuse(reasonNoField(context, given));
    }
    if (const EnumDef* found = enumOf(next, name)) {
        const std::string id = found->id;
        if (given == "delete") {
            std::erase_if(next.enums, [&id](const EnumDef& def) { return def.id == id; });
            return changed(std::move(next));
        }
        EnumDef* def = nullptr;
        for (EnumDef& candidate : next.enums) {
            if (candidate.id == id) {
                def = &candidate;
            }
        }
        if (def == nullptr) {
            return refuse(reasonNotFound(context));
        }
        if (given == "name") {
            if (!validName(text)) {
                return refuse(fill(say(context, "reason:typeName"), {text}));
            }
            if (text != def->name && nameUsedByType(next, text)) {
                return refuse(fill(say(context, "reason:typeTaken"), {text}));
            }
            def->name = text;
            return changed(std::move(next), id);
        }
        if (given == "addOption") {
            std::string option = defaultName(context, "option", "Option");
            int suffix = 2;
            const std::string base = option;
            while (std::find(def->options.begin(), def->options.end(), option) != def->options.end()) {
                option = base + std::to_string(suffix);
                ++suffix;
            }
            def->options.push_back(option);
            return changed(std::move(next), id);
        }
        if (given.starts_with("removeOption.")) {
            const std::string option = given.substr(13);
            const auto foundOption = std::find(def->options.begin(), def->options.end(), option);
            if (foundOption == def->options.end()) {
                return refuse(fill(say(context, "reason:noOption"), {option}));
            }
            if (def->options.size() <= 1) {
                return refuse(say(context, "reason:lastOption"));
            }
            const std::size_t uses = countOptionUses(next, id, option, context);
            if (uses > 0) {
                return refuse(fill(say(context, "reason:optionUsed"), {option, std::to_string(uses)}));
            }
            std::vector<std::string> before;
            for (const std::string& each : def->options) {
                before.push_back("s:" + each);
            }
            def->options.erase(foundOption);
            std::vector<std::string> after;
            for (const std::string& each : def->options) {
                after.push_back("s:" + each);
            }
            remapEnumSwitches(next, id, before, after);
            return changed(std::move(next), id);
        }
        if (given == "options") {
            if (!value.is_array()) {
                return refuse(reasonNotFound(context));
            }
            std::vector<std::string> list;
            std::set<std::string, std::less<>> seen;
            for (const nlohmann::json& entry : value) {
                if (!entry.is_string()) {
                    return refuse(reasonNotFound(context));
                }
                const std::string option = entry.get<std::string>();
                if (!validName(option)) {
                    return refuse(fill(say(context, "reason:typeName"), {option}));
                }
                if (!seen.insert(option).second) {
                    return refuse(fill(say(context, "reason:typeTaken"), {option}));
                }
                list.push_back(option);
            }
            if (list.size() != def->options.size()) {
                return refuse(say(context, "reason:optionOrder"));
            }
            for (const std::string& option : list) {
                if (std::find(def->options.begin(), def->options.end(), option) == def->options.end()) {
                    return refuse(say(context, "reason:optionOrder"));
                }
            }
            std::vector<std::string> before;
            for (const std::string& each : def->options) {
                before.push_back("s:" + each);
            }
            std::vector<std::string> after;
            for (const std::string& each : list) {
                after.push_back("s:" + each);
            }
            def->options = std::move(list);
            remapEnumSwitches(next, id, before, after);
            return changed(std::move(next), id);
        }
        if (given.starts_with("option.")) {
            const std::string option = given.substr(7);
            const auto foundOption = std::find(def->options.begin(), def->options.end(), option);
            if (foundOption == def->options.end()) {
                return refuse(fill(say(context, "reason:noOption"), {option}));
            }
            if (!validName(text)) {
                return refuse(fill(say(context, "reason:typeName"), {text}));
            }
            if (text != option && std::find(def->options.begin(), def->options.end(), text) != def->options.end()) {
                return refuse(fill(say(context, "reason:typeTaken"), {text}));
            }
            *foundOption = text;
            renameEnumOption(next, id, option, text, context);
            return changed(std::move(next), id);
        }
        return refuse(reasonNoField(context, given));
    }
    if (const Dispatcher* found = dispatcherOf(next, name)) {
        const std::string id = found->id;
        if (given == "delete") {
            std::erase_if(next.dispatchers, [&id](const Dispatcher& def) { return def.id == id; });
            return changed(std::move(next));
        }
        Dispatcher* def = nullptr;
        for (Dispatcher& candidate : next.dispatchers) {
            if (candidate.id == id) {
                def = &candidate;
            }
        }
        if (def == nullptr) {
            return refuse(reasonNotFound(context));
        }
        if (given == "name") {
            if (!validName(text)) {
                return refuse(fill(say(context, "reason:typeName"), {text}));
            }
            if (text != def->name && nameUsedByType(next, text)) {
                return refuse(fill(say(context, "reason:typeTaken"), {text}));
            }
            def->name = text;
            return changed(std::move(next), id);
        }
        if (given == "public") {
            def->isPublic = value.is_boolean() && value.get<bool>();
            return changed(std::move(next), id);
        }
        if (given == "params") {
            std::vector<Param> params;
            std::string reason;
            if (!normalizeParams(next, value, def->params, context, params, reason)) {
                return refuse(std::move(reason));
            }
            def->params = std::move(params);
            for (Graph& graph : next.graphs) {
                std::vector<std::string> targets;
                for (const Node& node : graph.nodes) {
                    if (node.type.starts_with("dispatcher.") && textMember(node.data, "dispatcher") == id) {
                        targets.push_back(node.id);
                    }
                }
                for (const std::string& node : targets) {
                    prunePins(next, graph, node, context);
                }
            }
            return changed(std::move(next), id);
        }
        if (given == "addParam") {
            Param param;
            std::set<std::string, std::less<>> used;
            param.id = nextId(next, 'p', used);
            param.name = defaultName(context, "param", "argument");
            int suffix = 2;
            const std::string base = param.name;
            while (std::find_if(def->params.begin(), def->params.end(),
                                [&param](const Param& each) { return each.name == param.name; })
                   != def->params.end()) {
                param.name = base + std::to_string(suffix);
                ++suffix;
            }
            param.type = "any";
            param.defaultValue = defaultValue(next, param.type, &context);
            def->params.push_back(std::move(param));
            return changed(std::move(next), id);
        }
        if (given.starts_with("removeParam.")) {
            const std::string key = given.substr(12);
            const auto target = std::find_if(def->params.begin(), def->params.end(), [&key](const Param& param) {
                return param.id == key || param.name == key;
            });
            if (target == def->params.end()) {
                return refuse(reasonNoField(context, key));
            }
            def->params.erase(target);
            for (Graph& graph : next.graphs) {
                std::vector<std::string> targets;
                for (const Node& node : graph.nodes) {
                    if (node.type.starts_with("dispatcher.") && textMember(node.data, "dispatcher") == id) {
                        targets.push_back(node.id);
                    }
                }
                for (const std::string& node : targets) {
                    prunePins(next, graph, node, context);
                }
            }
            return changed(std::move(next), id);
        }
        if (given.starts_with("param.")) {
            const std::string rest = given.substr(6);
            const std::size_t dot = rest.rfind('.');
            if (dot == std::string::npos) {
                return refuse(reasonNoField(context, given));
            }
            const std::string key = rest.substr(0, dot);
            const std::string property = rest.substr(dot + 1);
            Param* param = nullptr;
            for (Param& candidate : def->params) {
                if (candidate.id == key || candidate.name == key) {
                    param = &candidate;
                }
            }
            if (param == nullptr) {
                return refuse(reasonNoField(context, key));
            }
            if (property == "name") {
                if (!validName(text)) {
                    return refuse(fill(say(context, "reason:typeName"), {text}));
                }
                for (const Param& other : def->params) {
                    if (other.id != param->id && other.name == text) {
                        return refuse(fill(say(context, "reason:typeTaken"), {text}));
                    }
                }
                param->name = text;
                return changed(std::move(next), id);
            }
            if (property == "type") {
                const std::optional<Type> parsed = parseType(text);
                if (!parsed.has_value()) {
                    return refuse(fill(say(context, "reason:pinType"), {text, param->name}));
                }
                const std::optional<Type> previous = parseType(param->type);
                if (!previous.has_value() || *previous != *parsed) {
                    param->type = text;
                    param->defaultValue = defaultValue(next, text, &context);
                }
                return changed(std::move(next), id);
            }
            if (property == "default") {
                param->defaultValue = value;
                return changed(std::move(next), id);
            }
            return refuse(reasonNoField(context, given));
        }
        return refuse(reasonNoField(context, given));
    }
    if (Graph* graph = graphOf(next, name)) {
        const std::string id = graph->id;
        if (given == "delete") {
            std::set<std::string, std::less<>> doomed{id};
            bool grew = true;
            while (grew) {
                grew = false;
                for (const Graph& each : next.graphs) {
                    if (!doomed.contains(each.id)) {
                        continue;
                    }
                    for (const Node& node : each.nodes) {
                        if (node.type == "graph.collapsed") {
                            const std::string nested = textMember(node.data, "graph");
                            if (!nested.empty() && doomed.insert(nested).second) {
                                grew = true;
                            }
                        }
                    }
                }
            }
            std::size_t eventCount = 0;
            std::size_t removedEvents = 0;
            for (const Graph& each : next.graphs) {
                if (each.kind != GraphKind::Event) {
                    continue;
                }
                ++eventCount;
                if (doomed.contains(each.id)) {
                    ++removedEvents;
                }
            }
            if (removedEvents > 0 && removedEvents == eventCount) {
                return refuse(say(context, "reason:lastGraph"));
            }
            std::erase_if(next.graphs, [&doomed](const Graph& each) { return doomed.contains(each.id); });
            return changed(std::move(next));
        }
        if (given == "name") {
            if (!validName(text)) {
                return refuse(fill(say(context, "reason:typeName"), {text}));
            }
            if (text != graph->name && (nameUsedByType(next, text) || graphNameUsed(next, text, id))) {
                return refuse(fill(say(context, "reason:typeTaken"), {text}));
            }
            graph->name = text;
            return changed(std::move(next), id);
        }
        const bool function = graph->kind == GraphKind::Function;
        const bool macro = graph->kind == GraphKind::Macro;
        if (function || macro) {
            if (function && given == "public") {
                graph->isPublic = value.is_boolean() && value.get<bool>();
                return changed(std::move(next), id);
            }
            if (function && given == "pure") {
                graph->pure = value.is_boolean() && value.get<bool>();
                pruneFunctionCalls(next, id, context);
                return changed(std::move(next), id);
            }
            if (function && given == "category") {
                graph->category = text;
                return changed(std::move(next), id);
            }
            if (function && given == "description") {
                graph->description = text;
                return changed(std::move(next), id);
            }
            if (given == "inputs" || given == "outputs") {
                const std::vector<Param>& existing = given == "inputs" ? graph->inputs : graph->outputs;
                std::vector<Param> params;
                std::string reason;
                if (!normalizeParams(next, value, existing, context, params, reason, macro)) {
                    return refuse(std::move(reason));
                }
                if (given == "inputs") {
                    graph->inputs = std::move(params);
                } else {
                    graph->outputs = std::move(params);
                }
                if (macro) {
                    pruneMacroCalls(next, id, context.fileName, context);
                } else {
                    pruneFunctionCalls(next, id, context);
                }
                return changed(std::move(next), id);
            }
            if (given == "addInput" || given == "addOutput") {
                std::vector<Param>& params = given == "addInput" ? graph->inputs : graph->outputs;
                Param param;
                std::set<std::string, std::less<>> used;
                param.id = nextId(next, 'p', used);
                param.name = defaultName(context, "param", "argument");
                int suffix = 2;
                const std::string base = param.name;
                while (std::find_if(params.begin(), params.end(), [&param](const Param& each) {
                           return each.name == param.name;
                       }) != params.end()) {
                    param.name = base + std::to_string(suffix);
                    ++suffix;
                }
                param.type = "any";
                param.defaultValue = defaultValue(next, param.type, &context);
                params.push_back(std::move(param));
                if (macro) {
                    pruneMacroCalls(next, id, context.fileName, context);
                } else {
                    pruneFunctionCalls(next, id, context);
                }
                return changed(std::move(next), id);
            }
            if (given.starts_with("removeInput.") || given.starts_with("removeOutput.")) {
                const bool input = given.starts_with("removeInput.");
                const std::string key = given.substr(input ? 12 : 13);
                std::vector<Param>& params = input ? graph->inputs : graph->outputs;
                const auto target = std::find_if(params.begin(), params.end(), [&key](const Param& param) {
                    return param.id == key || param.name == key;
                });
                if (target == params.end()) {
                    return refuse(reasonNoField(context, key));
                }
                params.erase(target);
                if (macro) {
                    pruneMacroCalls(next, id, context.fileName, context);
                } else {
                    pruneFunctionCalls(next, id, context);
                }
                return changed(std::move(next), id);
            }
            if (given.starts_with("input.") || given.starts_with("output.")) {
                const bool input = given.starts_with("input.");
                const std::string rest = given.substr(input ? 6 : 7);
                const std::size_t dot = rest.rfind('.');
                if (dot == std::string::npos) {
                    return refuse(reasonNoField(context, given));
                }
                const std::string key = rest.substr(0, dot);
                const std::string property = rest.substr(dot + 1);
                std::vector<Param>& params = input ? graph->inputs : graph->outputs;
                Param* param = nullptr;
                for (Param& candidate : params) {
                    if (candidate.id == key || candidate.name == key) {
                        param = &candidate;
                    }
                }
                if (param == nullptr) {
                    return refuse(reasonNoField(context, key));
                }
                if (property == "name") {
                    if (!validName(text)) {
                        return refuse(fill(say(context, "reason:typeName"), {text}));
                    }
                    for (const Param& other : params) {
                        if (other.id != param->id && other.name == text) {
                            return refuse(fill(say(context, "reason:typeTaken"), {text}));
                        }
                    }
                    param->name = text;
                    return changed(std::move(next), id);
                }
                if (property == "type") {
                    if (macro && text == "exec") {
                        param->type = "exec";
                        param->defaultValue = nlohmann::json();
                    } else {
                        if (!parseType(text).has_value()) {
                            return refuse(fill(say(context, "reason:pinType"), {text, param->name}));
                        }
                        param->type = text;
                    }
                    if (macro) {
                        pruneMacroCalls(next, id, context.fileName, context);
                    } else {
                        pruneFunctionCalls(next, id, context);
                    }
                    return changed(std::move(next), id);
                }
                if (property == "default") {
                    param->defaultValue = value;
                    return changed(std::move(next), id);
                }
                return refuse(reasonNoField(context, given));
            }
        }
        return refuse(reasonNoField(context, given));
    }
    return refuse(reasonNotFound(context));
}

}
