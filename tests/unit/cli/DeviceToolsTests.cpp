#include "DeviceTools.h"

#include "FakeAdbServer.h"

#include <doctest/doctest.h>

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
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
        finish();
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
    std::vector<std::wstring_view> wide;
    std::vector<std::wstring> kept;
    kept.reserve(arguments.size());
    for (const std::string& argument : arguments) {
        kept.emplace_back(argument.begin(), argument.end());
    }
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

    std::string devices = "emulator-5556          device product:p model:Pixel 8 device:d transport_id:4\n";
    std::string pullContent = "pulled bytes";
    int shellExit = 0;
    std::string shellOut = "hello\n";
    std::string installOut = "Success\n";

private:
    void serve(FakeConnection& connection)
    {
        const std::string first = connection.readRequest();
        if (first == "host:version") {
            connection.write("OKAY" + FakeConnection::prefixed("0029"));
            return;
        }
        if (first == "host:devices-l") {
            connection.write("OKAY" + FakeConnection::prefixed(devices));
            return;
        }
        if (!first.starts_with("host:transport:")) {
            connection.write("FAIL" + FakeConnection::prefixed("unknown host request"));
            return;
        }
        connection.write("OKAY");
        const std::string service = connection.readRequest();
        if (service == "sync:") {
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
        m_commands.push_back(command);
        std::string out = shellOut;
        int exit = shellExit;
        if (command.starts_with("pm install")) {
            out = installOut;
            exit = installOut.starts_with("Success") ? 0 : 1;
        } else if (command.starts_with("rm -f")) {
            out.clear();
        }
        connection.write("OKAY" + shellPacket(1, out) + shellPacket(3, std::string(1, static_cast<char>(exit))));
    }

    void sync(FakeConnection& connection)
    {
        while (true) {
            const std::string id = connection.read(4);
            if (id.size() < 4) {
                return;
            }
            const std::uint32_t length = readLe32(connection);
            const std::string path = connection.read(length);
            if (id == "SEND") {
                std::string content;
                while (true) {
                    const std::string part = connection.read(4);
                    const std::uint32_t size = readLe32(connection);
                    if (part == "DONE") {
                        break;
                    }
                    content += connection.read(size);
                }
                m_pushedPath = path.substr(0, path.find(','));
                m_pushed = content;
                connection.write("OKAY" + le32(0));
            } else if (id == "RECV") {
                const std::size_t half = pullContent.size() / 2;
                connection.write("DATA" + le32(static_cast<std::uint32_t>(half)) + pullContent.substr(0, half));
                connection.write("DATA" + le32(static_cast<std::uint32_t>(pullContent.size() - half)) +
                                 pullContent.substr(half));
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

    [[nodiscard]] std::string path() const { return m_path.string(); }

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
    CHECK(contains(call.output, "\"serial\": \"emulator-5556\""));
    CHECK(contains(call.output, "\"state\": \"device\""));
    CHECK(contains(call.output, "\"model\": \"Pixel 8\""));
}

TEST_CASE("R12: gs device list says why there is no phone, as JSON, and exits 1")
{
    FakePhone phone;
    phone.devices = "R58M\tunauthorized transport_id:5\n";
    const Call call = run({"list", "--json"});
    CHECK(call.exit == 1);
    CHECK(contains(call.output, "\"ok\": false"));
    CHECK(contains(call.output, "\"devices\": ["));
    CHECK(contains(call.output, "\"state\": \"unauthorized\""));

    const Call missing = run({"push", "nope.bin", "/sdcard/nope.bin", "--json"});
    CHECK(missing.exit == 1);
    CHECK(contains(missing.output, "\"code\": \"local-file\""));
}

TEST_CASE("R12: gs device push sends the local file and reports it as JSON")
{
    FakePhone phone;
    const TempFile file("pushed bytes");
    const Call call = run({"push", file.path(), "/sdcard/Download/x.bin", "--json"});
    CHECK(call.exit == 0);
    CHECK(contains(call.output, "\"ok\": true"));
    CHECK(contains(call.output, "\"remote\": \"/sdcard/Download/x.bin\""));
    CHECK(phone.pushed == "pushed bytes");
    CHECK(phone.pushedPath == "/sdcard/Download/x.bin");
}

TEST_CASE("R12: gs device pull writes what the phone sent")
{
    FakePhone phone;
    phone.pullContent = "the phone's file";
    std::error_code error;
    const std::filesystem::path local =
        std::filesystem::temp_directory_path() / std::format("gs-device-pull-{}.bin", GetCurrentProcessId());
    std::filesystem::remove(local, error);
    const Call call = run({"pull", "/sdcard/a.bin", local.string(), "--json"});
    CHECK(call.exit == 0);
    CHECK(contains(call.output, "\"ok\": true"));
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

    phone.installOut = "Failure [INSTALL_FAILED_INSUFFICIENT_STORAGE: not enough room]\n";
    const Call refused = run({"install", apk.path(), "--json"});
    CHECK(refused.exit == 1);
    CHECK(contains(refused.output, "\"code\": \"install-failed\""));
    CHECK(contains(refused.output, "INSTALL_FAILED_INSUFFICIENT_STORAGE"));
}

TEST_CASE("R12: gs device shell prints what the command wrote and keeps its exit code")
{
    FakePhone phone;
    phone.shellOut = "Android 15\n";
    const Call ok = run({"shell", "getprop", "ro.build.version.release", "--json"});
    CHECK(ok.exit == 0);
    CHECK(contains(ok.output, "\"stdout\": \"Android 15\\n\""));
    CHECK(contains(ok.output, "\"exitCode\": 0"));
    REQUIRE(phone.commands().size() == 1);
    CHECK(phone.commands()[0] == "getprop ro.build.version.release");

    phone.shellExit = 3;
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