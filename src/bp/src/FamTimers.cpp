#include "Families.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp::detail {

namespace {

constexpr std::string_view kSet = "timer.set";
constexpr std::string_view kClear = "timer.clear";
constexpr std::string_view kPause = "timer.pause";
constexpr std::string_view kUnpause = "timer.unpause";
constexpr std::string_view kIsActive = "timer.isActive";
constexpr std::string_view kIsPaused = "timer.isPaused";
constexpr std::string_view kExists = "timer.exists";
constexpr std::string_view kRemaining = "timer.remaining";
constexpr std::string_view kElapsed = "timer.elapsed";

bool isPureTimerNode(std::string_view type)
{
    return type == kIsActive || type == kIsPaused || type == kExists || type == kRemaining || type == kElapsed;
}

PinSpec handleInput(const Asset& asset, const Context& context)
{
    return dataPinOf("handle", nodeText(context, "pin:handle", "Timer Handle"), "object:Timer", true, asset, context);
}

bool givenValue(const Node& node, std::string_view pin)
{
    return node.values.is_object() && node.values.contains(std::string(pin)) && !node.values[std::string(pin)].is_null();
}

const nlohmann::json* typedValue(const Node& node, std::string_view pin)
{
    if (!node.values.is_object()) {
        return nullptr;
    }
    const auto found = node.values.find(std::string(pin));
    return found == node.values.end() ? nullptr : &*found;
}

Node catalogNode(std::string_view type, nlohmann::json values = nlohmann::json::object())
{
    Node made;
    made.type = std::string(type);
    made.data = nlohmann::json::object();
    made.values = std::move(values);
    return made;
}

bool timerSpec(const Asset& asset, const Graph&, const Node& node, const Context& context, NodeSpec& spec)
{
    const std::string_view type = node.type;
    if (!type.starts_with("timer.")) {
        return false;
    }
    spec.icon = "timer";
    if (type == kSet) {
        spec.tone = Tone::Wait;
        spec.title = nodeText(context, "node:timerSet", "Set Timer by Event");
        spec.inputs.push_back(execPinOf("exec", std::string()));
        spec.inputs.push_back(
            dataPinOf("event", nodeText(context, "pin:delegate", "Delegate"), "object:Delegate", false, asset, context));
        PinSpec time = dataPinOf("time", nodeText(context, "pin:time", "Time"), "float", false, asset, context);
        time.editor = "number";
        time.min = 0.0;
        time.step = 0.01;
        time.unit = nodeText(context, "unit:s", "s");
        spec.inputs.push_back(std::move(time));
        PinSpec looping = dataPinOf("looping", nodeText(context, "pin:looping", "Looping"), "bool", false, asset, context);
        looping.editor = "toggle";
        spec.inputs.push_back(std::move(looping));
        PinSpec initial = dataPinOf("initialDelay", nodeText(context, "pin:initialDelay", "Initial Delay"),
                                    "float", true, asset, context);
        initial.editor = "number";
        initial.min = 0.0;
        initial.step = 0.01;
        initial.unit = nodeText(context, "unit:s", "s");
        spec.inputs.push_back(std::move(initial));
        spec.outputs.push_back(execPinOf("then", std::string()));
        spec.outputs.push_back(
            dataPinOf("handle", nodeText(context, "pin:handle", "Timer Handle"), "object:Timer", false, asset, context));
        return true;
    }
    if (isPureTimerNode(type)) {
        spec.pure = true;
        spec.tone = Tone::Pure;
        spec.inputs.push_back(handleInput(asset, context));
        if (type == kIsActive) {
            spec.title = nodeText(context, "node:timerIsActive", "Is Timer Active by Handle");
            spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset,
                                             context));
        } else if (type == kIsPaused) {
            spec.title = nodeText(context, "node:timerIsPaused", "Is Timer Paused by Handle");
            spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset,
                                             context));
        } else if (type == kExists) {
            spec.title = nodeText(context, "node:timerExists", "Is Timer Valid Handle");
            spec.outputs.push_back(dataPinOf("result", nodeText(context, "pin:result", "Result"), "bool", false, asset,
                                             context));
        } else if (type == kRemaining) {
            spec.title = nodeText(context, "node:timerRemaining", "Get Timer Remaining Time by Handle");
            PinSpec made = dataPinOf("remaining", nodeText(context, "pin:remaining", "Remaining"), "float", false, asset,
                                     context);
            made.unit = nodeText(context, "unit:s", "s");
            spec.outputs.push_back(std::move(made));
        } else {
            spec.title = nodeText(context, "node:timerElapsed", "Get Timer Elapsed Time by Handle");
            PinSpec made = dataPinOf("elapsed", nodeText(context, "pin:elapsed", "Elapsed"), "float", false, asset,
                                     context);
            made.unit = nodeText(context, "unit:s", "s");
            spec.outputs.push_back(std::move(made));
        }
        return true;
    }
    spec.tone = Tone::Wait;
    if (type == kClear) {
        spec.title = nodeText(context, "node:timerClear", "Clear and Invalidate Timer by Handle");
    } else if (type == kPause) {
        spec.title = nodeText(context, "node:timerPause", "Pause Timer by Handle");
    } else {
        spec.title = nodeText(context, "node:timerUnpause", "Unpause Timer by Handle");
    }
    spec.inputs.push_back(execPinOf("exec", std::string()));
    spec.inputs.push_back(handleInput(asset, context));
    spec.outputs.push_back(execPinOf("then", std::string()));
    return true;
}

