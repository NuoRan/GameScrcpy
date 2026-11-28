#include "ControlChannel.h"
#include "Settings.h"
#include "SettingsCatalog.h"

#include <doctest/doctest.h>

#include <QMetaObject>
#include <QMetaProperty>
#include <QObject>
#include <QVariantList>

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace gs::app::settings;

namespace {

template <typename Document>
bool reports(const Loaded<Document>& result, Problem problem, std::string_view path)
{
    return std::any_of(result.diagnostics.begin(), result.diagnostics.end(),
                       [&](const Diagnostic& d) { return d.problem == problem && d.path == path; });
}

}

TEST_CASE("unchanged settings are written as their format and version alone")
{
    CHECK(save(Settings{}) == "{\n  \"format\": \"gamescrcpy.settings\",\n  \"version\": 1\n}\n");
}

TEST_CASE("changed settings survive a save and a load, and only they are written")
{
    Settings settings;
    settings.appearance.theme = ThemeMode::Light;
    settings.appearance.accent = Accent::Teal;
    settings.hubWindow = {120, -40, 1300, 820, true};
    const std::string json = save(settings);
    CHECK(json.find("\"theme\": \"light\"") != std::string::npos);
    CHECK(json.find("reducedMotion") == std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == settings);
}

TEST_CASE("R12: the folder dropped files go to is /sdcard/Download unless set, and the files page remembers its folder")
{
    Settings settings;
    CHECK(settings.files.pushFolder == "/sdcard/Download");
    CHECK(settings.fileBrowser.folder.empty());
    const std::string json = save(settings);
    CHECK(json.find("pushFolder") == std::string::npos);
    CHECK(json.find("fileBrowser") == std::string::npos);

    settings.files.pushFolder = "/sdcard/Movies";
    settings.fileBrowser.folder = "/sdcard/DCIM/Camera";
    const std::string written = save(settings);
    CHECK(written.find("\"pushFolder\": \"/sdcard/Movies\"") != std::string::npos);
    CHECK(written.find("\"folder\": \"/sdcard/DCIM/Camera\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(written);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == settings);
}

TEST_CASE("R10: an independent display set to the computer screen's shape survives a save and a load")
{
    CHECK(kAppDisplayPresetNames[static_cast<std::size_t>(AppDisplayPreset::Screen)] == "screen");
    CHECK(kAppDisplayPresetNames[static_cast<std::size_t>(AppDisplayPreset::Window)] == "window");
    Settings settings;
    settings.independentDisplay.size = AppDisplayPreset::Screen;
    const std::string json = save(settings);
    CHECK(json.find("\"size\": \"screen\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.independentDisplay.size == AppDisplayPreset::Screen);
    CHECK(loaded.document == settings);
}

TEST_CASE("R12: an independent display set to follow its window survives a save and a load")
{
    Settings settings;
    settings.independentDisplay.size = AppDisplayPreset::Window;
    const std::string json = save(settings);
    CHECK(json.find("\"size\": \"window\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.independentDisplay.size == AppDisplayPreset::Window);
    CHECK(loaded.document == settings);
}

TEST_CASE("R12: the connection method, recording operations and the startup record keep their defaults and survive a "
          "save and a load")
{
    Settings fresh;
    CHECK(fresh.connections.method == ConnectionMethod::Auto);
    CHECK(fresh.capture.operations);
    CHECK(fresh.tray.autostartCommand.empty());
    CHECK(save(fresh).find("method") == std::string::npos);
    CHECK(save(fresh).find("operations") == std::string::npos);
    CHECK(save(fresh).find("autostartCommand") == std::string::npos);

    Settings settings;
    settings.connections.method = ConnectionMethod::WifiDirect;
    settings.capture.operations = false;
    settings.tray.autostartCommand = "\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden";
    const std::string json = save(settings);
    CHECK(json.find("\"method\": \"wifiDirect\"") != std::string::npos);
    CHECK(json.find("\"operations\": false") != std::string::npos);
    CHECK(json.find("\"autostartCommand\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == settings);
    CHECK(loaded.document.connections.method == ConnectionMethod::WifiDirect);
    CHECK_FALSE(loaded.document.capture.operations);
    CHECK(loaded.document.tray.autostartCommand == settings.tray.autostartCommand);
}

TEST_CASE("R12: the connection method has three names, so a phone record keeps its fourth of its own")
{
    CHECK(kConnectionMethodNames.size() == 3);
    CHECK(kConnectionMethodNames[static_cast<std::size_t>(ConnectionMethod::AdbTunnel)] == "adbTunnel");
    CHECK(kConnectionMethodNames[static_cast<std::size_t>(ConnectionMethod::WifiDirect)] == "wifiDirect");
    CHECK(kConnectionMethodNames[static_cast<std::size_t>(ConnectionMethod::Auto)] == "auto");
    CHECK(kTransportNames.size() == 4);
    CHECK(kTransportNames[static_cast<std::size_t>(Transport::Default)] == "default");
    const Entry* method = findSetting("connections.method");
    REQUIRE(method != nullptr);
    CHECK(method->kind == Kind::Choice);
    CHECK(method->page == Page::General);
    CHECK(method->facets.scope == Scope::Global);
    CHECK(method->choices == std::vector<std::string_view>{"adbTunnel", "wifiDirect", "auto"});
    CHECK(method->defaultValue == Value(std::string("auto")));
    const Entry* operations = findSetting("capture.operations");
    REQUIRE(operations != nullptr);
    CHECK(operations->kind == Kind::Boolean);
    CHECK(operations->facets.scope == Scope::Global);
    CHECK(operations->defaultValue == Value(true));
    CHECK(findSetting("tray.startAtLogon") == nullptr);
    CHECK(findSetting("tray.autostartCommand") == nullptr);
}

TEST_CASE("a wrong value resets that setting alone and says where")
{
    const Loaded<Settings> loaded = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,
        "appearance": {"theme": "purple", "accent": 3, "reducedMotion": true},
        "hubWindow": {"x": 10, "width": -5, "maximized": "yes"}})");
    CHECK(loaded.usable);
    CHECK(loaded.document.appearance.theme == ThemeMode::Dark);
    CHECK(loaded.document.appearance.accent == Accent::Ember);
    CHECK(loaded.document.appearance.reducedMotion == SystemToggle::On);
    CHECK(loaded.document.hubWindow.x == 10);
    CHECK(loaded.document.hubWindow.width == 0);
    CHECK_FALSE(loaded.document.hubWindow.maximized);
    CHECK(reports(loaded, Problem::UnknownName, "$.appearance.theme"));
    CHECK(reports(loaded, Problem::WrongType, "$.appearance.accent"));
    CHECK(reports(loaded, Problem::OutOfRange, "$.hubWindow.width"));
    CHECK(reports(loaded, Problem::WrongType, "$.hubWindow.maximized"));
}

TEST_CASE("unknown fields are ignored with a warning")
{
    const Loaded<Settings> loaded = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "future": 1, "appearance": {"glow": true}})");
    CHECK(loaded.usable);
    CHECK(reports(loaded, Problem::UnknownField, "$.future"));
    CHECK(reports(loaded, Problem::UnknownField, "$.appearance.glow"));
    CHECK(std::all_of(loaded.diagnostics.begin(), loaded.diagnostics.end(),
                      [](const Diagnostic& d) { return d.severity == Severity::Warning; }));
}

TEST_CASE("a file that cannot be read as a whole gives the defaults")
{
    const std::pair<std::string, Problem> cases[] = {
        {"", Problem::MalformedJson},
        {R"({"format": "gamescrcpy.settings", "version":)", Problem::MalformedJson},
        {"[]", Problem::WrongFormat},
        {R"({"version": 1, "appearance": {"theme": "light"}})", Problem::WrongFormat},
        {R"({"format": "gamescrcpy.devices", "version": 1, "appearance": {"theme": "light"}})", Problem::WrongFormat},
        {R"({"format": "gamescrcpy.settings", "version": 0, "appearance": {"theme": "light"}})", Problem::WrongVersion},
        {std::string(1024 * 1024 + 1, ' '), Problem::TooLarge},
        {std::string(65, '[') + std::string(65, ']'), Problem::TooLarge},
    };
    for (const auto& [json, problem] : cases) {
        CAPTURE(json.substr(0, 80));
        const Loaded<Settings> loaded = load<Settings>(json);
        CHECK_FALSE(loaded.usable);
        CHECK_FALSE(loaded.newer);
        CHECK(loaded.document == Settings{});
        CHECK(std::any_of(loaded.diagnostics.begin(), loaded.diagnostics.end(),
                          [&](const Diagnostic& d) { return d.problem == problem && d.severity == Severity::Error; }));
    }
}

TEST_CASE("a file from a newer GameScrcpy is recognised")
{
    const Loaded<Settings> loaded =
        load<Settings>(R"({"format": "gamescrcpy.settings", "version": 2, "appearance": {"theme": "light"}})");
    CHECK_FALSE(loaded.usable);
    CHECK(loaded.newer);
    CHECK(loaded.document == Settings{});
    CHECK(reports(loaded, Problem::WrongVersion, "$.version"));
}

TEST_CASE("devices keep their settings under their IDs, and only what differs from the defaults")
{
    Devices devices;
    devices.byId["R58M123ABC"].transport = Transport::WifiDirect;
    devices.byId["aid:ab3f31256ae3d44c"].transport = Transport::Auto;
    devices.byId["aid:ab3f31256ae3d44c"].profile = "shooter-2";
    devices.byId["aid:ab3f31256ae3d44c"].apps = {{"com.example.shooter", "shooter-2"}, {"com.example.launcher", ""}};
    devices.byId["0123456789ABCDEF"] = DeviceSettings{};
    const std::string json = save(devices);
    CHECK(json.find("0123456789ABCDEF") == std::string::npos);
    const Loaded<Devices> loaded = load<Devices>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.byId.size() == 2);
    CHECK(loaded.document.byId.at("R58M123ABC").transport == Transport::WifiDirect);
    CHECK(loaded.document.byId.at("R58M123ABC").profile.empty());
    CHECK(loaded.document.byId.at("aid:ab3f31256ae3d44c").transport == Transport::Auto);
    CHECK(loaded.document.byId.at("aid:ab3f31256ae3d44c").profile == "shooter-2");
    CHECK(loaded.document.byId.at("aid:ab3f31256ae3d44c").apps ==
          std::map<std::string, std::string, std::less<>>{{"com.example.shooter", "shooter-2"},
                                                         {"com.example.launcher", ""}});
    CHECK(loaded.document.byId.at("R58M123ABC").apps.empty());
    CHECK(save(Devices{}) == "{\n  \"format\": \"gamescrcpy.devices\",\n  \"version\": 1\n}\n");
}

TEST_CASE("a device remembers the games whose start panel was closed, newest last and within a limit")
{
    DeviceSettings device;
    CHECK(rememberClosedStart(device, "com.example.shooter"));
    CHECK(rememberClosedStart(device, "com.example.racer"));
    CHECK_FALSE(rememberClosedStart(device, "com.example.shooter"));
    CHECK_FALSE(rememberClosedStart(device, ""));
    CHECK_FALSE(rememberClosedStart(device, std::string(DeviceSettings::kMaxPackageLength + 1, 'p')));
    CHECK(device.closedStarts == std::vector<std::string>{"com.example.shooter", "com.example.racer"});

    Devices devices;
    devices.byId["aid:ab3f31256ae3d44c"] = device;
    const Loaded<Devices> loaded = load<Devices>(save(devices));
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.byId.at("aid:ab3f31256ae3d44c").closedStarts == device.closedStarts);

    for (std::size_t i = 0; i < DeviceSettings::kMaxClosedStarts; ++i) {
        CHECK(rememberClosedStart(device, "com.example.game" + std::to_string(i)));
    }
    CHECK(device.closedStarts.size() == DeviceSettings::kMaxClosedStarts);
    CHECK(device.closedStarts.front() == "com.example.game0");
    CHECK(device.closedStarts.back() ==
          "com.example.game" + std::to_string(DeviceSettings::kMaxClosedStarts - 1));
    CHECK(rememberClosedStart(device, "com.example.shooter"));
    CHECK(device.closedStarts.size() == DeviceSettings::kMaxClosedStarts);
    CHECK(device.closedStarts.front() == "com.example.game1");
}

TEST_CASE("R10: a deleted profile is forgotten by the phones that used it and by the games that chose it")
{
    DeviceSettings device;
    device.profile = "aa-2";
    device.apps["com.example.shooter"] = "aa-2";
    device.apps["com.example.racer"] = "aa";
    CHECK(forgetProfile(device, "aa-2"));
    CHECK(device.profile.empty());
    CHECK(device.apps.size() == 1);
    CHECK(device.apps.at("com.example.racer") == "aa");
    CHECK_FALSE(forgetProfile(device, "aa-2"));
    CHECK_FALSE(forgetProfile(device, ""));
}

TEST_CASE("a wrong closed start entry is left out and the others are kept")
{
    const Loaded<Devices> loaded = load<Devices>(R"({"format": "gamescrcpy.devices", "version": 1, "devices": {
        "R58M123ABC": {"closedStarts": ["com.example.shooter", 7, "", "com.example.racer"]},
        "HW-77AB": {"closedStarts": "com.example.shooter"}}})");
    CHECK(loaded.usable);
    CHECK(loaded.document.byId.at("R58M123ABC").closedStarts ==
          std::vector<std::string>{"com.example.shooter", "com.example.racer"});
    CHECK(reports(loaded, Problem::WrongType, "$.devices[\"R58M123ABC\"].closedStarts[1]"));
    CHECK(reports(loaded, Problem::OutOfRange, "$.devices[\"R58M123ABC\"].closedStarts[2]"));
    CHECK(loaded.document.byId.at("HW-77AB").closedStarts.empty());
    CHECK(reports(loaded, Problem::WrongType, "$.devices[\"HW-77AB\"].closedStarts"));
}

