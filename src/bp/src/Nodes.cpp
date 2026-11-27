#include "gs/bp/Nodes.h"

#include "CodeTypes.h"
#include "Families.h"
#include "MacroShared.h"
#include "TimelineShared.h"

#include "gs/bp/Api.h"
#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"
#include "gs/bp/RuleText.h"
#include "gs/bp/Types.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace gs::bp {

namespace {

std::string text(const Context& context, std::string_view key, std::string_view english)
{
    if (context.labels != nullptr) {
        std::string made = context.labels->text(key);
        if (!made.empty()) {
            return made;
        }
    }
    return std::string(english);
}

std::string fill(std::string text, std::string_view first, std::string_view second = {})
{
    if (const std::size_t at = text.find("%1"); at != std::string::npos) {
        text.replace(at, 2, first);
    }
    if (const std::size_t at = text.find("%2"); at != std::string::npos) {
        text.replace(at, 2, second);
    }
    return text;
}

std::string numberText(double value)
{
    if (!std::isfinite(value)) {
        return "0";
    }
    if (std::floor(value) == value && std::fabs(value) < 1e15) {
        return std::to_string(static_cast<long long>(value));
    }
    std::string made = std::to_string(value);
    while (!made.empty() && made.back() == '0') {
        made.pop_back();
    }
    if (!made.empty() && made.back() == '.') {
        made.pop_back();
    }
    return made;
}

std::string dataText(const Node& node, std::string_view key, std::string fallback = {})
{
    if (!node.data.is_object()) {
        return fallback;
    }
    const auto found = node.data.find(std::string(key));
    return found != node.data.end() && found->is_string() ? found->get<std::string>() : fallback;
}

double dataNumber(const Node& node, std::string_view key, double fallback)
{
    if (!node.data.is_object()) {
        return fallback;
    }
    const auto found = node.data.find(std::string(key));
    return found != node.data.end() && found->is_number() ? found->get<double>() : fallback;
}

std::string overrideNameOf(const Graph& graph)
{
    std::string name = codeOverrideOf(graph);
    if (!name.empty()) {
        return name;
    }
    for (const Node& node : graph.nodes) {
        if (node.type != "event.override") {
            continue;
        }
        const std::string event = dataText(node, "event");
        if (event.empty()) {
            continue;
        }
        if (!name.empty() && name != event) {
            return {};
        }
        name = event;
    }
    return name;
}

bool dataBool(const Node& node, std::string_view key, bool fallback)
{
    if (!node.data.is_object()) {
        return fallback;
    }
    const auto found = node.data.find(std::string(key));
    return found != node.data.end() && found->is_boolean() ? found->get<bool>() : fallback;
}

int dataCount(const Node& node, int fallback)
{
    const int count = static_cast<int>(dataNumber(node, "count", static_cast<double>(fallback)));
    return count >= 2 && count <= 16 ? count : fallback;
}

std::string unquote(std::string_view literal)
{
    if (literal.size() < 2) {
        return std::string(literal);
    }
    const char quote = literal.front();
    if ((quote != '"' && quote != '\'' && quote != '`') || literal.back() != quote) {
        return std::string(literal);
    }
    return std::string(literal.substr(1, literal.size() - 2));
}

std::string baseEditor(Base base)
{
    switch (base) {
    case Base::Bool:
        return "toggle";
    case Base::Int:
    case Base::Float:
        return "number";
    case Base::Text:
    case Base::Color:
        return "text";
    case Base::Point:
        return "point";
    case Base::Region:
        return "region";
    case Base::Image:
        return "image";
    case Base::Key:
        return "key";
    case Base::Duration:
        return "duration";
    case Base::Component:
        return "component";
    case Base::Struct:
    case Base::Enum:
    case Base::Object:
    case Base::Any:
        return {};
    }
    return {};
}

void decorate(PinSpec& pin, const Asset& asset, const Context& context)
{
    const std::optional<Type> parsed = parseType(pin.type);
    if (!parsed || parsed->container != Container::None) {
        pin.editor = "json";
        return;
    }
    pin.editor = baseEditor(parsed->base);
    switch (parsed->base) {
    case Base::Point:
        for (const std::string& name : context.points) {
            pin.choices.push_back({name, name});
        }
        break;
    case Base::Region:
        for (const std::string& name : context.regions) {
            pin.choices.push_back({name, name});
        }
        break;
    case Base::Image:
        for (const ImageInfo& image : context.images) {
            pin.choices.push_back({image.name, image.name});
        }
        break;
    case Base::Component:
        for (const ControlInfo& control : context.controls) {
            pin.choices.push_back({control.id, control.name.empty() ? control.id : control.name});
        }
        break;
    case Base::Duration:
        pin.min = 0.0;
        pin.unit = text(context, "unit:s", "s");
        break;
    case Base::Int:
        pin.step = 1.0;
        break;
    case Base::Enum: {
        const EnumDef* choices = findEnum(context, asset, parsed->name);
        if (choices != nullptr) {
            pin.editor = "choice";
            for (const std::string& option : choices->options) {
                pin.choices.push_back({option, option});
            }
        }
        break;
    }
    case Base::Bool:
    case Base::Float:
    case Base::Text:
    case Base::Color:
    case Base::Key:
        break;
    case Base::Struct:
    case Base::Object:
    case Base::Any:
        pin.editor = "json";
        break;
    }
}

PinSpec execPin(std::string id, std::string label)
{
    PinSpec pin;
    pin.id = std::move(id);
    pin.label = std::move(label);
    pin.exec = true;
    pin.type = "exec";
    return pin;
}

PinSpec dataPin(std::string id, std::string label, std::string type, bool optional, const Asset& asset,
                const Context& context)
{
    PinSpec pin;
    pin.id = std::move(id);
    pin.label = std::move(label);
    pin.type = std::move(type);
    pin.optional = optional;
    pin.defaultValue = defaultValue(asset, pin.type, &context);
    decorate(pin, asset, context);
    return pin;
}

void declaredRange(PinSpec& pin, const ApiMember& member)
{
    const auto found = member.ranges.find(pin.id);
    if (found == member.ranges.end()) {
        return;
    }
    const ApiRange& range = found->second;
    if (range.least.has_value()) {
        pin.min = range.least;
    }
    if (range.most.has_value()) {
        pin.max = range.most;
    }
    if (range.usual.has_value() && pin.defaultValue.is_number()) {
        const double value = pin.defaultValue.get<double>();
        if (!pin.min.has_value() || value < *pin.min) {
            pin.defaultValue = *range.usual;
        }
        if (pin.max.has_value() && value > *pin.max) {
            pin.defaultValue = *range.usual;
        }
    }
}

PinSpec paramPin(const Asset& asset, const Context& context, const Param& param, bool optional)
{
    PinSpec pin;
    pin.id = param.id.empty() ? param.name : param.id;
    pin.label = param.name;
    pin.type = param.type.empty() ? "any" : param.type;
    pin.optional = optional;
    pin.defaultValue = param.defaultValue.is_null() ? defaultValue(asset, pin.type, &context) : param.defaultValue;
    decorate(pin, asset, context);
    return pin;
}

}

std::string detail::settingKindOf(std::string_view type)
{
    if (type == "bool") {
        return "toggle";
    }
    if (type == "int" || type == "float" || type == "duration" || type == "number") {
        return "number";
    }
    if (type == "point" || type == "position") {
        return "point";
    }
    if (type == "key") {
        return "key";
    }
    if (type == "component") {
        return "component";
    }
    return "text";
}

bool detail::readableSetting(std::string_view kind)
{
    return kind == "number" || kind == "toggle" || kind == "text" || kind == "point";
}

std::string detail::settingPinType(std::string_view kind)
{
    if (kind == "number") {
        return "float";
    }
    if (kind == "toggle") {
        return "bool";
    }
    if (kind == "point") {
        return "point";
    }
    return "text";
}

std::string detail::nodeText(const Context& context, std::string_view key, std::string_view english)
{
    return bp::text(context, key, english);
}

PinSpec detail::execPinOf(std::string id, std::string label)
{
    return bp::execPin(std::move(id), std::move(label));
}

PinSpec detail::dataPinOf(std::string id, std::string label, std::string type, bool optional, const Asset& asset,
                          const Context& context)
{
    return bp::dataPin(std::move(id), std::move(label), std::move(type), optional, asset, context);
}

PinSpec detail::paramPinOf(const Asset& asset, const Context& context, const Param& param, bool optional)
{
    return bp::paramPin(asset, context, param, optional);
}

namespace {

NodeSpec specAt(const Asset& asset, const Graph& graph, const Node& node, const Context& context, int depth);
bool bodyLatent(const Asset& asset, const Graph& graph, std::string_view loop, const Context& context, int depth);
bool latentGraph(const Asset& asset, const Graph& graph, const Context& context, int depth);
std::string pinTypeOf(const Asset& asset, const Context& context, const TypeRef& type, const std::string& name,
                      std::vector<Choice>* choices);
std::string subscriptionTypeOf(const Context& context, const ApiMember* member);

std::vector<Param> paramsOf(const nlohmann::json& data)
{
    std::vector<Param> params;
    if (!data.is_object()) {
        return params;
    }
    const auto found = data.find("params");
    if (found == data.end() || !found->is_array()) {
        return params;
    }
    for (const nlohmann::json& item : *found) {
        if (!item.is_object()) {
            continue;
        }
        Param param;
        if (const auto id = item.find("id"); id != item.end() && id->is_string()) {
            param.id = id->get<std::string>();
        }
        if (const auto name = item.find("name"); name != item.end() && name->is_string()) {
            param.name = name->get<std::string>();
        }
        if (const auto type = item.find("type"); type != item.end() && type->is_string()) {
            param.type = type->get<std::string>();
        }
        if (const auto value = item.find("default"); value != item.end()) {
            param.defaultValue = *value;
        }
        params.push_back(std::move(param));
    }
    return params;
}

std::string typeTextOf(const TypeRef& type)
{
    return type == nullptr ? std::string() : typeText(type);
}

std::string optionTypeOf(const TypeRef& type)
{
    const TypeRef plain = withoutEmpty(type);
    const std::string name = typeTextOf(plain);
    return name.empty() ? "any" : "object:" + name;
}

bool identifierStart(char c) noexcept
{
    const auto value = static_cast<unsigned char>(c);
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || value >= 0x80;
}

bool identifierPart(char c) noexcept
{
    return identifierStart(c) || (c >= '0' && c <= '9');
}

std::vector<std::string> expressionNames(std::string_view expression)
{
    constexpr std::string_view kFunctions[] = {"abs",  "min",   "max", "floor", "ceil",  "round",  "sqrt", "pow",
                                               "clamp", "lerp", "sin", "cos",   "tan",   "atan2",  "random",
                                               "exp",   "log",  "sign", "trunc", "asin", "acos",   "atan"};
    std::vector<std::string> names;
    std::size_t at = 0;
    while (at < expression.size()) {
        if (!identifierStart(expression[at])) {
            ++at;
            continue;
        }
        const std::size_t begin = at;
        while (at < expression.size() && identifierPart(expression[at])) {
            ++at;
        }
        const std::string name(expression.substr(begin, at - begin));
        if (name == "true" || name == "false") {
            continue;
        }
        std::size_t next = at;
        while (next < expression.size() && (expression[next] == ' ' || expression[next] == '\t')) {
            ++next;
        }
        if (next < expression.size() && expression[next] == '(') {
            continue;
        }
        if (std::find(std::begin(kFunctions), std::end(kFunctions), name) != std::end(kFunctions)) {
            continue;
        }
        if (std::find(names.begin(), names.end(), name) == names.end()) {
            names.push_back(name);
        }
    }
    return names;
}

bool expressionCompares(std::string_view expression)
{
    for (std::size_t at = 0; at < expression.size(); ++at) {
        const char c = expression[at];
        const std::string_view rest = expression.substr(at);
        if (rest.starts_with("==") || rest.starts_with("!=") || rest.starts_with("<=") || rest.starts_with(">=")
            || rest.starts_with("&&") || rest.starts_with("||") || c == '<' || c == '>' || c == '!') {
            return true;
        }
    }
    return false;
}

class Maker
{
public:
    Maker(const Asset& asset, const Graph& graph, const Node& node, const Context& context, int depth)
        : a(asset), g(graph), n(node), c(context), d(depth)
    {
    }

