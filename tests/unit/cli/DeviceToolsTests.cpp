#include "DeviceTools.h"

#include "unit/adb/FakeAdbServer.h"

#include "ScriptProject.h"

#include <doctest/doctest.h>

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

using gs::adb::test::FakeAdbServer;
using gs::adb::test::FakeConnection;

namespace {

std::string le32(std::uint32_t value)
{
    std::string bytes(4, '\0');
    for (std::size_t i = 0; i < 4; ++i) {
        bytes[i] = static_cast<char>((value >> (8 * i)) & 0xFFU);
    }
    return bytes;
}

std::string le64(std::uint64_t value)
{
    return le32(static_cast<std::uint32_t>(value & 0xFFFFFFFFU)) + le32(static_cast<std::uint32_t>(value >> 32U));
}

std::uint32_t readLe32(FakeConnection& connection)
{
    const std::string bytes = connection.read(4);
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        value |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i])) << (8 * i);
    }
    return value;
}

std::string shellPacket(char id, std::string_view data)
{
    return std::string(1, id) + le32(static_cast<std::uint32_t>(data.size())) + std::string(data);
}

class Output
{
public:
    Output()
    {
        CreatePipe(&m_readOut, &m_write, &m_attributes, 64 * 1024);
        CreatePipe(&m_readErr, &m_writeErr, &m_attributes, 64 * 1024);
        m_oldOut = GetStdHandle(STD_OUTPUT_HANDLE);
        m_oldErr = GetStdHandle(STD_ERROR_HANDLE);
        SetStdHandle(STD_OUTPUT_HANDLE, m_write);
        SetStdHandle(STD_ERROR_HANDLE, m_writeErr);
    }

    ~Output()
    {
        static_cast<void>(finish());
        for (HANDLE* handle : {&m_readOut, &m_readErr}) {
            if (*handle != nullptr) {
                CloseHandle(*handle);
                *handle = nullptr;
            }
        }
    }

    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;

    [[nodiscard]] std::string finish()
    {
        if (m_done) {
            return m_out + m_err;
        }
        m_done = true;
        if (m_write != nullptr) {
            SetStdHandle(STD_OUTPUT_HANDLE, m_oldOut);
            SetStdHandle(STD_ERROR_HANDLE, m_oldErr);
            CloseHandle(m_write);
            m_write = nullptr;
            CloseHandle(m_writeErr);
            m_writeErr = nullptr;
        }
        drain(m_readOut, m_out);
        drain(m_readErr, m_err);
        return m_out + m_err;
    }

    [[nodiscard]] std::string out() const { return m_out; }
    [[nodiscard]] std::string err() const { return m_err; }

private:
    static void drain(HANDLE& read, std::string& text)
    {
        if (read == nullptr) {
            return;
        }
        char buffer[4096];
        DWORD got = 0;
        while (ReadFile(read, buffer, sizeof(buffer), &got, nullptr) && got > 0) {
            text.append(buffer, got);
        }
        CloseHandle(read);
        read = nullptr;
    }

    SECURITY_ATTRIBUTES m_attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE m_readOut = nullptr;
    HANDLE m_readErr = nullptr;
    HANDLE m_write = nullptr;
    HANDLE m_writeErr = nullptr;
    HANDLE m_oldOut = nullptr;
    HANDLE m_oldErr = nullptr;
    bool m_done = false;
    std::string m_out;
    std::string m_err;
};

class Environment
{
public:
    explicit Environment(const char* name, const std::string& value) : m_name(name)
    {
        char buffer[64] = {};
        const DWORD length = GetEnvironmentVariableA(name, buffer, sizeof(buffer));
        if (length > 0 && length < sizeof(buffer)) {
            m_had = true;
            m_old = buffer;
        }
        SetEnvironmentVariableA(name, value.c_str());
    }

    ~Environment()
    {
        SetEnvironmentVariableA(m_name.c_str(), m_had ? m_old.c_str() : nullptr);
    }

    Environment(const Environment&) = delete;
    Environment& operator=(const Environment&) = delete;

private:
    std::string m_name;
    std::string m_old;
    bool m_had = false;
};

struct Call {
    int exit = -1;
    std::string output;
    std::string err;
};

