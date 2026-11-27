#include "gs/platform/Autostart.h"

#include <gs/base/Log.h>

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <string>
#include <utility>
#include <vector>

namespace gs::platform {

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kStartupApprovedKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr std::string_view kLog = "autostart";

wchar_t folded(wchar_t letter) noexcept
{
    return static_cast<wchar_t>(std::towlower(static_cast<wint_t>(letter)));
}

bool sameText(std::wstring_view left, std::wstring_view right) noexcept
{
    return left.size() == right.size() &&
           std::ranges::equal(left, right, [](wchar_t a, wchar_t b) { return folded(a) == folded(b); });
}

std::wstring readTextValue(std::wstring_view subKey, std::wstring_view name, bool& present, bool& readFailed)
{
    present = false;
    readFailed = false;
    const std::wstring key(subKey);
    const std::wstring valueName(name);
    DWORD type = REG_SZ;
    DWORD bytes = 0;
    LSTATUS status =
        RegGetValueW(HKEY_CURRENT_USER, key.c_str(), valueName.c_str(), RRF_RT_REG_SZ, &type, nullptr, &bytes);
    if (status == ERROR_FILE_NOT_FOUND) {
        return {};
    }
    if (status == ERROR_UNSUPPORTED_TYPE || status == ERROR_DATATYPE_MISMATCH) {
        present = true;
        return {};
    }
    if (status != ERROR_SUCCESS || bytes < sizeof(wchar_t)) {
        log::warning(kLog, "the startup entry cannot be read: {}", static_cast<long>(status));
        readFailed = true;
        return {};
    }
    std::wstring buffer(bytes / sizeof(wchar_t), L'\0');
    status = RegGetValueW(HKEY_CURRENT_USER, key.c_str(), valueName.c_str(), RRF_RT_REG_SZ, &type, buffer.data(),
                          &bytes);
    if (status != ERROR_SUCCESS) {
        log::warning(kLog, "the startup entry cannot be read: {}", static_cast<long>(status));
        readFailed = true;
        return {};
    }
    buffer.resize(std::wcslen(buffer.c_str()));
    present = true;
    return buffer;
}

}

std::wstring autostartCommandLine(const std::wstring& program)
{
    return L"\"" + program + L"\" " + std::wstring(kStartHiddenArgument);
}

std::wstring programInCommand(std::wstring_view command)
{
    while (!command.empty() && command.front() == L' ') {
        command.remove_prefix(1);
    }
    if (command.empty()) {
        return {};
    }
    if (command.front() == L'"') {
        command.remove_prefix(1);
        const std::size_t closing = command.find(L'"');
        return std::wstring(command.substr(0, closing == std::wstring_view::npos ? command.size() : closing));
    }
    const std::size_t space = command.find(L' ');
    return std::wstring(command.substr(0, space == std::wstring_view::npos ? command.size() : space));
}

bool sameAutostartCommand(std::wstring_view stored, std::wstring_view expected) noexcept
{
    if (stored.empty() || expected.empty()) {
        return false;
    }
    return sameText(stored, expected);
}

bool commandRunsProgram(std::wstring_view command, std::wstring_view program) noexcept
{
    if (command.empty() || program.empty()) {
        return false;
    }
    return sameText(programInCommand(command), program);
}

AutostartValue autostartValue(std::wstring& command)
{
    bool present = false;
    bool readFailed = false;
    command = readTextValue(kRunKey, kAutostartValueName, present, readFailed);
    if (readFailed) {
        command.clear();
        return AutostartValue::Unreadable;
    }
    return present ? AutostartValue::Present : AutostartValue::Missing;
}

AutostartEntry autostartEntryOf(AutostartValue value, std::wstring_view stored, std::wstring_view program) noexcept
{
    switch (value) {
    case AutostartValue::Missing:
        return AutostartEntry::Missing;
    case AutostartValue::Unreadable:
        return AutostartEntry::Unreadable;
    case AutostartValue::Present:
        break;
    }
    if (stored.empty()) {
        return AutostartEntry::Unreadable;
    }
    return commandRunsProgram(stored, program) ? AutostartEntry::ThisProgram : AutostartEntry::AnotherProgram;
}