    NodeSpec run()
    {
        if (detail::familySpec(a, g, n, c, s)) {
            return s;
        }
        if (n.type == "default.action") {
            defaultAction();
        } else if (n.type.starts_with("event.")) {
            if (!events()) {
                unknown();
            }
        } else if (n.type.starts_with("function.")) {
            if (!functions()) {
                unknown();
            }
        } else if (n.type == "machine.state" || n.type.starts_with("state.")) {
            if (!machines()) {
                unknown();
            }
        } else if (n.type.starts_with("macro.") || n.type.starts_with("tunnel.")) {
            if (!nested()) {
                unknown();
            }
        } else if (n.type == "graph.collapsed") {
            if (!collapsed()) {
                unknown();
            }
        } else if (n.type.starts_with("flow.")) {
            if (!flow()) {
                unknown();
            }
        } else if (n.type.starts_with("var.")) {
            if (!variables()) {
                unknown();
            }
        } else if (n.type == "convert" || n.type == "math.expression" || n.type == "select" || n.type.starts_with("struct.")
                   || n.type.starts_with("enum.") || n.type == "reroute" || n.type == "interface.implements") {
            if (!data()) {
                unknown();
            }
        } else if (n.type.starts_with("call.")) {
            if (!calls()) {
                unknown();
            }
        } else if (n.type.starts_with("get.") || n.type.starts_with("set.")) {
            if (!accessors()) {
                unknown();
            }
        } else if (n.type.starts_with("dispatcher.")) {
            if (!dispatchers()) {
                unknown();
            }
        } else if (n.type.starts_with("task.")) {
            if (!taskBlocks()) {
                unknown();
            }
        } else {
            unknown();
        }
        return s;
    }

private:
    const Asset& a;
    const Graph& g;
    const Node& n;
    const Context& c;
    int d;
    NodeSpec s;

    [[nodiscard]] std::string say(std::string_view key, std::string_view english) const
    {
        return text(c, key, english);
    }

    [[nodiscard]] std::string pinLabel(std::string_view key, std::string_view english) const
    {
        return text(c, key, english);
    }

    PinSpec& in(PinSpec pin)
    {
        s.inputs.push_back(std::move(pin));
        return s.inputs.back();
    }

    PinSpec& out(PinSpec pin)
    {
        s.outputs.push_back(std::move(pin));
        return s.outputs.back();
    }

    void execIn(std::string label = {})
    {
        in(execPin("exec", std::move(label)));
    }

    void execOut(std::string id, std::string label = {})
    {
        out(execPin(std::move(id), std::move(label)));
    }

    void dataIn(std::string id, std::string label, std::string type, bool optional)
    {
        in(dataPin(std::move(id), std::move(label), std::move(type), optional, a, c));
    }

    void dataOut(std::string id, std::string label, std::string type)
    {
        out(dataPin(std::move(id), std::move(label), std::move(type), false, a, c));
    }

    [[nodiscard]] std::string paramLabel(std::string_view owner, std::string_view name) const
    {
        return detail::fieldLabel(c, owner, name);
    }

    [[nodiscard]] std::string keyName(std::string_view key) const
    {
        if (c.labels != nullptr) {
            std::string made = c.labels->keyName(key);
            if (!made.empty()) {
                return made;
            }
        }
        return std::string(key);
    }

    [[nodiscard]] std::string triggerText(std::string_view trigger) const
    {
        return fill(say(std::string("when:") + std::string(trigger), trigger), "");
    }

    [[nodiscard]] std::string memberTitle(const ApiMember& member) const
    {
        if (!member.label.empty()) {
            const std::string made = say(member.label, member.label);
            if (!made.empty()) {
                return made;
            }
        }
        return member.name;
    }

    [[nodiscard]] std::string groupIcon(std::string_view owner) const
    {
        if (owner == "touch") {
            return "mouse-pointer-click";
        }
        if (owner == "vision" || owner == "res") {
            return "search";
        }
        if (owner == "device" || owner == "input") {
            return "smartphone";
        }
        if (owner == "ui" || owner == "hints") {
            return "panel-top";
        }
        if (owner == "log") {
            return "terminal";
        }
        if (owner == "math") {
            return "sliders-horizontal";
        }
        if (owner == "text") {
            return "type";
        }
        if (owner == "list" || owner == "dict" || owner == "store") {
            return "layers";
        }
        if (owner == "set") {
            return "circle-check";
        }
        if (owner == "mapping" || owner == "profile") {
            return "layout-grid";
        }
        if (owner == "time") {
            return "timer";
        }
        if (owner.starts_with("ext.") || owner.starts_with("ext[")) {
            return "plug";
        }
        return "zap";
    }

    [[nodiscard]] const ControlInfo* controlOf(std::string_view id) const
    {
        const auto found = std::find_if(c.controls.begin(), c.controls.end(),
                                        [id](const ControlInfo& control) { return control.id == id; });
        return found == c.controls.end() ? nullptr : &*found;
    }

    [[nodiscard]] const External* externalOf(std::string_view file, std::string_view name,
                                             ExternalKind kind) const
    {
        const auto found = std::find_if(c.external.begin(), c.external.end(), [&](const External& item) {
            return item.kind == kind && item.name == name && item.file == file;
        });
        return found == c.external.end() ? nullptr : &*found;
    }

    [[nodiscard]] std::string unknownTarget(std::string_view name) const
    {
        return fill(say("reason:unknownTarget", "“%1” does not exist"), name);
    }

    [[nodiscard]] std::string missingControl(std::string_view name) const
    {
        return fill(say("reason:noControl", "Cannot find the component “%1”: it was deleted"), name);
    }

    [[nodiscard]] nlohmann::json valueOf(std::string_view pin) const
    {
        if (!n.values.is_object()) {
            return nullptr;
        }
        const auto found = n.values.find(std::string(pin));
        return found == n.values.end() ? nlohmann::json(nullptr) : *found;
    }

    [[nodiscard]] bool rerouteExec() const;

    void applyValue(PinSpec& pin) const
    {
        const nlohmann::json value = valueOf(pin.id);
        if (!value.is_null()) {
            pin.defaultValue = value;
        }
    }

    void payload(const ApiMember& member);
    void resultProperties(const ApiMember& member, const TypeRef& returned);

    void defaultAction();
    void keyEvent();
    void controlEvent();
    void apiEvent();
    void customEvent();
    void overrideEvent();
    void callSuper();
    bool events();
    bool functions();
    bool machines();
    bool nested();
    bool collapsed();
    bool flow();
    bool variables();
    bool data();
    bool calls();
    bool accessors();
    bool dispatchers();
    bool taskBlocks();
    void unknown();

