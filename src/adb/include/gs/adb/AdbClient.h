#pragma once

#include "gs/adb/DeviceList.h"
#include "gs/adb/ForwardList.h"
#include "gs/adb/ShellProtocol.h"
#include "gs/adb/WirelessServices.h"
#include "gs/base/Expected.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace gs::platform {
class TcpStream;
}

namespace gs::adb {

enum class AdbErrorKind : std::uint8_t {
    ServerUnavailable,
    ServerTooOld,
    Rejected,
    Protocol,
    Io,
    LocalFile,
    TimedOut,
    Cancelled,
    LaunchFailed,
    ShellUnreadable,
};

enum class AdbFailureReason : std::uint8_t {
    Unknown,
    PairingCodeRejected,
    PairingServiceUnreachable,
    AddressNotUnderstood,
    AuthenticationRequired,
    NameNotResolved,
    HostUnreachable,
    ConnectionRefused,
    ConnectionTimedOut,
};

struct AdbError {
    AdbErrorKind kind = AdbErrorKind::Io;
    std::string message;
    AdbFailureReason reason = AdbFailureReason::Unknown;
    int systemError = 0;
};

template <typename T>
using AdbResult = Expected<T, AdbError>;

struct RemoteFileStat {
    std::uint32_t mode = 0;
    std::uint32_t size = 0;
    std::uint32_t mtime = 0;
};

using TransferProgress = std::function<void(std::uint64_t done, std::uint64_t total)>;

struct RemoteEntry {
    std::string name;
    bool directory = false;
    std::uint64_t size = 0;
    std::int64_t modifiedSeconds = 0;
    std::uint32_t mode = 0;
};

enum class RebootMode : std::uint8_t { Normal, Recovery, Bootloader };

enum class MakeFolder : std::uint8_t { Made, AlreadyThere, NotPermitted, Failed };

[[nodiscard]] std::string_view rebootService(RebootMode mode) noexcept;

class ShellProcess
{
public:
    ShellProcess(ShellProcess&&) noexcept;
    ShellProcess& operator=(ShellProcess&&) noexcept;
    ~ShellProcess();

    [[nodiscard]] bool writeStdin(std::span<const std::uint8_t> bytes);
    [[nodiscard]] bool closeStdin();

    [[nodiscard]] std::optional<ShellPacket> read();

    void interrupt() noexcept;

private:
    friend class AdbClient;
    explicit ShellProcess(std::unique_ptr<platform::TcpStream> stream);

    std::unique_ptr<platform::TcpStream> m_stream;
    ShellPacketParser m_parser;
};

class AdbClient
{
public:
    using TransferProgress = adb::TransferProgress;
    using RemoteEntry = adb::RemoteEntry;

    static constexpr std::uint16_t kDefaultPort = 5037;
    static constexpr int kMinimumServerVersion = 39;

    struct Timeouts {
        std::chrono::milliseconds request{10000};
        std::chrono::milliseconds shellIdle{60000};
        std::chrono::milliseconds transferIdle{60000};
        std::chrono::milliseconds wireless{45000};
    };

    explicit AdbClient(std::uint16_t port = kDefaultPort, Timeouts timeouts = {}) noexcept
        : m_port(port), m_timeouts(timeouts)
    {
    }

    [[nodiscard]] static std::uint16_t portFromSetting(std::string_view setting) noexcept;

    [[nodiscard]] std::uint16_t port() const noexcept { return m_port; }
    [[nodiscard]] const Timeouts& timeouts() const noexcept { return m_timeouts; }

    [[nodiscard]] AdbResult<int> serverVersion(std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::vector<DeviceEntry>> devices(std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::vector<std::string>> features(std::string_view serial,
                                                               std::stop_token stop = {}) const;

    [[nodiscard]] AdbResult<std::string> connect(std::string_view address, std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> disconnect(std::string_view address, std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::string> pair(std::string_view address, std::string_view code,
                                              std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::vector<WirelessService>> wirelessServices(std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::string> tcpip(std::string_view serial, std::uint16_t port,
                                               std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> waitForDevice(std::string_view serial, std::stop_token stop = {}) const;

    [[nodiscard]] AdbResult<void> reboot(std::string_view serial, RebootMode mode) const;

    [[nodiscard]] AdbResult<ShellResult> shell(std::string_view serial, std::string_view command,
                                               std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<ShellProcess> spawn(std::string_view serial, std::string_view command,
                                                std::stop_token stop = {}) const;

    [[nodiscard]] AdbResult<void> push(std::string_view serial, std::span<const std::uint8_t> content,
                                       std::string_view remotePath, std::uint32_t permissions = 0644,
                                       std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::optional<RemoteFileStat>> stat(std::string_view serial, std::string_view remotePath,
                                                                std::stop_token stop = {}) const;

    [[nodiscard]] AdbResult<std::vector<RemoteEntry>> list(std::string_view serial, std::string_view remoteDir,
                                                           std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> pushFile(std::string_view serial, const std::filesystem::path& local,
                                           std::string_view remote, TransferProgress progress = {},
                                           std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> pullFile(std::string_view serial, std::string_view remote,
                                           const std::filesystem::path& local, TransferProgress progress = {},
                                           std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> removePaths(std::string_view serial, std::span<const std::string> remotePaths,
                                              std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> renamePath(std::string_view serial, std::string_view from, std::string_view to,
                                             std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> makeFolders(std::string_view serial, std::span<const std::string> remoteDirs,
                                              std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<MakeFolder> makeFolder(std::string_view serial, std::string_view remoteDir,
                                                   std::stop_token stop = {}) const;

    [[nodiscard]] static std::string removeCommand(std::span<const std::string> remotePaths);
    [[nodiscard]] static std::string renameCommand(std::string_view from, std::string_view to);
    [[nodiscard]] static std::string makeFoldersCommand(std::span<const std::string> remoteDirs);
    [[nodiscard]] static std::string makeFolderCommand(std::string_view remoteDir);
    [[nodiscard]] static MakeFolder folderOutcome(int exitCode) noexcept;

    [[nodiscard]] AdbResult<std::uint16_t> forward(std::string_view serial, std::string_view remote,
                                                   std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> removeForward(std::string_view serial, std::uint16_t localPort,
                                                std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> reverse(std::string_view serial, std::string_view remote,
                                          std::uint16_t localPort, std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<void> removeReverse(std::string_view serial, std::string_view remote,
                                                std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::vector<ForwardEntry>> forwards(std::stop_token stop = {}) const;
    [[nodiscard]] AdbResult<std::vector<ForwardEntry>> reverses(std::string_view serial,
                                                               std::stop_token stop = {}) const;

private:
    std::uint16_t m_port;
    Timeouts m_timeouts;
};

}
