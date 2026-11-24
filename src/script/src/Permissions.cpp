#include "gs/script/Permissions.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <utility>

namespace gs::script {

namespace {

constexpr std::string_view kInput = "device.input";
constexpr std::string_view kScreen = "device.screen";
constexpr std::string_view kClipboard = "device.clipboard";
constexpr std::string_view kApps = "device.apps";
constexpr std::string_view kMapping = "mapping";
constexpr std::string_view kRead = "input.read";
constexpr std::string_view kNotify = "notify";
constexpr std::string_view kAi = "ai";
constexpr std::string_view kMediaRead = "media.read";

struct Named {
    std::string_view name;
    ServiceRule rule;
};

constexpr Named kServices[] = {
    {"device", {{}, true}},
    {"tap", {kInput, true}},
    {"swipe", {kInput, true}},
    {"lift", {{}, true}},
    {"key", {kInput, true}},
    {"controls", {kMapping, true}},
    {"pressControl", {kMapping, true}},
    {"enableControl", {kMapping, true}},
    {"states", {kMapping, true}},
    {"stateValue", {kMapping, true}},
    {"setState", {kMapping, true}},
    {"loadStore", {{}, false}},
    {"saveStore", {{}, false}},
    {"toast", {{}, true}},
    {"ask", {{}, false}},
    {"withdraw", {{}, true}},
    {"draw", {{}, true}},
    {"erase", {{}, true}},
    {"find", {kScreen, true}},
    {"findColor", {kScreen, true}},
    {"pickColor", {kScreen, true}},
    {"capture", {kScreen, true}},
    {"changed", {kScreen, true}},
    {"readText", {kScreen, true}},
    {"saveCapture", {kNeverGranted, true}},
    {"cancelFind", {{}, true}},
    {"cursor", {kRead, true}},
    {"keyDown", {kRead, true}},
    {"controlAction", {kMapping, true}},
    {"tuneControl", {kMapping, true}},
    {"saveProfile", {kMapping, true}},
    {"controlStatus", {kMapping, true}},
    {"cameraLocked", {kMapping, true}},
    {"claimKey", {kRead, true}},
    {"handOver", {{}, true}},
    {"type", {kInput, true}},
    {"hold", {kInput, true}},
    {"move", {kInput, true}},
    {"liftAll", {{}, true}},
    {"globalValue", {kMapping, true}},
    {"setGlobal", {kMapping, true}},
    {"app", {{}, false}},
    {"connected", {{}, false}},
    {"awaitConnection", {{}, true}},
    {"readClipboard", {kClipboard, true}},
    {"writeClipboard", {kClipboard, true}},
    {"nodes", {{}, false}},
    {"callNode", {{}, false}},
    {"offersService", {{}, false}},
    {"callService", {{}, false}},
    {"requestService", {{}, false}},
    {"dropService", {{}, false}},
};

constexpr Named kAppRequests[] = {
    {"keymap", {kMapping, true}},
    {"hints", {kMapping, true}},
    {"hint", {kMapping, true}},
    {"profile", {kMapping, true}},
    {"foreground", {kApps, true}},
    {"launch", {kApps, true}},
    {"screen", {kInput, true}},
    {"rotate", {kInput, true}},
    {"focused", {{}, true}},
    {"progress", {{}, true}},
    {"notify", {kNotify, false}},
    {"taskParams", {{}, false}},
    {"taskProgress", {{}, false}},
    {"machineState", {{}, false}},
};

constexpr Named kAppEvents[] = {
    {"foreground", {kApps, false}},
    {"inputBox", {kInput, false}},
    {"rotation", {{}, false}},
    {"focus", {{}, false}},
    {"blur", {{}, false}},
    {"reconnect", {{}, false}},
    {"disconnect", {{}, false}},
};

constexpr Named kEventKinds[] = {
    {"control", {kMapping, false}},
    {"state", {kMapping, false}},
    {"enabled", {kMapping, false}},
    {"status", {kMapping, false}},
    {"lock", {kMapping, false}},
    {"global", {kMapping, false}},
    {"key", {kRead, false}},
    {"profile", {{}, false}},
    {"nodes", {{}, false}},
    {"extEvent", {{}, false}},
    {"mcp", {{}, false}},
};

constexpr Named kChannelServices[] = {
    {"ai.ask", {kAi, false}},
    {"media.frames", {kMediaRead, true}},
    {"vision.recognize", {kScreen, true}},
    {"ui.render", {{}, false}},
    {"ui.status", {{}, false}},
    {"ui.menu", {{}, false}},
    {"ui.close", {{}, false}},
    {"ui.toolbar", {{}, false}},
    {"ui.contextMenu", {{}, false}},
    {"ui.tray", {{}, false}},
    {"panel.show", {{}, false}},
    {"media.done", {{}, false}},
    {"media.close", {{}, false}},
    {"vision.engines", {{}, false}},
    {"mcp.register", {{}, false}},
    {"mcp.unregister", {{}, false}},
    {"mcp.result", {{}, false}},
    {"ext.call", {{}, false}},
    {"ext.provide", {{}, false}},
    {"ext.withdraw", {{}, false}},
    {"ext.answer", {{}, false}},
    {"ext.fail", {{}, false}},
    {"native.jobStart", {{}, false}},
    {"native.jobCancel", {{}, false}},
    {"native.jobResult", {{}, false}},
    {"convert.input", {{}, false}},
    {"convert.read", {{}, false}},
    {"convert.write", {{}, false}},
    {"convert.done", {{}, false}},
    {"net.fetch", {{}, false}},
    {"net.fetch.part", {{}, false}},
    {"net.socket", {{}, false}},
    {"net.socket.part", {{}, false}},
    {"net.socket.send", {{}, false}},
    {"net.socket.close", {{}, false}},
    {"net.listen", {{}, false}},
    {"net.respond", {{}, false}},
    {"net.close", {{}, false}},
    {"files.part", {{}, false}},
    {"files.pick", {{}, false}},
    {"files.pick.read", {{}, false}},
    {"files.pick.write", {{}, false}},
    {"files.pick.close", {{}, false}},
    {"files.folder", {{}, false}},
    {"files.folder.read", {{}, false}},
    {"files.folder.write", {{}, false}},
    {"files.folder.list", {{}, false}},
    {"files.folder.remove", {{}, false}},
    {"files.folder.close", {{}, false}},
    {"hardware.list", {{}, false}},
    {"hardware.input", {{}, false}},
    {"hardware.release", {{}, false}},
    {"hardware.request", {{}, false}},
    {"hardware.open", {{}, false}},
    {"hardware.write", {{}, false}},
    {"hardware.control", {{}, false}},
    {"hardware.close", {{}, false}},
    {"hardware.forget", {{}, false}},
    {"hardware.claim", {{}, false}},
    {"speech.say", {{}, false}},
    {"speech.stop", {{}, false}},
    {"speech.voices", {{}, false}},
    {"speech.engines", {{}, false}},
    {"speech.listen", {{}, false}},
    {"speech.close", {{}, false}},
};

}

ServiceRule serviceRule(std::string_view method) noexcept
{
    const auto found = std::ranges::find(kServices, method, &Named::name);
    return found != std::end(kServices) ? found->rule : ServiceRule{kNeverGranted, true};
}

ServiceRule appRule(std::string_view request) noexcept
{
    const auto found = std::ranges::find(kAppRequests, request, &Named::name);
    return found != std::end(kAppRequests) ? found->rule : ServiceRule{kNeverGranted, true};
}

ServiceRule eventRule(std::string_view kind, std::string_view id) noexcept
{
    if (kind == "app") {
        const auto found = std::ranges::find(kAppEvents, id, &Named::name);
        return found != std::end(kAppEvents) ? found->rule : ServiceRule{kNeverGranted, false};
    }
    const auto found = std::ranges::find(kEventKinds, kind, &Named::name);
    return found != std::end(kEventKinds) ? found->rule : ServiceRule{kNeverGranted, false};
}

ServiceRule channelRule(std::string_view service) noexcept
{
    const auto found = std::ranges::find(kChannelServices, service, &Named::name);
    return found != std::end(kChannelServices) ? found->rule : ServiceRule{kNeverGranted, false};
}

bool serviceKnown(std::string_view method) noexcept
{
    return std::ranges::find(kServices, method, &Named::name) != std::end(kServices);
}

bool appRequestKnown(std::string_view request) noexcept
{
    return std::ranges::find(kAppRequests, request, &Named::name) != std::end(kAppRequests);
}

bool eventKindKnown(std::string_view kind) noexcept
{
    return std::ranges::find(kEventKinds, kind, &Named::name) != std::end(kEventKinds);
}

bool appEventKnown(std::string_view id) noexcept
{
    return std::ranges::find(kAppEvents, id, &Named::name) != std::end(kAppEvents);
}

bool channelKnown(std::string_view service) noexcept
{
    return std::ranges::find(kChannelServices, service, &Named::name) != std::end(kChannelServices);
}

bool permits(const std::vector<std::string>& granted, std::string_view permission)
{
    if (permission.empty()) {
        return true;
    }
    return permission != kNeverGranted && std::ranges::find(granted, permission) != granted.end();
}

std::string permissionProblem(std::string_view permission)
{
    if (permission == kNeverGranted) {
        return "GS-API-072 the logic of an extension cannot do this";
    }
    return std::format("GS-API-072 this needs the permission \"{}\": list it under permissions in the extension's "
                       "manifest.json with a reason, then turn the extension on again so that it can be allowed",
                       permission);
}

std::string phoneProblem()
{
    return "GS-API-073 this logic has no phone: it is an app script of an extension, so act on phones from a "
           "session script";
}

std::string_view servicePermission(std::string_view service) noexcept
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 7> kPrefixes{
        {{"hardware.", "hardware"},
         {"net.fetch", "network"},
         {"net.socket", "network"},
         {"net.", "network.listen"},
         {"speech.listen", "speech.listen"},
         {"files.pick", "files.pick"},
         {"files.folder", "files.paths"}}};
    for (const auto& [prefix, permission] : kPrefixes) {
        if (service.starts_with(prefix)) {
            return permission;
        }
    }
    return {};
}

std::string serviceLimitProblem(std::string_view permission)
{
    return std::format("GS-API-072 this answers a service call of another extension and needs the permission \"{}\", "
                       "which that extension has not been allowed",
                       permission);
}

}