    bool apiCall(const ApiMember& member, std::string_view path, Tone tone);
};

}
namespace {

void Maker::payload(const ApiMember& member)
{
    if (c.api == nullptr) {
        return;
    }
    for (const TypeParam& param : member.params) {
        if (!isFunctionType(*c.api, param.type)) {
            continue;
        }
        const TypeNode* function = functionType(*c.api, param.type);
        if (function == nullptr || function->params.empty()) {
            continue;
        }
        for (const TypeProp& prop : propsOf(*c.api, function->params.front().type)) {
            if (prop.name == "signal" || prop.name == "[]" || prop.method) {
                continue;
            }
            std::vector<Choice> choices;
            const std::string type = pinTypeOf(a, c, prop.type, prop.name, &choices);
            PinSpec made = dataPin(prop.name, paramLabel(member.label, prop.name), type, false, a, c);
            if (!choices.empty()) {
                made.choices = std::move(choices);
                made.editor = "choice";
            }
            out(std::move(made));
        }
    }
}

void Maker::resultProperties(const ApiMember& member, const TypeRef& returned)
{
    if (c.api == nullptr || returned == nullptr) {
        return;
    }
    const auto known = [this](std::string_view id) {
        return std::any_of(s.outputs.begin(), s.outputs.end(),
                           [id](const PinSpec& pin) { return pin.id == id; });
    };
    const auto add = [this, &member, &known](const std::string& name, const TypeRef& type) {
        if (name.empty() || name == "[]" || name == "signal" || known(name)) {
            return;
        }
        std::vector<Choice> choices;
        PinSpec made =
            dataPin(name, paramLabel(member.label, name), pinTypeOf(a, c, type, name, &choices), false, a, c);
        if (!choices.empty()) {
            made.choices = std::move(choices);
            made.editor = "choice";
        }
        out(std::move(made));
    };
    const std::string resultType = pinTypeOf(a, c, returned, "", nullptr);
    if (resultType.starts_with("object:")) {
        const std::string shape = resultType.substr(std::string("object:").size());
        for (const ApiMember* prop : c.api->members(shape)) {
            if (prop->property && prop->readonly) {
                add(prop->name, prop->type);
            }
        }
    }
    for (const TypeProp& prop : propsOf(*c.api, returned)) {
        if (!prop.method) {
            add(prop.name, prop.type);
        }
    }
}

void Maker::defaultAction()
{
    s.tone = Tone::Action;
    s.icon = "pointer";
    s.title = say("node:defaultAction", "Default Action");
    s.fixed = true;
    execIn();
    execOut("then");
}

void Maker::keyEvent()
{
    s.event = true;
    s.tone = Tone::Event;
    s.icon = "keyboard";
    const std::string key = dataText(n, "key", "F");
    const std::string trigger = dataText(n, "trigger", "onPress");
    s.title = say("node:keyEvent", "On Key Pressed");
    const std::string variable = dataText(n, "keyVariable");
    std::string keyText = keyName(key);
    if (!variable.empty()) {
        const Variable* found = findVariable(a, variable, nullptr);
        if (found != nullptr && validName(found->name)) {
            keyText = found->name;
        } else {
            keyText = variable;
            s.problem = unknownTarget(variable);
        }
    }
    s.subtitle = keyText + " · " + triggerText(trigger);
    const std::string badge = text(c, std::string("badge:Key.") + trigger, "");
    if (!badge.empty()) {
        s.badge = badge.find("%1") != std::string::npos
                    ? fill(badge, numberText(dataNumber(n, "holdMs", 500) / 1000.0))
                    : badge;
    }
    execOut("then");
    if (c.api == nullptr) {
        return;
    }
    const ApiMember* handler = nullptr;
    for (const ApiMember* each : c.api->members("Key")) {
        if (each->name == trigger) {
            handler = each;
        }
    }
    if (handler != nullptr) {
        s.apiMember = handler->label;
        payload(*handler);
    }
}

void Maker::controlEvent()
{
    s.event = true;
    s.tone = Tone::Event;
    s.icon = "pointer";
    const std::string id = dataText(n, "control", c.ownControl);
    const std::string event = dataText(n, "event");
    const ControlInfo* control = controlOf(id);
    const bool own = id.empty() && a.kind == AssetKind::Component;
    std::string shape = own ? baseShapeOf(c) : std::string("Component");
    std::string name = own ? a.component.name : id;
    if (control != nullptr) {
        shape = control->type;
        name = control->name.empty() ? control->id : control->name;
    }
    s.title = say("node:controlEvent", "On Component Event");
    s.subtitle = own ? "this" : id;
    execOut("then");
    const ApiMember* handler = c.api != nullptr ? c.api->member(shape, event) : nullptr;
    if (handler == nullptr) {
        s.problem = control == nullptr ? missingControl(id) : unknownTarget(event);
        return;
    }
    s.apiMember = handler->label;
    s.title = name + " · " + memberTitle(*handler);
    payload(*handler);
    if (control == nullptr && id != c.ownControl) {
        s.problem = missingControl(id);
    }
}

void Maker::apiEvent()
{
    s.event = true;
    s.tone = Tone::Event;
    s.icon = "zap";
    const std::string path = dataText(n, "member");
    s.apiMember = path;
    s.subtitle = path;
    constexpr std::string_view kVariables = "vars.";
    if (path.starts_with(kVariables)) {
        std::string rest = path.substr(kVariables.size());
        const std::size_t dot = rest.find('.');
        const std::string id = rest.substr(0, dot);
        const auto found = std::find_if(c.vars.begin(), c.vars.end(),
                                        [&id](const ProfileVariable& variable) { return variable.id == id; });
        std::string type = "any";
        std::string name = id;
        if (found != c.vars.end()) {
            name = found->name.empty() ? found->id : found->name;
            type = found->kind == "toggle" ? "bool" : found->kind == "number" ? "float" : "text";
        }
        s.title = say("Variable.onChange", "On Value Changed");
        s.subtitle = name;
        execOut("then");
        dataOut("subscription", pinLabel("pin:subscription", "Subscription"), "object:Subscription");
        dataOut("value", pinLabel("pin:value", "Value"), type);
        if (found == c.vars.end()) {
            s.problem = unknownTarget(id);
        }
        return;
    }
    const ApiMember* handler = c.api != nullptr ? eventMemberOf(*c.api, path) : nullptr;
    if (handler == nullptr) {
        s.title = path;
        s.problem = unknownTarget(path);
        execOut("then");
        return;
    }
    s.title = memberTitle(*handler);
    s.icon = handler->owner.empty() ? "timer" : groupIcon(handler->owner);
    if (path == "globals.onChange") {
        const std::string name = n.values.is_object() && n.values.contains("name") && n.values["name"].is_string()
                                     ? n.values["name"].get<std::string>()
                                     : std::string();
        s.subtitle = name.empty() ? path : name;
    }
    execOut("then");
    dataOut("subscription", pinLabel("pin:subscription", "Subscription"), subscriptionTypeOf(c, handler));
    for (const TypeParam& param : handler->params) {
        if (c.api != nullptr && isFunctionType(*c.api, param.type)) {
            continue;
        }
        if (param.name == "options") {
            continue;
        }
        PinSpec made = dataPin(param.name, paramLabel(handler->label, param.name),
                               pinTypeOf(a, c, param.type, param.name, nullptr), param.optional, a, c);
        declaredRange(made, *handler);
        applyValue(made);
        in(std::move(made));
    }
    payload(*handler);
}

void Maker::customEvent()
{
    s.event = true;
    s.tone = Tone::Event;
    s.icon = "puzzle";
    s.title = say("node:customEvent", "On Custom Event");
    s.subtitle = dataText(n, "name");
    if (dataBool(n, "public", false)) {
        s.badge = say("badge:global", "Global");
    }
    execOut("then");
    PinSpec delegate = dataPin("delegate", pinLabel("pin:delegate", "Delegate"), "object:Delegate", false, a, c);
    delegate.editor.clear();
    out(std::move(delegate));
    for (const Param& param : paramsOf(n.data)) {
        out(paramPin(a, c, param, false));
    }
}

void Maker::overrideEvent()
{
    s.event = true;
    s.tone = Tone::Event;
    s.icon = "pointer";
    const std::string event = dataText(n, "event");
    const auto nameOf = [this](const std::string& name) {
        if (const CodeMethod* method = findCodeMethod(c, name); method != nullptr) {
            return method->name;
        }
        if (c.api != nullptr) {
            std::string base = a.component.base;
            constexpr std::string_view kBuiltin = "builtin:";
            constexpr std::string_view kComponent = "component:";
            if (base.starts_with(kBuiltin)) {
                base = base.substr(kBuiltin.size());
            } else if (base.starts_with(kComponent) || base.empty()) {
                base = baseShapeOf(c);
            }
            if (const ApiMember* handler = base.empty() ? nullptr : c.api->member(base, name); handler != nullptr) {
                return memberTitle(*handler);
            }
            if (const ApiMember* handler = c.api->member("Component", name); handler != nullptr) {
                return memberTitle(*handler);
            }
        }
        return name;
    };
    s.title = event.empty() ? say("node:override", "Override")
                            : fill(say("node:overrideNamed", "Override · %1"), nameOf(event));
    s.subtitle = event;
    execOut("then");
    if (a.kind != AssetKind::Component) {
        s.problem = say("reason:overrideKind", "Only a component blueprint based on a code component can override "
                                                "its methods");
    }
    if (const CodeMethod* method = findCodeMethod(c, event); method != nullptr) {
        if (!method->returnType.empty()) {
            s.problem = fill(say("reason:overridePage", "“%1” returns a value: override it as a function page"), event);
        }
        for (const Param& param : method->params) {
            out(paramPin(a, c, param, false));
        }
        return;
    }
    if (c.api == nullptr) {
        return;
    }
    std::string base = a.component.base;
    constexpr std::string_view kBuiltin = "builtin:";
    constexpr std::string_view kComponent = "component:";
    if (base.starts_with(kBuiltin)) {
        base = base.substr(kBuiltin.size());
    } else if (base.starts_with(kComponent) || base.empty()) {
        base = baseShapeOf(c);
    }
    const ApiMember* handler = base.empty() ? nullptr : c.api->member(base, event);
    if (handler == nullptr) {
        handler = c.api->member("Component", event);
    }
    if (handler == nullptr) {
        s.problem = unknownTarget(event);
        return;
    }
    s.apiMember = handler->label;
    payload(*handler);
}

void Maker::callSuper()
{
    s.tone = Tone::Action;
    s.icon = "undo-2";
    execIn();
    std::string name = dataText(n, "method");
    if (name.empty()) {
        name = overrideNameOf(g);
    }
    s.title = name.empty() ? say("node:superName", "Call Parent") : fill(say("node:super", "Call Parent · %1"), name);
    s.subtitle = name;
    if (a.kind != AssetKind::Component) {
        s.problem = say("reason:overrideKind", "Only a component blueprint based on a code component can override "
                                                "its methods");
    }
    const CodeMethod* method = findCodeMethod(c, name);
    if (method == nullptr) {
        s.problem = name.empty() ? say("reason:noChoice", "Choose the method to call on the parent") : unknownTarget(name);
        execOut("then");
        return;
    }
    if (!method->hasDefault) {
        s.problem = fill(say("reason:noDefault", "“%1” has no default implementation to call"), name);
    }
    for (const Param& param : method->params) {
        PinSpec pin = paramPin(a, c, param, true);
        applyValue(pin);
        in(std::move(pin));
    }
    if (!method->returnType.empty()) {
        dataOut("result", pinLabel("pin:result", "Result"), method->returnType);
    }
    execOut("then");
}

bool Maker::events()
{
    if (n.type == "event.load") {
        s.event = true;
        s.tone = Tone::Event;
        s.icon = "play";
        s.title = say("node:load", "On Logic Loaded");
        execOut("then");
        return true;
    }
    if (n.type == "event.task") {
        s.event = true;
        s.tone = Tone::Event;
        s.icon = "play";
        s.title = say("node:run", "On Task Started");
        execOut("then");
        return true;
    }
    if (n.type == "event.ready") {
        s.event = true;
        s.tone = Tone::Event;
        s.icon = "play";
        s.title = say("node:setup", "On Component Ready");
        execOut("then");
        return true;
    }
    if (n.type == "event.key") {
        keyEvent();
        return true;
    }
    if (n.type == "event.control") {
        controlEvent();
        return true;
    }
    if (n.type == "event.api") {
        apiEvent();
        return true;
    }
    if (n.type == "event.custom") {
        customEvent();
        return true;
    }
    if (n.type == "event.override") {
        overrideEvent();
        return true;
    }
    return false;
}

bool Maker::functions()
{
    if (n.type == "function.entry") {
        s.tone = Tone::Function;
        s.icon = "play";
        s.title = say("node:entry", "Function Entry");
        s.subtitle = g.name;
        s.fixed = true;
        s.removable = false;
        if (!g.pure) {
            execOut("then");
        }
        for (const Param& param : g.inputs) {
            out(paramPin(a, c, param, false));
        }
        return true;
    }
    if (n.type == "function.return") {
        s.tone = Tone::Flow;
        s.icon = "arrow-left";
        s.title = say("node:return", "Return");
        if (!g.pure) {
            execIn();
        }
        for (const Param& param : g.outputs) {
            in(paramPin(a, c, param, false));
        }
        return true;
    }
    return false;
}

bool Maker::machines()
{
    if (n.type == "machine.state") {
        s.tone = Tone::Flow;
        s.icon = "square";
        const std::string id = dataText(n, "state");
        const Graph* target = findGraph(a, id);
        s.title = target != nullptr && !target->name.empty() ? target->name : say("node:state", "State");
        if (dataBool(n, "start", false)) {
            s.badge = say("badge:start", "Start");
        }
        in(execPin("in", pinLabel("pin:in", "In")));
        out(execPin("out", pinLabel("pin:out", "Out")));
        if (target == nullptr && !id.empty()) {
            s.problem = unknownTarget(id);
        }
        return true;
    }
    if (n.type == "state.entry") {
        s.tone = Tone::Flow;
        s.icon = "play";
        s.title = say("node:stateEntry", "State Entry");
        s.fixed = true;
        s.removable = false;
        execOut("then");
        return true;
    }
    if (n.type == "state.goto") {
        s.tone = Tone::Flow;
        s.icon = "chevron-right";
        const std::string id = dataText(n, "state");
        const Graph* target = findGraph(a, id);
        const std::string name = target != nullptr && !target->name.empty() ? target->name : id;
        s.title = fill(say("node:goto", "Go to State %1"), name);
        execIn();
        dataIn("reason", pinLabel("pin:reason", "Reason"), "text", true);
        if (target == nullptr && !id.empty()) {
            s.problem = unknownTarget(id);
        }
        return true;
    }
    if (n.type == "state.finish") {
        s.tone = Tone::Flow;
        s.icon = "square";
        s.title = say("node:finish", "Exit State Machine");
        execIn();
        return true;
    }
    return false;
}

bool Maker::nested()
{
    const auto execPinOf = [this](const Param& param) {
        return execPin(param.id.empty() ? param.name : param.id, param.name);
    };
    if (n.type == "macro.entry" || n.type == "tunnel.entry") {
        s.tone = Tone::Function;
        s.icon = "play";
        s.title = n.type == "macro.entry" ? say("node:macroEntry", "Macro Entry")
                                          : say("node:tunnelEntry", "Tunnel Entry");
        s.subtitle = g.name;
        s.fixed = true;
        s.removable = false;
        for (const Param& param : g.inputs) {
            if (detail::execType(param.type)) {
                out(execPinOf(param));
            } else {
                out(paramPin(a, c, param, false));
            }
        }
        return true;
    }
    if (n.type == "macro.exit" || n.type == "tunnel.exit") {
        s.tone = Tone::Flow;
        s.icon = "arrow-left";
        s.title = n.type == "macro.exit" ? say("node:macroExit", "Macro Exit") : say("node:tunnelExit", "Tunnel Exit");
        s.subtitle = g.name;
        s.fixed = true;
        s.removable = false;
        for (const Param& param : g.outputs) {
            if (detail::execType(param.type)) {
                in(execPinOf(param));
            } else {
                in(paramPin(a, c, param, false));
            }
        }
        return true;
    }
    return false;
}

bool Maker::collapsed()
{
    const std::string id = dataText(n, "graph");
    const Graph* target = findGraph(a, id);
    s.tone = Tone::Function;
    s.icon = "shade-tiles";
    s.subtitle = say("node:collapsed", "Collapsed Graph");
    if (target == nullptr || target->kind != GraphKind::Collapsed) {
        s.title = id.empty() ? say("node:collapsed", "Collapsed Graph") : id;
        s.problem = id.empty() ? say("reason:noChoice", "Choose a value") : unknownTarget(id);
        execIn();
        execOut("then");
        return true;
    }
    s.title = target->name.empty() ? say("node:collapsed", "Collapsed Graph") : target->name;
    s.latent = latentGraph(a, *target, c, d + 1);
    for (const Param& param : target->inputs) {
        if (detail::execType(param.type)) {
            in(execPin(param.id.empty() ? param.name : param.id, param.name));
        } else {
            in(paramPin(a, c, param, !param.defaultValue.is_null()));
        }
    }
    for (const Param& param : target->outputs) {
        if (detail::execType(param.type)) {
            out(execPin(param.id.empty() ? param.name : param.id, param.name));
        } else {
            out(paramPin(a, c, param, false));
        }
    }
    return true;
}

}
namespace {

bool Maker::taskBlocks()
{
    if (n.type == "task.progress") {
        s.tone = Tone::Action;
        s.icon = "gauge";
        s.title = say("node:taskProgress", "Set Task Progress");
        if (a.kind != AssetKind::Task) {
            s.problem = say("reason:taskOnly", "This block only works in a task");
        }
        execIn();
        dataIn("text", pinLabel("pin:progressText", "Progress"), "text", false);
        execOut("then");
        return true;
    }
    return false;
}

}
namespace {

bool Maker::flow()
{
    const std::string& type = n.type;
    if (type == "flow.branch") {
        s.tone = Tone::Flow;
        s.icon = "workflow";
        s.title = say("node:if", "Branch");
        execIn();
        dataIn("condition", pinLabel("pin:condition", "Condition"), "bool", false);
        execOut("true", pinLabel("pin:true", "Yes"));
        execOut("false", pinLabel("pin:false", "No"));
        return true;
    }
    if (type == "flow.sequence") {
        s.tone = Tone::Flow;
        s.icon = "layers";
        s.title = say("node:sequence", "Sequence");
        execIn();
        const int count = dataCount(n, 2);
        for (int index = 0; index < count; ++index) {
            execOut("o" + std::to_string(index), std::to_string(index));
        }
        return true;
    }
    if (type == "flow.forEach") {
        s.tone = Tone::Flow;
        s.icon = "refresh-cw";
        s.title = say("node:forOf", "For Each Loop");
        execIn();
        dataIn("list", pinLabel("pin:list", "List"), "list<any>", false);
        execOut("body", pinLabel("pin:body", "Body"));
        dataOut("item", pinLabel("pin:item", "Item"), "any");
        dataOut("index", pinLabel("pin:index", "Index"), "int");
        execOut("done", pinLabel("pin:done", "Done"));
        s.latent = bodyLatent(a, g, n.id, c, d + 1);
        return true;
    }
    if (type == "flow.forLoop") {
        s.tone = Tone::Flow;
        s.icon = "refresh-cw";
        s.title = say("node:forRange", "For Loop");
        execIn();
        dataIn("first", pinLabel("pin:first", "First"), "int", false);
        dataIn("last", pinLabel("pin:last", "Last"), "int", false);
        execOut("body", pinLabel("pin:body", "Body"));
        dataOut("index", pinLabel("pin:index", "Index"), "int");
        execOut("done", pinLabel("pin:done", "Done"));
        s.latent = bodyLatent(a, g, n.id, c, d + 1);
        return true;
    }
    if (type == "flow.while") {
        s.tone = Tone::Flow;
        s.icon = "rotate-cw";
        s.title = say("node:while", "While Loop");
        execIn();
        dataIn("condition", pinLabel("pin:condition", "Condition"), "bool", false);
        execOut("body", pinLabel("pin:body", "Body"));
        execOut("done", pinLabel("pin:done", "Done"));
        s.latent = bodyLatent(a, g, n.id, c, d + 1);
        return true;
    }
    if (type == "flow.break") {
        s.tone = Tone::Flow;
        s.icon = "x";
        s.title = say("node:break", "Break");
        execIn();
        return true;
    }
    if (type == "flow.stop") {
        s.tone = Tone::Flow;
        s.icon = "square";
        s.title = say("node:stop", "Stop");
        execIn();
        return true;
    }
    if (type == "flow.doOnce") {
        s.tone = Tone::Flow;
        s.icon = "circle-check";
        s.title = say("doOnce", "Do Once");
        execIn();
        in(execPin("reset", pinLabel("pin:reset", "Reset")));
        execOut("then");
        return true;
    }
    if (type == "flow.doN") {
        s.tone = Tone::Flow;
        s.icon = "circle-check";
        s.title = say("doN", "Do N");
        execIn();
        dataIn("n", pinLabel("pin:times", "Times"), "int", false);
        in(execPin("reset", pinLabel("pin:reset", "Reset")));
        execOut("then");
        dataOut("counter", pinLabel("pin:counter", "Counter"), "int");
        return true;
    }
    if (type == "flow.flipFlop") {
        s.tone = Tone::Flow;
        s.icon = "workflow";
        s.title = say("flipFlop", "Flip Flop");
        execIn();
        execOut("a", "A");
        execOut("b", "B");
        dataOut("isA", pinLabel("pin:isA", "Is A"), "bool");
        return true;
    }
    if (type == "flow.gate") {
        s.tone = Tone::Flow;
        s.icon = "dial-cells";
        s.title = say("gate", "Gate");
        in(execPin("enter", pinLabel("pin:enter", "Enter")));
        in(execPin("open", pinLabel("pin:open", "Open")));
        in(execPin("close", pinLabel("pin:close", "Close")));
        in(execPin("toggle", pinLabel("pin:toggle", "Toggle")));
        out(execPin("exit", pinLabel("pin:exit", "Exit")));
        return true;
    }
    if (type == "flow.multiGate") {
        s.tone = Tone::Flow;
        s.icon = "dial-cells";
        s.title = say("node:multiGate", "MultiGate");
        execIn();
        in(execPin("reset", pinLabel("pin:reset", "Reset")));
        const int count = dataCount(n, 2);
        for (int index = 0; index < count; ++index) {
            execOut("o" + std::to_string(index), std::to_string(index));
        }
        return true;
    }
    if (type == "flow.switch") {
        const std::string on = dataText(n, "on", "int");
        s.tone = Tone::Flow;
        s.icon = "workflow";
        s.title = say("node:switch", "Switch on Value");
        execIn();
        dataIn("value", pinLabel("pin:value", "Value"), on, false);
        if (on.starts_with("enum:")) {
            const EnumDef* choices = findEnum(c, a, on.substr(5));
            if (choices != nullptr) {
                for (std::size_t index = 0; index < choices->options.size(); ++index) {
                    execOut("c" + std::to_string(index), choices->options[index]);
                }
            } else {
                s.problem = unknownTarget(on.substr(5));
            }
        } else {
            if (n.data.is_object()) {
                const auto cases = n.data.find("cases");
                if (cases != n.data.end() && cases->is_array()) {
                    for (std::size_t index = 0; index < cases->size(); ++index) {
                        const nlohmann::json& item = (*cases)[index];
                        const std::string label = item.is_string() ? item.get<std::string>()
                                                : item.is_number() ? numberText(item.get<double>())
                                                                   : std::string();
                        execOut("c" + std::to_string(index), label);
                    }
                }
            }
        }
        execOut("default", pinLabel("pin:default", "Default"));
        return true;
    }
    if (type == "flow.delay" || type == "flow.retriggerableDelay") {
        s.tone = Tone::Wait;
        s.icon = "timer";
        s.latent = true;
        s.title = type == "flow.delay" ? say("node:wait", "Wait")
                                       : say("node:retriggerableDelay", "Retriggerable Wait");
        execIn();
        dataIn("duration", pinLabel("param:durationMs", "Duration"), "duration", false);
        execOut("then");
        return true;
    }
    if (type == "flow.machine") {
        s.tone = Tone::Flow;
        s.icon = "workflow";
        s.latent = true;
        const std::string id = dataText(n, "machine");
        const Graph* target = findGraph(a, id);
        s.title = say("node:machine", "State Machine");
        s.subtitle = target != nullptr ? target->name : id;
        execIn();
        execOut("then");
        if (target == nullptr && !id.empty()) {
            s.problem = unknownTarget(id);
        }
        return true;
    }
    if (type == "flow.timeline") {
        s.tone = Tone::Flow;
        s.icon = "activity";
        s.title = say("node:timeline", "Timeline");
        const TimelineSpec timeline = detail::timelineOf(n.data);
        s.subtitle = timeline.name;
        detail::timelinePins(a, c, n, s.inputs, s.outputs);
        if (const std::optional<TimelineIssue> problem = detail::timelineIssue(n.data)) {
            s.problem = detail::timelineIssueText(c.labels, *problem);
        } else if (!detail::timelineGraphAllowed(g.kind)) {
            s.problem = ruleText(c.labels, "bp.timelineHere", {});
        }
        return true;
    }
    return false;
}

bool Maker::variables()
{
    const bool setting = n.type == "var.set";
    if (!setting && n.type != "var.get") {
        return false;
    }
    std::string type = "any";
    std::string name;
    bool found = false;
    const std::string variable = dataText(n, "variable");
    const std::string shared = dataText(n, "blueprintVar");
    const std::string profile = dataText(n, "profileVar");
    const std::string global = dataText(n, "globalVar");
    if (!variable.empty()) {
        const Graph* owner = nullptr;
        const Variable* declared = findVariable(a, variable, &owner);
        if (declared != nullptr) {
            type = declared->type.empty() ? "any" : declared->type;
            name = declared->name.empty() ? declared->id : declared->name;
            found = true;
        } else {
            name = variable;
        }
    } else if (!shared.empty()) {
        const std::optional<std::pair<std::string, std::string>> ref = blueprintVariableOf(shared);
        const auto entry = ref ? std::find_if(c.blueprintVars.begin(), c.blueprintVars.end(),
                                              [&ref](const BlueprintVariable& item) {
                                                  return item.file == ref->first && item.id == ref->second;
                                              })
                               : c.blueprintVars.end();
        if (entry != c.blueprintVars.end()) {
            name = entry->name;
            type = entry->type.empty() ? "any" : entry->type;
            found = true;
        } else {
            name = shared;
        }
    } else if (!profile.empty()) {
        const auto entry = std::find_if(c.vars.begin(), c.vars.end(),
                                        [&profile](const ProfileVariable& item) { return item.id == profile; });
        if (entry != c.vars.end()) {
            name = entry->name.empty() ? entry->id : entry->name;
            type = entry->kind == "toggle" ? "bool" : entry->kind == "number" ? "float" : "text";
            found = true;
        } else {
            name = profile;
        }
    } else if (!global.empty()) {
        name = global;
        found = true;
    } else {
        return false;
    }
    s.tone = setting ? Tone::Action : Tone::Pure;
    s.icon = "sliders-horizontal";
    s.pure = !setting;
    s.title = setting ? fill(say("node:setVar", "Set Variable %1"), name)
                      : fill(say("node:varGet", "Get Variable %1"), name);
    if (setting) {
        execIn();
        dataIn("value", pinLabel("pin:value", "Value"), type, false);
        execOut("then");
        dataOut("result", pinLabel("pin:result", "Result"), type);
    } else {
        dataOut("value", "", type);
    }
    if (!found) {
        s.problem = unknownTarget(name);
    }
    return true;
}

bool Maker::data()
{
    const std::string& type = n.type;
    if (type == "interface.implements") {
        const std::string iface = dataText(n, "interface");
        s.tone = Tone::Pure;
        s.icon = "plug";
        s.pure = true;
        s.title = fill(say("node:implements", "Implements %1"), iface);
        s.subtitle = iface;
        if (findInterface(c, iface) == nullptr) {
            s.problem = fill(say("reason:missingInterface", "Cannot find the blueprint interface “%1”"), iface);
        }
        dataIn("target", pinLabel("pin:target", "Target"), "component", false);
        dataOut("result", pinLabel("pin:result", "Result"), "bool");
        return true;
    }
    if (type == "convert") {
        const std::string from = dataText(n, "from", "any");
        const std::string to = dataText(n, "to", "any");
        s.tone = Tone::Pure;
        s.icon = "workflow";
        s.pure = true;
        s.title = say("node:convert", "Convert");
        s.subtitle = from + " → " + to;
        dataIn("value", pinLabel("pin:value", "Value"), from, false);
        dataOut("result", pinLabel("pin:result", "Result"), to);
        return true;
    }
    if (type == "select") {
        s.tone = Tone::Pure;
        s.icon = "workflow";
        s.pure = true;
        s.title = say("node:select", "Select");
        dataIn("condition", pinLabel("pin:condition", "Condition"), "bool", false);
        PinSpec whenTrue = dataPin("whenTrue", pinLabel("pin:ifTrue", "If true"), "any", false, a, c);
        whenTrue.group = "value";
        in(std::move(whenTrue));
        PinSpec whenFalse = dataPin("whenFalse", pinLabel("pin:ifFalse", "If false"), "any", false, a, c);
        whenFalse.group = "value";
        in(std::move(whenFalse));
        PinSpec result = dataPin("result", pinLabel("pin:result", "Result"), "any", false, a, c);
        result.group = "value";
        out(std::move(result));
        return true;
    }
    if (type == "math.expression") {
        const std::string expression = dataText(n, "expression");
        s.tone = Tone::Pure;
        s.icon = "sliders-horizontal";
        s.pure = true;
        s.title = say("node:expression", "Expression");
        s.subtitle = expression;
        for (const std::string& name : expressionNames(expression)) {
            dataIn(name, name, "float", true);
        }
        dataOut("result", pinLabel("pin:result", "Result"), expressionCompares(expression) ? "bool" : "float");
        return true;
    }
    if (type == "struct.make" || type == "struct.break") {
        const std::string id = dataText(n, "struct");
        const StructDef* shape = findStruct(c, a, id);
        s.tone = Tone::Pure;
        s.icon = "square";
        s.pure = true;
        const std::string name = shape != nullptr ? shape->name : id;
        if (type == "struct.make") {
            s.title = detail::joinName(say("node:make", "Make %1"), name);
            if (shape != nullptr) {
                for (const Param& field : shape->fields) {
                    in(paramPin(a, c, field, false));
                }
            }
            dataOut("value", "", shape != nullptr ? "struct:" + shape->id : "any");
        } else {
            s.title = detail::joinName(say("node:breakStruct", "Break %1"), name);
            dataIn("value", name, shape != nullptr ? "struct:" + shape->id : "any", false);
            if (shape != nullptr) {
                for (const Param& field : shape->fields) {
                    dataOut(field.id, field.name, field.type);
                }
            }
        }
        if (shape == nullptr) {
            s.problem = unknownTarget(id);
        }
        return true;
    }
    if (type == "enum.value") {
        const std::string id = dataText(n, "enum");
        const EnumDef* choices = findEnum(c, a, id);
        const std::string option = dataText(n, "option");
        s.tone = Tone::Pure;
        s.icon = "layers";
        s.pure = true;
        s.title = choices != nullptr ? choices->name : id;
        s.subtitle = option;
        dataOut("value", "", choices != nullptr ? "enum:" + choices->id : "any");
        if (choices == nullptr) {
            s.problem = unknownTarget(id);
        } else if (std::find(choices->options.begin(), choices->options.end(), option) == choices->options.end()) {
            s.problem = fill(say("reason:noOption", "Pick an option of “%1”"), choices->name);
        }
        return true;
    }
    if (type == "reroute") {
        const bool exec = rerouteExec();
        s.tone = exec ? Tone::Flow : Tone::Pure;
        s.icon = "workflow";
        s.pure = !exec;
        s.title = say("node:reroute", "Reroute");
        if (exec) {
            in(execPin("in", ""));
            out(execPin("out", ""));
        } else {
            dataIn("in", "", "any", false);
            dataOut("out", "", "any");
        }
        return true;
    }
    return false;
}

}
namespace {

std::string pinTypeOf(const Asset& asset, const Context& context, const TypeRef& type, const std::string& name,
                      std::vector<Choice>* choices)
{
    if (type == nullptr || context.api == nullptr) {
        return "any";
    }
    const TypeRef current = withoutEmpty(type);
    if (current == nullptr) {
        return "any";
    }
    switch (current->kind) {
    case TypeNode::Kind::Name: {
        const std::string& label = current->name;
        if (label == "number") {
            return name.ends_with("Ms") || name == "ms" ? "duration" : "float";
        }
        if (label == "boolean") {
            return "bool";
        }
        if (label == "string") {
            return "text";
        }
        if (label == "InputName") {
            return "key";
        }
        if (label == "PointName") {
            if (choices != nullptr) {
                for (const std::string& point : context.points) {
                    choices->push_back({point, point});
                }
            }
            return "text";
        }
        if (label == "PathName") {
            return "text";
        }
        if (label == "PicturePoint" || label == "Found" || label == "Point") {
            return "point";
        }
        if (label == "Region" || label == "RegionName") {
            return "region";
        }
        if (label == "TemplateName" || label == "ImagePath") {
            return "image";
        }
        if (label == "ColorName" || label == "HexColor" || label == "Rgb") {
            return "color";
        }
        if (label == "Array" || label == "ReadonlyArray") {
            if (!current->items.empty()) {
                const std::string element = pinTypeOf(asset, context, current->items.front(), name, nullptr);
                if (element != "any") {
                    return "list<" + element + ">";
                }
            }
            return "list<any>";
        }
        if (context.api->interfaces.contains(label)) {
            return context.api->derives(label, "Component") ? "component" : "object:" + label;
        }
        if (const StructDef* shape = findStruct(context, asset, label); shape != nullptr) {
            return "struct:" + shape->id;
        }
        if (const EnumDef* declared = findEnum(context, asset, label); declared != nullptr) {
            return "enum:" + declared->id;
        }
        const TypeRef resolved = context.api->resolve(current);
        if (resolved == current) {
            return "any";
        }
        return pinTypeOf(asset, context, resolved, name, choices);
    }
    case TypeNode::Kind::Union: {
        bool literals = true;
        for (const TypeRef& item : current->items) {
            literals = literals && item != nullptr && item->kind == TypeNode::Kind::Literal && item->name.size() >= 2
                    && (item->name.front() == '"' || item->name.front() == '\'');
        }
        if (literals) {
            if (choices != nullptr) {
                for (const TypeRef& item : current->items) {
                    const std::string value = unquote(item->name);
                    choices->push_back({value, text(context, "choice:" + value, value)});
                }
            }
            return "text";
        }
        for (const TypeRef& item : current->items) {
            if (isName(item, "PicturePoint") || isName(item, "Found")) {
                return "point";
            }
            if (isName(item, "TemplateName") || isName(item, "ImagePath")) {
                return "image";
            }
            if (isName(item, "RegionName") || isName(item, "Region")) {
                return "region";
            }
            if (isName(item, "ColorName") || isName(item, "HexColor")) {
                return "color";
            }
        }
        std::string common = "any";
        bool first = true;
        for (const TypeRef& item : current->items) {
            const std::string one = pinTypeOf(asset, context, item, name, nullptr);
            if (one == "any") {
                return "any";
            }
            if (first) {
                common = one;
                first = false;
            } else if (common != one) {
                return "any";
            }
        }
        return common;
    }
    case TypeNode::Kind::Array:
    case TypeNode::Kind::Tuple: {
        if (!current->items.empty()) {
            const std::string element = pinTypeOf(asset, context, current->items.front(), name, nullptr);
            if (element != "any") {
                return "list<" + element + ">";
            }
        }
        return "list<any>";
    }
    case TypeNode::Kind::Literal:
        return current->name.size() >= 2 && (current->name.front() == '"' || current->name.front() == '\'') ? "text"
                                                                                                          : "float";
    case TypeNode::Kind::Object: {
        const auto has = [&current](std::string_view field) {
            return std::any_of(current->props.begin(), current->props.end(),
                               [field](const TypeProp& prop) { return prop.name == field; });
        };
        if (has("x") && has("y")) {
            return has("width") ? "region" : "point";
        }
        return "any";
    }
    case TypeNode::Kind::Intersection:
    case TypeNode::Kind::Template:
    case TypeNode::Kind::Keyof:
    case TypeNode::Kind::Function:
    case TypeNode::Kind::Unknown:
        return "any";
    }
    return "any";
}

std::string subscriptionTypeOf(const Context& context, const ApiMember* member)
{
    if (member == nullptr || context.api == nullptr) {
        return "object:Subscription";
    }
    const TypeRef handle = awaited(member->returns);
    if (handle == nullptr || handle->kind != TypeNode::Kind::Name || !context.api->interfaces.contains(handle->name)
        || context.api->derives(handle->name, "Component")) {
        return "object:Subscription";
    }
    return "object:" + handle->name;
}

bool Maker::rerouteExec() const
{
    if (d > 8) {
        return false;
    }
    for (const Wire& wire : g.wires) {
        PinRef other;
        bool linked = false;
        if (wire.from.node == n.id) {
            other = wire.to;
            linked = true;
        } else if (wire.to.node == n.id) {
            other = wire.from;
            linked = true;
        }
        if (!linked) {
            continue;
        }
        const Node* peer = findNode(g, other.node);
        if (peer == nullptr) {
            continue;
        }
        const NodeSpec spec = specAt(a, g, *peer, c, d + 1);
        for (const PinSpec& pin : spec.inputs) {
            if (pin.id == other.pin) {
                return pin.exec;
            }
        }
        for (const PinSpec& pin : spec.outputs) {
            if (pin.id == other.pin) {
                return pin.exec;
            }
        }
    }
    return false;
}

bool Maker::apiCall(const ApiMember& member, std::string_view path, Tone tone)
{
    if (c.api == nullptr) {
        return false;
    }
    const bool removing = member.label == "list.remove" || member.label == "dict.remove"
                       || member.label == "set.remove";
    const bool pure = !removing
                   && (member.property
                       || (!awaitable(member.returns) && !isName(member.returns, "void")
                           && (!isName(member.returns, "boolean") || member.owner == "list" || member.owner == "dict"
                               || member.owner == "set" || member.owner == "text" || member.label == "doN")));
    if (member.property) {
        s.tone = Tone::Pure;
        s.icon = groupIcon(member.owner);
        s.pure = true;
        s.title = memberTitle(member);
        s.subtitle = member.label;
        dataOut("result", pinLabel("pin:value", "Value"), pinTypeOf(a, c, member.type, member.name, nullptr));
        return true;
    }
    const std::vector<TypeParam>* chosen = &member.params;
    if (n.data.is_object()) {
        const auto overload = n.data.find("overload");
        if (overload != n.data.end() && overload->is_number_integer()) {
            const auto index = overload->get<long long>();
            if (index >= 0 && static_cast<std::size_t>(index) < member.overloads.size()) {
                chosen = &member.overloads[static_cast<std::size_t>(index)];
            }
        }
    }
    const std::vector<TypeParam>& params = *chosen;
    s.tone = pure ? Tone::Pure : tone;
    s.icon = groupIcon(member.owner);
    s.pure = pure;
    s.latent = awaitable(member.returns);
    s.title = memberTitle(member);
    if (path == "sleep") {
        s.title = say("node:wait", "Wait");
        s.icon = "timer";
    } else if (path == "vision.find" || path == "vision.waitFor") {
        s.title = say(path == "vision.find" ? "node:find" : "node:waitFor",
                      path == "vision.find" ? "Find Image" : "Wait for Image");
        s.icon = "search";
    } else if (path == "vision.recognize" || path == "vision.engines" || path == "vision.engine") {
        s.icon = "eye";
    }
    s.subtitle = member.label;
    s.apiMember = member.label;
    if (!pure) {
        execIn();
    }
    for (const TypeParam& param : params) {
        if (param.name == "options") {
            PinSpec made = dataPin(param.name, paramLabel(member.label, param.name), optionTypeOf(param.type), true, a,
                                   c);
            made.editor = "json";
            applyValue(made);
            in(std::move(made));
            continue;
        }
        if (isFunctionType(*c.api, param.type)) {
            PinSpec made =
                dataPin(param.name, paramLabel(member.label, param.name), "object:Delegate", param.optional, a, c);
            made.editor.clear();
            applyValue(made);
            in(std::move(made));
            continue;
        }
        if (param.rest) {
            PinSpec made = dataPin(param.name, paramLabel(member.label, param.name), "list<any>", true, a, c);
            made.editor = "json";
            applyValue(made);
            in(std::move(made));
            continue;
        }
        std::vector<Choice> choices;
        const std::string pinType = pinTypeOf(a, c, param.type, param.name, &choices);
        PinSpec made = dataPin(param.name, paramLabel(member.label, param.name), pinType, param.optional, a, c);
        declaredRange(made, member);
        if (!choices.empty()) {
            made.choices = std::move(choices);
            made.editor = "choice";
        }
        applyValue(made);
        in(std::move(made));
    }
    if (!pure) {
        execOut("then");
    }
    const TypeRef returned = withoutEmpty(awaited(member.returns));
    if (returned != nullptr && !isName(returned, "void")) {
        const std::string resultType = isEventMember(*c.api, member)
                                           ? subscriptionTypeOf(c, &member)
                                           : pinTypeOf(a, c, returned, "", nullptr);
        dataOut("result", pinLabel("pin:result", "Result"), resultType);
        resultProperties(member, returned);
    }
    return true;
}

bool Maker::calls()
{
    const std::string& type = n.type;
    if (type == "call.super") {
        callSuper();
        return true;
    }
    if (type == "call.api") {
        const std::string path = dataText(n, "member");
        const ApiMember* member = c.api != nullptr ? c.api->find(path) : nullptr;
        s.subtitle = path;
        s.apiMember = path;
        if (member == nullptr) {
            s.tone = Tone::Action;
            s.title = path;
            s.problem = unknownTarget(path);
            execIn();
            execOut("then");
            dataOut("result", pinLabel("pin:result", "Result"), "any");
            return true;
        }
        Tone tone = member->owner == "vision" ? Tone::Vision : Tone::Action;
        if (path == "sleep" || path == "nextFrame" || path == "waitUntil" || path == "withTimeout" || path == "retry") {
            tone = Tone::Wait;
        }
        return apiCall(*member, path, tone);
    }
    if (type == "call.interface") {
        const std::string iface = dataText(n, "interface");
        const std::string function = dataText(n, "function");
        const InterfaceInfo* info = findInterface(c, iface);
        s.tone = Tone::Function;
        s.icon = "plug";
        s.latent = true;
        s.subtitle = iface;
        const InterfaceFunction* target = info != nullptr ? findInterfaceFunction(*info, function) : nullptr;
        if (info == nullptr) {
            s.title = function.empty() ? iface : function;
            s.problem = fill(say("reason:missingInterface", "Cannot find the blueprint interface “%1”"), iface);
            execIn();
            dataIn("target", pinLabel("pin:target", "Target"), "component", true);
            execOut("then");
            return true;
        }
        if (target == nullptr) {
            s.title = function.empty() ? info->name : function;
            s.problem = unknownTarget(function);
            execIn();
            dataIn("target", pinLabel("pin:target", "Target"), "component", true);
            execOut("then");
            return true;
        }
        s.title = target->name;
        execIn();
        const InterfaceTargets willing = interfaceTargetsOf(a, c, iface);
        PinSpec pin = dataPin("target", pinLabel("pin:target", "Target"), "component", !c.ownControl.empty(), a, c);
        if (!c.ownControl.empty()) {
            pin.defaultValue = c.ownControl;
        } else if (!willing.implementers.empty()) {
            std::erase_if(pin.choices, [&willing](const Choice& choice) {
                return std::ranges::find(willing.implementers, choice.value) == willing.implementers.end();
            });
        }
        in(std::move(pin));
        for (const Param& param : target->inputs) {
            in(paramPin(a, c, param, !param.defaultValue.is_null()));
        }
        execOut("then");
        for (const Param& param : target->outputs) {
            out(paramPin(a, c, param, false));
        }
        return true;
    }
    if (type == "call.control") {
        const std::string id = dataText(n, "control", c.ownControl);
        const std::string memberName = dataText(n, "member");
        const ControlInfo* control = controlOf(id);
        const bool own = control == nullptr && id == c.ownControl && a.kind == AssetKind::Component;
        const std::string shape = control != nullptr ? control->type : (own ? baseShapeOf(c) : std::string("Component"));
        const ApiMember* member = c.api != nullptr ? c.api->member(shape, memberName) : nullptr;
        const std::string name =
            control != nullptr ? (control->name.empty() ? control->id : control->name) : (own ? a.component.name : id);
        s.tone = Tone::Action;
        s.icon = "pointer";
        s.subtitle = own ? "this." + memberName : "controls." + id + "." + memberName;
        if (member == nullptr) {
            s.title = name;
            s.problem = control == nullptr && !own ? missingControl(id) : unknownTarget(memberName);
            execIn();
            execOut("then");
            dataOut("result", pinLabel("pin:result", "Result"), "any");
            return true;
        }
        s.title = name + " · " + memberTitle(*member);
        return apiCall(*member, s.subtitle, Tone::Action);
    }
    if (type == "call.function") {
        const std::string id = dataText(n, "function");
        const Graph* target = findGraph(a, id);
        s.tone = Tone::Function;
        s.icon = "puzzle";
        if (target == nullptr || target->kind != GraphKind::Function) {
            s.title = id;
            s.problem = unknownTarget(id);
            execIn();
            execOut("then");
            return true;
        }
        s.title = target->name;
        s.pure = target->pure;
        s.latent = latentGraph(a, *target, c, d + 1);
        if (!target->pure) {
            execIn();
        }
        for (const Param& param : target->inputs) {
            in(paramPin(a, c, param, !param.defaultValue.is_null()));
        }
        if (!target->pure) {
            execOut("then");
        }
        for (const Param& param : target->outputs) {
            out(paramPin(a, c, param, false));
        }
        return true;
    }
    if (type == "call.library" || type == "call.blueprint") {
        const std::string fallback =
            type == "call.library" ? std::string(kCodeLibrary) : std::string(kBlueprintLibrary);
        const std::string file = dataText(n, "file", fallback);
        const std::string name = dataText(n, "name");
        const External* external = externalOf(file, name, ExternalKind::Function);
        ExternalKind used = ExternalKind::Function;
        if (external == nullptr && type == "call.blueprint") {
            external = externalOf(file, name, ExternalKind::Event);
            used = ExternalKind::Event;
        }
        s.tone = Tone::Function;
        s.icon = "puzzle";
        s.subtitle = file + " · " + name;
        if (external == nullptr) {
            s.title = name;
            s.problem = unknownTarget(name);
            execIn();
            execOut("then");
            return true;
        }
        s.title = external->signature.displayName.empty() ? name : external->signature.displayName;
        s.deprecated = external->signature.deprecated;
        s.deprecatedNote = external->signature.deprecatedNote;
        const bool fromCode = file.ends_with(".ts") || file.ends_with(".js");
        s.badge = fromCode ? say("badge:code", "Code") : say("badge:library", "Library");
        s.pure = used == ExternalKind::Function && external->signature.pure;
        s.latent = external->signature.latent;
        if (!s.pure) {
            execIn();
        }
        for (const Param& param : external->signature.inputs) {
            PinSpec made = paramPin(a, c, param, false);
            if (param.extra.is_object()) {
                const auto optional = param.extra.find("optional");
                if (optional != param.extra.end() && optional->is_boolean()) {
                    made.optional = optional->get<bool>();
                }
            }
            in(std::move(made));
        }
        if (!s.pure) {
            execOut("then");
        }
        if (used == ExternalKind::Function) {
            for (const Param& param : external->signature.outputs) {
                out(paramPin(a, c, param, false));
            }
        }
        return true;
    }
    if (type == "call.macro") {
        const std::string file = dataText(n, "file");
        const std::string id = dataText(n, "macro");
        const Graph* target = detail::nestedGraphOf(a, c, n);
        s.tone = Tone::Function;
        s.icon = "layout-grid";
        s.subtitle = file;
        if (target == nullptr || target->kind != GraphKind::Macro) {
            s.title = id.empty() ? say("node:macro", "Macro") : id;
            s.problem = id.empty() ? say("reason:noChoice", "Choose a value") : unknownTarget(id);
            execIn();
            execOut("then");
            return true;
        }
        s.title = target->name.empty() ? say("node:macro", "Macro") : target->name;
        if (!file.empty()) {
            s.badge = say("badge:library", "Library");
        }
        s.latent = latentGraph(a, *target, c, d + 1);
        for (const Param& param : target->inputs) {
            if (detail::execType(param.type)) {
                in(execPin(param.id.empty() ? param.name : param.id, param.name));
            } else {
                in(paramPin(a, c, param, !param.defaultValue.is_null()));
            }
        }
        for (const Param& param : target->outputs) {
            if (detail::execType(param.type)) {
                out(execPin(param.id.empty() ? param.name : param.id, param.name));
            } else {
                out(paramPin(a, c, param, false));
            }
        }
        return true;
    }
    if (type == "call.event") {
        const std::string id = dataText(n, "event");
        const Node* event = findNode(a, id);
        s.tone = Tone::Event;
        s.icon = "zap";
        if (event == nullptr || event->type != "event.custom") {
            s.title = id;
            s.problem = unknownTarget(id);
            execIn();
            execOut("then");
            return true;
        }
        const std::string name = dataText(*event, "name");
        s.title = fill(say("node:callEvent", "Call %1"), name);
        s.subtitle = name;
        execIn();
        for (const Param& param : paramsOf(event->data)) {
            in(paramPin(a, c, param, false));
        }
        execOut("then");
        return true;
    }
    return false;
}

bool Maker::accessors()
{
    const std::string& type = n.type;
    if (type != "get.api" && type != "set.api" && type != "get.control" && type != "set.control") {
        return false;
    }
    const bool setting = type == "set.api" || type == "set.control";
    const std::string path = dataText(n, "member");
    const bool control = type == "get.control" || type == "set.control";
    std::string id = dataText(n, "control", c.ownControl);
    const ControlInfo* owner = control ? controlOf(id) : nullptr;
    if (type == "get.control") {
        const std::string prop = dataText(n, "prop");
        if (!prop.empty()) {
            const bool own = id.empty() && a.kind == AssetKind::Component;
            const Variable* declared = nullptr;
            if (own) {
                for (const Variable& variable : a.variables) {
                    if (variable.editable && variable.name == prop) {
                        declared = &variable;
                    }
                }
            }
            const ControlSetting* found = nullptr;
            if (owner != nullptr && !own) {
                for (const ControlSetting& each : owner->settings) {
                    if (each.name == prop) {
                        found = &each;
                    }
                }
            }
            const std::string kind = declared != nullptr ? detail::settingKindOf(declared->type)
                                   : found != nullptr    ? found->kind
                                                         : std::string();
            std::string label = prop;
            if (declared != nullptr) {
                label = declared->name;
                if (declared->extra.is_object()) {
                    const auto shown = declared->extra.find("label");
                    if (shown != declared->extra.end() && shown->is_string()
                        && !shown->get<std::string>().empty()) {
                        label = shown->get<std::string>();
                    }
                }
            } else if (found != nullptr && !found->label.empty()) {
                label = found->label;
            }
            const std::string name = owner != nullptr ? (owner->name.empty() ? owner->id : owner->name)
                                   : own              ? a.component.name
                                                      : id;
            s.tone = Tone::Pure;
            s.icon = "sliders-horizontal";
            s.pure = true;
            s.title = fill(say("node:get", "Get %1"), name.empty() ? label : name + " · " + label);
            s.subtitle = own ? "this.props." + prop : "controls." + id + ".props." + prop;
            dataOut("value", pinLabel("pin:value", "Value"),
                    detail::readableSetting(kind) ? detail::settingPinType(kind) : std::string("any"));
            if (declared == nullptr && found == nullptr) {
                if (owner == nullptr && !own) {
                    s.problem = missingControl(id);
                } else if (owner != nullptr && !owner->settings.empty()) {
                    s.problem = unknownTarget(prop);
                }
            }
            return true;
        }
    }
    const std::string shape =
        control ? (owner != nullptr ? owner->type
                                    : (id.empty() && a.kind == AssetKind::Component ? baseShapeOf(c)
                                                                                    : std::string("Component")))
                : std::string();
    const ApiMember* member = c.api == nullptr ? nullptr
                             : control ? c.api->member(shape, path)
                                       : c.api->find(path);
    s.subtitle = control ? (id.empty() && a.kind == AssetKind::Component ? "this." + path
                                                                          : "controls." + id + "." + path)
                         : path;
    if (member == nullptr) {
        s.tone = setting ? Tone::Action : Tone::Pure;
        s.title = path;
        s.problem = control && owner == nullptr && id != c.ownControl ? missingControl(id) : unknownTarget(path);
        if (setting) {
            execIn();
            dataIn("value", pinLabel("pin:value", "Value"), "any", false);
            execOut("then");
        } else {
            dataOut("value", pinLabel("pin:value", "Value"), "any");
        }
        return true;
    }
    s.apiMember = member->label;
    bool receiver = false;
    if (control) {
        const std::string name = owner != nullptr ? (owner->name.empty() ? owner->id : owner->name)
                                 : (id.empty() && a.kind == AssetKind::Component ? a.component.name : id);
        const std::string pair = name.empty() ? memberTitle(*member) : name + " · " + memberTitle(*member);
        s.tone = setting ? Tone::Action : Tone::Pure;
        s.title = fill(setting ? say("node:set", "Set %1") : say("node:get", "Get %1"), pair);
        s.icon = "pointer";
    } else {
        s.tone = setting ? Tone::Action : Tone::Pure;
        s.icon = groupIcon(member->owner);
        s.title = setting ? fill(say("node:set", "Set %1"), memberTitle(*member)) : memberTitle(*member);
        receiver = member->property && !member->owner.empty() && c.api != nullptr
                && c.api->space(member->owner) == nullptr;
    }
    s.pure = !setting;
    if (!member->property) {
        s.problem = fill(say("reason:noMember", "“%1” has no such member"), path);
    }
    const std::string memberType = pinTypeOf(a, c, member->type, member->name, nullptr);
    if (setting) {
        execIn();
    }
    if (receiver) {
        dataIn("object", pinLabel("pin:object", "Object"), "object:" + member->owner, false);
    }
    if (setting) {
        dataIn("value", pinLabel("pin:value", "Value"), memberType, false);
        execOut("then");
    } else {
        dataOut("value", pinLabel("pin:value", "Value"), memberType);
    }
    return true;
}

bool Maker::dispatchers()
{
    const std::string& type = n.type;
    if (type != "dispatcher.call" && type != "dispatcher.bind" && type != "dispatcher.unbind"
        && type != "dispatcher.unbindAll") {
        return false;
    }
    const std::string id = dataText(n, "dispatcher");
    const Dispatcher* dispatcher = findDispatcher(a, id);
    const std::string name = dispatcher != nullptr ? dispatcher->name : id;
    s.tone = Tone::Action;
    s.icon = "zap";
    execIn();
    if (type == "dispatcher.call") {
        s.title = fill(say("node:emit", "Call %1"), name);
        if (dispatcher != nullptr) {
            for (const Param& param : dispatcher->params) {
                in(paramPin(a, c, param, false));
            }
        }
    } else if (type == "dispatcher.bind") {
        s.title = fill(say("node:bind", "Bind Event to %1"), name);
        dataIn("event", pinLabel("pin:event", "Event"), "object:Delegate", false);
    } else if (type == "dispatcher.unbind") {
        s.title = fill(say("node:unbind", "Unbind Event from %1"), name);
        dataIn("event", pinLabel("pin:event", "Event"), "object:Delegate", false);
    } else {
        s.title = fill(say("node:unbindAll", "Unbind All Events from %1"), name);
    }
    execOut("then");
    if (dispatcher == nullptr) {
        s.problem = unknownTarget(id);
    }
    return true;
}

void Maker::unknown()
{
    s.known = false;
    s.tone = Tone::Action;
    s.icon = "zap";
    s.title = say("node:unknown", "Unknown Node");
    s.subtitle = n.type;
    s.problem = say("problem:unknown", "This version does not know this node");
    for (const Wire& wire : g.wires) {
        if (wire.from.node == n.id && outputPin(s, wire.from.pin) == nullptr) {
            PinSpec made = dataPin(wire.from.pin, wire.from.pin, "any", false, a, c);
            made.editor.clear();
            out(std::move(made));
        }
        if (wire.to.node == n.id && inputPin(s, wire.to.pin) == nullptr) {
            PinSpec made = dataPin(wire.to.pin, wire.to.pin, "any", false, a, c);
            made.editor.clear();
            in(std::move(made));
        }
    }
}

}
namespace {

std::string resolvedAt(const Asset& asset, const Graph& graph, const Node& node, std::string_view pin,
                       const Context& context, int depth)
{
    if (depth > 8) {
        return "any";
    }
    const NodeSpec spec = specAt(asset, graph, node, context, 0);
    const PinSpec* known = outputPin(spec, pin);
    const bool outgoing = known != nullptr;
    if (known == nullptr) {
        known = inputPin(spec, pin);
    }
    if (known == nullptr) {
        return "any";
    }
    if (known->exec) {
        return "exec";
    }
    const auto peerOf = [&](const PinSpec& other, bool direction) -> std::string {
        for (const Wire& wire : graph.wires) {
            PinRef peer;
            bool linked = false;
            if (direction && wire.from.node == node.id && wire.from.pin == other.id) {
                peer = wire.to;
                linked = true;
            } else if (!direction && wire.to.node == node.id && wire.to.pin == other.id) {
                peer = wire.from;
                linked = true;
            }
            if (!linked) {
                continue;
            }
            const Node* found = findNode(graph, peer.node);
            if (found == nullptr) {
                continue;
            }
            return resolvedAt(asset, graph, *found, peer.pin, context, depth + 1);
        }
        return {};
    };
    if (node.type == "reroute") {
        if (pin == "out") {
            for (const Wire& wire : graph.wires) {
                if (wire.to.node == node.id && wire.to.pin == "in") {
                    const Node* peer = findNode(graph, wire.from.node);
                    if (peer != nullptr) {
                        return resolvedAt(asset, graph, *peer, wire.from.pin, context, depth + 1);
                    }
                }
            }
        } else if (pin == "in") {
            for (const Wire& wire : graph.wires) {
                if (wire.from.node == node.id && wire.from.pin == "out") {
                    const Node* peer = findNode(graph, wire.to.node);
                    if (peer != nullptr) {
                        return resolvedAt(asset, graph, *peer, wire.to.pin, context, depth + 1);
                    }
                }
            }
        }
    }
    if (known->type != "any") {
        return known->type;
    }
    if (const std::string direct = peerOf(*known, outgoing); !direct.empty()) {
        return direct;
    }
    if (!known->group.empty()) {
        for (const PinSpec& other : spec.inputs) {
            if (other.exec || other.group != known->group || (other.id == pin && !outgoing)) {
                continue;
            }
            if (const std::string one = peerOf(other, false); !one.empty() && one != "any") {
                return one;
            }
        }
        for (const PinSpec& other : spec.outputs) {
            if (other.group != known->group || (other.id == pin && outgoing)) {
                continue;
            }
            if (const std::string one = peerOf(other, true); !one.empty() && one != "any") {
                return one;
            }
        }
    }
    return known->type;
}

bool bodyLatent(const Asset& asset, const Graph& graph, std::string_view loop, const Context& context, int depth)
{
    if (depth > 8) {
        return false;
    }
    std::set<std::string, std::less<>> seen;
    std::vector<std::string> pending;
    for (const Wire& wire : graph.wires) {
        if (wire.from.node == loop && wire.from.pin == "body") {
            pending.push_back(wire.to.node);
        }
    }
    while (!pending.empty()) {
        const std::string id = pending.back();
        pending.pop_back();
        if (!seen.insert(id).second) {
            continue;
        }
        const Node* node = findNode(graph, id);
        if (node == nullptr) {
            continue;
        }
        const NodeSpec spec = specAt(asset, graph, *node, context, depth + 1);
        if (spec.latent) {
            return true;
        }
        for (const Wire& wire : graph.wires) {
            if (wire.from.node != id) {
                continue;
            }
            const PinSpec* pin = outputPin(spec, wire.from.pin);
            if (pin != nullptr && pin->exec) {
                pending.push_back(wire.to.node);
            }
        }
    }
    return false;
}

bool latentGraph(const Asset& asset, const Graph& graph, const Context& context, int depth)
{
    if (depth > 16) {
        return false;
    }
    for (const Node& node : graph.nodes) {
        const NodeSpec spec = specAt(asset, graph, node, context, depth);
        if (spec.latent) {
            return true;
        }
    }
    return false;
}

NodeSpec specAt(const Asset& asset, const Graph& graph, const Node& node, const Context& context, int depth)
{
    Maker maker(asset, graph, node, context, depth);
    return maker.run();
}

}