TEST_CASE("a wrong device entry is left out and its path names the device")
{
    const Loaded<Devices> loaded = load<Devices>(R"({"format": "gamescrcpy.devices", "version": 1, "devices": {
        "R58M123ABC": {"transport": "wifiDirect"},
        "HW-77AB": {"transport": "carrier pigeon"},
        "SM-1": "adbTunnel",
        "": {"transport": "auto"}}})");
    CHECK(loaded.usable);
    CHECK(loaded.document.byId.at("R58M123ABC").transport == Transport::WifiDirect);
    CHECK(loaded.document.byId.at("HW-77AB").transport == Transport::Default);
    CHECK_FALSE(loaded.document.byId.contains("SM-1"));
    CHECK_FALSE(loaded.document.byId.contains(""));
    CHECK(reports(loaded, Problem::UnknownName, R"($.devices["HW-77AB"].transport)"));
    CHECK(reports(loaded, Problem::WrongType, R"($.devices["SM-1"])"));
    CHECK(reports(loaded, Problem::OutOfRange, R"($.devices[""])"));
}

TEST_CASE("recent wireless connections survive a save and a load")
{
    Settings settings;
    settings.wireless.collapsed = true;
    rememberConnection(settings.wireless, "192.168.1.5:41234", 1'760'000'000);
    settings.wireless.recent.at("192.168.1.5:41234").name = "Pixel 7 · café";
    const std::string json = save(settings);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == settings);

    const Loaded<Settings> wrong = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,
        "wireless": {"recent": {"10.0.0.2:5555": {"name": 7, "lastUsed": 1760000000}}}})");
    CHECK(wrong.document.wireless.recent.at("10.0.0.2:5555").lastUsed == 1'760'000'000);
    CHECK(wrong.document.wireless.recent.at("10.0.0.2:5555").name.empty());
    CHECK(reports(wrong, Problem::WrongType, R"($.wireless.recent["10.0.0.2:5555"].name)"));
}

TEST_CASE("changed shortcuts survive a save and a load, an emptied one included, and bad entries are named")
{
    Settings settings;
    settings.shortcuts = {{"device.mute", "Ctrl+M"}, {"settings.search", ""}};
    const std::string json = save(settings);
    CHECK(json.find(R"("settings.search": "")") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == settings);

    const std::string longId(Settings::kMaxCommandIdLength + 1, 'a');
    const std::string longKeys(Settings::kMaxKeysLength + 1, 'F');
    const Loaded<Settings> wrong = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1, "shortcuts": {
        "device.mute": "Ctrl+M", "device.home": 3, "device.back": ")" + longKeys + R"(", ")" + longId + R"(": "F1",
        "": "F2"}})");
    CHECK(wrong.usable);
    CHECK(wrong.document.shortcuts == std::map<std::string, std::string, std::less<>>{{"device.mute", "Ctrl+M"}});
    CHECK(reports(wrong, Problem::WrongType, R"($.shortcuts["device.home"])"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.shortcuts["device.back"])"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.shortcuts[")" + longId + R"("])"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.shortcuts[""])"));

    const Loaded<Settings> notAnObject =
        load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1, "shortcuts": ["Ctrl+M"]})");
    CHECK(notAnObject.document.shortcuts.empty());
    CHECK(reports(notAnObject, Problem::WrongType, "$.shortcuts"));
}