StartupApproved startupApprovedFrom(std::span<const std::uint8_t> bytes) noexcept
{
    if (bytes.size() < 4) {
        return StartupApproved::Unknown;
    }
    const std::uint32_t state = static_cast<std::uint32_t>(bytes[0]) |
                                (static_cast<std::uint32_t>(bytes[1]) << 8) |
                                (static_cast<std::uint32_t>(bytes[2]) << 16) |
                                (static_cast<std::uint32_t>(bytes[3]) << 24);
    if (state == 2) {
        return StartupApproved::Allowed;
    }
    if (state == 3) {
        return StartupApproved::Disabled;
    }
    return StartupApproved::Unknown;
}

StartupApproved startupApproved()
{
    const std::wstring key(kStartupApprovedKey);
    const std::wstring valueName(kAutostartValueName);
    DWORD type = REG_BINARY;
    DWORD bytes = 0;
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, key.c_str(), valueName.c_str(), RRF_RT_REG_BINARY, &type, nullptr,
                                  &bytes);
    if (status == ERROR_FILE_NOT_FOUND) {
        return StartupApproved::Allowed;
    }
    if (status != ERROR_SUCCESS || bytes == 0) {
        log::warning(kLog, "the startup approval state cannot be read: {}", static_cast<long>(status));
        return StartupApproved::Unknown;
    }
    std::vector<std::uint8_t> buffer(bytes, 0);
    status = RegGetValueW(HKEY_CURRENT_USER, key.c_str(), valueName.c_str(), RRF_RT_REG_BINARY, &type, buffer.data(),
                          &bytes);
    if (status != ERROR_SUCCESS) {
        log::warning(kLog, "the startup approval state cannot be read: {}", static_cast<long>(status));
        return StartupApproved::Unknown;
    }
    buffer.resize(bytes);
    return startupApprovedFrom(buffer);
}

bool writeAutostart(const std::wstring& command)
{
    HKEY opened = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr,
                        &opened, nullptr) != ERROR_SUCCESS) {
        log::warning(kLog, "the startup entry cannot be opened for writing");
        return false;
    }
    const std::wstring name(kAutostartValueName);
    const LSTATUS status =
        RegSetValueExW(opened, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()),
                       static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(opened);
    if (status != ERROR_SUCCESS) {
        log::warning(kLog, "the startup entry cannot be written: {}", static_cast<long>(status));
        return false;
    }
    return true;
}

bool removeAutostart()
{
    const std::wstring name(kAutostartValueName);
    const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, name.c_str());
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_SUCCESS) {
        return true;
    }
    log::warning(kLog, "the startup entry cannot be removed: {}", static_cast<long>(status));
    return false;
}

AutostartStep autostartStep(std::wstring_view recorded, AutostartValue value, std::wstring_view stored,
                            std::wstring_view current) noexcept
{
    if (recorded.empty() || value != AutostartValue::Present) {
        return AutostartStep::None;
    }
    if (!sameAutostartCommand(stored, recorded)) {
        return AutostartStep::None;
    }
    return sameAutostartCommand(stored, current) ? AutostartStep::None : AutostartStep::Rewrite;
}

AutostartChange autostartChange(bool on, AutostartValue value, std::wstring_view stored,
                                std::wstring_view program) noexcept
{
    if (value == AutostartValue::Unreadable) {
        return AutostartChange::Leave;
    }
    if (on) {
        const std::wstring wanted = autostartCommandLine(std::wstring(program));
        return value == AutostartValue::Present && sameAutostartCommand(stored, wanted) ? AutostartChange::Leave
                                                                                       : AutostartChange::Write;
    }
    if (value != AutostartValue::Present) {
        return AutostartChange::Leave;
    }
    return commandRunsProgram(stored, program) ? AutostartChange::Remove : AutostartChange::Leave;
}

}