NodeSpec specOf(const Asset& asset, const Graph& graph, const Node& node, const Context& context)
{
    return specAt(asset, graph, node, context, 0);
}

const PinSpec* inputPin(const NodeSpec& spec, std::string_view pin) noexcept
{
    const auto found = std::find_if(spec.inputs.begin(), spec.inputs.end(),
                                    [pin](const PinSpec& item) { return item.id == pin; });
    return found == spec.inputs.end() ? nullptr : &*found;
}

const PinSpec* outputPin(const NodeSpec& spec, std::string_view pin) noexcept
{
    const auto found = std::find_if(spec.outputs.begin(), spec.outputs.end(),
                                    [pin](const PinSpec& item) { return item.id == pin; });
    return found == spec.outputs.end() ? nullptr : &*found;
}

bool isLatentFunction(const Asset& asset, const Graph& function, const Context& context)
{
    return latentGraph(asset, function, context, 0);
}

std::string resolvedType(const Asset& asset, const Graph& graph, const Node& node, std::string_view pin,
                         const Context& context)
{
    return resolvedAt(asset, graph, node, pin, context, 0);
}

std::string nodeKindOf(const NodeSpec& spec, std::string_view type)
{
    if (type == "reroute") {
        return "reroute";
    }
    if (type == "function.entry" || type == "state.entry" || type == "macro.entry" || type == "tunnel.entry") {
        return "entry";
    }
    if (type == "function.return" || type == "state.goto" || type == "state.finish" || type == "macro.exit"
        || type == "tunnel.exit") {
        return "return";
    }
    if (type == "graph.collapsed") {
        return "collapsed";
    }
    if (type == "call.macro") {
        return "macro";
    }
    if (type == "machine.state") {
        return "state";
    }
    if (type == "flow.machine") {
        return "machine";
    }
    if (type == "default.action") {
        return "action";
    }
    if (spec.pure) {
        return "pure";
    }
    if (spec.event || type.starts_with("event.")) {
        return "event";
    }
    if (spec.tone == Tone::Flow || spec.tone == Tone::Wait) {
        return "flow";
    }
    return "action";
}