TEST_CASE("the palette's recent commands survive a save and a load in order, and bad entries are named")
{
    Settings settings;
    settings.palette.recent = {"hub.settings", "app.about", "device.transport"};
    const Loaded<Settings> loaded = load<Settings>(save(settings));
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.palette.recent == settings.palette.recent);
    CHECK(save(Settings{}).find("palette") == std::string::npos);

    const std::string longId(kMaxCommandIdLength + 1, 'a');
    const Loaded<Settings> wrong = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "palette": {"recent": ["a.b", 3, "", ")" + longId +
        R"(", "c.d", "e.f", "g.h", "i.j", "k.l", "m.n", "o.p", "q.r"]}})");
    CHECK(wrong.usable);
    CHECK(wrong.document.palette.recent ==
          std::vector<std::string>{"a.b", "c.d", "e.f", "g.h", "i.j", "k.l", "m.n", "o.p"});
    CHECK(reports(wrong, Problem::WrongType, "$.palette.recent[1]"));
    CHECK(reports(wrong, Problem::OutOfRange, "$.palette.recent[2]"));
    CHECK(reports(wrong, Problem::OutOfRange, "$.palette.recent[3]"));
    CHECK(reports(wrong, Problem::OutOfRange, "$.palette.recent[11]"));

    const Loaded<Settings> notAList =
        load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1, "palette": {"recent": "a.b"}})");
    CHECK(notAList.document.palette.recent.empty());
    CHECK(reports(notAList, Problem::WrongType, "$.palette.recent"));
}

TEST_CASE("extension states and per-device extension values survive a save and a load, and bad values are named")
{
    Settings settings;
    settings.extensions["alice.glow"] = {.enabled = true,
                                         .version = "1.2.0",
                                         .granted = {"notify"},
                                         .values = {{"strength", 0.25},
                                                    {"steps", std::int64_t{3}},
                                                    {"mode", std::string("soft")},
                                                    {"on", true}}};
    settings.extensions["bob.empty"] = {};
    const std::string json = save(settings);
    CHECK(json.find("bob.empty") == std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.diagnostics.empty());
    REQUIRE(loaded.document.extensions.size() == 1);
    CHECK(loaded.document.extensions.at("alice.glow") == settings.extensions.at("alice.glow"));

    Devices devices;
    devices.byId["phone"].extensions["alice.glow"].values = {{"strength", 0.75}};
    const Loaded<Devices> loadedDevices = load<Devices>(save(devices));
    CHECK(loadedDevices.diagnostics.empty());
    CHECK(loadedDevices.document == devices);

    const Loaded<Settings> wrong = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1, "extensions": {
        "alice.glow": {"enabled": true, "values": {"ok": 1.5, "list": [1], "big": 18446744073709551615, "": 1}}}})");
    CHECK(wrong.usable);
    CHECK(wrong.document.extensions.at("alice.glow").enabled);
    CHECK(wrong.document.extensions.at("alice.glow").values == Scalars{{"ok", 1.5}});
    CHECK(reports(wrong, Problem::WrongType, R"($.extensions["alice.glow"].values["list"])"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.extensions["alice.glow"].values["big"])"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.extensions["alice.glow"].values[""])"));
}

TEST_CASE("an extension's add-ons for every profile are kept with their parameters (ADR-0073 revision 2026-11-08)")
{
    Settings settings;
    settings.extensions["alice.feel"] = {.enabled = true,
                                         .version = "1.0.0",
                                         .granted = {},
                                         .values = {},
                                         .addOns = {{"randomLanding", {.on = true, .params = R"({"radius":2.5})"}},
                                                    {"smoothing", {.on = false, .params = {}}}}};
    const std::string json = save(settings);
    CHECK(json.find("randomLanding") != std::string::npos);
    CHECK(json.find("smoothing") == std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.diagnostics.empty());
    const ExtensionState& state = loaded.document.extensions.at("alice.feel");
    REQUIRE(state.addOns.size() == 1);
    CHECK(state.addOns.at("randomLanding").on);
    CHECK(state.addOns.at("randomLanding").params == R"({"radius":2.5})");

    const Loaded<Settings> wrong = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1, "extensions": {
        "alice.feel": {"enabled": true, "addOns": {"smoothing": {"on": "yes"}, "": {"on": true}}}}})");
    CHECK(wrong.usable);
    CHECK(wrong.document.extensions.at("alice.feel").enabled);
    CHECK_FALSE(wrong.document.extensions.at("alice.feel").addOns.at("smoothing").on);
    CHECK(reports(wrong, Problem::WrongType, R"($.extensions["alice.feel"].addOns["smoothing"].on)"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.extensions["alice.feel"].addOns[""])"));
}

TEST_CASE("the settings that ADR-0036 removed are not declared (UI-018)")
{
    constexpr std::array removed{"autorefresh",   "reverseconnect", "renderexpired",  "desktopopengl", "keepalive",
                                 "simplemode",    "record",         "maxtouchpoints", "adbpath",       "serverpath",
                                 "codecoptions",  "frameless",      "showtoolbar",    "windowtitle",   "traymessage",
                                 "maxfpsuser",    "aoa",            "channel",        "tutorial",      "guide"};
    for (const Entry& entry : catalog()) {
        std::string path = entry.path;
        std::ranges::transform(path, path.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        for (const std::string_view name : removed) {
            CHECK_MESSAGE(path.find(name) == std::string::npos, entry.path);
        }
    }
}

TEST_CASE("remembering a connection keeps its name and only the latest eight")
{
    Wireless wireless;
    for (int i = 0; i < 9; ++i) {
        rememberConnection(wireless, "10.0.0." + std::to_string(i) + ":5555", 1000 + i);
    }
    CHECK(wireless.recent.size() == Wireless::kMaxRecent);
    CHECK_FALSE(wireless.recent.contains("10.0.0.0:5555"));

    wireless.recent.at("10.0.0.1:5555").name = "Pad Air";
    rememberConnection(wireless, "10.0.0.1:5555", 2000);
    CHECK(wireless.recent.at("10.0.0.1:5555").lastUsed == 2000);
    CHECK(wireless.recent.at("10.0.0.1:5555").name == "Pad Air");
    rememberConnection(wireless, "10.0.0.9:5555", 2001);
    CHECK(wireless.recent.contains("10.0.0.1:5555"));
    CHECK_FALSE(wireless.recent.contains("10.0.0.2:5555"));

    rememberConnection(wireless, "", 3000);
    rememberConnection(wireless, std::string(Wireless::kMaxAddressLength + 1, '1'), 3000);
    CHECK(wireless.recent.size() == Wireless::kMaxRecent);
}

TEST_CASE("R12: the maximum resolution row carries a description that says what the limit costs")
{
    const Entry* maxSize = findSetting("video.maxSize");
    REQUIRE(maxSize != nullptr);
    CHECK_FALSE(maxSize->facets.description.empty());
}

TEST_CASE("R12: every settings row the mockup marks with an info icon carries a description")
{
    const std::array<std::string_view, 10> keys{
        "video.maxSize", "video.cropX",   "video.cropY", "display.titleBar", "display.toolbar",
        "display.cameraGlow", "keymap.hints", "tray.closeMainWindow", "capture.operations", "taskHistory.keep",
    };
    for (const std::string_view key : keys) {
        CAPTURE(key);
        const Entry* entry = findSetting(std::string(key));
        REQUIRE(entry != nullptr);
        CHECK_FALSE(entry->facets.description.empty());
    }
}

TEST_CASE("R12: task run records can be kept forever, and the segmented day choices come from Settings")
{
    const Entry* keep = findSetting("taskHistory.keep");
    REQUIRE(keep != nullptr);
    CHECK(keep->choices == std::vector<std::string_view>{"days", "forever"});
    CHECK(keep->defaultValue == Value(std::string("days")));
    CHECK(std::vector<std::int64_t>(kTaskRecordKeepDayChoices.begin(), kTaskRecordKeepDayChoices.end())
          == std::vector<std::int64_t>{7, 30, 90});
}

TEST_CASE("R12: an archive that kept a number of runs reads as thirty days, and the old count row is dropped")
{
    const Loaded<Settings> loaded = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1,)"
        R"( "taskHistory": {"keep": "runs", "keepDays": 90, "keepRuns": 5}})");
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.taskRecords.keep == TaskRecordKeep::Days);
    CHECK(loaded.document.taskRecords.keepDays == 30);
    CHECK(findSetting("taskHistory.keepRuns") == nullptr);
    CHECK(save(loaded.document).find("keepRuns") == std::string::npos);

    const Loaded<Settings> byDays = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "taskHistory": {"keep": "days", "keepDays": 7}})");
    CHECK(byDays.diagnostics.empty());
    CHECK(byDays.document.taskRecords.keep == TaskRecordKeep::Days);
    CHECK(byDays.document.taskRecords.keepDays == 7);
}

