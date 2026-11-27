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

std::wstring folded(std::wstring_view text)
{
    std::wstring lowered(text);
    std::ranges::transform(lowered, lowered.begin(), [](wchar_t letter) {
        return static_cast<wchar_t>(std::towlower(static_cast<wint_t>(letter)));
    });
    return lowered;
}

bool readRunValue(std::wstring& stored)
{
    DWORD type = REG_SZ;
    DWORD bytes = 0;
    const std::wstring name(kAutostartValueName);
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, kRunKey, name.c_str(), RRF_RT_REG_SZ, &type, nullptr, &bytes);
    if (status == ERROR_FILE_NOT_FOUND) {
        return false;
    }
    if (status != ERROR_SUCCESS || bytes < sizeof(wchar_t)) {
        log::warning(kLog, "the startup entry cannot be read: {}", static_cast<long>(status));
        return false;
    }
    std::wstring buffer(bytes / sizeof(wchar_t), L'\0');
    status = RegGetValueW(HKEY_CURRENT_USER, kRunKey, name.c_str(), RRF_RT_REG_SZ, &type, buffer.data(), &bytes);
    if (status != ERROR_SUCCESS) {
        log::warning(kLog, "the startup entry cannot be read: {}", static_cast<long>(status));
        return false;
    }
    buffer.resize(std::wcslen(buffer.c_str()));
    stored = std::move(buffer);
    return true;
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
    return folded(stored) == folded(expected);
}

bool autostartCommand(std::wstring& stored)
{
    stored.clear();
    return readRunValue(stored);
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
    const bool present = readRunValue(stored);
    if (wanted) {
        if (present && sameAutostartCommand(stored, command)) {
            return true;
        }
        return writeAutostart(command);
    }
    if (!present) {
        return true;
    }
    return removeAutostart();
}

}