Call run(std::initializer_list<std::string> arguments)
{
    std::vector<std::wstring> kept;
    kept.reserve(arguments.size());
    for (const std::string& argument : arguments) {
        const int size = static_cast<int>(argument.size());
        const int length = MultiByteToWideChar(CP_UTF8, 0, argument.data(), size, nullptr, 0);
        std::wstring wide(static_cast<std::size_t>(std::max(length, 0)), L'\0');
        if (length > 0) {
            MultiByteToWideChar(CP_UTF8, 0, argument.data(), size, wide.data(), length);
        }
        kept.push_back(std::move(wide));
    }
    std::vector<std::wstring_view> wide;
    wide.reserve(kept.size());
    for (const std::wstring& argument : kept) {
        wide.push_back(argument);
    }
    Output output;
    const int exit = gs::cli::runDeviceCommand(wide);
    static_cast<void>(output.finish());
    return {exit, output.out(), output.err()};
}

class FakePhone
{
public:
    FakePhone()
    {
        m_server = std::make_unique<FakeAdbServer>([this](FakeConnection& connection) { serve(connection); });
        m_environment = std::make_unique<Environment>("ANDROID_ADB_SERVER_PORT", std::to_string(m_server->port()));
    }

    ~FakePhone() = default;
    FakePhone(const FakePhone&) = delete;
    FakePhone& operator=(const FakePhone&) = delete;

    [[nodiscard]] std::vector<std::string> commands() const
    {
        const std::lock_guard lock(m_mutex);
        return m_commands;
    }
    [[nodiscard]] std::string pushed() const
    {
        const std::lock_guard lock(m_mutex);
        return m_pushed;
    }
    [[nodiscard]] std::string pushedPath() const
    {
        const std::lock_guard lock(m_mutex);
        return m_pushedPath;
    }

    void setDevices(std::string text)
    {
        const std::lock_guard lock(m_mutex);
        m_devices = std::move(text);
    }

    void setPullContent(std::string text)
    {
        const std::lock_guard lock(m_mutex);
        m_pullContent = std::move(text);
    }

    void setShellOut(std::string text, int exit)
    {
        const std::lock_guard lock(m_mutex);
        m_shellOut = std::move(text);
        m_shellExit = exit;
    }

    void setInstallOut(std::string text)
    {
        const std::lock_guard lock(m_mutex);
        m_installOut = std::move(text);
    }

private:
    struct Snapshot {
        std::string devices;
        std::string pullContent;
        std::string shellOut;
        std::string installOut;
        int shellExit = 0;
    };

    [[nodiscard]] Snapshot snapshot() const
    {
        const std::lock_guard lock(m_mutex);
        return {m_devices, m_pullContent, m_shellOut, m_installOut, m_shellExit};
    }

    void serve(FakeConnection& connection)
    {
        const std::string first = connection.readRequest();
        if (first == "host:version") {
            connection.write("OKAY" + FakeConnection::prefixed("0029"));
            return;
        }
        if (first == "host:devices-l") {
            connection.write("OKAY" + FakeConnection::prefixed(snapshot().devices));
            return;
        }
        if (first.starts_with("host-serial:") && first.ends_with(":features")) {
            connection.write("OKAY" + FakeConnection::prefixed("shell_v2,stat_v2,sendrecv_v2"));
            return;
        }
        if (!first.starts_with("host:transport:")) {
            connection.write("FAIL" + FakeConnection::prefixed("unknown host request"));
            return;
        }
        connection.write("OKAY");
        const std::string service = connection.readRequest();
        if (service == "sync:") {
            connection.write("OKAY");
            sync(connection);
            return;
        }
        constexpr std::string_view kShell = "shell,v2,raw:";
        if (service.starts_with(kShell)) {
            shell(connection, service.substr(kShell.size()));
            return;
        }
        connection.write("FAIL" + FakeConnection::prefixed("unknown service"));
    }

    void shell(FakeConnection& connection, const std::string& command)
    {
        {
            const std::lock_guard lock(m_mutex);
            m_commands.push_back(command);
        }
        const Snapshot state = snapshot();
        std::string out = state.shellOut;
        int exit = state.shellExit;
        if (command.starts_with("pm install")) {
            out = state.installOut;
            exit = state.installOut.starts_with("Success") ? 0 : 1;
        } else if (command.starts_with("rm -f")) {
            out.clear();
        }
        connection.write("OKAY" + shellPacket(1, out) + shellPacket(3, std::string(1, static_cast<char>(exit))));
    }