TEST_CASE("R12: the settings catalog hands the task record day choices to the interface, as a constant list")
{
    gs::app::SettingsCatalog catalog;
    const QMetaObject* meta = catalog.metaObject();
    const QMetaProperty property = meta->property(meta->indexOfProperty("taskRecordKeepDays"));
    REQUIRE(property.isValid());
    CHECK(property.isConstant());
    CHECK_FALSE(property.isWritable());

    const QVariantList days = catalog.taskRecordKeepDays();
    REQUIRE(days.size() == 3);
    CHECK(days.at(0).toLongLong() == 7);
    CHECK(days.at(1).toLongLong() == 30);
    CHECK(days.at(2).toLongLong() == 90);
}

TEST_CASE("the catalog lists the settings the settings page shows, with their facets and defaults")
{
    const Entry* theme = findSetting("appearance.theme");
    REQUIRE(theme != nullptr);
    CHECK(theme->kind == Kind::Choice);
    CHECK(theme->page == Page::Appearance);
    CHECK(theme->facets.scope == Scope::Global);
    CHECK(theme->facets.live);
    CHECK(theme->choices == std::vector<std::string_view>{"dark", "light", "system"});
    CHECK(theme->defaultValue == Value(std::string("dark")));

    const Entry* maxSize = findSetting("video.maxSize");
    REQUIRE(maxSize != nullptr);
    CHECK(maxSize->kind == Kind::Integer);
    CHECK(maxSize->page == Page::Video);
    CHECK(maxSize->facets.scope == Scope::Device);
    CHECK_FALSE(maxSize->facets.live);
    CHECK(maxSize->min == 0);
    CHECK(maxSize->max == 8192);
    CHECK(maxSize->defaultValue == Value(std::int64_t{0}));

    const Entry* language = findSetting("general.language");
    REQUIRE(language != nullptr);
    CHECK(language->page == Page::Appearance);
    CHECK(language->facets.scope == Scope::Global);
    CHECK(language->facets.live);
    CHECK(language->choices == std::vector<std::string_view>{"system", "zh_CN", "en"});
    CHECK(language->defaultValue == Value(std::string("system")));

    const Entry* tray = findSetting("tray.closeMainWindow");
    REQUIRE(tray != nullptr);
    CHECK(tray->kind == Kind::Choice);
    CHECK(tray->page == Page::General);
    CHECK(tray->facets.scope == Scope::Global);
    CHECK(tray->facets.live);
    CHECK(tray->choices == std::vector<std::string_view>{"ask", "keepRunning", "quit"});
    CHECK(tray->defaultValue == Value(std::string("ask")));
    CHECK(findSetting("tray.closeToTray") == nullptr);

    const Entry* capsule = findSetting("display.statusCapsule");
    REQUIRE(capsule != nullptr);
    CHECK(capsule->kind == Kind::Choice);
    CHECK(capsule->page == Page::Video);
    CHECK(capsule->facets.scope == Scope::Global);
    CHECK(capsule->facets.live);
    CHECK(capsule->choices == std::vector<std::string_view>{"auto", "always", "hidden"});
    CHECK(capsule->defaultValue == Value(std::string("auto")));
    CHECK(findSetting("display.showStatus") == nullptr);

    const Entry* toolbar = findSetting("display.toolbar");
    REQUIRE(toolbar != nullptr);
    CHECK(toolbar->kind == Kind::Choice);
    CHECK(toolbar->page == Page::Video);
    CHECK(toolbar->facets.scope == Scope::Global);
    CHECK(toolbar->facets.live);
    CHECK(toolbar->choices == std::vector<std::string_view>{"dwell", "pinned", "shortcut"});
    CHECK(toolbar->defaultValue == Value(std::string("pinned")));

    const Entry* screenOff = findSetting("display.screenOffWhileMirroring");
    REQUIRE(screenOff != nullptr);
    CHECK(screenOff->kind == Kind::Boolean);
    CHECK(screenOff->page == Page::Video);
    CHECK(screenOff->facets.scope == Scope::Device);
    CHECK_FALSE(screenOff->facets.live);
    CHECK(screenOff->defaultValue == Value(false));

    CHECK(findSetting("hubWindow.x") == nullptr);
    CHECK(findSetting("wireless.collapsed") == nullptr);
    CHECK(findSetting("hints.mirrorToolbar") == nullptr);
    CHECK(findSetting("video") == nullptr);
    CHECK(findSetting("nonsense") == nullptr);
}

TEST_CASE("R12: every setting that has a title names the group of the settings page its row sits in")
{
    CHECK(kGroups.size() == 13);
    CHECK(groupName(Group::Video) == "video");
    CHECK(groupName(Group::Window) == "window");
    CHECK(groupName(Group::Shortcuts) == "shortcuts");
    CHECK(groupName(Group::About) == "about");
    CHECK(groupName(Group::None).empty());
    CHECK(groupTitle(Group::Video) == "Mirrored picture");
    CHECK(groupTitle(Group::Window) == "Mirror window");
    CHECK(groupTitle(Group::Input) == "Keys and controls");
    CHECK(groupTitle(Group::Recording) == "Recording and screenshots");
    CHECK(groupTitle(Group::Startup) == "Startup and tray");
    for (const Group each : kGroups) {
        CHECK_FALSE(groupName(each).empty());
        CHECK_FALSE(groupTitle(each).empty());
    }
    for (const Entry& entry : catalog()) {
        INFO(entry.path);
        CHECK(entry.group != Group::None);
    }

    const auto groupOf = [](std::string_view path) {
        const Entry* entry = findSetting(path);
        return entry != nullptr ? entry->group : Group::None;
    };
    CHECK(groupOf("video.maxFps") == Group::Video);
    CHECK(groupOf("independentDisplay.size") == Group::Video);
    CHECK(groupOf("display.titleBar") == Group::Window);
    CHECK(groupOf("display.cameraGlow") == Group::Window);
    CHECK(groupOf("display.screenOffWhileMirroring") == Group::Phone);
    CHECK(groupOf("keymap.hints") == Group::Window);
    CHECK(groupOf("touch.method") == Group::Input);
    CHECK(groupOf("picture.source") == Group::Input);
    CHECK(groupOf("companion.cursorSize") == Group::Input);
    CHECK(groupOf("audio.bitrateKbps") == Group::Audio);
    CHECK(groupOf("speech.engine") == Group::Audio);
    CHECK(groupOf("capture.folder") == Group::Recording);
    CHECK(groupOf("screenshots.folder") == Group::Recording);
    CHECK(groupOf("mcp.enabled") == Group::Mcp);
    CHECK(groupOf("assistant.service") == Group::Ai);
    CHECK(groupOf("assistant.openai.model") == Group::Ai);
    CHECK(groupOf("general.language") == Group::Appearance);
    CHECK(groupOf("appearance.theme") == Group::Appearance);
    CHECK(groupOf("connections.autoConnectLast") == Group::Startup);
    CHECK(groupOf("tray.closeMainWindow") == Group::Startup);
    CHECK(groupOf("updates.app") == Group::Startup);
    CHECK(groupOf("notifications.mcp") == Group::Startup);
    CHECK(groupOf("trash.keepDays") == Group::Startup);
    CHECK(groupOf("files.pushFolder") == Group::Phone);
}

TEST_CASE("R12: the sound comes from the phone's output, the phone stays silent, and both can be set per phone")
{
    const Entry* source = findSetting("audio.source");
    REQUIRE(source != nullptr);
    CHECK(source->kind == Kind::Choice);
    CHECK(source->page == Page::Audio);
    CHECK(source->facets.scope == Scope::Device);
    CHECK(source->choices == std::vector<std::string_view>{"system", "microphone"});
    CHECK(source->defaultValue == Value(std::string("system")));

    const Entry* phoneSound = findSetting("audio.phoneSound");
    REQUIRE(phoneSound != nullptr);
    CHECK(phoneSound->kind == Kind::Boolean);
    CHECK(phoneSound->page == Page::Audio);
    CHECK(phoneSound->facets.scope == Scope::Device);
    CHECK(phoneSound->defaultValue == Value(false));
    CHECK(Settings{}.audio.source == SoundSource::System);
    CHECK_FALSE(Settings{}.audio.phoneSound);
    CHECK(save(Settings{}).find("\"audio\"") == std::string::npos);

    DeviceSettings device;
    CHECK(setOverride(device, "audio.source", Value(std::string("microphone"))));
    CHECK_FALSE(setOverride(device, "audio.source", Value(std::string("call"))));
    CHECK(setOverride(device, "audio.phoneSound", Value(true)));
    CHECK(effectiveSettings(Settings{}, device).audio.source == SoundSource::Microphone);
    CHECK(effectiveSettings(Settings{}, device).audio.phoneSound);
}

