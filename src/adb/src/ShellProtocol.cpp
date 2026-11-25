#include "gs/adb/ShellProtocol.h"

#include "Wire.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace gs::adb {

void ShellPacketParser::feed(std::span<const std::uint8_t> bytes)
{
    if (m_consumed > 0) {
        m_buffer.erase(m_buffer.begin(), m_buffer.begin() + static_cast<std::ptrdiff_t>(m_consumed));
        m_consumed = 0;
    }
    m_buffer.insert(m_buffer.end(), bytes.begin(), bytes.end());
}

std::optional<ShellPacket> ShellPacketParser::next()
{
    if (m_failed || m_buffer.size() - m_consumed < kShellHeaderSize) {
        return std::nullopt;
    }
    const std::uint8_t* header = m_buffer.data() + m_consumed;
    const std::size_t length = detail::loadLe32(header + 1);
    if (length > kMaxPacket) {
        m_failed = true;
        return std::nullopt;
    }
    if (m_buffer.size() - m_consumed < kShellHeaderSize + length) {
        return std::nullopt;
    }
    ShellPacket packet;
    packet.id = header[0];
    packet.data.assign(header + kShellHeaderSize, header + kShellHeaderSize + length);
    m_consumed += kShellHeaderSize + length;
    return packet;
}

std::string shellQuote(std::string_view argument)
{
    std::string quoted;
    quoted.reserve(argument.size() + 2);
    quoted.push_back('\'');
    for (const char c : argument) {
        if (c == '\'') {
            quoted.append("'\\''");
        } else {
            quoted.push_back(c);
        }
    }
    quoted.push_back('\'');
    return quoted;
}

namespace {

std::string_view trimmedLine(std::string_view text) noexcept
{
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!text.empty() && blank(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && blank(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

}

PmOutcome pmOutcome(std::string_view out, std::string_view err)
{
    constexpr std::string_view kSuccess = "Success";
    constexpr std::string_view kFailure = "Failure [";
    PmOutcome outcome;
    for (const std::string_view text : {out, err}) {
        std::size_t start = 0;
        while (start < text.size()) {
            const std::size_t end = std::min(text.find('\n', start), text.size());
            const std::string_view line = trimmedLine(text.substr(start, end - start));
            if (line == kSuccess) {
                outcome.ok = true;
            } else if (const std::size_t at = line.find(kFailure); at != std::string_view::npos) {
                std::string_view inside = line.substr(at + kFailure.size());
                if (const std::size_t close = inside.find_first_of("]:");
                    close != std::string_view::npos) {
                    inside = inside.substr(0, close);
                }
                return {.ok = false, .code = std::string(trimmedLine(inside))};
            }
            start = end + 1;
        }
    }
    return outcome;
}

}
