#pragma once

#include "TranslateNoop.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace gs::app::settings {

enum class Page : std::uint8_t { None, General, Video, Audio, Input, Appearance, Advanced, Ai, Assistant };

enum class Group : std::uint8_t {
    None,
    Video,
    Window,
    Audio,
    Input,
    Shortcuts,
    Phone,
    Recording,
    Ai,
    Mcp,
    Appearance,
    Startup,
    Extensions,
    About
};

enum class Scope : std::uint8_t { Global, Device };

struct Facets {
    std::string_view title;
    std::string_view description;
    std::string_view keywords;
    Scope scope = Scope::Global;
    Group group = Group::None;
    bool live = false;
};

inline constexpr std::string_view kFormat = "gamescrcpy.settings";
inline constexpr int kVersion = 1;

inline constexpr std::array<std::string_view, 3> kLanguageNames{"system", "zh_CN", "en"};

enum class ConnectionMethod : std::uint8_t { AdbTunnel, WifiDirect, Auto };
inline constexpr std::array<std::string_view, 3> kConnectionMethodNames{"adbTunnel", "wifiDirect", "auto"};

[[nodiscard]] bool languageTag(std::string_view text) noexcept;

struct General {
    static constexpr std::size_t kMaxVersionLength = 64;

    std::string language = std::string(kLanguageNames.front());
    std::string lastVersion;
    std::string lastUpdateCheck;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.language("language", m.language, kLanguageNames,
                   {.title = GS_TRANSLATE_NOOP("Settings", "Interface language"),
                    .keywords = GS_TRANSLATE_NOOP("Settings", "language chinese english locale"),
                    .live = true});
        v.text("lastVersion", m.lastVersion, kMaxVersionLength);
        v.text("lastUpdateCheck", m.lastUpdateCheck, kMaxVersionLength);
    }

    friend bool operator==(const General&, const General&) = default;
};

enum class CloseMainWindow : std::uint8_t { Ask, KeepRunning, Quit };
inline constexpr std::array<std::string_view, 3> kCloseMainWindowNames{"ask", "keepRunning", "quit"};

struct Tray {
    CloseMainWindow closeMainWindow = CloseMainWindow::Ask;
    std::string autostartCommand;
    bool stillRunningNoticeShown = false;

    static constexpr std::size_t kMaxAutostartCommandLength = 2048;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("closeMainWindow", m.closeMainWindow, kCloseMainWindowNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "When the main window closes"),
                  .description = GS_TRANSLATE_NOOP("Settings", "What closing the main window does. The answer you "
                                                               "remember in the close dialog is saved here, where "
                                                               "you can change it."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "tray notification area background keep running close "
                                                            "exit quit mirror window minimize"),
                  .live = true});
        v.text("autostartCommand", m.autostartCommand, kMaxAutostartCommandLength);
        v.boolean("stillRunningNoticeShown", m.stillRunningNoticeShown);
    }

    friend bool operator==(const Tray&, const Tray&) = default;
};

struct NoticeSwitches {
    bool mcp = true;
    bool clip = true;
    bool logic = true;
    bool update = true;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("mcp", m.mcp,
                  {.title = GS_TRANSLATE_NOOP("Settings", "AI connects through MCP"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "notification mcp ai claude cursor connect approve toast"),
                   .live = true});
        v.boolean("clip", m.clip,
                  {.title = GS_TRANSLATE_NOOP("Settings", "A recording is saved"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "notification recording saved video clip toast"),
                   .live = true});
        v.boolean("logic", m.logic,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Logic sends a notification"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "notification logic script notify toast"),
                   .live = true});
        v.boolean("update", m.update,
                  {.title = GS_TRANSLATE_NOOP("Settings", "A new version is available"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "notification update new version release toast"),
                   .live = true});
    }

    friend bool operator==(const NoticeSwitches&, const NoticeSwitches&) = default;
};

struct Connections {
    static constexpr std::size_t kMaxPhoneIdentityLength = 256;

    bool autoMirrorOnUsb = false;
    bool autoConnectLast = false;
    ConnectionMethod method = ConnectionMethod::Auto;
    std::string lastPhone;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("autoMirrorOnUsb", m.autoMirrorOnUsb,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Open the mirror window when a phone is plugged in"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "auto automatic mirror usb cable plug unplug connect "
                                                             "open window launch start"),
                   .live = true});
        v.choice("method", m.method, kConnectionMethodNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Connection method"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Used for phones that have no method of their own. "
                                                               "Automatic picks Wi-Fi direct for a wireless phone and "
                                                               "the adb tunnel for one on the cable."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "connection method transport adb tunnel wifi direct "
                                                            "automatic default wireless usb"),
                  .live = true});
        v.boolean("autoConnectLast", m.autoConnectLast,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Connect to the last phone when GameScrcpy starts"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "auto automatic connect startup launch last phone "
                                                             "remember reconnect"),
                   .group = Group::Startup,
                   .live = true});
        v.text("lastPhone", m.lastPhone, kMaxPhoneIdentityLength);
    }

    friend bool operator==(const Connections&, const Connections&) = default;
};

struct Updates {
    bool extensions = false;
    bool app = true;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("extensions", m.extensions,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Check extensions for updates"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "update upgrade new version check extension index "
                                                             "online download"),
                   .live = true});
        v.boolean("app", m.app,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Check for a new GameScrcpy"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Once a day, from the release page on GitHub."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "update upgrade new version release github check "
                                                             "online download"),
                   .live = true});
    }

    friend bool operator==(const Updates&, const Updates&) = default;
};

enum class ThemeMode : std::uint8_t { Dark, Light, System };
inline constexpr std::array<std::string_view, 3> kThemeModeNames{"dark", "light", "system"};

enum class Accent : std::uint8_t { Ember, Teal, Azure, Lime, Rose, Amber };
inline constexpr std::array<std::string_view, 6> kAccentNames{"ember", "teal", "azure", "lime", "rose", "amber"};

enum class CursorSize : std::uint8_t { Small, Medium, Large };
inline constexpr std::array<std::string_view, 3> kCursorSizeNames{"small", "medium", "large"};

enum class CursorStyle : std::uint8_t { Arrow, Dot };
inline constexpr std::array<std::string_view, 2> kCursorStyleNames{"arrow", "dot"};

enum class HintBar : std::uint8_t { Bottom, Top };
inline constexpr std::array<std::string_view, 2> kHintBarNames{"bottom", "top"};

enum class SystemToggle : std::uint8_t { System, On, Off };
inline constexpr std::array<std::string_view, 3> kSystemToggleNames{"system", "on", "off"};

enum class BackdropStyle : std::uint8_t { Blue, Neutral };
inline constexpr std::array<std::string_view, 2> kBackdropStyleNames{"blue", "neutral"};

struct Appearance {
    static constexpr std::size_t kMaxPaletteLength = 64 + 1 + 4 * 64;

    ThemeMode theme = ThemeMode::Dark;
    BackdropStyle style = BackdropStyle::Blue;
    Accent accent = Accent::Ember;
    SystemToggle reducedMotion = SystemToggle::System;
    SystemToggle reducedTransparency = SystemToggle::System;
    std::string palette;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("theme", m.theme, kThemeModeNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Theme"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "dark light mode color scheme"),
                  .live = true});
        v.choice("style", m.style, kBackdropStyleNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Style"),
                  .description = GS_TRANSLATE_NOOP("Settings", "The moving light behind the windows: blue, or neutral grey with a warm corner."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "background backdrop blue neutral style light"),
                  .live = true});
        v.choice("accent", m.accent, kAccentNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Accent color"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "color highlight"),
                  .live = true});
        v.choice("reducedMotion", m.reducedMotion, kSystemToggleNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Reduce motion"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "animation motion accessibility"),
                  .live = true});
        v.choice("reducedTransparency", m.reducedTransparency, kSystemToggleNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Reduce transparency"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "transparent opacity blur accessibility"),
                  .live = true});
        v.text("palette", m.palette, kMaxPaletteLength);
    }

    friend bool operator==(const Appearance&, const Appearance&) = default;
};

