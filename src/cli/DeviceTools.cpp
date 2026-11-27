#include "DeviceTools.h"

#include "ScriptProject.h"

#include <gs/adb/AdbClient.h>
#include <gs/adb/ServerLauncher.h>
#include <gs/adb/ShellProtocol.h>
#include <gs/base/BuildInfo.h>
#include <gs/protocol/Messages.h>
#include <gs/record/Mp4Export.h>
#include <gs/record/Recorder.h>
#include <gs/record/Recording.h>
#include <gs/script/Session.h>
#include <gs/session/AdbServerHost.h>
#include <gs/session/Session.h>

#include <nlohmann/json.hpp>

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace gs::cli {

namespace {

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;
using namespace std::chrono_literals;

constexpr std::string_view kDeviceUsage =
    "usage: gs device list [--serial <serial>] [--json]\n"
    "       gs device mirror [--no-window] [--record <file>] [--serial <serial>] [--json]\n"
    "       gs device record <file> [--time-limit <seconds>] [--serial <serial>] [--json]\n"
    "       gs device shot <file> [--serial <serial>] [--json]\n"
    "       gs device install <apk> [--serial <serial>] [--json]\n"
    "       gs device push <local> <remote> [--serial <serial>] [--json]\n"
    "       gs device pull <remote> <local> [--serial <serial>] [--json]\n"
    "       gs device shell <command>... [--serial <serial>] [--json]\n"
    "       gs device logcat [--serial <serial>] [--json]\n"
    "       gs device battery [--serial <serial>] [--json]\n";

constexpr std::size_t kMostCommandOutput = std::size_t{64} << 20U;
constexpr std::uint32_t kVideoBitrate = 8'000'000;
constexpr std::uint32_t kAudioBitrate = 128'000;

struct Fail {
    std::string code;
    std::string message;
};

struct Options {
    std::string verb;
    std::vector<std::string> positional;
    std::string serial;
    std::string record;
    int timeLimitSeconds = 0;
    bool json = false;
    bool noWindow = false;
};

std::atomic<std::function<void()>*> g_interrupt{nullptr};

BOOL WINAPI onBreak(DWORD signal)
{
    if (signal != CTRL_C_EVENT && signal != CTRL_BREAK_EVENT) {
        return FALSE;
    }
    std::function<void()>* interrupt = g_interrupt.load();
    if (interrupt == nullptr || !*interrupt) {
        return FALSE;
    }
    (*interrupt)();
    return TRUE;
}

std::string stateName(adb::DeviceState state)
{
    switch (state) {
    case adb::DeviceState::Device:
        return "device";
    case adb::DeviceState::Offline:
        return "offline";
    case adb::DeviceState::Unauthorized:
        return "unauthorized";
    case adb::DeviceState::Authorizing:
        return "authorizing";
    case adb::DeviceState::Connecting:
        return "connecting";
    case adb::DeviceState::Recovery:
        return "recovery";
    case adb::DeviceState::Sideload:
        return "sideload";
    case adb::DeviceState::Bootloader:
        return "bootloader";
    case adb::DeviceState::NoPermissions:
        return "no-permissions";
    case adb::DeviceState::Host:
        return "host";
    case adb::DeviceState::Unknown:
        break;
    }
    return "unknown";
}

std::string describe(const adb::AdbError& error)
{
    std::string text = error.message.empty() ? std::string("the adb command failed") : error.message;
    if (error.systemError != 0) {
        text += std::format(" (error {})", error.systemError);
    }
    return text;
}

Fail failOf(const adb::AdbError& error)
{
    switch (error.kind) {
    case adb::AdbErrorKind::ServerUnavailable:
        return {"adb-unavailable", describe(error)};
    case adb::AdbErrorKind::ServerTooOld:
        return {"adb-too-old", describe(error)};
    case adb::AdbErrorKind::Rejected:
        return {"phone-refused", describe(error)};
    case adb::AdbErrorKind::Protocol:
        return {"adb-protocol", describe(error)};
    case adb::AdbErrorKind::Io:
        return {"adb-io", describe(error)};
    case adb::AdbErrorKind::LocalFile:
        return {"local-file", describe(error)};
    case adb::AdbErrorKind::TimedOut:
        return {"timed-out", describe(error)};
    case adb::AdbErrorKind::Cancelled:
        return {"cancelled", describe(error)};
    case adb::AdbErrorKind::LaunchFailed:
        return {"adb-launch-failed", describe(error)};
    }
    return {"adb-io", describe(error)};
}

template <typename T>
std::optional<T> number(std::string_view text)
{
    T value{};
    const auto read = std::from_chars(text.data(), text.data() + text.size(), value);
    if (read.ec != std::errc{} || read.ptr != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

std::optional<Options> parse(const std::vector<std::string>& args)
{
    if (args.empty()) {
        return std::nullopt;
    }
    Options options;
    options.verb = args.front();
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& argument = args[i];
        if (argument == "--json") {
            options.json = true;
        } else if (argument == "--no-window") {
            options.noWindow = true;
        } else if (argument == "--serial" && i + 1 < args.size()) {
            options.serial = args[++i];
        } else if (argument == "--record" && i + 1 < args.size()) {
            options.record = args[++i];
        } else if (argument == "--time-limit" && i + 1 < args.size()) {
            const std::optional<int> seconds = number<int>(args[++i]);
            if (!seconds || *seconds <= 0) {
                return std::nullopt;
            }
            options.timeLimitSeconds = *seconds;
        } else if (argument == "-h" || argument == "--help") {
            return std::nullopt;
        } else if (argument.starts_with("--")) {
            return std::nullopt;
        } else {
            options.positional.push_back(argument);
        }
    }
    const std::size_t count = options.positional.size();
    if (!options.record.empty() && options.verb != "mirror") {
        return std::nullopt;
    }
    if (options.noWindow && options.verb != "mirror") {
        return std::nullopt;
    }
    if (options.timeLimitSeconds > 0 && options.verb != "record") {
        return std::nullopt;
    }
    if ((options.verb == "record" || options.verb == "shot" || options.verb == "install") && count != 1) {
        return std::nullopt;
    }
    if ((options.verb == "push" || options.verb == "pull") && count != 2) {
        return std::nullopt;
    }
    if (options.verb == "shell" && count < 1) {
        return std::nullopt;
    }
    if ((options.verb == "list" || options.verb == "mirror" || options.verb == "logcat" ||
         options.verb == "battery") &&
        count != 0) {
        return std::nullopt;
    }
    const bool known = options.verb == "list" || options.verb == "mirror" || options.verb == "record" ||
                       options.verb == "shot" || options.verb == "install" || options.verb == "push" ||
                       options.verb == "pull" || options.verb == "shell" || options.verb == "logcat" ||
                       options.verb == "battery";
    return known ? std::optional<Options>(std::move(options)) : std::nullopt;
}

void printJson(const Json& value)
{
    writeTo(Stream::Out, value.dump(2, ' ', false, Json::error_handler_t::replace) + "\n");
}

void printText(std::string_view text)
{
    writeTo(Stream::Out, text);
}

int reportUsage(bool json)
{
    if (json) {
        printJson(Json{{"ok", false}, {"error", {{"code", "usage"}, {"message", "the command line is not understood"}}},
                       {"usage", kDeviceUsage}});
        return kUsage;
    }
    writeTo(Stream::Error, kDeviceUsage);
    return kUsage;
}

int reportFail(bool json, const Fail& fail)
{
    if (json) {
        printJson(Json{{"ok", false}, {"error", {{"code", fail.code}, {"message", fail.message}}}});
        return kProblems;
    }
    writeTo(Stream::Error, "gs device: " + fail.message + "\n");
    return kProblems;
}

std::string environmentText(const char* name)
{
    std::string value(32767, '\0');
    const DWORD length = GetEnvironmentVariableA(name, value.data(), static_cast<DWORD>(value.size()));
    if (length == 0 || length >= value.size()) {
        return {};
    }
    value.resize(length);
    return value;
}

fs::path adbExecutable()
{
    const fs::path bundled = programFolder() / "adb" / "adb.exe";
    std::error_code error;
    if (fs::exists(bundled, error)) {
        return bundled;
    }
    if (const std::string sdk = environmentText("ANDROID_HOME"); !sdk.empty()) {
        const fs::path fromSdk = pathOf(sdk) / "platform-tools" / "adb.exe";
        if (fs::exists(fromSdk, error)) {
            return fromSdk;
        }
    }
    return {};
}

struct Ready {
    adb::AdbClient adb;
    std::string serial;
};

std::optional<Fail> chooseSerial(const adb::AdbClient& adb, const std::string& wanted, std::string& serial)
{
    const adb::AdbResult<std::vector<adb::DeviceEntry>> listed = adb.devices();
    if (!listed) {
        return failOf(listed.error());
    }
    std::vector<std::string> ready;
    std::vector<std::string> others;
    for (const adb::DeviceEntry& entry : *listed) {
        if (entry.state == adb::DeviceState::Device) {
            ready.push_back(entry.serial);
        } else {
            others.push_back(entry.serial);
        }
    }
    if (!wanted.empty()) {
        if (std::ranges::find(ready, wanted) != ready.end()) {
            serial = wanted;
            return std::nullopt;
        }
        if (std::ranges::find(others, wanted) != others.end()) {
            return Fail{"phone-not-ready", "the phone " + wanted + " is listed but not ready for adb"};
        }
        return Fail{"phone-not-found", "no phone with the serial " + wanted + " is connected"};
    }
    if (ready.empty()) {
        return Fail{"no-phone", "no phone is connected with adb debugging on"};
    }
    if (ready.size() > 1) {
        std::string names;
        for (const std::string& each : ready) {
            names += (names.empty() ? "" : ", ") + each;
        }
        return Fail{"several-phones", "several phones are connected (" + names + "); choose one with --serial"};
    }
    serial = ready.front();
    return std::nullopt;
}

std::optional<Fail> connect(const Options& options, Ready& ready)
{
    ready.adb = adb::AdbClient(adb::AdbClient::portFromSetting(environmentText("ANDROID_ADB_SERVER_PORT")));
    const fs::path executable = adbExecutable();
    if (!executable.empty()) {
        if (const adb::AdbResult<int> server = adb::ensureServer(ready.adb, executable); !server) {
            return failOf(server.error());
        }
    }
    return chooseSerial(ready.adb, options.serial, ready.serial);
}

int listPhones(const Options& options)
{
    adb::AdbClient adb(adb::AdbClient::portFromSetting(environmentText("ANDROID_ADB_SERVER_PORT")));
    const fs::path executable = adbExecutable();
    if (!executable.empty()) {
        if (const adb::AdbResult<int> server = adb::ensureServer(adb, executable); !server) {
            return reportFail(options.json, failOf(server.error()));
        }
    }
    const adb::AdbResult<std::vector<adb::DeviceEntry>> listed = adb.devices();
    if (!listed) {
        return reportFail(options.json, failOf(listed.error()));
    }
    std::vector<adb::DeviceEntry> entries = *listed;
    if (!options.serial.empty()) {
        std::erase_if(entries, [&options](const adb::DeviceEntry& entry) { return entry.serial != options.serial; });
        if (entries.empty()) {
            return reportFail(options.json,
                              {"phone-not-found", "no phone with the serial " + options.serial + " is connected"});
        }
    }
    const int ready = static_cast<int>(std::ranges::count_if(entries, [](const adb::DeviceEntry& entry) {
        return entry.state == adb::DeviceState::Device;
    }));
    if (options.json) {
        Json rows = Json::array();
        for (const adb::DeviceEntry& entry : entries) {
            Json row{{"serial", entry.serial}, {"state", stateName(entry.state)}};
            if (!entry.model.empty()) {
                row["model"] = entry.model;
            }
            if (!entry.product.empty()) {
                row["product"] = entry.product;
            }
            if (!entry.device.empty()) {
                row["device"] = entry.device;
            }
            rows.push_back(std::move(row));
        }
        printJson(Json{{"ok", true}, {"ready", ready}, {"devices", std::move(rows)}});
    } else if (entries.empty()) {
        printText("no phones are connected\n");
    } else {
        std::string text;
        for (const adb::DeviceEntry& entry : entries) {
            text += entry.serial + "  " + stateName(entry.state);
            if (!entry.model.empty()) {
                text += "  " + entry.model;
            }
            text += "\n";
        }
        if (ready == 0) {
            text += "no phone is ready for adb\n";
        }
        printText(text);
    }
    return kSuccess;
}

int pushFile(const Options& options)
{
    const fs::path local = pathOf(options.positional[0]);
    std::error_code error;
    if (!fs::is_regular_file(local, error)) {
        return reportFail(options.json, {"local-file", "the local file " + options.positional[0] + " cannot be read"});
    }
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    const adb::AdbResult<void> pushed = ready.adb.pushFile(ready.serial, local, options.positional[1]);
    if (!pushed) {
        return reportFail(options.json, failOf(pushed.error()));
    }
    if (options.json) {
        printJson(Json{{"ok", true}, {"serial", ready.serial}, {"local", options.positional[0]},
                       {"remote", options.positional[1]}});
    } else {
        printText("pushed " + options.positional[0] + " to " + options.positional[1] + "\n");
    }
    return kSuccess;
}

int pullFile(const Options& options)
{
    const fs::path local = pathOf(options.positional[1]);
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    const adb::AdbResult<void> pulled = ready.adb.pullFile(ready.serial, options.positional[0], local);
    if (!pulled) {
        return reportFail(options.json, failOf(pulled.error()));
    }
    if (options.json) {
        printJson(Json{{"ok", true}, {"serial", ready.serial}, {"remote", options.positional[0]},
                       {"local", options.positional[1]}});
    } else {
        printText("pulled " + options.positional[0] + " to " + options.positional[1] + "\n");
    }
    return kSuccess;
}

int installApk(const Options& options)
{
    const fs::path apk = pathOf(options.positional[0]);
    std::error_code error;
    if (!fs::is_regular_file(apk, error)) {
        return reportFail(options.json, {"local-file", "the APK " + options.positional[0] + " cannot be read"});
    }
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    std::random_device device;
    const std::string remote = std::format("/data/local/tmp/gs-install-{:08x}{:08x}.apk", device(), device());
    const adb::AdbResult<void> pushed = ready.adb.pushFile(ready.serial, apk, remote);
    if (!pushed) {
        return reportFail(options.json, failOf(pushed.error()));
    }
    const adb::AdbResult<adb::ShellResult> installed =
        ready.adb.shell(ready.serial, "pm install -r -t " + remote);
    const adb::AdbResult<adb::ShellResult> cleaned = ready.adb.shell(ready.serial, "rm -f " + remote);
    if (installed) {
        const adb::PmOutcome outcome = adb::pmOutcome(installed->out, installed->err);
        if (installed->exitCode == 0 && outcome.ok && outcome.code.empty()) {
            if (options.json) {
                printJson(Json{{"ok", true}, {"serial", ready.serial}, {"apk", options.positional[0]}});
            } else {
                printText("installed " + options.positional[0] + "\n");
            }
            return kSuccess;
        }
        std::string message = outcome.code;
        if (message.empty()) {
            message = installed->out.empty() ? "the phone did not confirm the install" : installed->out;
        }
        if (!cleaned) {
            message += "; the copy of the APK stays in " + remote;
        }
        return reportFail(options.json, {"install-failed", message});
    }
    std::string message = describe(installed.error());
    if (!cleaned) {
        message += "; the copy of the APK stays in " + remote;
    }
    return reportFail(options.json, {"install-failed", message});
}

std::string joinArguments(const std::vector<std::string>& words)
{
    std::string command;
    for (const std::string& word : words) {
        if (!command.empty()) {
            command += ' ';
        }
        command += word;
    }
    return command;
}

int shellCommand(const Options& options)
{
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    const adb::AdbResult<adb::ShellResult> result = ready.adb.shell(ready.serial, joinArguments(options.positional));
    if (!result) {
        return reportFail(options.json, failOf(result.error()));
    }
    if (options.json) {
        printJson(Json{{"ok", result->exitCode == 0}, {"serial", ready.serial},
                       {"exitCode", result->exitCode}, {"stdout", result->out}, {"stderr", result->err}});
    } else {
        printText(result->out);
        writeTo(Stream::Error, result->err);
    }
    return result->exitCode == 0 ? kSuccess : kProblems;
}

int battery(const Options& options)
{
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    const adb::AdbResult<adb::ShellResult> result =
        ready.adb.shell(ready.serial, "cat /sys/class/power_supply/battery/capacity");
    if (!result) {
        return reportFail(options.json, failOf(result.error()));
    }
    const std::string text = result->out;
    const std::optional<int> percent = number<int>(text.substr(0, text.find_first_of("\r\n")));
    if (result->exitCode != 0 || !percent) {
        return reportFail(options.json, Fail{"battery-unknown", "the phone did not say how full its battery is"});
    }
    if (options.json) {
        printJson(Json{{"ok", true}, {"serial", ready.serial}, {"percent", *percent}});
    } else {
        printText(std::to_string(*percent) + "%\n");
    }
    return kSuccess;
}

std::optional<Fail> streamShell(const adb::AdbClient& adb, const std::string& serial, const std::string& command,
                                std::size_t limit, std::string& out, std::string& err, int& exitCode)
{
    adb::AdbResult<adb::ShellProcess> process = adb.spawn(serial, command);
    if (!process) {
        return failOf(process.error());
    }
    exitCode = -1;
    while (const std::optional<adb::ShellPacket> packet = process->read()) {
        const std::string_view data(reinterpret_cast<const char*>(packet->data.data()), packet->data.size());
        switch (static_cast<adb::ShellPacketId>(packet->id)) {
        case adb::ShellPacketId::Stdout:
            out.append(data);
            break;
        case adb::ShellPacketId::Stderr:
            err.append(data);
            break;
        case adb::ShellPacketId::Exit:
            exitCode = packet->data.empty() ? 0 : packet->data.front();
            return std::nullopt;
        default:
            break;
        }
        if (out.size() + err.size() > limit) {
            process->interrupt();
            return Fail{"too-much-output", "the phone wrote more than the command can hold"};
        }
    }
    return Fail{"shell-closed", "the shell closed before the command finished"};
}

int takeShot(const Options& options)
{
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    std::string shot;
    std::string err;
    int exitCode = -1;
    if (const std::optional<Fail> problem =
            streamShell(ready.adb, ready.serial, "screencap -p", kMostCommandOutput, shot, err, exitCode)) {
        return reportFail(options.json, *problem);
    }
    if (exitCode != 0) {
        return reportFail(options.json, {"screenshot-failed", "the phone did not take a screenshot"});
    }
    const fs::path file = pathOf(options.positional[0]);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(shot.data(), static_cast<std::streamsize>(shot.size()));
    out.close();
    if (!out) {
        return reportFail(options.json, {"local-file", "the screenshot cannot be written to " + options.positional[0]});
    }
    if (options.json) {
        printJson(Json{{"ok", true}, {"serial", ready.serial}, {"file", options.positional[0]},
                       {"bytes", shot.size()}});
    } else {
        printText("saved " + options.positional[0] + "\n");
    }
    return kSuccess;
}

int logcat(const Options& options)
{
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    adb::AdbResult<adb::ShellProcess> process = ready.adb.spawn(ready.serial, "logcat");
    if (!process) {
        return reportFail(options.json, failOf(process.error()));
    }
    std::atomic<bool> stopped{false};
    std::atomic<adb::ShellProcess*> running{&*process};
    std::function<void()> interrupt = [&] {
        adb::ShellProcess* live = running.load();
        if (live != nullptr) {
            live->interrupt();
        }
        stopped.store(true);
    };
    g_interrupt.store(&interrupt);
    SetConsoleCtrlHandler(&onBreak, TRUE);
    std::string kept;
    std::size_t lines = 0;
    bool tooLong = false;
    bool ended = false;
    while (!stopped.load()) {
        const std::optional<adb::ShellPacket> packet = process->read();
        if (!packet) {
            ended = true;
            break;
        }
        if (static_cast<adb::ShellPacketId>(packet->id) == adb::ShellPacketId::Stdout) {
            const std::string_view text(reinterpret_cast<const char*>(packet->data.data()), packet->data.size());
            lines += static_cast<std::size_t>(std::ranges::count(text, '\n'));
            if (options.json) {
                if (kept.size() + text.size() > kMostCommandOutput) {
                    tooLong = true;
                    break;
                }
                kept.append(text);
            } else {
                printText(text);
            }
        } else if (static_cast<adb::ShellPacketId>(packet->id) == adb::ShellPacketId::Exit) {
            ended = true;
            break;
        }
    }
    running.store(nullptr);
    g_interrupt.store(nullptr);
    SetConsoleCtrlHandler(&onBreak, FALSE);
    process->interrupt();
    if (ended && !stopped.load()) {
        if (!options.json) {
            return reportFail(false, {"logcat-ended", "logcat ended by itself"});
        }
        printJson(Json{{"ok", false},
                       {"serial", ready.serial},
                       {"error", {{"code", "logcat-ended"}, {"message", "logcat ended by itself"}}},
                       {"lines", lines},
                       {"log", std::move(kept)}});
        return kProblems;
    }
    if (tooLong) {
        return reportFail(options.json,
                          {"logcat-too-long", std::format("logcat wrote more than {} MB, which is more than one JSON "
                                                          "object can hold; pipe it through gs device shell with a "
                                                          "filter instead",
                                                          kMostCommandOutput >> 20U)});
    }
    if (options.json) {
        printJson(Json{{"ok", true}, {"serial", ready.serial}, {"lines", lines}, {"log", std::move(kept)}});
    }
    return kSuccess;
}

struct SessionRun {
    bool record = false;
    fs::path file;
};

fs::path recordingFolder(const fs::path& asked)
{
    const std::wstring extension = asked.extension().wstring();
    if (extension == pathOf(record::kRecordingExtension).wstring()) {
        return asked;
    }
    const fs::path video = extension == L".mp4" ? asked : fs::path(asked.native() + L".mp4");
    fs::path folder = video;
    folder.replace_extension(pathOf(record::kRecordingExtension));
    return folder;
}

class RunListener final : public session::SessionListener
{
public:
    explicit RunListener(record::Recorder* recorder) : m_recorder(recorder) {}

    void onVideoPacket(const protocol::MediaPacket& packet) override
    {
        if (m_recorder != nullptr) {
            m_recorder->video(packet);
        }
    }

    void onAudioPacket(const protocol::MediaPacket& packet) override
    {
        if (m_recorder != nullptr) {
            m_recorder->audio(packet);
        }
    }

    void onMessage(const protocol::ToClientMessage& message) override
    {
        if (const auto* notice = std::get_if<protocol::Notice>(&message);
            notice != nullptr && notice->level == protocol::NoticeLevel::Error) {
            m_refused.store(true);
        }
    }

    void onStateChanged(const session::SessionState& state) override
    {
        {
            const std::lock_guard lock(m_mutex);
            if (state.phase == session::SessionPhase::Streaming) {
                m_streamed = true;
            }
            if (state.phase == session::SessionPhase::Failed) {
                m_failure = state.failure ? state.failure->detail : std::string("the session failed");
                m_ended = true;
            } else if (state.phase == session::SessionPhase::Stopped) {
                m_ended = true;
            }
        }
        m_changed.notify_all();
    }

    [[nodiscard]] bool waitUntilOver(std::optional<std::chrono::steady_clock::time_point> deadline)
    {
        std::unique_lock lock(m_mutex);
        const auto done = [this] { return m_ended; };
        if (!deadline) {
            m_changed.wait(lock, done);
            return true;
        }
        return m_changed.wait_until(lock, *deadline, done);
    }

    [[nodiscard]] bool streamed() const
    {
        const std::lock_guard lock(m_mutex);
        return m_streamed;
    }
    [[nodiscard]] bool refused() const noexcept { return m_refused.load(); }
    [[nodiscard]] std::string failure() const
    {
        const std::lock_guard lock(m_mutex);
        return m_failure;
    }

private:
    record::Recorder* m_recorder = nullptr;
    mutable std::mutex m_mutex;
    std::condition_variable m_changed;
    bool m_ended = false;
    bool m_streamed = false;
    std::string m_failure;
    std::atomic<bool> m_refused{false};
};

int runDeviceSession(const Options& options, const adb::AdbClient& adb, const std::string& serial,
                     const SessionRun& run)
{
    const fs::path package = programFolder() / "gs-server.apk";
    std::error_code error;
    if (!fs::is_regular_file(package, error)) {
        return reportFail(options.json, {"server-missing", "the server gs-server.apk is not next to gs.exe"});
    }
    const std::shared_ptr<const session::ServerPackage> loaded = session::ServerPackage::load(package);
    if (loaded == nullptr) {
        return reportFail(options.json, {"server-missing", "the server package cannot be read"});
    }

    std::shared_ptr<record::Recorder> recorder;
    fs::path plan;
    if (run.record) {
        plan = recordingFolder(run.file);
        if (fs::exists(plan, error)) {
            return reportFail(options.json, {"recording-exists", "the folder " + utf8(plan) + " exists already"});
        }
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::system_clock::now().time_since_epoch())
                             .count();
        auto made = record::Recorder::start(record::RecorderOptions{
            .folder = plan, .device = script::DeviceInfo{.model = serial}, .startedAtMs = now});
        if (!made) {
            return reportFail(options.json, {"recording-failed", made.error().text});
        }
        recorder = std::move(*made);
    }

    session::SessionOptions sessionOptions;
    sessionOptions.clientVersion = std::string(buildInfo().version);
    if (run.record) {
        protocol::ConfigureVideo video;
        video.codec = protocol::VideoCodec::H264;
        video.bitrate = kVideoBitrate;
        sessionOptions.video = video;
        protocol::ConfigureAudio audio;
        audio.enabled = true;
        audio.bitrate = kAudioBitrate;
        sessionOptions.audio = audio;
    }

    RunListener listener(recorder.get());
    session::Session live(std::make_unique<session::AdbServerHost>(adb, serial, loaded, session::TransportChoice::AdbTunnel),
                          sessionOptions, listener);
    live.start();

    std::function<void()> interrupt = [&listener, &live] { live.stop(); };
    g_interrupt.store(&interrupt);
    SetConsoleCtrlHandler(&onBreak, TRUE);
    const std::optional<std::chrono::steady_clock::time_point> deadline =
        options.timeLimitSeconds > 0
            ? std::optional(std::chrono::steady_clock::now() + std::chrono::seconds(options.timeLimitSeconds))
            : std::nullopt;
    const bool over = listener.waitUntilOver(deadline);
    if (!over) {
        live.stop();
    }
    const bool stopped = live.waitStopped(std::chrono::seconds(5));
    SetConsoleCtrlHandler(&onBreak, FALSE);
    g_interrupt.store(nullptr);

    const std::string failure = listener.failure();
    std::optional<record::RecorderSummary> summary;
    if (recorder != nullptr) {
        summary = recorder->stop();
        recorder.reset();
    }
    const bool keptSomething = summary && recordingKeepsSomething(*summary);
    if (summary) {
        removeEmptyRecording(plan, *summary);
    }
    std::vector<record::ExportedVideo> exported;
    std::string exportProblem;
    if (keptSomething) {
        auto files = record::exportMp4(plan);
        if (files) {
            exported = std::move(*files);
        } else {
            exportProblem = files.error();
        }
    }
    Json recording = Json::object();
    if (keptSomething) {
        Json parts = Json::array();
        for (const record::ExportedVideo& part : exported) {
            parts.push_back(utf8(part.file));
        }
        recording = {{"folder", utf8(plan)},
                     {"durationMs", summary->durationMs},
                     {"video", summary->video},
                     {"audio", summary->audio},
                     {"videos", std::move(parts)}};
        if (!exported.empty()) {
            recording["file"] = utf8(exported.front().file);
        }
    }
    SessionEnd outcome;
    outcome.recordedSomething = keptSomething;
    outcome.exportedVideo = !exported.empty();
    outcome.exportProblem = exportProblem;
    outcome.failure = failure;
    outcome.refused = listener.refused();
    outcome.stoppedInTime = stopped;
    outcome.recordAsked = run.record;
    const SessionReport result = reportOfSession(outcome);
    const bool ok = result.ok();
    if (options.json) {
        Json report{{"ok", ok}, {"serial", serial}, {"streamed", listener.streamed()}};
        if (!ok) {
            report["error"] = {{"code", result.code}, {"message", result.message}};
        }
        if (!result.warning.empty()) {
            report["warning"] = result.warning;
        }
        if (result.keep) {
            report["recording"] = std::move(recording);
        }
        printJson(report);
    } else {
        if (result.keep) {
            if (result.wroteVideo) {
                printText("recorded " + utf8(exported.front().file) + "\n");
                for (std::size_t index = 1; index < exported.size(); ++index) {
                    printText("wrote " + utf8(exported[index].file) + "\n");
                }
            } else {
                printText("kept the recording in " + utf8(plan) + ", without making a video\n");
            }
        } else if (!run.record) {
            printText("connected to " + serial + ", not mirroring\n");
        }
        if (!result.warning.empty()) {
            writeTo(Stream::Error, "gs device: " + result.warning + "\n");
        }
        if (!ok) {
            writeTo(Stream::Error, "gs device: " + result.message + "\n");
        }
    }
    return ok ? kSuccess : kProblems;
}

int mirror(const Options& options)
{
    if (!options.noWindow) {
        return reportFail(options.json,
                          {"window-unsupported",
                           "gs has no interface, so it cannot open a mirror window; add --no-window to keep a session"});
    }
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    SessionRun run;
    run.record = !options.record.empty();
    run.file = run.record ? pathOf(options.record) : fs::path();
    return runDeviceSession(options, ready.adb, ready.serial, run);
}

int record(const Options& options)
{
    Ready ready;
    if (const std::optional<Fail> problem = connect(options, ready)) {
        return reportFail(options.json, *problem);
    }
    SessionRun run;
    run.record = true;
    run.file = pathOf(options.positional[0]);
    return runDeviceSession(options, ready.adb, ready.serial, run);
}

int dispatch(const Options& options)
{
    if (options.verb == "list") {
        return listPhones(options);
    }
    if (options.verb == "push") {
        return pushFile(options);
    }
    if (options.verb == "pull") {
        return pullFile(options);
    }
    if (options.verb == "install") {
        return installApk(options);
    }
    if (options.verb == "shell") {
        return shellCommand(options);
    }
    if (options.verb == "battery") {
        return battery(options);
    }
    if (options.verb == "shot") {
        return takeShot(options);
    }
    if (options.verb == "logcat") {
        return logcat(options);
    }
    if (options.verb == "mirror") {
        return mirror(options);
    }
    if (options.verb == "record") {
        return record(options);
    }
    return reportUsage(options.json);
}

}

bool recordingKeepsSomething(const record::RecorderSummary& recording) noexcept
{
    return recording.video || recording.audio || recording.events > 0 || recording.operations > 0;
}

void removeEmptyRecording(const std::filesystem::path& folder, const record::RecorderSummary& recording)
{
    if (recordingKeepsSomething(recording)) {
        return;
    }
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

SessionReport reportOfSession(const SessionEnd& end)
{
    SessionReport report;
    report.keep = end.recordedSomething;
    report.wroteVideo = end.exportedVideo;
    const auto add = [&report](std::string_view text) {
        if (!report.message.empty()) {
            report.message += "; ";
        }
        report.message += text;
    };
    if (!end.failure.empty()) {
        add(end.failure);
        report.code = "session-failed";
    }
    if (!end.exportProblem.empty()) {
        add("what was recorded could not be exported: " + end.exportProblem);
        if (report.code.empty()) {
            report.code = "export-failed";
        }
    }
    if (report.message.empty() && end.refused) {
        add("the phone refused something during the session");
        report.code = "session-refused";
    }
    if (report.message.empty() && end.recordAsked && !end.recordedSomething) {
        add("nothing was recorded, so the recording folder is removed");
        report.code = "nothing-recorded";
    }
    if (!end.stoppedInTime) {
        report.warning = "the session did not stop within 5 seconds";
    }
    return report;
}

int runDeviceCommand(const std::vector<std::wstring_view>& args)
{
    std::vector<std::string> words;
    words.reserve(args.size());
    for (const std::wstring_view argument : args) {
        const int size = static_cast<int>(argument.size());
        const int length = WideCharToMultiByte(CP_UTF8, 0, argument.data(), size, nullptr, 0, nullptr, nullptr);
        std::string text(static_cast<std::size_t>(std::max(length, 0)), '\0');
        if (length > 0) {
            WideCharToMultiByte(CP_UTF8, 0, argument.data(), size, text.data(), length, nullptr, nullptr);
        }
        words.push_back(std::move(text));
    }
    if (args.empty()) {
        return reportUsage(false);
    }
    const std::optional<Options> options = parse(words);
    if (!options) {
        return reportUsage(std::ranges::any_of(words, [](const std::string& word) { return word == "--json"; }));
    }
    return dispatch(*options);
}

}