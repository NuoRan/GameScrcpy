#include "gs/platform/Autostart.h"

#include <gs/base/Log.h>

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <string>
#include <utility>

namespace gs::platform {

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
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

enum class ReadOutcome : std::uint8_t { Missing, Present, Failed };

ReadOutcome readRunValue(std::wstring& stored)
{
    DWORD type = REG_SZ;
    DWORD bytes = 0;
    const std::wstring name(kAutostartValueName);
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, kRunKey, name.c_str(), RRF_RT_REG_SZ, &type, nullptr, &bytes);
    if (status == ERROR_FILE_NOT_FOUND) {
        return ReadOutcome::Missing;
    }
    if (status == ERROR_UNSUPPORTED_TYPE || status == ERROR_DATATYPE_MISMATCH) {
        stored.clear();
        return ReadOutcome::Present;
    }
    if (status != ERROR_SUCCESS || bytes < sizeof(wchar_t)) {
        log::warning(kLog, "the startup entry cannot be read: {}", static_cast<long>(status));
        return ReadOutcome::Failed;
    }
    std::wstring buffer(bytes / sizeof(wchar_t), L'\0');
    status = RegGetValueW(HKEY_CURRENT_USER, kRunKey, name.c_str(), RRF_RT_REG_SZ, &type, buffer.data(), &bytes);
    if (status != ERROR_SUCCESS) {
        log::warning(kLog, "the startup entry cannot be read: {}", static_cast<long>(status));
        return ReadOutcome::Failed;
    }
    buffer.resize(std::wcslen(buffer.c_str()));
    stored = std::move(buffer);
    return ReadOutcome::Present;
}

}

std::wstring autostartCommandLine(const std::wstring& program)
{
    std::wstring command = L"\"" + program + L"\" " + std::wstring(kStartHiddenArgument);
    return command;
}

bool sameAutostartCommand(std::wstring_view stored, std::wstring_view expected) noexcept
{
    if (stored.empty() || expected.empty()) {
        return false;
    }
    return sameText(stored, expected);
}

AutostartAction autostartAction(bool wanted, bool present, std::wstring_view stored,
                               std::wstring_view expected) noexcept
{
    if (wanted) {
        return present && sameAutostartCommand(stored, expected) ? AutostartAction::None : AutostartAction::Write;
    }
    return present ? AutostartAction::Remove : AutostartAction::None;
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

bool applyAutostart(bool wanted, const std::wstring& command)
{
    std::wstring stored;
    const ReadOutcome outcome = readRunValue(stored);
    if (outcome == ReadOutcome::Failed) {
        return false;
    }
    switch (autostartAction(wanted, outcome == ReadOutcome::Present, stored, command)) {
    case AutostartAction::None:
        return true;
    case AutostartAction::Write:
        return writeAutostart(command);
    case AutostartAction::Remove:
        return removeAutostart();
    }
    return true;
}

}