enum class Codec : std::uint8_t { H264, H265, Av1 };
inline constexpr std::array<std::string_view, 3> kCodecNames{"h264", "h265", "av1"};

enum class PicturePriority : std::uint8_t { Balanced, Quality, Latency };
inline constexpr std::array<std::string_view, 3> kPicturePriorityNames{"balanced", "quality", "latency"};

struct Video {
    static constexpr std::size_t kMaxEncoderNameLength = 128;

    std::int32_t maxSize = 0;
    std::int32_t maxFps = 0;
    Codec codec = Codec::H264;
    std::string encoder;
    std::int32_t bitrateKbps = 8000;
    PicturePriority priority = PicturePriority::Balanced;
    std::int32_t displayId = 0;
    std::int32_t cropX = 0;
    std::int32_t cropY = 0;
    std::int32_t cropWidth = 0;
    std::int32_t cropHeight = 0;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.integer("maxSize", m.maxSize, 0, 8192,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Maximum resolution"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The longest edge of the picture, in pixels. "
                                                               "A higher limit is sharper but takes more bandwidth "
                                                               "and decoding."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "size resolution scale 1080p 1920"),
                   .scope = Scope::Device});
        v.integer("maxFps", m.maxFps, 0, 240,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Frame rate limit"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Lower saves bandwidth and battery."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "fps frames refresh smooth"),
                   .scope = Scope::Device});
        v.choice("codec", m.codec, kCodecNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Video codec"),
                  .description = GS_TRANSLATE_NOOP("Settings", "H.265 and AV1 need less bandwidth; H.264 works on every phone."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "h264 h265 hevc av1 encoder format"),
                  .scope = Scope::Device});
        v.text("encoder", m.encoder, kMaxEncoderNameLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Video encoder"),
                .description = GS_TRANSLATE_NOOP("Settings", "Automatic picks the first encoder of the phone that works; a named one is used alone, and a missing or failing one is reported."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "encoder codec hardware software media codec name"),
                .scope = Scope::Device});
        v.choice("priority", m.priority, kPicturePriorityNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Picture priority"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Picture quality keeps the bit rate steady and drops fewer frames, so a weak network adds delay instead of blur. Low latency drops frames sooner to stay current."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "quality latency delay smooth sharp blur priority"),
                  .scope = Scope::Device,
                  .live = true});
        v.integer("bitrateKbps", m.bitrateKbps, 500, 100'000,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Bit rate limit"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Lowered by itself when the network gets worse."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "bitrate quality bandwidth mbps"),
                   .scope = Scope::Device});
        v.integer("displayId", m.displayId, 0, 0xFFFF,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Display"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Touches and keys go to this display too."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "display screen monitor second external dex desktop"),
                   .scope = Scope::Device});
        v.integer("cropX", m.cropX, 0, 0xFFFF,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Crop left edge"),
                   .description = GS_TRANSLATE_NOOP("Settings", "How many pixels from the left edge of the phone's "
                                                                "screen the mirrored area starts."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "crop cut left edge x offset"),
                   .scope = Scope::Device});
        v.integer("cropY", m.cropY, 0, 0xFFFF,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Crop top edge"),
                   .description = GS_TRANSLATE_NOOP("Settings", "How many pixels from the top edge of the phone's "
                                                                "screen the mirrored area starts."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "crop cut top edge y offset"),
                   .scope = Scope::Device});
        v.integer("cropWidth", m.cropWidth, 0, 0xFFFF,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Cropped width"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Zero shows the whole screen."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "crop cut width part of the screen"),
                   .scope = Scope::Device});
        v.integer("cropHeight", m.cropHeight, 0, 0xFFFF,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Cropped height"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Zero shows the whole screen."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "crop cut height part of the screen"),
                   .scope = Scope::Device});
    }

    friend bool operator==(const Video&, const Video&) = default;
};

enum class AppDisplayPreset : std::uint8_t { Same, Screen, P720, P1080, P1440, Custom, Window };
inline constexpr std::array<std::string_view, 7> kAppDisplayPresetNames{"same", "screen", "720p", "1080p",
                                                                       "1440p", "custom", "window"};

struct IndependentDisplay {
    AppDisplayPreset size = AppDisplayPreset::Same;
    std::int32_t width = 1080;
    std::int32_t height = 2400;
    std::int32_t density = 0;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("size", m.size, kAppDisplayPresetNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Independent display resolution"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "independent display virtual screen resolution size "
                                                            "computer screen aspect ratio full screen fill stretch "
                                                            "720p 1080p 1440p window follow resizable"),
                  .scope = Scope::Device});
        v.integer("width", m.width, 320, 8192,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Independent display width"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "independent display width pixels custom"),
                   .scope = Scope::Device});
        v.integer("height", m.height, 320, 8192,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Independent display height"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "independent display height pixels custom"),
                   .scope = Scope::Device});
        v.integer("density", m.density, 0, 640,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Independent display density"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "independent display density dpi scaling"),
                   .scope = Scope::Device});
    }

    friend bool operator==(const IndependentDisplay&, const IndependentDisplay&) = default;
};

enum class TitleBarMode : std::uint8_t { Fixed, Auto };
inline constexpr std::array<std::string_view, 2> kTitleBarModeNames{"fixed", "auto"};

enum class ToolbarMode : std::uint8_t { Dwell, Pinned, Shortcut };
inline constexpr std::array<std::string_view, 3> kToolbarModeNames{"dwell", "pinned", "shortcut"};

enum class StatusCapsule : std::uint8_t { Auto, Always, Hidden };
inline constexpr std::array<std::string_view, 3> kStatusCapsuleNames{"auto", "always", "hidden"};

enum class EditingClose : std::uint8_t { Ask, ExitEditing, CloseWindow };
inline constexpr std::array<std::string_view, 3> kEditingCloseNames{"ask", "exitEditing", "closeWindow"};

struct Display {
    static constexpr std::size_t kMaxWidgetsLength = 512;

