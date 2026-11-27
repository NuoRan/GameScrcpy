#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace gs::platform {

inline constexpr std::wstring_view kAutostartValueName = L"GameScrcpy";
inline constexpr std::wstring_view kStartHiddenArgument = L"--start-hidden";

[[nodiscard]] std::wstring autostartCommandLine(const std::wstring& program);
[[nodiscard]] std::wstring programInCommand(std::wstring_view command);
[[nodiscard]] bool commandRunsProgram(std::wstring_view command, std::wstring_view program) noexcept;
[[nodiscard]] bool sameAutostartCommand(std::wstring_view stored, std::wstring_view expected) noexcept;

enum class AutostartValue : std::uint8_t { Missing, Present, Unreadable };
enum class AutostartEntry : std::uint8_t { Missing, ThisProgram, AnotherProgram, Unreadable };
enum class StartupApproved : std::uint8_t { Allowed, Disabled, Unknown };

[[nodiscard]] AutostartValue autostartValue(std::wstring& command);
[[nodiscard]] AutostartEntry autostartEntryOf(AutostartValue value, std::wstring_view stored,
                                               std::wstring_view program) noexcept;
[[nodiscard]] StartupApproved startupApproved();
[[nodiscard]] StartupApproved startupApprovedFrom(std::span<const std::uint8_t> bytes) noexcept;

[[nodiscard]] bool writeAutostart(const std::wstring& command);
[[nodiscard]] bool removeAutostart();

enum class AutostartStep : std::uint8_t { None, Rewrite };
[[nodiscard]] AutostartStep autostartStep(std::wstring_view recorded, AutostartValue value, std::wstring_view stored,
                                          std::wstring_view current) noexcept;

enum class AutostartChange : std::uint8_t { Write, Remove, Leave };
[[nodiscard]] AutostartChange autostartChange(bool on, AutostartValue value, std::wstring_view stored,
                                              std::wstring_view program) noexcept;

}