    void sync(FakeConnection& connection)
    {
        const Snapshot state = snapshot();
        while (true) {
            const std::string id = connection.read(4);
            if (id.size() < 4) {
                return;
            }
            const std::uint32_t length = readLe32(connection);
            const std::string path = connection.read(length);
            if (id == "STAT") {
                connection.write("STAT" + le32(0100660) +
                                 le32(static_cast<std::uint32_t>(state.pullContent.size())) + le32(1700000000));
            } else if (id == "STA2") {
                connection.write("STA2" + le32(0) + le64(0) + le64(0) + le32(0100660) + le32(1) + le32(0) + le32(0) +
                                 le64(state.pullContent.size()) + le64(1700000000) + le64(1700000000) +
                                 le64(1700000000));
            } else if (id == "SEND") {
                std::string content;
                while (true) {
                    const std::string part = connection.read(4);
                    const std::uint32_t size = readLe32(connection);
                    if (part == "DONE") {
                        break;
                    }
                    content += connection.read(size);
                }
                {
                    const std::lock_guard lock(m_mutex);
                    m_pushedPath = path.substr(0, path.find(','));
                    m_pushed = content;
                }
                connection.write("OKAY" + le32(0));
            } else if (id == "RECV" || (id == "RCV2" && !path.empty())) {
                if (id == "RCV2") {
                    const std::string again = connection.read(4);
                    const std::uint32_t flags = readLe32(connection);
                    if (again != "RCV2" || flags != 0) {
                        connection.write("FAIL" + le32(13) + "unknown flags");
                        return;
                    }
                }
                const std::size_t half = state.pullContent.size() / 2;
                connection.write("DATA" + le32(static_cast<std::uint32_t>(half)) + state.pullContent.substr(0, half));
                connection.write("DATA" + le32(static_cast<std::uint32_t>(state.pullContent.size() - half)) +
                                 state.pullContent.substr(half));
                connection.write("DONE" + le32(0));
            } else if (id == "QUIT") {
                return;
            } else {
                connection.write("FAIL" + le32(7) + "unknown");
                return;
            }
        }
    }

    std::unique_ptr<FakeAdbServer> m_server;
    std::unique_ptr<Environment> m_environment;
    mutable std::mutex m_mutex;
    std::string m_devices =
        "emulator-5556          device product:p model:Pixel_8 device:d transport_id:4\n";
    std::string m_pullContent = "pulled bytes";
    int m_shellExit = 0;
    std::string m_shellOut = "hello\n";
    std::string m_installOut = "Success\n";
    std::vector<std::string> m_commands;
    std::string m_pushed;
    std::string m_pushedPath;
};

class TempFile
{
public:
    explicit TempFile(std::string_view content)
    {
        static int counter = 0;
        m_path = std::filesystem::temp_directory_path() /
                 std::format("gs-device-tests-{}-{}.bin", GetCurrentProcessId(), ++counter);
        std::ofstream file(m_path, std::ios::binary | std::ios::trunc);
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    ~TempFile()
    {
        std::error_code ignored;
        std::filesystem::remove(m_path, ignored);
    }

    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;

    [[nodiscard]] std::string path() const { return gs::cli::utf8(m_path); }

private:
    std::filesystem::path m_path;
};

bool contains(const std::string& text, std::string_view what)
{
    return text.find(what) != std::string::npos;
}

}

TEST_CASE("R12: gs device list writes the phones as JSON and exits 0")
{
    FakePhone phone;
    const Call call = run({"list", "--json"});
    CHECK(call.exit == 0);
    CHECK(contains(call.output, "\"ok\": true"));
    CHECK(contains(call.output, "\"ready\": 1"));
    CHECK(contains(call.output, "\"serial\": \"emulator-5556\""));
    CHECK(contains(call.output, "\"state\": \"device\""));
    CHECK(contains(call.output, "\"model\": \"Pixel_8\""));
}

TEST_CASE("R12: gs device list still lists phones that are not ready, and says how many are")
{
    FakePhone phone;
    phone.setDevices("R58M\tunauthorized transport_id:5\n");
    const Call call = run({"list", "--json"});
    CHECK(call.exit == 0);
    CHECK(contains(call.output, "\"ok\": true"));
    CHECK(contains(call.output, "\"ready\": 0"));
    CHECK(contains(call.output, "\"devices\": ["));
    CHECK(contains(call.output, "\"state\": \"unauthorized\""));

    const Call missing = run({"push", "nope.bin", "/sdcard/nope.bin", "--json"});
    CHECK(missing.exit == 1);
    CHECK(contains(missing.output, "\"code\": \"local-file\""));
}

TEST_CASE("R12: gs device list with a serial that is not there fails, as does a command that needs one")
{
    FakePhone phone;
    phone.setDevices("R58M\tunauthorized transport_id:5\n");
    const Call asked = run({"list", "--serial", "emulator-5556", "--json"});
    CHECK(asked.exit == 1);
    CHECK(contains(asked.output, "\"code\": \"phone-not-found\""));

    const TempFile file("pushed bytes");
    const Call push = run({"push", file.path(), "/sdcard/x.bin", "--serial", "emulator-5556", "--json"});
    CHECK(push.exit == 1);
    CHECK(contains(push.output, "\"code\": \"phone-not-found\""));
}