    bool lowLatency = false;
    std::int32_t sharpness = 0;
    TitleBarMode titleBar = TitleBarMode::Fixed;
    ToolbarMode toolbar = ToolbarMode::Pinned;
    StatusCapsule statusCapsule = StatusCapsule::Auto;
    bool phoneStatus = false;
    bool cameraGlow = true;
    bool screenOffWhileMirroring = false;
    bool wakeOnConnect = true;
    bool stayAwake = false;
    bool showTouches = false;
    EditingClose closeWhileEditing = EditingClose::Ask;
    std::string widgets;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("lowLatency", m.lowLatency,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Low-latency mode"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The least delay, with occasional tearing."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "latency delay lag vsync tearing"),
                   .scope = Scope::Device});
        v.integer("sharpness", m.sharpness, 0, 100,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Sharpening"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "sharpen sharpness detail clarity blur"),
                   .scope = Scope::Device,
                   .live = true});
        v.choice("titleBar", m.titleBar, kTitleBarModeNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Title bar"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Where the mirror window's title bar sits: always "
                                                               "above the picture, or only while the toolbar shows."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "title bar caption hide frame window buttons"),
                  .live = true});
        v.choice("toolbar", m.toolbar, kToolbarModeNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Toolbar"),
                  .description = GS_TRANSLATE_NOOP("Settings", "When the mirror window's toolbar shows: always, when "
                                                               "the pointer rests at the top edge, or only when you "
                                                               "press its shortcut."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "toolbar title bar pin buttons"),
                  .live = true});
        v.choice("statusCapsule", m.statusCapsule, kStatusCapsuleNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Status capsule"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Frame rate, delay and connection method."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "fps latency statistics overlay"),
                  .live = true});
        v.boolean("phoneStatus", m.phoneStatus,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Phone status"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The phone's battery, temperature and CPU use."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "battery charge charging temperature heat cpu load usage "
                                                             "phone status overlay"),
                   .scope = Scope::Device,
                   .live = true});
        v.boolean("cameraGlow", m.cameraGlow,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Glow while the camera is locked"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Lights the edge of the picture while the camera is "
                                                                "locked, so a locked aim is visible at a glance."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "camera lock glow edge border outline orange frame"),
                   .group = Group::Window,
                   .live = true});
        v.boolean("screenOffWhileMirroring", m.screenOffWhileMirroring,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Turn the phone's screen off while mirroring"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The picture, touches and keys keep working."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "screen off dark sleep power saving turn off while "
                                                             "mirroring"),
                   .scope = Scope::Device,
                   .group = Group::Phone});
        v.boolean("wakeOnConnect", m.wakeOnConnect,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Turn the screen on when connecting"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "wake screen on light up unlock connect start power on"),
                   .scope = Scope::Device,
                   .group = Group::Phone});
        v.boolean("stayAwake", m.stayAwake,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Keep the phone awake while mirroring"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Only while the phone is charging, so long sessions "
                                                                "and tasks are not frozen by the screen turning off."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "stay awake keep awake screen on sleep long session "
                                                             "charging idle afk"),
                   .scope = Scope::Device,
                   .group = Group::Phone});
        v.boolean("showTouches", m.showTouches,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Show touches on the phone"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The phone draws a dot wherever it is touched; the "
                                                                "phone's own setting comes back when the session ends."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "show touches touch dots circles pointer tap display "
                                                             "recording tutorial"),
                   .scope = Scope::Device,
                   .group = Group::Phone,
                   .live = true});
        v.choice("closeWhileEditing", m.closeWhileEditing, kEditingCloseNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Closing while editing keys"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "close window edit editing key mapping exit leave ask "
                                                            "remember"),
                  .group = Group::Window,
                  .live = true});
        v.text("widgets", m.widgets, kMaxWidgetsLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Toolbar widgets"),
                .description = GS_TRANSLATE_NOOP("Settings", "Which widgets the mirror window's toolbar shows, in order."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "toolbar widgets buttons capsule customize order more"),
                .group = Group::Window,
                .live = true});
    }

    friend bool operator==(const Display&, const Display&) = default;
};

enum class SoundSource : std::uint8_t { System, Microphone };
inline constexpr std::array<std::string_view, 2> kSoundSourceNames{"system", "microphone"};

struct Audio {
    bool enabled = true;
    SoundSource source = SoundSource::System;
    bool phoneSound = false;
    std::int32_t bitrateKbps = 128;
    std::int32_t delayMs = 0;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("enabled", m.enabled,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Sound"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Android 11 and later."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "audio sound volume"),
                   .scope = Scope::Device});
        v.choice("source", m.source, kSoundSourceNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Sound source"),
                  .description = GS_TRANSLATE_NOOP("Settings", "The microphone records the sound around the phone, "
                                                               "such as your voice, instead of what the phone plays."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "microphone mic record voice audio source sound narrate"),
                  .scope = Scope::Device});
        v.boolean("phoneSound", m.phoneSound,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Play the sound on the phone too"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Android 13 and later. Apps that do not allow their "
                                                                "sound to be captured stay silent on this computer."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "phone speaker keep playing duplicate audio dup "
                                                             "device sound"),
                   .scope = Scope::Device});
        v.integer("bitrateKbps", m.bitrateKbps, 32, 512,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Sound bit rate"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "audio quality opus kbps"),
                   .scope = Scope::Device});
        v.integer("delayMs", m.delayMs, 0, 500,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Sound delay compensation"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Plays the sound this many milliseconds later, to line "
                                                               "it up with the picture when it runs ahead."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "audio sound delay sync lip latency alignment compensate"),
                   .scope = Scope::Device,
                   .live = true});
    }

    friend bool operator==(const Audio&, const Audio&) = default;
};

inline constexpr std::string_view kSystemSpeechEngine = "system";

struct Speech {
    static constexpr std::size_t kMaxEngineLength = 160;
    static constexpr std::size_t kMaxVoiceLength = 512;
    static constexpr std::size_t kMaxLanguageLength = 16;

    std::string engine = std::string(kSystemSpeechEngine);
    std::string voice;
    std::int32_t rate = 100;
    std::int32_t volume = 100;
    std::string listenEngine = std::string(kSystemSpeechEngine);
    std::string language;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("engine", m.engine, kMaxEngineLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Speech engine"),
                .keywords = GS_TRANSLATE_NOOP("Settings", "speech say read aloud voice tts text to speech engine"),
                .live = true});
        v.text("voice", m.voice, kMaxVoiceLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Voice"),
                .keywords = GS_TRANSLATE_NOOP("Settings", "speech voice read aloud tts"),
                .live = true});
        v.integer("rate", m.rate, 50, 200,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Speaking rate"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "speech rate speed fast slow tts"),
                   .live = true});
        v.integer("volume", m.volume, 0, 100,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Speaking volume"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "speech volume loud quiet tts"),
                   .live = true});
        v.text("listenEngine", m.listenEngine, kMaxEngineLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Voice command engine"),
                .keywords = GS_TRANSLATE_NOOP("Settings", "speech listen voice command recognition microphone "
                                                          "engine"),
                .live = true});
        v.text("language", m.language, kMaxLanguageLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Voice command language"),
                .keywords = GS_TRANSLATE_NOOP("Settings", "speech listen voice command language chinese english"),
                .live = true});
    }

    friend bool operator==(const Speech&, const Speech&) = default;
};

struct Keymap {
    bool autoProfile = true;
    bool hints = true;
    std::int32_t hintOpacity = 70;
    bool hintIntro = true;
    std::int32_t hintIntroMs = 3000;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("autoProfile", m.autoProfile,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Switch profiles with the game"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Uses the profile linked to the game in front."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "keymap profile automatic game app switch"),
                   .live = true});
        v.boolean("hints", m.hints,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Show key hints"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Overlays the keys of the current profile on the "
                                                               "mirror window's picture."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "keymap overlay labels keys show"),
                   .group = Group::Window,
                   .live = true});
        v.integer("hintOpacity", m.hintOpacity, 10, 100,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Opacity"),
                   .description = GS_TRANSLATE_NOOP("Settings", "After the hints fade."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "keymap hint transparency opacity fade"),
                   .group = Group::Window,
                   .live = true});
        v.boolean("hintIntro", m.hintIntro,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Show in full when the profile changes"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "keymap hint fade start"),
                   .group = Group::Window,
                   .live = true});
        v.integer("hintIntroMs", m.hintIntroMs, 500, 10'000,
                  {.title = GS_TRANSLATE_NOOP("Settings", "How long to show in full"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "keymap hint fade duration seconds"),
                   .group = Group::Window,
                   .live = true});
    }

    friend bool operator==(const Keymap&, const Keymap&) = default;
};