nlohmann::json timeValue()
{
    nlohmann::json made = nlohmann::json::object();
    made["time"] = 1;
    return made;
}

void timersCatalog(const Asset&, const Graph&, const Context&, std::vector<FamilyEntry>& entries)
{
    entries.push_back({"timer.set", "timers", catalogNode(kSet, timeValue()), "Set Timer by Event",
                       "timer set start repeating loop delay by event handle"});
    entries.push_back({"timer.clear", "timers", catalogNode(kClear), "Clear and Invalidate Timer by Handle",
                       "timer clear stop cancel invalidate handle"});
    entries.push_back({"timer.pause", "timers", catalogNode(kPause), "Pause Timer by Handle",
                       "timer pause hold handle"});
    entries.push_back({"timer.unpause", "timers", catalogNode(kUnpause), "Unpause Timer by Handle",
                       "timer unpause resume continue handle"});
    entries.push_back({"timer.isActive", "timers", catalogNode(kIsActive), "Is Timer Active by Handle",
                       "timer active running handle"});
    entries.push_back({"timer.isPaused", "timers", catalogNode(kIsPaused), "Is Timer Paused by Handle",
                       "timer paused handle"});
    entries.push_back({"timer.exists", "timers", catalogNode(kExists), "Is Timer Valid Handle",
                       "timer valid exists handle"});
    entries.push_back({"timer.remaining", "timers", catalogNode(kRemaining), "Get Timer Remaining Time by Handle",
                       "timer remaining left time handle"});
    entries.push_back({"timer.elapsed", "timers", catalogNode(kElapsed), "Get Timer Elapsed Time by Handle",
                       "timer elapsed spent time handle"});
}

bool timersPure(Build& b, const Graph& graph, const Node& node)
{
    const std::string_view type = node.type;
    if (!isPureTimerNode(type)) {
        return false;
    }
    const std::string handle = inExpr(b, graph, node, "handle");
    if (type == kRemaining) {
        put(b, "return { remaining: __bp.timers.remaining(__f, " + handle + ") };");
        return true;
    }
    if (type == kElapsed) {
        put(b, "return { elapsed: __bp.timers.elapsed(__f, " + handle + ") };");
        return true;
    }
    const std::string call = type == kIsActive ? "isActive" : type == kIsPaused ? "isPaused" : "exists";
    put(b, "return { result: __bp.timers." + call + "(__f, " + handle + ") };");
    return true;
}

bool timersExec(Build& b, const Graph& graph, const Node& node, std::string_view)
{
    const std::string_view type = node.type;
    if (type == kSet) {
        std::string first = "null";
        if (wireTo(graph, node.id, "initialDelay") != nullptr || givenValue(node, "initialDelay")) {
            first = inExpr(b, graph, node, "initialDelay");
        }
        put(b, "const __tm = __bp.timers.set(__f, " + inExpr(b, graph, node, "event") + ", "
                + inExpr(b, graph, node, "time") + ", " + inExpr(b, graph, node, "looping") + ", " + first + ");");
        put(b, "__f.out[" + jsString(node.id) + "] = { handle: __tm };");
        emitNext(b, graph, node, "then");
        return true;
    }
    if (type != kClear && type != kPause && type != kUnpause) {
        return false;
    }
    const std::string call = type == kClear ? "clear" : type == kPause ? "pause" : "unpause";
    put(b, "__bp.timers." + call + "(__f, " + inExpr(b, graph, node, "handle") + ");");
    emitNext(b, graph, node, "then");
    return true;
}

void timersCheck(const Asset&, const Graph& graph, const Node& node, const Context& context,
                 std::vector<Diagnostic>& out)
{
    if (node.type != kSet || wireTo(graph, node.id, "time") != nullptr) {
        return;
    }
    const nlohmann::json* value = typedValue(node, "time");
    if (value == nullptr || !value->is_number() || value->get<double>() > 0) {
        return;
    }
    Diagnostic made;
    made.severity = Severity::Error;
    made.code = "bp.badTimerTime";
    made.graph = graph.id;
    made.node = node.id;
    made.pin = "time";
    made.text = nodeText(context, "diag:timerTime", "A timer needs a time above 0 seconds");
    out.push_back(std::move(made));
}

}

const Family& timersFamily()
{
    static const Family family{.spec = &timerSpec,
                               .catalog = &timersCatalog,
                               .pure = &timersPure,
                               .exec = &timersExec,
                               .check = &timersCheck};
    return family;
}

}
