#include "HostProtocol.h"

#include <array>
#include <charconv>
#include <format>

namespace gs::adb::detail {

namespace {

constexpr std::size_t kMaxRequest = 0xFFFF;

bool sendRequest(TcpStream& stream, std::string_view text)
{
    std::string framed = std::format("{:04x}", text.size());
    framed.append(text);
    return stream.writeAll(framed);
}

AdbResult<std::string> readText(TcpStream& stream, std::string_view header, std::string_view during)
{
    std::size_t length = 0;
    const auto [end, error] = std::from_chars(header.data(), header.data() + header.size(), length, 16);
    if (error != std::errc{} || end != header.data() + header.size()) {
        return failure(AdbErrorKind::Protocol, "malformed length prefix");
    }
    std::string text(length, '\0');
    if (!text.empty() && !stream.readExact(bytesOf(text))) {
        return readFailure(stream, during);
    }
    return text;
}

}

Unexpected<AdbError> failure(AdbErrorKind kind, std::string message)
{
    return makeUnexpected(AdbError{.kind = kind, .message = std::move(message)});
}

std::span<std::uint8_t> bytesOf(std::string& text) noexcept
{
    return {reinterpret_cast<std::uint8_t*>(text.data()), text.size()};
}

AdbErrorKind kindOf(IoStatus status) noexcept
{
    switch (status) {
    case IoStatus::TimedOut:
        return AdbErrorKind::TimedOut;
    case IoStatus::Interrupted:
        return AdbErrorKind::Cancelled;
    case IoStatus::Done:
    case IoStatus::Closed:
    case IoStatus::Failed:
        break;
    }
    return AdbErrorKind::Io;
}

std::string ioProblem(IoStatus status, std::string_view during, std::chrono::milliseconds timeout)
{
    switch (status) {
    case IoStatus::TimedOut:
        return std::format("the phone did not answer within {} ms {}", timeout.count(), during);
    case IoStatus::Interrupted:
        return "cancelled";
    case IoStatus::Closed:
        return "the connection closed " + std::string(during);
    case IoStatus::Failed:
        return "the connection failed " + std::string(during);
    case IoStatus::Done:
        break;
    }
    return std::string(during);
}

Unexpected<AdbError> readFailure(const TcpStream& stream, std::string_view during)
{
    const IoStatus status = stream.lastRead();
    return failure(kindOf(status), ioProblem(status, during, stream.readTimeout()));
}

Unexpected<AdbError> writeFailure(const TcpStream& stream, std::string_view during)
{
    const IoStatus status = stream.lastWrite();
    return failure(kindOf(status), ioProblem(status, during, stream.writeTimeout()));
}

AdbResult<TcpStream> connectServer(std::uint16_t port, std::chrono::milliseconds timeout)
{
    std::optional<TcpStream> stream = TcpStream::connectLoopback(port);
    if (!stream) {
        return failure(AdbErrorKind::ServerUnavailable, std::format("no adb server on port {}", port));
    }
    stream->setReadTimeout(timeout);
    stream->setWriteTimeout(timeout);
    return std::move(*stream);
}

AdbResult<std::string> readLengthPrefixed(TcpStream& stream)
{
    std::array<char, 4> header{};
    if (!stream.readExact(std::span(reinterpret_cast<std::uint8_t*>(header.data()), header.size()))) {
        return readFailure(stream, "before the length prefix");
    }
    return readText(stream, std::string_view(header.data(), header.size()), "inside a reply");
}

AdbResult<std::string> readTextOrFailure(TcpStream& stream)
{
    std::array<char, 4> header{};
    if (!stream.readExact(std::span(reinterpret_cast<std::uint8_t*>(header.data()), header.size()))) {
        return readFailure(stream, "before the reply");
    }
    const std::string_view id(header.data(), header.size());
    if (id == "FAIL") {
        AdbResult<std::string> reason = readLengthPrefixed(stream);
        if (!reason) {
            return makeUnexpected(std::move(reason.error()));
        }
        return failure(AdbErrorKind::Rejected, std::move(*reason));
    }
    return readText(stream, id, "inside a reply");
}

AdbResult<void> readStatus(TcpStream& stream)
{
    std::array<char, 4> status{};
    if (!stream.readExact(std::span(reinterpret_cast<std::uint8_t*>(status.data()), status.size()))) {
        return readFailure(stream, "before the status");
    }
    const std::string_view id(status.data(), status.size());
    if (id == "OKAY") {
        return {};
    }
    if (id == "FAIL") {
        AdbResult<std::string> reason = readLengthPrefixed(stream);
        if (!reason) {
            return makeUnexpected(std::move(reason.error()));
        }
        return failure(AdbErrorKind::Rejected, std::move(*reason));
    }
    return failure(AdbErrorKind::Protocol, "unexpected status");
}

AdbResult<void> request(TcpStream& stream, std::string_view text)
{
    if (text.size() > kMaxRequest) {
        return failure(AdbErrorKind::Protocol, "request too long");
    }
    if (!sendRequest(stream, text)) {
        return writeFailure(stream, "sending the request");
    }
    return readStatus(stream);
}

}