enum class TouchMethod : std::uint8_t { Inject, Uhid, Aoa, None };
inline constexpr std::array<std::string_view, 4> kTouchMethodNames{"inject", "uhid", "aoa", "none"};

struct Touch {
    static constexpr std::size_t kMaxExtensionLength = 64 + 1 + 64;
    static constexpr std::size_t kMaxDeviceLength = 512;

    TouchMethod method = TouchMethod::Inject;
    std::string extension;
    std::string device;
    std::int32_t rateHz = 0;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("method", m.method, kTouchMethodNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Touch method"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Applies the next time the phone connects."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "touch uhid inject injection multitouch fingers hid aoa "
                                                            "usb otg accessory winusb zadig driver none no touch "
                                                            "view only"),
                  .scope = Scope::Device});
        v.text("extension", m.extension, kMaxExtensionLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Touch method from an extension"),
                .description = GS_TRANSLATE_NOOP("Settings", "Applies the next time the phone connects."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "touch extension dll native box board method"),
                .scope = Scope::Device});
        v.text("device", m.device, kMaxDeviceLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Device for the touch method"),
                .description = GS_TRANSLATE_NOOP("Settings", "Applies the next time the phone connects."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "touch device serial usb hid bluetooth box port"),
                .scope = Scope::Device});
        v.integer("rateHz", m.rateHz, 0, 1000,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Touch send rate"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Automatic is twice the screen's refresh rate."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "touch send rate frequency hz moves latency aim camera "
                                                             "smooth polling"),
                   .scope = Scope::Device,
                   .live = true});
    }

    friend bool operator==(const Touch&, const Touch&) = default;
};

enum class PictureSource : std::uint8_t { Phone, Capture, None };
inline constexpr std::array<std::string_view, 3> kPictureSourceNames{"phone", "capture", "none"};

struct Picture {
    PictureSource source = PictureSource::Phone;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("source", m.source, kPictureSourceNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Picture source"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Applies the next time the phone is mirrored."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "picture source capture card hdmi screen mirror none no "
                                                            "picture"),
                  .scope = Scope::Device});
    }

    friend bool operator==(const Picture&, const Picture&) = default;
};

enum class RecordingContainer : std::uint8_t { Mp4, Mkv };
inline constexpr std::array<std::string_view, 2> kRecordingContainerNames{"mp4", "mkv"};

enum class RecordingLimit : std::uint8_t { Off, M5, M10, M30, M60, Custom };
inline constexpr std::array<std::string_view, 6> kRecordingLimitNames{"off", "5", "10", "30", "60", "custom"};

struct Capture {
    static constexpr std::size_t kMaxFolderLength = 1024;
    static constexpr std::int64_t kLongestLimitMinutes = 1440;

    std::string folder;
    RecordingContainer container = RecordingContainer::Mp4;
    RecordingLimit limit = RecordingLimit::Off;
    std::int32_t limitMinutes = 15;
    bool soundOnly = false;
    bool operations = true;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("folder", m.folder, kMaxFolderLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Recording location"),
                .description = GS_TRANSLATE_NOOP("Settings", "Empty uses GameScrcpy in your Videos folder."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "recording record video folder location save path mp4"),
                .live = true});
        v.choice("container", m.container, kRecordingContainerNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Recording format"),
                  .description = GS_TRANSLATE_NOOP("Settings", "MKV keeps a recording readable even if the program or "
                                                               "the computer stops in the middle of it."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "recording format container mkv matroska mp4 video file"),
                  .live = true});
        v.boolean("soundOnly", m.soundOnly,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Record only the sound"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Leaves the picture out of the recording; needs a "
                                                                "session with sound."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "recording sound only audio no picture music"),
                   .live = true});
        v.choice("limit", m.limit, kRecordingLimitNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Stop recording after"),
                  .description = GS_TRANSLATE_NOOP("Settings", "A recording that reaches this length stops and says "
                                                               "why."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "recording stop limit minutes duration length time limit"),
                  .live = true});
        v.integer("limitMinutes", m.limitMinutes, 1, kLongestLimitMinutes,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Minutes until the recording stops"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Used when the length above is Custom."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "recording limit custom minutes length duration"),
                   .live = true});
        v.boolean("operations", m.operations,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Record touches and keys with the picture"),
                   .description = GS_TRANSLATE_NOOP("Settings", "A recording then replays as a session file: the "
                                                                "logic can be tried against it, and it keeps exactly "
                                                                "where each touch and key went."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "recording operations touches keys input replay session "
                                                             "try logic"),
                   .live = true});
    }

    friend bool operator==(const Capture&, const Capture&) = default;
};

[[nodiscard]] std::int32_t recordingLimitMinutes(const Capture& capture);

struct Screenshots {
    static constexpr std::size_t kMaxFolderLength = 1024;

    std::string folder;
    bool copyToClipboard = false;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("folder", m.folder, kMaxFolderLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Screenshot location"),
                .description = GS_TRANSLATE_NOOP("Settings", "Empty uses GameScrcpy in your Pictures folder."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "screenshot picture image png folder location save path"),
                .live = true});
        v.boolean("copyToClipboard", m.copyToClipboard,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Copy screenshots to the clipboard"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "screenshot copy clipboard paste image png"),
                   .live = true});
    }

    friend bool operator==(const Screenshots&, const Screenshots&) = default;
};

enum class TaskRecordKeep : std::uint8_t { Days, Runs, Forever };
inline constexpr std::array<std::string_view, 3> kTaskRecordKeepNames{"days", "runs", "forever"};
inline constexpr std::array<std::int64_t, 3> kTaskRecordKeepDayChoices{7, 30, 90};

struct TaskRecordRetention {
    static constexpr std::int64_t kLongestKeepDays = 3650;
    static constexpr std::int64_t kMostKeptRuns = 1000;

    TaskRecordKeep keep = TaskRecordKeep::Days;
    std::int64_t keepDays = 30;
    std::int64_t keepRuns = 100;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("keep", m.keep, kTaskRecordKeepNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Keep task run records for"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Each run of a task keeps its steps and a picture of "
                                                               "each step. Older records are removed when GameScrcpy "
                                                               "starts, unless they are kept forever."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "task run record history keep days expiry steps pictures "
                                                            "disk forever"),
                  .live = true});
        v.integer("keepDays", m.keepDays, 1, kLongestKeepDays,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Days to keep task run records"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Used when they are kept by time."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "task run record days keep expiry history"),
                   .live = true});
        v.integer("keepRuns", m.keepRuns, 1, kMostKeptRuns,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Runs to keep for each task"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Used when they are kept by count."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "task run record count keep runs history"),
                   .live = true});
    }

    friend bool operator==(const TaskRecordRetention&, const TaskRecordRetention&) = default;
};

struct Files {
    static constexpr std::size_t kMaxFolderLength = 256;
    static constexpr std::string_view kDefaultPushFolder = "/sdcard/Download";

    std::string pushFolder = std::string(kDefaultPushFolder);

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("pushFolder", m.pushFolder, kMaxFolderLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Folder on the phone for files sent from this computer"),
                .description = GS_TRANSLATE_NOOP("Settings", "Files dropped on a mirror window or sent to several "
                                                            "phones at once go here. Uploads in Files go to the folder "
                                                            "you have open."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "push upload send folder destination sdcard download drop "
                                                          "transfer"),
                .live = true});
    }

    friend bool operator==(const Files&, const Files&) = default;
};

