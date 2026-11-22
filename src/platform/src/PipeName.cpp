#include "gs/platform/PipeName.h"

#include "gs/platform/Crypto.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace gs::platform {

namespace {

std::wstring environmentText(const wchar_t* name)
{
    std::wstring buffer(64, L'\0');
    for (;;) {
        const DWORD length = GetEnvironmentVariableW(name, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size()) {
            buffer.resize(length);
            return buffer;
        }
        buffer.resize(length);
    }
}

std::string utf8Of(std::wstring_view text)
{
    if (text.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr,
                                         nullptr);
    if (size <= 0) {
        return {};
    }
    std::string bytes(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), bytes.data(), size, nullptr, nullptr);
    return bytes;
}

}

std::wstring mcpPipeName()
{
    const std::wstring overridden = environmentText(L"GS_MCP_PIPE");
    if (!overridden.empty()) {
        return overridden;
    }
    std::wstring name = L"GameScrcpy-MCP";
    const std::wstring data = environmentText(L"GS_DATA_DIR");
    if (data.empty()) {
        return name;
    }
    std::wstring cleaned = std::filesystem::path(data).lexically_normal().generic_wstring();
    while (!cleaned.empty() && cleaned.back() == L'/') {
        cleaned.pop_back();
    }
    std::ranges::transform(cleaned, cleaned.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    const std::string bytes = utf8Of(cleaned);
    const Sha256Digest digest = sha256(std::span(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()));
    const std::string hex = toHex(digest);
    name += L'-';
    name.append(hex.begin(), hex.begin() + 12);
    return name;
}

}