TEST_CASE("R12: the sound delay is a per-phone number of milliseconds, 0 to 500, off by default")
{
    const Entry* delay = findSetting("audio.delayMs");
    REQUIRE(delay != nullptr);
    CHECK(delay->kind == Kind::Integer);
    CHECK(delay->page == Page::Audio);
    CHECK(delay->facets.scope == Scope::Device);
    CHECK(delay->facets.live);
    CHECK(delay->min == 0);
    CHECK(delay->max == 500);
    CHECK(delay->defaultValue == Value(std::int64_t{0}));
    CHECK(Settings{}.audio.delayMs == 0);

    DeviceSettings device;
    CHECK(setOverride(device, "audio.delayMs", Value(std::int64_t{120})));
    CHECK(effectiveSettings(Settings{}, device).audio.delayMs == 120);
    CHECK_FALSE(setOverride(device, "audio.delayMs", Value(std::int64_t{501})));
    CHECK_FALSE(setOverride(device, "audio.delayMs", Value(std::int64_t{-1})));

    Settings settings;
    CHECK(assign(settings, "audio.delayMs", Value(std::int64_t{250})));
    CHECK(valueOf(settings, "audio.delayMs") == Value(std::int64_t{250}));
    const Loaded<Settings> loaded = load<Settings>(save(settings));
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.audio.delayMs == 250);
}

TEST_CASE("every shown setting takes what its declaration allows, through the file, and nothing else (UI-016)")
{
    REQUIRE_FALSE(catalog().empty());
    for (const Entry& entry : catalog()) {
        CAPTURE(entry.path);
        CHECK_FALSE(entry.facets.title.empty());
        CHECK(entry.page != Page::None);
        CHECK(valueOf(Settings{}, entry.path) == entry.defaultValue);

        std::vector<Value> allowed;
        std::vector<Value> refused;
        switch (entry.kind) {
        case Kind::Choice:
            for (const std::string_view name : entry.choices) {
                allowed.emplace_back(std::string(name));
            }
            refused = {std::string("no such name"), std::int64_t{1}};
            break;
        case Kind::Integer:
            allowed = {entry.min, entry.max};
            refused = {entry.min - 1, entry.max + 1, std::string("8")};
            break;
        case Kind::Boolean:
            allowed = {true, false};
            refused = {std::int64_t{1}};
            break;
        case Kind::Text:
            allowed = {std::string(), std::string(entry.maxLength, 'x')};
            refused = {std::string(entry.maxLength + 1, 'x'), false};
            break;
        }
        for (const Value& value : allowed) {
            Settings settings;
            REQUIRE(assign(settings, entry.path, value));
            CHECK(valueOf(settings, entry.path) == value);
            const Loaded<Settings> loaded = load<Settings>(save(settings));
            CHECK(loaded.diagnostics.empty());
            CHECK(valueOf(loaded.document, entry.path) == value);
        }
        for (const Value& value : refused) {
            Settings settings;
            CHECK_FALSE(assign(settings, entry.path, value));
            CHECK(settings == Settings{});
        }
    }
    Settings settings;
    CHECK_FALSE(assign(settings, "hubWindow.x", std::int64_t{5}));
}

TEST_CASE("a device's own values survive the file; others are dropped and their place is named")
{
    Devices devices;
    auto& overrides = devices.byId["R58M123ABC"].overrides;
    overrides["video.maxSize"] = std::int64_t{1920};
    overrides["video.codec"] = std::string("h265");
    overrides["audio.enabled"] = false;
    const Loaded<Devices> loaded = load<Devices>(save(devices));
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == devices);

    const Loaded<Devices> wrong = load<Devices>(R"({"format": "gamescrcpy.devices", "version": 1, "devices": {"X": {
        "overrides": {"video.maxSize": 1280, "appearance.theme": "light", "nonsense": 1, "video.maxFps": "fast",
                      "video.bitrateKbps": 1, "video.codec": "vp9"}}}})");
    CHECK(wrong.usable);
    const auto& kept = wrong.document.byId.at("X").overrides;
    CHECK(kept.size() == 1);
    CHECK(kept.at("video.maxSize") == Value(std::int64_t{1280}));
    CHECK(reports(wrong, Problem::UnknownField, R"($.devices["X"].overrides["appearance.theme"])"));
    CHECK(reports(wrong, Problem::UnknownField, R"($.devices["X"].overrides["nonsense"])"));
    CHECK(reports(wrong, Problem::WrongType, R"($.devices["X"].overrides["video.maxFps"])"));
    CHECK(reports(wrong, Problem::OutOfRange, R"($.devices["X"].overrides["video.bitrateKbps"])"));
    CHECK(reports(wrong, Problem::UnknownName, R"($.devices["X"].overrides["video.codec"])"));
}

TEST_CASE("the settings for a device are the global ones with its own values in their place")
{
    Settings global;
    global.video.maxFps = 30;
    global.video.bitrateKbps = 4000;
    DeviceSettings device;
    device.overrides["video.bitrateKbps"] = std::int64_t{12000};
    const Settings effective = effectiveSettings(global, device);
    CHECK(effective.video.maxFps == 30);
    CHECK(effective.video.bitrateKbps == 12000);
    CHECK(effectiveSettings(global, DeviceSettings{}) == global);
}

TEST_CASE("a device takes its own value only for a per-device setting in range, and gives it back")
{
    DeviceSettings device;
    CHECK(setOverride(device, "video.maxFps", Value(std::int64_t{90})));
    CHECK(setOverride(device, "video.codec", Value(std::string("h265"))));
    CHECK(device.overrides.at("video.maxFps") == Value(std::int64_t{90}));
    CHECK_FALSE(setOverride(device, "appearance.theme", Value(std::string("light"))));
    CHECK_FALSE(setOverride(device, "video.maxFps", Value(std::int64_t{999})));
    CHECK_FALSE(setOverride(device, "video.maxFps", Value(true)));
    CHECK_FALSE(setOverride(device, "video.codec", Value(std::string("vp9"))));
    CHECK_FALSE(setOverride(device, "nonsense", Value(true)));
    CHECK(device.overrides.size() == 2);
    CHECK(effectiveSettings(Settings{}, device).video.maxFps == 90);

    CHECK(clearOverride(device, "video.maxFps"));
    CHECK_FALSE(clearOverride(device, "video.maxFps"));
    CHECK(clearOverride(device, "video.codec"));
    CHECK(device == DeviceSettings{});
}

TEST_CASE("2026-11-14: the touch send rate is automatic by default, live, set per phone and kept within 0 to 1000")
{
    const Entry* rate = findSetting("touch.rateHz");
    REQUIRE(rate != nullptr);
    CHECK(rate->page == Page::Input);
    CHECK(rate->kind == Kind::Integer);
    CHECK(rate->facets.scope == Scope::Device);
    CHECK(rate->facets.live);
    CHECK(rate->defaultValue == Value(std::int64_t{0}));
    CHECK(Settings{}.touch.rateHz == 0);
    CHECK(save(Settings{}).find("\"touch\"") == std::string::npos);

    DeviceSettings device;
    CHECK(setOverride(device, "touch.rateHz", Value(std::int64_t{480})));
    CHECK_FALSE(setOverride(device, "touch.rateHz", Value(std::int64_t{1001})));
    CHECK_FALSE(setOverride(device, "touch.rateHz", Value(std::int64_t{-1})));
    CHECK(effectiveSettings(Settings{}, device).touch.rateHz == 480);
    CHECK(effectiveSettings(Settings{}, DeviceSettings{}).touch.rateHz == 0);
}

TEST_CASE("the touch method is normal by default, set on the input page and per phone, and the test option wins (HID-005)")
{
    const Entry* method = findSetting("touch.method");
    REQUIRE(method != nullptr);
    CHECK(method->page == Page::Input);
    CHECK(method->kind == Kind::Choice);
    CHECK(method->facets.scope == Scope::Device);
    CHECK(method->choices == std::vector<std::string_view>{"inject", "uhid", "aoa", "none"});
    CHECK(method->defaultValue == Value(std::string("inject")));
    CHECK(Settings{}.touch.method == TouchMethod::Inject);
    CHECK(save(Settings{}).find("\"touch\"") == std::string::npos);

    DeviceSettings device;
    CHECK(setOverride(device, "touch.method", Value(std::string("uhid"))));
    CHECK_FALSE(setOverride(device, "touch.method", Value(std::string("bluetooth"))));
    CHECK(effectiveSettings(Settings{}, device).touch.method == TouchMethod::Uhid);
    CHECK(effectiveSettings(Settings{}, DeviceSettings{}).touch.method == TouchMethod::Inject);

    using gs::app::TouchBackend;
    CHECK(gs::app::touchBackendOf(TouchBackend::Injection, std::nullopt) == TouchBackend::Injection);
    CHECK(gs::app::touchBackendOf(TouchBackend::Uhid, std::nullopt) == TouchBackend::Uhid);
    CHECK(gs::app::touchBackendOf(TouchBackend::Aoa, std::nullopt) == TouchBackend::Aoa);
    CHECK(gs::app::touchBackendOf(TouchBackend::Uhid, TouchBackend::Injection) == TouchBackend::Injection);
    CHECK(gs::app::touchBackendOf(TouchBackend::Injection, TouchBackend::Uhid) == TouchBackend::Uhid);
    CHECK(gs::app::touchBackendOf(TouchBackend::Injection, TouchBackend::Aoa) == TouchBackend::Aoa);
}

