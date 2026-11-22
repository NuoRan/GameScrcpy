#include <gs/platform/PipeName.h>

#include <doctest/doctest.h>

#include <windows.h>

#include <cwctype>
#include <string>
#include <string_view>

namespace {

class SavedVariable
{
public:
    explicit SavedVariable(const wchar_t* name)
        : m_name(name)
    {
        const DWORD size = GetEnvironmentVariableW(m_name.c_str(), nullptr, 0);
        if (size > 0) {
            std::wstring buffer(size, L'\0');
            const DWORD length = GetEnvironmentVariableW(m_name.c_str(), buffer.data(), size);
            m_had = length > 0 && length < size;
            if (m_had) {
                buffer.resize(length);
                m_value = std::move(buffer);
            }
        }
    }
    ~SavedVariable()
    {
        if (m_had) {
            SetEnvironmentVariableW(m_name.c_str(), m_value.c_str());
        } else {
            SetEnvironmentVariableW(m_name.c_str(), nullptr);
        }
    }
    SavedVariable(const SavedVariable&) = delete;
    SavedVariable& operator=(const SavedVariable&) = delete;

    void set(std::wstring_view value) { SetEnvironmentVariableW(m_name.c_str(), std::wstring(value).c_str()); }
    void clear() { SetEnvironmentVariableW(m_name.c_str(), nullptr); }

private:
    std::wstring m_name;
    std::wstring m_value;
    bool m_had = false;
};

}

TEST_CASE("R10: the MCP pipe is named after the data folder, so two data folders listen on separate pipes")
{
    const SavedVariable data(L"GS_DATA_DIR");
    const SavedVariable pipe(L"GS_MCP_PIPE");
    data.clear();
    pipe.clear();
    CHECK(gs::platform::mcpPipeName() == L"GameScrcpy-MCP");

    data.set(L"D:\\one\\GameScrcpy");
    const std::wstring first = gs::platform::mcpPipeName();
    CHECK(first.starts_with(L"GameScrcpy-MCP-"));
    CHECK(first.size() == std::wstring_view(L"GameScrcpy-MCP-").size() + 12);
    for (const wchar_t c : first.substr(std::wstring_view(L"GameScrcpy-MCP-").size())) {
        CHECK(iswxdigit(c) != 0);
    }

    data.set(L"d:/one/./GameScrcpy/");
    CHECK(gs::platform::mcpPipeName() == first);

    data.set(L"D:\\one\\GameScrcpy2");
    CHECK(gs::platform::mcpPipeName() != first);

    pipe.set(L"chosen");
    CHECK(gs::platform::mcpPipeName() == L"chosen");
}
