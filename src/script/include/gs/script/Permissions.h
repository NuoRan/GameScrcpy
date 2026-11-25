#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gs::script {

inline constexpr std::string_view kNeverGranted = "never";

struct ServiceRule {
    std::string_view permission;
    bool phone = true;
};

struct ChannelService {
    std::string_view name;
    std::string_view permission;
    bool phone = false;
    bool call = true;
    bool request = false;
    std::string_view limit;
};

namespace channels {

inline constexpr std::array<ChannelService, 7> kPanels{{
    {"ui.render", {}, false, true, false, {}},
    {"ui.status", {}, false, true, false, {}},
    {"ui.menu", {}, false, true, false, {}},
    {"ui.close", {}, false, true, false, {}},
    {"ui.toolbar", {}, false, true, false, {}},
    {"ui.contextMenu", {}, false, true, false, {}},
    {"ui.tray", {}, false, true, false, {}},
}};

inline constexpr std::array<ChannelService, 1> kPanelShow{{
    {"panel.show", {}, false, true, false, {}},
}};

inline constexpr std::array<ChannelService, 3> kMedia{{
    {"media.frames", "media.read", true, false, true, {}},
    {"media.done", {}, false, true, false, {}},
    {"media.close", {}, false, true, false, {}},
}};

inline constexpr std::array<ChannelService, 1> kAi{{
    {"ai.ask", "ai", false, false, true, {}},
}};

inline constexpr std::array<ChannelService, 2> kVision{{
    {"vision.engines", {}, false, true, false, {}},
    {"vision.recognize", "device.screen", true, false, true, {}},
}};

inline constexpr std::array<ChannelService, 3> kMcp{{
    {"mcp.register", {}, false, true, false, {}},
    {"mcp.unregister", {}, false, true, false, {}},
    {"mcp.result", {}, false, true, false, {}},
}};

inline constexpr std::array<ChannelService, 5> kExtensions{{
    {"ext.call", {}, false, false, true, {}},
    {"ext.provide", {}, false, true, false, {}},
    {"ext.withdraw", {}, false, true, false, {}},
    {"ext.answer", {}, false, true, false, {}},
    {"ext.fail", {}, false, true, false, {}},
}};

inline constexpr std::array<ChannelService, 3> kNativeJobs{{
    {"native.jobStart", {}, false, true, false, {}},
    {"native.jobCancel", {}, false, true, false, {}},
    {"native.jobResult", {}, false, false, true, {}},
}};

inline constexpr std::array<ChannelService, 4> kConvert{{
    {"convert.input", {}, false, true, false, {}},
    {"convert.read", {}, false, true, false, {}},
    {"convert.write", {}, false, true, false, {}},
    {"convert.done", {}, false, true, false, {}},
}};

inline constexpr std::array<ChannelService, 6> kNet{{
    {"net.fetch", {}, false, false, true, "network"},
    {"net.fetch.part", {}, false, true, false, "network"},
    {"net.socket", {}, false, false, true, "network"},
    {"net.socket.part", {}, false, true, false, "network"},
    {"net.socket.send", {}, false, true, false, "network"},
    {"net.socket.close", {}, false, true, false, "network"},
}};

inline constexpr std::array<ChannelService, 3> kLocalServers{{
    {"net.listen", {}, false, false, true, "network.listen"},
    {"net.respond", {}, false, true, false, "network.listen"},
    {"net.close", {}, false, true, false, "network.listen"},
}};

inline constexpr std::array<ChannelService, 11> kFiles{{
    {"files.part", {}, false, true, false, {}},
    {"files.pick", {}, false, false, true, "files.pick"},
    {"files.pick.read", {}, false, false, true, "files.pick"},
    {"files.pick.write", {}, false, false, true, "files.pick"},
    {"files.pick.close", {}, false, true, false, "files.pick"},
    {"files.folder", {}, false, false, true, "files.paths"},
    {"files.folder.read", {}, false, false, true, "files.paths"},
    {"files.folder.write", {}, false, false, true, "files.paths"},
    {"files.folder.list", {}, false, false, true, "files.paths"},
    {"files.folder.remove", {}, false, false, true, "files.paths"},
    {"files.folder.close", {}, false, true, false, "files.paths"},
}};

inline constexpr std::array<ChannelService, 10> kHardware{{
    {"hardware.list", {}, false, true, false, "hardware"},
    {"hardware.input", {}, false, true, false, "hardware"},
    {"hardware.release", {}, false, true, false, "hardware"},
    {"hardware.claim", {}, false, false, true, "hardware"},
    {"hardware.request", {}, false, false, true, "hardware"},
    {"hardware.open", {}, false, false, true, "hardware"},
    {"hardware.write", {}, false, false, true, "hardware"},
    {"hardware.control", {}, false, false, true, "hardware"},
    {"hardware.close", {}, false, true, true, "hardware"},
    {"hardware.forget", {}, false, false, true, "hardware"},
}};

inline constexpr std::array<ChannelService, 6> kSpeech{{
    {"speech.say", {}, false, false, true, {}},
    {"speech.stop", {}, false, true, false, {}},
    {"speech.voices", {}, false, false, true, {}},
    {"speech.engines", {}, false, true, false, {}},
    {"speech.listen", {}, false, false, true, "speech.listen"},
    {"speech.close", {}, false, true, false, {}},
}};

inline constexpr std::array<std::span<const ChannelService>, 14> kAll{
    kPanels,     kPanelShow, kMedia, kAi,  kVision, kMcp,       kExtensions,
    kNativeJobs, kConvert,   kNet,   kLocalServers, kFiles, kHardware, kSpeech};

}

[[nodiscard]] ServiceRule serviceRule(std::string_view method) noexcept;
[[nodiscard]] ServiceRule appRule(std::string_view request) noexcept;
[[nodiscard]] ServiceRule eventRule(std::string_view kind, std::string_view id) noexcept;
[[nodiscard]] ServiceRule channelRule(std::string_view service) noexcept;
[[nodiscard]] bool serviceKnown(std::string_view method) noexcept;
[[nodiscard]] const ChannelService* declaredChannel(std::string_view service) noexcept;
[[nodiscard]] bool permits(const std::vector<std::string>& granted, std::string_view permission);
[[nodiscard]] std::string permissionProblem(std::string_view permission);
[[nodiscard]] std::string phoneProblem();
[[nodiscard]] std::string_view servicePermission(std::string_view service) noexcept;
[[nodiscard]] std::string serviceLimitProblem(std::string_view permission);

}