struct TrashSettings {
    static constexpr std::int32_t kDefaultKeepDays = 30;
    static constexpr std::int32_t kLongestKeepDays = 3650;

    std::int32_t keepDays = kDefaultKeepDays;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.integer("keepDays", m.keepDays, 0, kLongestKeepDays,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Keep deleted profiles, tasks and recordings for"),
                   .description = GS_TRANSLATE_NOOP("Settings", "They wait in Recently deleted for this many days "
                                                                "before they are removed for good. Zero keeps them "
                                                                "until you empty Recently deleted."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "trash recently deleted recycle bin restore undo keep "
                                                             "days"),
                   .live = true});
    }

    friend bool operator==(const TrashSettings&, const TrashSettings&) = default;
};

struct FileBrowser {
    static constexpr std::size_t kMaxFolderLength = 256;

    std::string folder;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("folder", m.folder, kMaxFolderLength);
    }

    friend bool operator==(const FileBrowser&, const FileBrowser&) = default;
};

struct Companion {
    bool cursor = false;
    bool ime = true;
    bool hints = false;
    std::int32_t hintOpacity = 60;
    bool autoConnect = true;
    CursorSize cursorSize = CursorSize::Medium;
    CursorStyle cursorStyle = CursorStyle::Arrow;
    HintBar hintBar = HintBar::Bottom;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("cursor", m.cursor,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Show the cursor on the phone"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Uses GameScrcpy Companion on the phone."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "cursor pointer mouse arrow companion overlay phone"),
                   .scope = Scope::Device,
                   .live = true});
        v.boolean("ime", m.ime,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Type with this computer's keyboard"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Uses GameScrcpy Companion on the phone."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "keyboard typing input method ime chat text chinese "
                                                             "companion"),
                   .scope = Scope::Device,
                   .live = true});
        v.boolean("hints", m.hints,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Show key hints on the phone"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "key hints keymap overlay labels phone companion"),
                   .scope = Scope::Device,
                   .live = true});
        v.integer("hintOpacity", m.hintOpacity, 10, 100,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Opacity of the key hints on the phone"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "key hints opacity transparency fade phone companion"),
                   .scope = Scope::Device,
                   .live = true});
        v.boolean("autoConnect", m.autoConnect,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Connect again by itself over Wi-Fi"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Uses GameScrcpy Companion on the phone."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "auto connect reconnect wifi lan wireless pair companion "
                                                             "phone"),
                   .scope = Scope::Device,
                   .live = true});
        v.choice("cursorSize", m.cursorSize, kCursorSizeNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Size of the cursor on the phone"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "cursor pointer arrow size small medium large companion"),
                  .scope = Scope::Device,
                  .live = true});
        v.choice("cursorStyle", m.cursorStyle, kCursorStyleNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Look of the cursor on the phone"),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "cursor pointer arrow dot look style companion"),
                  .scope = Scope::Device,
                  .live = true});
        v.choice("hintBar", m.hintBar, kHintBarNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Where the typing hint sits on the phone"),
                  .description = GS_TRANSLATE_NOOP("Settings", "At the top it needs Display over other apps."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "typing hint bar keyboard input method top bottom companion"),
                  .scope = Scope::Device,
                  .live = true});
    }

    friend bool operator==(const Companion&, const Companion&) = default;
};

struct WindowPlacement {
    static constexpr std::int64_t kLimit = 100'000;

    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    bool maximized = false;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.integer("x", m.x, -kLimit, kLimit);
        v.integer("y", m.y, -kLimit, kLimit);
        v.integer("width", m.width, 0, kLimit);
        v.integer("height", m.height, 0, kLimit);
        v.boolean("maximized", m.maximized);
    }

    friend bool operator==(const WindowPlacement&, const WindowPlacement&) = default;
};

struct RecentConnection {
    static constexpr std::size_t kMaxNameLength = 256;
    static constexpr std::int64_t kMaxTime = std::int64_t{1} << 40;

    std::string name;
    std::int64_t lastUsed = 0;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("name", m.name, kMaxNameLength);
        v.integer("lastUsed", m.lastUsed, 0, kMaxTime);
    }

    friend bool operator==(const RecentConnection&, const RecentConnection&) = default;
};

struct Wireless {
    static constexpr std::size_t kMaxRecent = 8;
    static constexpr std::size_t kMaxAddressLength = 128;

    bool collapsed = false;
    std::map<std::string, RecentConnection, std::less<>> recent;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("collapsed", m.collapsed);
        v.map("recent", m.recent, kMaxAddressLength);
    }

    friend bool operator==(const Wireless&, const Wireless&) = default;
};

struct OtherVideo {
    bool expanded = false;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("expanded", m.expanded);
    }

    friend bool operator==(const OtherVideo&, const OtherVideo&) = default;
};

void rememberConnection(Wireless& wireless, const std::string& address, std::int64_t now);

inline constexpr std::size_t kMaxCommandIdLength = 64;
inline constexpr std::size_t kMaxFolderPurposeLength = 32;
inline constexpr std::size_t kMaxFolderLength = 1024;

struct Palette {
    static constexpr std::size_t kMaxRecent = 8;

    std::vector<std::string> recent;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.textList("recent", m.recent, kMaxRecent, kMaxCommandIdLength);
    }

    friend bool operator==(const Palette&, const Palette&) = default;
};

struct Hints {
    static constexpr std::size_t kMaxCrashLength = 64;
    static constexpr std::size_t kMaxDisclaimerVersionLength = 32;
    static constexpr std::size_t kMaxTours = 64;
    static constexpr std::size_t kMaxTourNameLength = 112;
    static constexpr std::int32_t kMaxLaunches = 1'000'000'000;
    static constexpr std::int32_t kMaxWelcomeLater = 2;

    bool mirrorToolbar = false;
    bool setupGuide = false;
    std::int32_t disclaimer = 0;
    std::string disclaimerVersion;
    std::string crashNotice;
    std::vector<std::string> tours;
    std::int32_t launches = 0;
    std::int32_t sponsorAsked = 0;
    std::int32_t welcomeLater = 0;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("mirrorToolbar", m.mirrorToolbar);
        v.boolean("setupGuide", m.setupGuide);
        v.integer("disclaimer", m.disclaimer, 0, 1);
        v.text("disclaimerVersion", m.disclaimerVersion, kMaxDisclaimerVersionLength);
        v.text("crashNotice", m.crashNotice, kMaxCrashLength);
        v.textList("tours", m.tours, kMaxTours, kMaxTourNameLength);
        v.integer("launches", m.launches, 0, kMaxLaunches);
        v.integer("sponsorAsked", m.sponsorAsked, 0, kMaxLaunches);
        v.integer("welcomeLater", m.welcomeLater, 0, kMaxWelcomeLater);
    }

    friend bool operator==(const Hints&, const Hints&) = default;
};

enum class McpApproval : std::uint8_t { Run, Ask };
inline constexpr std::array<std::string_view, 2> kMcpApprovalNames{"run", "ask"};

struct Mcp {
    bool enabled = false;
    McpApproval approval = McpApproval::Run;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("enabled", m.enabled,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Allow AI to connect through MCP"),
                   .description = GS_TRANSLATE_NOOP("Settings", "For AI clients on this computer, such as Claude Desktop or Cursor."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "mcp ai assistant agent claude cursor model llm"),
                   .live = true});
        v.choice("approval", m.approval, kMcpApprovalNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Approval lasts"),
                  .description = GS_TRANSLATE_NOOP("Settings", "An approval holds until GameScrcpy closes, or every connection asks again."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "mcp ai client approve allow permission remember session forever"),
                  .live = true});
    }

    friend bool operator==(const Mcp&, const Mcp&) = default;
};