std::string toneName(Tone tone)
{
    switch (tone) {
    case Tone::Event:
        return "event";
    case Tone::Action:
        return "action";
    case Tone::Wait:
        return "wait";
    case Tone::Vision:
        return "vision";
    case Tone::Flow:
        return "flow";
    case Tone::Custom:
        return "custom";
    case Tone::Pure:
        return "pure";
    case Tone::Code:
        return "code";
    case Tone::Function:
        return "custom";
    }
    return "flow";
}

std::string typeTitle(const Asset& asset, const Context& context, std::string_view type)
{
    if (type == "exec") {
        return text(context, "type:exec", "Exec");
    }
    const std::optional<Type> parsed = parseType(type);
    if (!parsed) {
        return std::string(type);
    }
    if (parsed->container != Container::None) {
        const std::string element = typeTitle(asset, context, formatType(elementOf(*parsed)));
        const char* key = parsed->container == Container::Dict ? "variable:mapOf"
                        : parsed->container == Container::Set ? "variable:setOf"
                                                             : "variable:listOf";
        return fill(text(context, key, "%1 list"), element);
    }
    switch (parsed->base) {
    case Base::Bool:
        return text(context, "type:bool", "Switch");
    case Base::Int:
    case Base::Float:
        return text(context, "type:number", "Number");
    case Base::Text:
        return text(context, "type:text", "Text");
    case Base::Point:
        return text(context, "type:point", "Position");
    case Base::Region:
        return text(context, "type:region", "Region");
    case Base::Image:
        return text(context, "type:image", "Image");
    case Base::Color:
        return text(context, "type:color", "Color");
    case Base::Key:
        return text(context, "type:key", "Key");
    case Base::Duration:
        return text(context, "type:duration", "Duration");
    case Base::Component:
        return text(context, "type:component", "Component");
    case Base::Any:
        return text(context, "type:any", "Any");
    case Base::Struct: {
        const StructDef* shape = findStruct(context, asset, parsed->name);
        return shape != nullptr && !shape->name.empty() ? shape->name : text(context, "type:struct", "Structure");
    }
    case Base::Enum: {
        const EnumDef* choices = findEnum(context, asset, parsed->name);
        return choices != nullptr && !choices->name.empty() ? choices->name : text(context, "type:enum", "Enum");
    }
    case Base::Object:
        return parsed->name.empty() ? text(context, "type:object", "Object") : parsed->name;
    }
    return std::string(type);
}

}

namespace gs::bp::detail {

PinSpec apiPinOf(const Asset& asset, const Context& context, std::string id, std::string label, const TypeRef& type,
                 bool optional)
{
    std::vector<Choice> choices;
    const std::string made = pinTypeOf(asset, context, type, id, &choices);
    PinSpec pin = dataPin(std::move(id), std::move(label), made, optional, asset, context);
    if (!choices.empty()) {
        pin.choices = std::move(choices);
        pin.editor = "choice";
    }
    return pin;
}

}