TEST_CASE("AOA is the third touch method, chosen for every phone or for one, and survives the files (HID-005, "
          "HID-006)")
{
    Settings settings;
    REQUIRE(assign(settings, "touch.method", Value(std::string("aoa"))));
    CHECK(settings.touch.method == TouchMethod::Aoa);
    const std::string json = save(settings);
    CHECK(json.find("\"method\": \"aoa\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.touch.method == TouchMethod::Aoa);

    DeviceSettings device;
    REQUIRE(setOverride(device, "touch.method", Value(std::string("aoa"))));
    CHECK(effectiveSettings(Settings{}, device).touch.method == TouchMethod::Aoa);
    Settings uhid;
    REQUIRE(assign(uhid, "touch.method", Value(std::string("uhid"))));
    CHECK(effectiveSettings(uhid, device).touch.method == TouchMethod::Aoa);
    CHECK(effectiveSettings(settings, DeviceSettings{}).touch.method == TouchMethod::Aoa);
    CHECK(clearOverride(device, "touch.method"));
    CHECK(effectiveSettings(uhid, device).touch.method == TouchMethod::Uhid);
}

TEST_CASE("ADR-0108: no touch is the fourth touch method, chosen for every phone or for one, and survives the files")
{
    const Entry* method = findSetting("touch.method");
    REQUIRE(method != nullptr);
    CHECK(std::ranges::find(method->choices, std::string_view("none")) != method->choices.end());

    Settings settings;
    REQUIRE(assign(settings, "touch.method", Value(std::string("none"))));
    CHECK(settings.touch.method == TouchMethod::None);
    const std::string json = save(settings);
    CHECK(json.find("\"method\": \"none\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.touch.method == TouchMethod::None);

    DeviceSettings device;
    REQUIRE(setOverride(device, "touch.method", Value(std::string("none"))));
    CHECK(effectiveSettings(Settings{}, device).touch.method == TouchMethod::None);
    CHECK(gs::app::touchBackendOf(gs::app::TouchBackend::None, std::nullopt) == gs::app::TouchBackend::None);
    CHECK(gs::app::touchBackendOf(gs::app::TouchBackend::None, gs::app::TouchBackend::Uhid) ==
          gs::app::TouchBackend::Uhid);
}

TEST_CASE("ADR-0108: the picture source is phone mirroring unless changed, set on the input page and per phone, and "
          "survives the files")
{
    const Entry* source = findSetting("picture.source");
    REQUIRE(source != nullptr);
    CHECK(source->page == Page::Input);
    CHECK(source->kind == Kind::Choice);
    CHECK(source->facets.scope == Scope::Device);
    CHECK(source->choices == std::vector<std::string_view>{"phone", "capture", "none"});
    CHECK(source->defaultValue == Value(std::string("phone")));
    CHECK(Settings{}.picture.source == PictureSource::Phone);
    CHECK(save(Settings{}).find("\"picture\"") == std::string::npos);

    Settings settings;
    REQUIRE(assign(settings, "picture.source", Value(std::string("capture"))));
    CHECK_FALSE(assign(settings, "picture.source", Value(std::string("hdmi"))));
    CHECK(settings.picture.source == PictureSource::Capture);
    const std::string json = save(settings);
    CHECK(json.find("\"picture\": {\n    \"source\": \"capture\"\n  }") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.picture.source == PictureSource::Capture);

    DeviceSettings device;
    REQUIRE(setOverride(device, "picture.source", Value(std::string("none"))));
    CHECK_FALSE(setOverride(device, "picture.source", Value(std::int64_t{1})));
    CHECK(effectiveSettings(Settings{}, device).picture.source == PictureSource::None);
    CHECK(effectiveSettings(settings, DeviceSettings{}).picture.source == PictureSource::Capture);
    Devices devices;
    devices.byId["R58M123ABC"] = device;
    const Loaded<Devices> kept = load<Devices>(save(devices));
    CHECK(kept.diagnostics.empty());
    CHECK(effectiveSettings(settings, kept.document.byId.at("R58M123ABC")).picture.source == PictureSource::None);
    CHECK(clearOverride(device, "picture.source"));
    CHECK(effectiveSettings(settings, device).picture.source == PictureSource::Capture);
}

TEST_CASE("ADR-0108: a capture card remembers whether it shows a phone, is used on its own or is not decided yet")
{
    CHECK(CaptureSettings{}.phone.empty());
    DeviceSettings shows;
    shows.capture.phone = "R58M123ABC";
    DeviceSettings alone;
    alone.capture.phone = "standalone";
    Devices devices;
    devices.byId["capture-1a2b"] = shows;
    devices.byId["capture-3c4d"] = alone;
    devices.byId["capture-5e6f"] = DeviceSettings{};
    const std::string json = save(devices);
    CHECK(json.find("\"phone\": \"R58M123ABC\"") != std::string::npos);
    CHECK(json.find("\"phone\": \"standalone\"") != std::string::npos);
    const Loaded<Devices> loaded = load<Devices>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.byId.at("capture-1a2b").capture.phone == "R58M123ABC");
    CHECK(loaded.document.byId.at("capture-3c4d").capture.phone == "standalone");
    CHECK_FALSE(loaded.document.byId.contains("capture-5e6f"));
    CHECK(findSetting("capture.phone") == nullptr);

    const Loaded<Devices> tooLong =
        load<Devices>(std::string(R"({"format": "gamescrcpy.devices", "version": 1,)") +
                      R"( "devices": {"capture-1": {"capture": {"phone": ")" +
                      std::string(CaptureSettings::kMaxPhoneLength + 1, 'x') + R"("}}}})");
    CHECK(tooLong.usable);
    REQUIRE(tooLong.document.byId.contains("capture-1"));
    CHECK(tooLong.document.byId.at("capture-1").capture.phone.empty());
    CHECK(reports(tooLong, Problem::OutOfRange, R"($.devices["capture-1"].capture.phone)"));
}

TEST_CASE("R10: a capture device remembers that it is hidden from the devices page and the name it is listed under")
{
    CHECK_FALSE(CaptureSettings{}.hiddenFromDevices);
    Devices devices;
    devices.byId["capture-1a2b"].capture.hiddenFromDevices = true;
    devices.byId["capture-1a2b"].capture.hiddenName = "USB3 Video";
    const std::string json = save(devices);
    CHECK(json.find("\"hiddenFromDevices\": true") != std::string::npos);
    CHECK(json.find("\"hiddenName\": \"USB3 Video\"") != std::string::npos);
    const Loaded<Devices> loaded = load<Devices>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document == devices);
    CHECK(loaded.document.byId.at("capture-1a2b").capture.hiddenFromDevices);
    CHECK(loaded.document.byId.at("capture-1a2b").capture.hiddenName == "USB3 Video");
    CHECK(findSetting("capture.hiddenFromDevices") == nullptr);

    const Loaded<Devices> old = load<Devices>(R"({"format": "gamescrcpy.devices", "version": 1, "devices": {)"
                                              R"( "capture-1a2b": {"capture": {"hidden": true}}}})");
    CHECK(old.usable);
    CHECK(old.diagnostics.empty());
    REQUIRE(old.document.byId.contains("capture-1a2b"));
    CHECK_FALSE(old.document.byId.at("capture-1a2b").capture.hiddenFromDevices);
    CHECK(old.document.byId.at("capture-1a2b").capture.kind == CaptureKind::NotCaptureCard);
}