TEST_CASE("R12: gs device push sends the local file and reports it as JSON")
{
    FakePhone phone;
    const TempFile file("pushed bytes");
    const Call call = run({"push", file.path(), "/sdcard/Download/x.bin", "--json"});
    CHECK(call.exit == 0);
    CHECK(contains(call.output, "\"ok\": true"));
    CHECK(contains(call.output, "\"remote\": \"/sdcard/Download/x.bin\""));
    CHECK(phone.pushed() == "pushed bytes");
    CHECK(phone.pushedPath() == "/sdcard/Download/x.bin");
}

TEST_CASE("R12: gs device pull writes what the phone sent")
{
    FakePhone phone;
    phone.setPullContent("the phone's file");
    std::error_code error;
    const std::filesystem::path local =
        std::filesystem::temp_directory_path() / std::format("gs-device-pull-{}.bin", GetCurrentProcessId());
    std::filesystem::remove(local, error);
    {
        const Call call = run({"pull", "/sdcard/a.bin", gs::cli::utf8(local), "--json"});
        CHECK(call.exit == 0);
        CHECK(contains(call.output, "\"ok\": true"));
    }
    std::ifstream read(local, std::ios::binary);
    const std::string content{std::istreambuf_iterator<char>(read), std::istreambuf_iterator<char>()};
    CHECK(content == "the phone's file");
    std::filesystem::remove(local, error);
}

TEST_CASE("R12: gs device install copies the APK, installs it and cleans up")
{
    FakePhone phone;
    const TempFile apk("an apk");
    const Call ok = run({"install", apk.path(), "--json"});
    CHECK(ok.exit == 0);
    CHECK(contains(ok.output, "\"ok\": true"));
    REQUIRE(phone.commands().size() == 2);
    CHECK(phone.commands()[0].starts_with("pm install -r -t /data/local/tmp/gs-install-"));
    CHECK(phone.commands()[1].starts_with("rm -f /data/local/tmp/gs-install-"));

    phone.setInstallOut("Failure [INSTALL_FAILED_INSUFFICIENT_STORAGE: not enough room]\n");
    const Call refused = run({"install", apk.path(), "--json"});
    CHECK(refused.exit == 1);
    CHECK(contains(refused.output, "\"code\": \"install-failed\""));
    CHECK(contains(refused.output, "INSTALL_FAILED_INSUFFICIENT_STORAGE"));
}

TEST_CASE("R12: gs device shell prints what the command wrote and keeps its exit code")
{
    FakePhone phone;
    phone.setShellOut("Android 15\n", 0);
    const Call ok = run({"shell", "getprop", "ro.build.version.release", "--json"});
    CHECK(ok.exit == 0);
    CHECK(contains(ok.output, "\"stdout\": \"Android 15\\n\""));
    CHECK(contains(ok.output, "\"exitCode\": 0"));
    REQUIRE(phone.commands().size() == 1);
    CHECK(phone.commands()[0] == "getprop ro.build.version.release");

    phone.setShellOut("hello\n", 3);
    const Call failed = run({"shell", "false"});
    CHECK(failed.exit == 1);
}

TEST_CASE("R12: gs device refuses a command line it does not understand with exit code 2")
{
    FakePhone phone;
    const Call unknown = run({"nonsense", "--json"});
    CHECK(unknown.exit == 2);
    CHECK(contains(unknown.output, "\"code\": \"usage\""));

    const Call wrongArguments = run({"push", "only-one"});
    CHECK(wrongArguments.exit == 2);

    const Call noWindowWithList = run({"list", "--no-window"});
    CHECK(noWindowWithList.exit == 2);
}

TEST_CASE("R12: with --json an error is the one object on the output, with nothing printed beside it")
{
    FakePhone phone;
    phone.setDevices("R58M\tunauthorized transport_id:5\n");
    const Call failed = run({"list", "--serial", "emulator-5556", "--json"});
    CHECK(failed.exit == 1);
    CHECK(contains(failed.output, "\"code\": \"phone-not-found\""));
    CHECK(failed.err.empty());
}

TEST_CASE("R12: without --json gs device still says what went wrong in words")
{
    FakePhone phone;
    phone.setDevices("R58M\tunauthorized transport_id:5\n");
    const Call failed = run({"list", "--serial", "emulator-5556"});
    CHECK(failed.exit == 1);
    CHECK(failed.output.empty());
    CHECK(contains(failed.err, "gs device: no phone with the serial emulator-5556 is connected"));
}

