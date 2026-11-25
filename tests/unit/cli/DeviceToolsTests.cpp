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
        SECURITY_ATTRIBUTES attributes{};
        attributes.nLength = sizeof(attributes);
        attributes.bInheritHandle = TRUE;
        CreatePipe(&m_read, &m_write, &attributes, 0);
        m_oldOut = GetStdHandle(STD_OUTPUT_HANDLE);
        m_oldErr = GetStdHandle(STD_ERROR_HANDLE);
        SetStdHandle(STD_OUTPUT_HANDLE, m_write);
        SetStdHandle(STD_ERROR_HANDLE, m_write);
    }

    ~Output()
    {
        static_cast<void>(finish());
        if (m_read != nullptr) {
            CloseHandle(m_read);
        }
    }

    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;

    [[nodiscard]] std::string finish()
    {
        if (m_write != nullptr) {
            SetStdHandle(STD_OUTPUT_HANDLE, m_oldOut);
            SetStdHandle(STD_ERROR_HANDLE, m_oldErr);
            CloseHandle(m_write);
            m_write = nullptr;
        }
        if (m_read == nullptr) {
            return m_text;
        }
        char buffer[4096];
        DWORD read = 0;
        while (ReadFile(m_read, buffer, sizeof(buffer), &read, nullptr) && read > 0) {
            m_text.append(buffer, read);
        }
        CloseHandle(m_read);
        m_read = nullptr;
        return m_text;
    }

private:
    HANDLE m_read = nullptr;
    HANDLE m_write = nullptr;
    HANDLE m_oldOut = nullptr;
    HANDLE m_oldErr = nullptr;
    std::string m_text;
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
    return {exit, output.finish()};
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