TEST_CASE("R12: the recording format and the length it stops at are settings of the recording group")
{
    const Entry* container = findSetting("capture.container");
    REQUIRE(container != nullptr);
    CHECK(container->kind == Kind::Choice);
    CHECK(container->page == Page::Video);
    CHECK(container->choices == std::vector<std::string_view>{"mp4", "mkv"});
    CHECK(container->defaultValue == Value(std::string("mp4")));

    const Entry* limit = findSetting("capture.limit");
    REQUIRE(limit != nullptr);
    CHECK(limit->kind == Kind::Choice);
    CHECK(limit->page == Page::Video);
    CHECK(limit->choices == std::vector<std::string_view>{"off", "5", "10", "30", "60", "custom"});
    CHECK(limit->defaultValue == Value(std::string("off")));

    const Entry* minutes = findSetting("capture.limitMinutes");
    REQUIRE(minutes != nullptr);
    CHECK(minutes->kind == Kind::Integer);
    CHECK(minutes->min == 1);
    CHECK(minutes->max == Capture::kLongestLimitMinutes);

    const Entry* soundOnly = findSetting("capture.soundOnly");
    REQUIRE(soundOnly != nullptr);
    CHECK(soundOnly->kind == Kind::Boolean);
    CHECK(soundOnly->defaultValue == Value(false));

    Capture capture;
    capture.limit = RecordingLimit::Off;
    CHECK(recordingLimitMinutes(capture) == 0);
    for (const auto& [name, expected] :
         std::array{std::pair{RecordingLimit::M5, 5}, std::pair{RecordingLimit::M10, 10},
                    std::pair{RecordingLimit::M30, 30}, std::pair{RecordingLimit::M60, 60}}) {
        capture.limit = name;
        CHECK(recordingLimitMinutes(capture) == expected);
    }
    capture.limit = RecordingLimit::Custom;
    capture.limitMinutes = 17;
    CHECK(recordingLimitMinutes(capture) == 17);
    capture.limitMinutes = 0;
    CHECK(recordingLimitMinutes(capture) == 1);
}

TEST_CASE("ADR-0108: files written before picture sources read as they did")
{
    const Loaded<Settings> settings = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,)"
                                                     R"( "touch": {"method": "uhid"}, "capture": {"folder": "D:/V"}})");
    CHECK(settings.usable);
    CHECK(settings.diagnostics.empty());
    CHECK(settings.document.touch.method == TouchMethod::Uhid);
    CHECK(settings.document.capture.folder == "D:/V");
    CHECK(settings.document.picture.source == PictureSource::Phone);

    const Loaded<Devices> devices = load<Devices>(
        R"({"format": "gamescrcpy.devices", "version": 1, "devices": {)"
        R"( "capture-1a2b": {"capture": {"touch": "aoa", "aoaPhone": "R58M", "sound": false,)"
        R"( "landscape": "right"}}, "R58M123ABC": {"overrides": {"touch.method": "aoa"}}}})");
    CHECK(devices.usable);
    CHECK(devices.diagnostics.empty());
    const DeviceSettings& card = devices.document.byId.at("capture-1a2b");
    CHECK(card.capture.phone.empty());
    CHECK(card.capture.touch == "aoa");
    CHECK(card.capture.aoaPhone == "R58M");
    CHECK_FALSE(card.capture.sound);
    CHECK(card.capture.landscape == CaptureLandscape::Right);
    const Settings phone = effectiveSettings(Settings{}, devices.document.byId.at("R58M123ABC"));
    CHECK(phone.touch.method == TouchMethod::Aoa);
    CHECK(phone.picture.source == PictureSource::Phone);
}

TEST_CASE("ADR-0112: the ESP32 settings of GameScrcpy 2.0 load without errors and are dropped, for every phone and for "
          "one")
{
    const auto noErrors = [](const std::vector<Diagnostic>& diagnostics) {
        return std::none_of(diagnostics.begin(), diagnostics.end(),
                            [](const Diagnostic& d) { return d.severity == Severity::Error; });
    };
    for (const std::string_view path : {"esp32.port", "esp32.link", "esp32.address"}) {
        CHECK(findSetting(path) == nullptr);
    }

    const Loaded<Settings> loaded = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "video": {"maxFps": 90},)"
        R"( "esp32": {"port": "COM7", "link": "wifi", "address": "192.168.1.20:4545"}})");
    CHECK(loaded.usable);
    CHECK(noErrors(loaded.diagnostics));
    CHECK(loaded.document.video.maxFps == 90);
    CHECK(save(loaded.document).find("esp32") == std::string::npos);

    const Loaded<Devices> devices = load<Devices>(
        R"({"format": "gamescrcpy.devices", "version": 1, "devices": {"R58M123ABC": {"overrides":)"
        R"( {"esp32.link": "wifi", "esp32.port": "COM7", "touch.method": "uhid"}}}})");
    CHECK(devices.usable);
    CHECK(noErrors(devices.diagnostics));
    const DeviceSettings& phone = devices.document.byId.at("R58M123ABC");
    CHECK(phone.overrides.size() == 1);
    CHECK(effectiveSettings(Settings{}, phone).touch.method == TouchMethod::Uhid);
    CHECK(save(devices.document).find("esp32") == std::string::npos);

    DeviceSettings device;
    CHECK_FALSE(setOverride(device, "esp32.port", Value(std::string("COM7"))));
    CHECK_FALSE(setOverride(device, "touch.method", Value(std::string("esp32"))));
    CHECK(device == DeviceSettings{});
}

TEST_CASE("a phone remembers how its control window was held and its screen size, and only when they differ "
          "(HID-006)")
{
    DeviceSettings device;
    CHECK(device.controlOrientation == ControlOrientation::Profile);
    device.controlOrientation = ControlOrientation::LandscapeRight;
    device.screenWidth = 1080;
    device.screenHeight = 2400;
    Devices devices;
    devices.byId["R58M123ABC"] = device;
    const std::string json = save(devices);
    CHECK(json.find("\"controlOrientation\": \"landscapeRight\"") != std::string::npos);
    CHECK(json.find("\"screenWidth\": 1080") != std::string::npos);
    const Loaded<Devices> loaded = load<Devices>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.byId.at("R58M123ABC") == device);
    CHECK(save(Devices{}).find("controlOrientation") == std::string::npos);

    const Loaded<Devices> wrong = load<Devices>(R"({"format": "gamescrcpy.devices", "version": 1, "devices": {
        "X": {"controlOrientation": "upsideDown", "screenWidth": 99999}}})");
    REQUIRE(wrong.document.byId.contains("X"));
    CHECK(wrong.document.byId.at("X").controlOrientation == ControlOrientation::Profile);
    CHECK(wrong.document.byId.at("X").screenWidth == 0);
    CHECK_FALSE(wrong.diagnostics.empty());
}

TEST_CASE("R11: a phone keeps the USB serial it was first seen on, so its identity survives the AOA transport")
{
    DeviceSettings phone;
    phone.usbSerial = "R58M123ABC";
    Devices devices;
    devices.byId["ab3f31256ae3d44c"] = phone;
    const std::string json = save(devices);
    CHECK(json.find("\"usbSerial\": \"R58M123ABC\"") != std::string::npos);
    const Loaded<Devices> loaded = load<Devices>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.byId.at("ab3f31256ae3d44c").usbSerial == "R58M123ABC");

    CHECK(deviceIdForUsbSerial(loaded.document.byId, "R58M123ABC") == "ab3f31256ae3d44c");
    CHECK(deviceIdForUsbSerial(loaded.document.byId, "other").empty());
    CHECK(deviceIdForUsbSerial(loaded.document.byId, "").empty());
    CHECK(save(Devices{}).find("usbSerial") == std::string::npos);
}

TEST_CASE("the status capsule is automatic until changed, which survives a save and a load (UI-007)")
{
    CHECK(Settings{}.display.statusCapsule == StatusCapsule::Auto);
    CHECK(save(Settings{}).find("statusCapsule") == std::string::npos);

    Settings settings;
    REQUIRE(assign(settings, "display.statusCapsule", Value(std::string("hidden"))));
    const std::string json = save(settings);
    CHECK(json.find("\"statusCapsule\": \"hidden\"") != std::string::npos);
    const Loaded<Settings> loaded = load<Settings>(json);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.display.statusCapsule == StatusCapsule::Hidden);
    CHECK(valueOf(loaded.document, "display.statusCapsule") == Value(std::string("hidden")));
    CHECK(loaded.document == settings);

    Settings unchanged;
    CHECK_FALSE(assign(unchanged, "display.statusCapsule", Value(std::string("sometimes"))));
    CHECK(unchanged == Settings{});

    DeviceSettings device;
    CHECK_FALSE(setOverride(device, "display.statusCapsule", Value(std::string("always"))));
}

TEST_CASE("reduce motion and reduce transparency follow Windows unless set, and old switches carry over")
{
    CHECK(Settings{}.appearance.reducedMotion == SystemToggle::System);
    CHECK(Settings{}.appearance.reducedTransparency == SystemToggle::System);
    const Entry* motion = findSetting("appearance.reducedMotion");
    REQUIRE(motion != nullptr);
    CHECK(motion->kind == Kind::Choice);
    CHECK(motion->choices == std::vector<std::string_view>{"system", "on", "off"});
    CHECK(motion->defaultValue == Value(std::string("system")));

    const Loaded<Settings> old = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,)"
                                                R"( "appearance": {"reducedMotion": true, "reducedTransparency": false}})");
    CHECK(old.usable);
    CHECK(old.diagnostics.empty());
    CHECK(old.document.appearance.reducedMotion == SystemToggle::On);
    CHECK(old.document.appearance.reducedTransparency == SystemToggle::System);

    const Loaded<Settings> current = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,)"
                                                    R"( "appearance": {"reducedTransparency": "off"}})");
    CHECK(current.diagnostics.empty());
    CHECK(current.document.appearance.reducedTransparency == SystemToggle::Off);
    CHECK(save(current.document).find("\"reducedTransparency\": \"off\"") != std::string::npos);
}

