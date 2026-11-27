#include "gs/platform/Accessibility.h"

#include <windows.h>

namespace gs::platform {

namespace {

using ClientsAreListening = BOOL(WINAPI*)();

ClientsAreListening clientsAreListening() noexcept
{
    static const ClientsAreListening entry = [] {
        const HMODULE library = ::LoadLibraryExW(L"UIAutomationCore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (library == nullptr) {
            return static_cast<ClientsAreListening>(nullptr);
        }
        return reinterpret_cast<ClientsAreListening>(
            reinterpret_cast<void*>(::GetProcAddress(library, "UiaClientsAreListening")));
    }();
    return entry;
}

}

bool systemAnimationsOn() noexcept
{
    BOOL on = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) == FALSE) {
        return true;
    }
    return on != FALSE;
}

bool systemTransparencyOn() noexcept
{
    DWORD value = 1;
    DWORD size = sizeof(value);
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                                        L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &value, &size);
    return status != ERROR_SUCCESS || value != 0;
}

std::optional<bool> uiAutomationClientsListening() noexcept
{
    const ClientsAreListening listening = clientsAreListening();
    if (listening == nullptr) {
        return std::nullopt;
    }
    return listening() != FALSE;
}

}
