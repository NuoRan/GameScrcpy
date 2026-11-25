#include <gs/platform/WindowFrame.h>

#include <doctest/doctest.h>

#include <windows.h>

#include <vector>

using gs::platform::keepFrameActive;
using gs::platform::showFrameActivation;

namespace {

struct Call {
    std::uintptr_t window = 0;
    unsigned message = 0;
    std::uintptr_t wParam = 0;
    std::intptr_t lParam = 0;
};

std::vector<Call> g_calls;

std::intptr_t recordingProcedure(std::uintptr_t window, unsigned message, std::uintptr_t wParam,
                                 std::intptr_t lParam)
{
    g_calls.push_back({window, message, wParam, lParam});
    return FALSE;
}

LRESULT CALLBACK keepingProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    const MSG msg{window, message, wParam, lParam, 0, {}};
    if (const auto result = keepFrameActive(&msg, reinterpret_cast<std::uintptr_t>(window))) {
        return *result;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

class TestWindow {
public:
    explicit TestWindow(WNDPROC procedure)
    {
        const wchar_t* name = procedure == &DefWindowProcW ? L"GsFramePlain" : L"GsFrameKept";
        WNDCLASSEXW type{};
        type.cbSize = sizeof(type);
        type.lpfnWndProc = procedure;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = name;
        RegisterClassExW(&type);
        m_window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, name, L"", WS_OVERLAPPEDWINDOW, -32000,
                                   -32000, 320, 240, nullptr, nullptr, type.hInstance, nullptr);
    }
    ~TestWindow()
    {
        if (m_window != nullptr) {
            DestroyWindow(m_window);
        }
    }
    TestWindow(const TestWindow&) = delete;
    TestWindow& operator=(const TestWindow&) = delete;

    [[nodiscard]] HWND handle() const { return m_window; }
    [[nodiscard]] bool drawnActive() const
    {
        WINDOWINFO info{};
        info.cbSize = sizeof(info);
        return GetWindowInfo(m_window, &info) != FALSE && (info.dwWindowStatus & WS_ACTIVECAPTION) != 0;
    }

private:
    HWND m_window = nullptr;
};

}

TEST_CASE("R12: losing focus still lets the default handling draw the frame active, and the loss goes ahead")
{
    const auto window = static_cast<std::uintptr_t>(0x5150);
    for (const WPARAM state : {WPARAM{FALSE}, WPARAM{TRUE}}) {
        g_calls.clear();
        const MSG msg{reinterpret_cast<HWND>(window), WM_NCACTIVATE, state, 0x2468, 0, {}};

        const auto result = keepFrameActive(&msg, window, recordingProcedure);

        REQUIRE(result.has_value());
        CHECK(*result == TRUE);
        REQUIRE(g_calls.size() == 1);
        CHECK(g_calls[0].window == window);
        CHECK(g_calls[0].message == static_cast<unsigned>(WM_NCACTIVATE));
        CHECK(g_calls[0].wParam == static_cast<std::uintptr_t>(TRUE));
        CHECK(g_calls[0].lParam == 0x2468);
    }
}

TEST_CASE("R12: other windows, other messages and a window without a backdrop are left to the usual handling")
{
    g_calls.clear();
    const auto window = static_cast<std::uintptr_t>(0x5150);
    const MSG other{reinterpret_cast<HWND>(0x7170), WM_NCACTIVATE, FALSE, 0, 0, {}};
    const MSG activate{reinterpret_cast<HWND>(window), WM_ACTIVATE, WA_INACTIVE, 0, 0, {}};
    const MSG focus{reinterpret_cast<HWND>(window), WM_KILLFOCUS, 0, 0, 0, {}};
    const MSG frame{reinterpret_cast<HWND>(window), WM_NCACTIVATE, FALSE, 0, 0, {}};

    CHECK_FALSE(keepFrameActive(&other, window, recordingProcedure).has_value());
    CHECK_FALSE(keepFrameActive(&activate, window, recordingProcedure).has_value());
    CHECK_FALSE(keepFrameActive(&focus, window, recordingProcedure).has_value());
    CHECK_FALSE(keepFrameActive(&frame, 0, recordingProcedure).has_value());
    CHECK_FALSE(keepFrameActive(nullptr, window, recordingProcedure).has_value());
    CHECK(g_calls.empty());
}

TEST_CASE("R12: a real window keeps its frame active through a loss of focus, unlike a plain one")
{
    const TestWindow plain(&DefWindowProcW);
    const TestWindow kept(&keepingProcedure);
    REQUIRE(plain.handle() != nullptr);
    REQUIRE(kept.handle() != nullptr);

    SendMessageW(plain.handle(), WM_NCACTIVATE, TRUE, 0);
    SendMessageW(kept.handle(), WM_NCACTIVATE, TRUE, 0);
    REQUIRE(plain.drawnActive());
    REQUIRE(kept.drawnActive());

    CHECK(SendMessageW(plain.handle(), WM_NCACTIVATE, FALSE, 0) == TRUE);
    CHECK(SendMessageW(kept.handle(), WM_NCACTIVATE, FALSE, 0) == TRUE);

    CHECK_FALSE(plain.drawnActive());
    CHECK(kept.drawnActive());
}

TEST_CASE("R12: the frame is shown active while it should be and as the window really is otherwise")
{
    const TestWindow plain(&DefWindowProcW);
    REQUIRE(plain.handle() != nullptr);
    REQUIRE(GetActiveWindow() != plain.handle());

    showFrameActivation(reinterpret_cast<std::uintptr_t>(plain.handle()), true);
    CHECK(plain.drawnActive());

    showFrameActivation(reinterpret_cast<std::uintptr_t>(plain.handle()), false);
    CHECK_FALSE(plain.drawnActive());

    showFrameActivation(0, true);
}
