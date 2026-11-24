#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace gs::platform {

enum class IoStatus : std::uint8_t { Done, Closed, TimedOut, Interrupted, Failed };

class TcpStream
{
public:
    TcpStream() noexcept = default;
    TcpStream(TcpStream&& other) noexcept;
    TcpStream& operator=(TcpStream&& other) noexcept;
    TcpStream(const TcpStream&) = delete;
    TcpStream& operator=(const TcpStream&) = delete;
    ~TcpStream();

    [[nodiscard]] static std::optional<TcpStream> connectLoopback(std::uint16_t port);

    void setReadTimeout(std::chrono::milliseconds timeout) noexcept;
    void setWriteTimeout(std::chrono::milliseconds timeout) noexcept;
    [[nodiscard]] std::chrono::milliseconds readTimeout() const noexcept { return m_readTimeout; }
    [[nodiscard]] std::chrono::milliseconds writeTimeout() const noexcept { return m_writeTimeout; }

    [[nodiscard]] bool writeAll(std::span<const std::uint8_t> bytes) noexcept;
    [[nodiscard]] bool writeAll(std::string_view text) noexcept;
    [[nodiscard]] bool readExact(std::span<std::uint8_t> bytes) noexcept;
    [[nodiscard]] std::size_t readSome(std::span<std::uint8_t> bytes) noexcept;

    [[nodiscard]] IoStatus lastRead() const noexcept { return m_lastRead; }
    [[nodiscard]] IoStatus lastWrite() const noexcept { return m_lastWrite; }
    [[nodiscard]] bool readTimedOut() const noexcept { return m_lastRead == IoStatus::TimedOut; }
    [[nodiscard]] bool writeTimedOut() const noexcept { return m_lastWrite == IoStatus::TimedOut; }
    [[nodiscard]] bool interrupted() const noexcept { return m_interrupted.load(std::memory_order_acquire); }

    void interrupt() noexcept;

private:
    static constexpr std::uintptr_t kInvalid = ~std::uintptr_t{0};

    explicit TcpStream(std::uintptr_t socket) noexcept : m_socket(socket) {}
    void close() noexcept;

    std::uintptr_t m_socket = kInvalid;
    std::chrono::milliseconds m_readTimeout{0};
    std::chrono::milliseconds m_writeTimeout{0};
    IoStatus m_lastRead = IoStatus::Done;
    IoStatus m_lastWrite = IoStatus::Done;
    std::atomic<bool> m_interrupted{false};
};

}