enum class AiService : std::uint8_t { OpenAi, Anthropic, OpenAiResponses, Extension };
inline constexpr std::array<std::string_view, 4> kAiServiceNames{"openai", "anthropic", "openaiResponses",
                                                                 "extension"};
inline constexpr std::string_view kOpenAiAddress = "https://api.openai.com/v1";
inline constexpr std::string_view kAnthropicAddress = "https://api.anthropic.com";

enum class AiEffort : std::uint8_t { Automatic, Minimal, Low, Medium, High, ExtraHigh, Max };
inline constexpr std::array<std::string_view, 7> kAiEffortNames{"auto", "minimal", "low", "medium", "high",
                                                                "xhigh", "max"};

struct AiEndpoint {
    static constexpr std::size_t kMaxAddressLength = 2048;
    static constexpr std::size_t kMaxModelLength = 256;

    std::string address;
    std::string model;
    bool thinking = false;
    AiEffort effort = AiEffort::Automatic;
    bool longContext = false;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("address", m.address, kMaxAddressLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Address"),
                .description = GS_TRANSLATE_NOOP("Settings", "Empty uses the service's own address."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant address url endpoint base api server ollama "
                                                          "proxy"),
                .live = true});
        v.text("model", m.model, kMaxModelLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Model"),
                .description = GS_TRANSLATE_NOOP("Settings", "Such as gpt-4.1, deepseek-chat or qwen-plus."),
                .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant model name gpt claude deepseek qwen kimi "
                                                          "llama"),
                .live = true});
        v.boolean("thinking", m.thinking,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Deep thinking"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Slower, and uses more of your quota."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant think thinking reasoning claude qwen "
                                                             "openai slow quota"),
                   .live = true});
        v.choice("effort", m.effort, kAiEffortNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Reasoning effort"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Higher is slower and uses more of your quota."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant reasoning effort strength minimal low "
                                                            "medium high xhigh max think gpt claude "
                                                            "deepseek"),
                  .live = true});
        v.boolean("longContext", m.longContext,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Long context"),
                   .description = GS_TRANSLATE_NOOP("Settings", "A million tokens where the model offers it; costs more."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant long context max million tokens 1m "
                                                             "claude sonnet"),
                   .live = true});
    }

    friend bool operator==(const AiEndpoint&, const AiEndpoint&) = default;
};

struct AiExtensionService {
    static constexpr std::size_t kMaxProviderLength = 160;
    static constexpr std::size_t kMaxModelLength = AiEndpoint::kMaxModelLength;

    std::string provider;
    std::string model;
    bool thinking = false;
    AiEffort effort = AiEffort::Automatic;
    bool longContext = false;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("provider", m.provider, kMaxProviderLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "AI provider"),
                .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant provider extension model service plugin"),
                .live = true});
        v.text("model", m.model, kMaxModelLength,
               {.title = GS_TRANSLATE_NOOP("Settings", "Model"),
                .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant model name extension provider"),
                .live = true});
        v.boolean("thinking", m.thinking,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Deep thinking"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Slower, and uses more of your quota."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant think thinking reasoning claude qwen "
                                                             "openai slow quota"),
                   .live = true});
        v.choice("effort", m.effort, kAiEffortNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Reasoning effort"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Higher is slower and uses more of your quota."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant reasoning effort strength minimal low "
                                                            "medium high xhigh max think gpt claude "
                                                            "deepseek"),
                  .live = true});
        v.boolean("longContext", m.longContext,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Long context"),
                   .description = GS_TRANSLATE_NOOP("Settings", "A million tokens where the model offers it; costs more."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant long context max million tokens 1m "
                                                             "claude sonnet"),
                   .live = true});
    }

    friend bool operator==(const AiExtensionService&, const AiExtensionService&) = default;
};

struct Assistant {
    AiService service = AiService::OpenAi;
    AiEndpoint openai;
    AiEndpoint anthropic;
    AiEndpoint openaiResponses;
    AiExtensionService extension;
    bool explain = true;
    bool scripts = false;
    bool bubble = true;
    bool mirrorBubble = false;
    bool readTools = true;
    bool askBeforeChanges = true;
    bool phoneTools = false;
    bool separateWindow = false;
    bool windowOnTop = false;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("service", m.service, kAiServiceNames,
                 {.title = GS_TRANSLATE_NOOP("Settings", "Model service"),
                  .description = GS_TRANSLATE_NOOP("Settings", "Compatible with OpenAI also covers DeepSeek, Qwen, Kimi and Ollama."),
                  .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant llm chat model service openai anthropic "
                                                            "claude deepseek qwen kimi ollama api key"),
                  .live = true});
        v.object("openai", m.openai, Page::Assistant, Group::Ai);
        v.object("anthropic", m.anthropic, Page::Assistant, Group::Ai);
        v.object("openaiResponses", m.openaiResponses, Page::Assistant, Group::Ai);
        v.object("extension", m.extension, Page::Assistant, Group::Ai);
        v.boolean("explain", m.explain,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Explain what is sent"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant privacy data sent disclosure"),
                   .live = true});
        v.boolean("scripts", m.scripts,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Let logic call AI"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Each call spends your quota."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai logic script ask question picture quota api model "
                                                             "llm"),
                   .live = true});
        v.boolean("bubble", m.bubble,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Assistant bubble"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The round button at the bottom right of each window."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant bubble chat corner button helper"),
                   .live = true});
        v.boolean("mirrorBubble", m.mirrorBubble,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Bubble in mirror windows"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant bubble mirror window picture frame"),
                   .live = true});
        v.boolean("readTools", m.readTools,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Read-only tools run without asking"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Reading a profile, a log, a picture or the help "
                                                                "changes nothing."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant permission tools reading screenshot help "
                                                             "profile log"),
                   .live = true});
        v.boolean("askBeforeChanges", m.askBeforeChanges,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Ask before it changes anything"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Files, keys, settings and blueprints wait for your "
                                                                "Allow in the conversation; the change can be undone."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant permission confirm allow change file key "
                                                             "setting blueprint undo"),
                   .live = true});
        v.boolean("phoneTools", m.phoneTools,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Let it act on the phone"),
                   .description = GS_TRANSLATE_NOOP("Settings", "Taps, swipes, keys and recordings run straight away, "
                                                                "are shown in the conversation, and can be stopped "
                                                                "there at any time."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant permission phone tap swipe key run script "
                                                             "recording act"),
                   .live = true});
        v.boolean("separateWindow", m.separateWindow,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Open in its own window"),
                   .description = GS_TRANSLATE_NOOP("Settings", "The assistant takes a window of its own, with the "
                                                                "conversations on the left. The button in the corner "
                                                                "of each window stays."),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant window separate own chat conversations"),
                   .live = true});
        v.boolean("windowOnTop", m.windowOnTop,
                  {.title = GS_TRANSLATE_NOOP("Settings", "Keep the assistant window on top"),
                   .keywords = GS_TRANSLATE_NOOP("Settings", "ai assistant window on top always above pin"),
                   .live = true});
    }

    friend bool operator==(const Assistant&, const Assistant&) = default;
};

using Scalar = std::variant<bool, std::int64_t, double, std::string>;
using Scalars = std::map<std::string, Scalar, std::less<>>;

