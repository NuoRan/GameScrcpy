#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace gs::platform {

inline constexpr std::wstring_view kAutostartValueName = L"GameScrcpy";
inline constexpr std::wstring_view kStartHiddenArgument = L"--start-hidden";

[[nodiscard]] std::wstring autostartCommandLine(const std::wstring& program);

[[nodiscard]] bool sameAutostartCommand(std::wstring_view stored, std::wstring_view expected) noexcept;

enum class AutostartAction : std::uint8_t { None, Write, Remove };

[[nodiscard]] AutostartAction autostartAction(bool wanted, bool present, std::wstring_view stored,
                                              std::wstring_view expected) noexcept;

[[nodiscard]] bool writeAutostart(const std::wstring& command);

[[nodiscard]] bool removeAutostart();

[[nodiscard]] bool applyAutostart(bool wanted, const std::wstring& command);

}