TEST_CASE("R12: a command line gs device does not understand is JSON alone with --json")
{
    const Call usage = run({"nonsense", "--json"});
    CHECK(usage.exit == 2);
    CHECK(contains(usage.output, "\"code\": \"usage\""));
    CHECK(usage.err.empty());

    const Call usageInWords = run({"nonsense"});
    CHECK(usageInWords.exit == 2);
    CHECK(usageInWords.output.empty());
    CHECK(contains(usageInWords.err, "usage: gs device list"));
}

TEST_CASE("R12: logcat with --json keeps the phone's lines in the one object, error or not")
{
    FakePhone phone;
    phone.setShellOut("11-27 10:00:00.000 I/Test: one\n11-27 10:00:00.001 I/Test: two\n", 0);
    const Call logged = run({"logcat", "--json"});
    CHECK(logged.exit == 1);
    CHECK(logged.err.empty());
    CHECK(contains(logged.output, "\"ok\": false"));
    CHECK(contains(logged.output, "\"code\": \"logcat-ended\""));
    CHECK(contains(logged.output, "\"lines\": 2"));
    CHECK(contains(logged.output, "\"log\": \"11-27 10:00:00.000 I/Test: one\\n11-27 10:00:00.001 I/Test: two\\n\""));
}

TEST_CASE("R12: logcat without --json still prints the lines themselves and the word for the failure")
{
    FakePhone phone;
    phone.setShellOut("11-27 10:00:00.000 I/Test: one\n", 0);
    const Call logged = run({"logcat"});
    CHECK(logged.exit == 1);
    CHECK(contains(logged.output, "11-27 10:00:00.000 I/Test: one"));
    CHECK_FALSE(contains(logged.output, "\"ok\""));
    CHECK(contains(logged.err, "gs device: logcat ended by itself"));
}

TEST_CASE("R12: a recording that kept nothing is not announced as recorded and its folder is removed")
{
    gs::record::RecorderSummary nothing;
    nothing.durationMs = 121;
    CHECK_FALSE(gs::cli::recordingKeepsSomething(nothing));

    std::error_code error;
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / std::format("gs-device-empty-{}.gsrec", GetCurrentProcessId());
    std::filesystem::remove_all(folder, error);
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "session.json") << "{}";
    gs::cli::removeEmptyRecording(folder, nothing);
    CHECK_FALSE(std::filesystem::exists(folder));

    gs::record::RecorderSummary pictures;
    pictures.video = true;
    CHECK(gs::cli::recordingKeepsSomething(pictures));
    std::filesystem::create_directories(folder);
    gs::cli::removeEmptyRecording(folder, pictures);
    CHECK(std::filesystem::exists(folder));
    std::filesystem::remove_all(folder, error);
}

TEST_CASE("R12: a recording whose picture cannot be exported keeps its folder and says so instead of claiming a file")
{
    gs::cli::SessionEnd end;
    end.recordedSomething = true;
    end.exportedVideo = false;
    end.exportProblem = "the recording has neither a picture nor a sound";
    end.recordAsked = true;
    const gs::cli::SessionReport report = gs::cli::reportOfSession(end);
    CHECK_FALSE(report.ok());
    CHECK(report.code == "export-failed");
    CHECK(report.keep);
    CHECK_FALSE(report.wroteVideo);
    CHECK(contains(report.message, "what was recorded could not be exported"));
    CHECK(contains(report.message, "neither a picture nor a sound"));
}

TEST_CASE("R12: a session that recorded nothing at all is a failure that leaves no folder behind")
{
    gs::cli::SessionEnd end;
    end.recordAsked = true;
    end.failure = "the phone did not report its Android API level";
    const gs::cli::SessionReport report = gs::cli::reportOfSession(end);
    CHECK_FALSE(report.ok());
    CHECK(report.code == "session-failed");
    CHECK_FALSE(report.keep);
    CHECK(contains(report.message, "did not report its Android API level"));

    gs::cli::SessionEnd nothingRecorded;
    nothingRecorded.recordAsked = true;
    const gs::cli::SessionReport empty = gs::cli::reportOfSession(nothingRecorded);
    CHECK_FALSE(empty.ok());
    CHECK(empty.code == "nothing-recorded");
    CHECK_FALSE(empty.keep);
}

TEST_CASE("R12: a session that streamed and exported a picture is a success with its file")
{
    gs::cli::SessionEnd end;
    end.recordedSomething = true;
    end.exportedVideo = true;
    const gs::cli::SessionReport report = gs::cli::reportOfSession(end);
    CHECK(report.ok());
    CHECK(report.keep);
    CHECK(report.wroteVideo);
    CHECK(report.message.empty());
}