inline constexpr std::size_t kMaxExtensionIdLength = 64;
inline constexpr std::size_t kMaxExtensionKeyLength = 64;
inline constexpr std::size_t kMaxExtensionTextCharacters = 4096;
inline constexpr std::size_t kMaxExtensionTextLength = 4 * kMaxExtensionTextCharacters;

struct GlobalAddOn {
    static constexpr std::size_t kMaxParamsLength = 16 * 1024;

    bool on = false;
    std::string params;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("on", m.on);
        v.text("params", m.params, kMaxParamsLength);
    }

    friend bool operator==(const GlobalAddOn&, const GlobalAddOn&) = default;
};

struct ExtensionState {
    static constexpr std::size_t kMaxVersionLength = 64;
    static constexpr std::size_t kMaxGranted = 32;
    static constexpr std::size_t kMaxPermissionLength = 64;

    bool enabled = false;
    std::string version;
    std::vector<std::string> granted;
    Scalars values;
    std::map<std::string, GlobalAddOn, std::less<>> addOns;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.boolean("enabled", m.enabled);
        v.text("version", m.version, kMaxVersionLength);
        v.textList("granted", m.granted, kMaxGranted, kMaxPermissionLength);
        v.scalars("values", m.values, kMaxExtensionKeyLength, kMaxExtensionTextLength);
        v.map("addOns", m.addOns, kMaxExtensionKeyLength);
    }

    friend bool operator==(const ExtensionState&, const ExtensionState&) = default;
};

using ExtensionStates = std::map<std::string, ExtensionState, std::less<>>;

struct Settings {
    static constexpr std::size_t kMaxCommandIdLength = settings::kMaxCommandIdLength;
    static constexpr std::size_t kMaxKeysLength = 64;

    General general;
    Tray tray;
    Connections connections;
    Updates updates;
    Appearance appearance;
    Video video;
    IndependentDisplay independentDisplay;
    Display display;
    Audio audio;
    Speech speech;
    Keymap keymap;
    Touch touch;
    Picture picture;
    Capture capture;
    Screenshots screenshots;
    TaskRecordRetention taskRecords;
    Files files;
    Companion companion;
    WindowPlacement hubWindow;
    WindowPlacement assistantWindow;
    WindowPlacement adbConsoleWindow;
    Wireless wireless;
    OtherVideo otherVideo;
    FileBrowser fileBrowser;
    Palette palette;
    std::map<std::string, std::string, std::less<>> folders;
    Hints hints;
    std::map<std::string, std::string, std::less<>> shortcuts;
    std::vector<std::string> globalShortcuts;
    ExtensionStates extensions;
    Mcp mcp;
    Assistant assistant;
    NoticeSwitches noticeSwitches;
    TrashSettings trash;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.constantText("format", kFormat);
        v.constantInteger("version", kVersion);
        v.object("general", m.general, Page::Appearance, Group::Appearance);
        v.object("tray", m.tray, Page::General, Group::Startup);
        v.object("connections", m.connections, Page::General, Group::Phone);
        v.object("updates", m.updates, Page::General, Group::Startup);
        v.object("appearance", m.appearance, Page::Appearance, Group::Appearance);
        v.object("video", m.video, Page::Video, Group::Video);
        v.object("independentDisplay", m.independentDisplay, Page::Video, Group::Video);
        v.object("display", m.display, Page::Video, Group::Window);
        v.object("audio", m.audio, Page::Audio, Group::Audio);
        v.object("speech", m.speech, Page::Audio, Group::Audio);
        v.object("keymap", m.keymap, Page::Input, Group::Input);
        v.object("touch", m.touch, Page::Input, Group::Input);
        v.object("picture", m.picture, Page::Input, Group::Input);
        v.object("capture", m.capture, Page::Video, Group::Recording);
        v.object("screenshots", m.screenshots, Page::Video, Group::Recording);
        v.object("taskHistory", m.taskRecords, Page::Video, Group::Recording);
        v.object("files", m.files, Page::General, Group::Phone);
        v.object("companion", m.companion, Page::Input, Group::Input);
        v.object("hubWindow", m.hubWindow);
        v.object("assistantWindow", m.assistantWindow);
        v.object("adbConsoleWindow", m.adbConsoleWindow);
        v.object("wireless", m.wireless);
        v.object("otherVideo", m.otherVideo);
        v.object("fileBrowser", m.fileBrowser);
        v.object("palette", m.palette);
        v.textMap("folders", m.folders, kMaxFolderPurposeLength, kMaxFolderLength);
        v.object("hints", m.hints);
        v.textMap("shortcuts", m.shortcuts, kMaxCommandIdLength, kMaxKeysLength);
        v.textList("globalShortcuts", m.globalShortcuts, kMaxCommandIdLength, kMaxCommandIdLength);
        v.map("extensions", m.extensions, kMaxExtensionIdLength);
        v.object("mcp", m.mcp, Page::Ai, Group::Mcp);
        v.object("assistant", m.assistant, Page::Assistant, Group::Ai);
        v.object("notifications", m.noticeSwitches, Page::General, Group::Startup);
        v.object("trash", m.trash, Page::General, Group::Startup);
    }

    friend bool operator==(const Settings&, const Settings&) = default;
};

enum class Kind : std::uint8_t { Choice, Integer, Boolean, Text };

using Value = std::variant<bool, std::int64_t, std::string>;

struct Entry {
    std::string path;
    Page page = Page::None;
    Group group = Group::None;
    Kind kind = Kind::Boolean;
    Facets facets;
    std::vector<std::string_view> choices;
    std::int64_t min = 0;
    std::int64_t max = 0;
    std::size_t maxLength = 0;
    Value defaultValue;
};

[[nodiscard]] const std::vector<Entry>& catalog();
[[nodiscard]] const Entry* findSetting(std::string_view path);
[[nodiscard]] std::optional<Value> valueOf(const Settings& settings, std::string_view path);
[[nodiscard]] bool assign(Settings& settings, std::string_view path, const Value& value);

inline constexpr std::array<Group, 13> kGroups{Group::Video,      Group::Window,    Group::Audio,    Group::Input,
                                               Group::Shortcuts,  Group::Phone,     Group::Recording,
                                               Group::Ai,         Group::Mcp,       Group::Appearance,
                                               Group::Startup,    Group::Extensions, Group::About};

[[nodiscard]] std::string_view groupName(Group group) noexcept;
[[nodiscard]] std::string_view groupTitle(Group group) noexcept;

inline constexpr std::string_view kDevicesFormat = "gamescrcpy.devices";
inline constexpr int kDevicesVersion = 1;

enum class Transport : std::uint8_t { AdbTunnel, WifiDirect, Auto, Default };
inline constexpr std::array<std::string_view, 4> kTransportNames{"adbTunnel", "wifiDirect", "auto", "default"};

struct DeviceExtension {
    Scalars values;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.scalars("values", m.values, kMaxExtensionKeyLength, kMaxExtensionTextLength);
    }

    friend bool operator==(const DeviceExtension&, const DeviceExtension&) = default;
};

enum class LinkWay : std::uint8_t { None, Usb, Wireless, Direct };
inline constexpr std::array<std::string_view, 4> kLinkWayNames{"none", "usb", "wireless", "direct"};

enum class ControlOrientation : std::uint8_t { Profile, Portrait, LandscapeLeft, LandscapeRight };
inline constexpr std::array<std::string_view, 4> kControlOrientationNames{"profile", "portrait", "landscapeLeft",
                                                                          "landscapeRight"};