TEST_CASE("R12: the theme starts dark and the style blue, and the style takes only blue or neutral")
{
    CHECK(Settings{}.appearance.theme == ThemeMode::Dark);
    CHECK(Settings{}.appearance.style == BackdropStyle::Blue);
    const Entry* style = findSetting("appearance.style");
    REQUIRE(style != nullptr);
    CHECK(style->kind == Kind::Choice);
    CHECK(style->page == Page::Appearance);
    CHECK(style->facets.scope == Scope::Global);
    CHECK(style->facets.live);
    CHECK(style->choices == std::vector<std::string_view>{"blue", "neutral"});
    CHECK(style->defaultValue == Value(std::string("blue")));

    Settings settings;
    CHECK(assign(settings, "appearance.style", Value(std::string("neutral"))));
    CHECK(settings.appearance.style == BackdropStyle::Neutral);
    CHECK_FALSE(assign(settings, "appearance.style", Value(std::string("wallpaper"))));
    CHECK(settings.appearance.style == BackdropStyle::Neutral);

    const Loaded<Settings> loaded = load<Settings>(R"({"format": "gamescrcpy.settings", "version": 1,)"
                                                   R"( "appearance": {"style": "neutral"}})");
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.appearance.style == BackdropStyle::Neutral);
    CHECK(save(loaded.document).find("\"style\": \"neutral\"") != std::string::npos);
    CHECK(findSetting("appearance.backdropStreaming") == nullptr);
    CHECK(findSetting("appearance.backdropIdle") == nullptr);
}

TEST_CASE("the key hints show in full for a set time, three seconds unless changed")
{
    CHECK(Settings{}.keymap.hintIntroMs == 3000);
    const Entry* duration = findSetting("keymap.hintIntroMs");
    REQUIRE(duration != nullptr);
    CHECK(duration->page == Page::Input);
    CHECK(duration->min == 500);
    CHECK(duration->max == 10'000);
    Settings settings;
    CHECK(assign(settings, "keymap.hintIntroMs", Value(std::int64_t{4500})));
    CHECK(settings.keymap.hintIntroMs == 4500);
    CHECK_FALSE(assign(settings, "keymap.hintIntroMs", Value(std::int64_t{100})));
}

TEST_CASE("the retired mouse button settings are dropped without a complaint (ADR-0070, 2026-10-28 revision)")
{
    const Loaded<Settings> loaded = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "keymap": {"hintOpacity": 40, "rightButton": "back",)"
        R"( "middleButton": "home", "backButton": "none", "forwardButton": "appSwitch"}})");
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.keymap.hintOpacity == 40);
    const std::string saved = save(loaded.document);
    CHECK(saved.find("Button") == std::string::npos);
    CHECK(findSetting("keymap.rightButton") == nullptr);
}

TEST_CASE("a status capsule turned off by the old switch stays hidden, and the old switch is dropped (UI-007)")
{
    const Loaded<Settings> off = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "display": {"showStatus": false}})");
    CHECK(off.usable);
    CHECK(off.diagnostics.empty());
    CHECK(off.document.display.statusCapsule == StatusCapsule::Hidden);
    CHECK(save(off.document).find("showStatus") == std::string::npos);

    const Loaded<Settings> on = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "display": {"showStatus": true, "sharpness": 20}})");
    CHECK(on.diagnostics.empty());
    CHECK(on.document.display.statusCapsule == StatusCapsule::Auto);
    CHECK(on.document.display.sharpness == 20);

    const Loaded<Settings> both = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1,)"
        R"( "display": {"showStatus": false, "statusCapsule": "always"}})");
    CHECK(both.diagnostics.empty());
    CHECK(both.document.display.statusCapsule == StatusCapsule::Always);
}

TEST_CASE("ADR-0099 2026-11-10: each service keeps its own thinking options, and the old switch moves onto them")
{
    const AiEndpoint fresh;
    CHECK_FALSE(fresh.thinking);
    CHECK(fresh.effort == AiEffort::Automatic);
    CHECK_FALSE(fresh.longContext);
    const Entry* effort = findSetting("assistant.anthropic.effort");
    REQUIRE(effort != nullptr);
    CHECK(effort->kind == Kind::Choice);
    CHECK(effort->choices ==
          std::vector<std::string_view>{"auto", "minimal", "low", "medium", "high", "xhigh", "max"});
    CHECK(findSetting("assistant.openai.thinking") != nullptr);
    CHECK(findSetting("assistant.openaiResponses.longContext") != nullptr);
    CHECK(findSetting("assistant.deepThinking") == nullptr);

    const Loaded<Settings> on = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1,)"
        R"( "assistant": {"deepThinking": true, "anthropic": {"model": "claude-sonnet-4-5", "thinking": false}}})");
    CHECK(on.usable);
    CHECK(on.diagnostics.empty());
    CHECK(on.document.assistant.openai.thinking);
    CHECK(on.document.assistant.openaiResponses.thinking);
    CHECK_FALSE(on.document.assistant.anthropic.thinking);
    CHECK(on.document.assistant.anthropic.model == "claude-sonnet-4-5");
    CHECK(save(on.document).find("deepThinking") == std::string::npos);

    const Loaded<Settings> off = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "assistant": {"deepThinking": false}})");
    CHECK(off.diagnostics.empty());
    CHECK_FALSE(off.document.assistant.openai.thinking);

    Settings chosen;
    REQUIRE(assign(chosen, "assistant.openai.effort", Value(std::string("minimal"))));
    CHECK(chosen.assistant.openai.effort == AiEffort::Minimal);
    CHECK_FALSE(assign(chosen, "assistant.openai.effort", Value(std::string("turbo"))));
}

TEST_CASE("a hint once shown is remembered through the file and is no setting (UI-007)")
{
    CHECK_FALSE(Settings{}.hints.mirrorToolbar);
    CHECK(save(Settings{}).find("hints") == std::string::npos);

    Settings settings;
    settings.hints.mirrorToolbar = true;
    const Loaded<Settings> loaded = load<Settings>(save(settings));
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.hints.mirrorToolbar);
    CHECK(loaded.document == settings);

    CHECK_FALSE(valueOf(settings, "hints.mirrorToolbar").has_value());
    Settings untouched;
    CHECK_FALSE(assign(untouched, "hints.mirrorToolbar", Value(true)));
    CHECK(untouched == Settings{});

    const Loaded<Settings> wrong = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "hints": {"mirrorToolbar": "yes"}})");
    CHECK(wrong.usable);
    CHECK_FALSE(wrong.document.hints.mirrorToolbar);
    CHECK(reports(wrong, Problem::WrongType, "$.hints.mirrorToolbar"));
}

TEST_CASE("ADR-0110: the guided tours already finished or skipped are kept in the settings file as a plain list")
{
    CHECK(Settings{}.hints.tours.empty());
    Settings settings;
    settings.hints.tours = {"devices", "keymap"};
    const Loaded<Settings> loaded = load<Settings>(save(settings));
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.hints.tours == std::vector<std::string>{"devices", "keymap"});
    CHECK(loaded.document == settings);
    CHECK_FALSE(valueOf(settings, "hints.tours").has_value());

    const Loaded<Settings> wrong = load<Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "hints": {"tours": ["devices", 3]}})");
    CHECK(wrong.usable);
    CHECK(wrong.document.hints.tours == std::vector<std::string>{"devices"});
    CHECK(reports(wrong, Problem::WrongType, "$.hints.tours[1]"));

    Settings many;
    for (int index = 0; index <= static_cast<int>(Hints::kMaxTours); ++index) {
        many.hints.tours.push_back("tour" + std::to_string(index));
    }
    const Loaded<Settings> capped = load<Settings>(save(many));
    CHECK(capped.document.hints.tours.size() == Hints::kMaxTours);
    CHECK(reports(capped, Problem::OutOfRange, "$.hints.tours[" + std::to_string(Hints::kMaxTours) + "]"));
}

TEST_CASE("bytes that are no UTF-8 do not stop the settings from being written")
{
    Settings settings;
    rememberConnection(settings.wireless, "10.0.0.2:5555", 1000);
    settings.wireless.recent.at("10.0.0.2:5555").name = "bad \xff name";
    const std::string json = save(settings);
    CHECK(json.find("10.0.0.2:5555") != std::string::npos);
    CHECK(load<Settings>(json).usable);
}