enum class CaptureLandscape : std::uint8_t { Left, Right };
inline constexpr std::array<std::string_view, 2> kCaptureLandscapeNames{"left", "right"};

enum class CaptureKind : std::uint8_t { Automatic, CaptureCard, NotCaptureCard };
inline constexpr std::array<std::string_view, 3> kCaptureKindNames{"automatic", "captureCard", "notCaptureCard"};

struct CaptureSettings {
    static constexpr std::size_t kMaxTouchLength = 4 + 64 + 1 + 64 + 1 + 64;
    static constexpr std::size_t kMaxPhoneLength = 128;
    static constexpr std::size_t kMaxFormatLength = 64;
    static constexpr std::size_t kMaxNameLength = 512;
    static constexpr std::int64_t kCropScale = 10000;

    std::string touch = "none";
    std::string aoaPhone;
    std::string format;
    bool sound = true;
    CaptureLandscape landscape = CaptureLandscape::Left;
    std::int32_t cropX = 0;
    std::int32_t cropY = 0;
    std::int32_t cropWidth = 0;
    std::int32_t cropHeight = 0;
    CaptureKind kind = CaptureKind::Automatic;
    std::string phone;
    bool hiddenFromDevices = false;
    std::string hiddenName;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.text("touch", m.touch, kMaxTouchLength);
        v.text("aoaPhone", m.aoaPhone, kMaxPhoneLength);
        v.text("format", m.format, kMaxFormatLength);
        v.boolean("sound", m.sound);
        v.choice("landscape", m.landscape, kCaptureLandscapeNames);
        v.integer("cropX", m.cropX, 0, kCropScale);
        v.integer("cropY", m.cropY, 0, kCropScale);
        v.integer("cropWidth", m.cropWidth, 0, kCropScale);
        v.integer("cropHeight", m.cropHeight, 0, kCropScale);
        v.choice("kind", m.kind, kCaptureKindNames);
        v.text("phone", m.phone, kMaxPhoneLength);
        v.boolean("hiddenFromDevices", m.hiddenFromDevices);
        v.text("hiddenName", m.hiddenName, kMaxNameLength);
    }

    friend bool operator==(const CaptureSettings&, const CaptureSettings&) = default;
};

struct DeviceSettings {
    static constexpr std::size_t kMaxProfileIdLength = 128;
    static constexpr std::size_t kMaxPackageLength = 255;
    static constexpr std::size_t kMaxClosedStarts = 256;
    static constexpr std::int64_t kMaxScreenSide = 16384;
    static constexpr std::size_t kMaxCompanionHex = 64;
    static constexpr std::size_t kMaxCompanionSecret = 2048;
    static constexpr std::size_t kMaxFrameTaps = 64;
    static constexpr std::size_t kMaxFrameTapLength = 129;
    static constexpr std::size_t kMaxUsbSerialLength = 128;
    static constexpr std::size_t kMaxAddressLength = 128;
    static constexpr std::int64_t kMaxTime = std::int64_t{1} << 40;

    Transport transport = Transport::Default;
    std::string profile;
    std::map<std::string, std::string, std::less<>> apps;
    std::vector<std::string> closedStarts;
    std::map<std::string, Value, std::less<>> overrides;
    std::map<std::string, DeviceExtension, std::less<>> extensions;
    ControlOrientation controlOrientation = ControlOrientation::Profile;
    std::int32_t screenWidth = 0;
    std::int32_t screenHeight = 0;
    std::string companionPhone;
    std::string companionKey;
    std::string companionPc;
    std::string usbSerial;
    CaptureSettings capture;
    std::vector<std::string> frameTaps;
    LinkWay lastLink = LinkWay::None;
    std::int64_t lastConnected = 0;
    std::string lastAddress;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.choice("transport", m.transport, kTransportNames);
        v.text("profile", m.profile, kMaxProfileIdLength);
        v.textMap("apps", m.apps, kMaxPackageLength, kMaxProfileIdLength);
        v.textList("closedStarts", m.closedStarts, kMaxClosedStarts, kMaxPackageLength);
        v.overrides("overrides", m.overrides);
        v.map("extensions", m.extensions, kMaxExtensionIdLength);
        v.choice("controlOrientation", m.controlOrientation, kControlOrientationNames);
        v.integer("screenWidth", m.screenWidth, 0, kMaxScreenSide);
        v.integer("screenHeight", m.screenHeight, 0, kMaxScreenSide);
        v.text("companionPhone", m.companionPhone, kMaxCompanionHex);
        v.text("companionKey", m.companionKey, kMaxCompanionSecret);
        v.text("companionPc", m.companionPc, kMaxCompanionHex);
        v.text("usbSerial", m.usbSerial, kMaxUsbSerialLength);
        v.object("capture", m.capture);
        v.textList("frameTaps", m.frameTaps, kMaxFrameTaps, kMaxFrameTapLength);
        v.choice("lastLink", m.lastLink, kLinkWayNames);
        v.integer("lastConnected", m.lastConnected, 0, kMaxTime);
        v.text("lastAddress", m.lastAddress, kMaxAddressLength);
    }

    friend bool operator==(const DeviceSettings&, const DeviceSettings&) = default;
};

struct RejectedOverride {
    enum class Why : std::uint8_t { Unknown, NotForDevice, BadValue };

    std::string path;
    Why why = Why::Unknown;

    friend bool operator==(const RejectedOverride&, const RejectedOverride&) = default;
};

using DeviceMap = std::map<std::string, DeviceSettings, std::less<>>;

[[nodiscard]] std::string deviceIdForUsbSerial(const DeviceMap& devices, std::string_view usbSerial);

[[nodiscard]] std::vector<RejectedOverride> rejectedOverrides(const DeviceSettings& device);
[[nodiscard]] Settings effectiveSettings(const Settings& global, const DeviceSettings& device,
                                         std::vector<RejectedOverride>* rejected = nullptr);
[[nodiscard]] bool setOverride(DeviceSettings& device, std::string_view path, const Value& value);
bool clearOverride(DeviceSettings& device, std::string_view path);
bool rememberClosedStart(DeviceSettings& device, std::string_view package);
[[nodiscard]] bool forgetProfile(DeviceSettings& device, std::string_view profile);

struct Devices {
    static constexpr std::size_t kMaxIdLength = 256;

    DeviceMap byId;

    template <typename V, typename Self>
    static void visit(V& v, Self& m)
    {
        v.constantText("format", kDevicesFormat);
        v.constantInteger("version", kDevicesVersion);
        v.map("devices", m.byId, kMaxIdLength);
    }

    friend bool operator==(const Devices&, const Devices&) = default;
};

enum class Severity : std::uint8_t { Error, Warning };

enum class Problem : std::uint8_t {
    TooLarge,
    MalformedJson,
    WrongFormat,
    WrongVersion,
    WrongType,
    OutOfRange,
    UnknownName,
    UnknownField,
};

struct Diagnostic {
    Severity severity = Severity::Error;
    Problem problem = Problem::WrongType;
    std::string path;
    std::string detail;

    friend bool operator==(const Diagnostic&, const Diagnostic&) = default;
};

template <typename Document>
struct Loaded {
    Document document;
    std::vector<Diagnostic> diagnostics;
    bool usable = true;
    bool newer = false;
};

template <typename Document>
[[nodiscard]] Loaded<Document> load(std::string_view json);

template <typename Document>
[[nodiscard]] std::string save(const Document& document);

[[nodiscard]] std::string_view problemName(Problem problem) noexcept;

}
