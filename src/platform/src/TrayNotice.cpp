#include "gs/platform/TrayNotice.h"

#include "gs/base/Log.h"

#include <windows.h>

#include <shellapi.h>
#include <windowsx.h>

#include <utility>

namespace gs::platform {

namespace {

constexpr wchar_t kWindowClass[] = L"GameScrcpyTrayNotice";
constexpr UINT kCallback = WM_APP + 41;
constexpr UINT kIconId = 1;

UINT taskbarCreated()
{
    static const UINT message = RegisterWindowMessageW(L"TaskbarCreated");
    return message;
}

void call(const std::function<void()>& callback)
{
    if (callback) {
        const std::function<void()> kept = callback;
        kept();
    }
}

bool carriesAnchor(UINT event)
{
    return event == WM_CONTEXTMENU || event == NIN_SELECT || event == NIN_KEYSELECT || event == NIN_POPUPOPEN;
}

TrayMenuAnchor iconRect(HWND window)
{
    TrayMenuAnchor where;
    NOTIFYICONIDENTIFIER identifier{};
    identifier.cbSize = sizeof(identifier);
    identifier.hWnd = window;
    identifier.uID = kIconId;
    RECT icon{};
    if (Shell_NotifyIconGetRect(&identifier, &icon) != S_OK) {
        return where;
    }
    where.x = (icon.left + icon.right) / 2;
    where.y = (icon.top + icon.bottom) / 2;
    where.valid = true;
    return where;
}

TrayMenuAnchor anchorFrom(HWND window, UINT event, WPARAM wParam)
{
    if (!carriesAnchor(event)) {
        return {};
    }
    if (event == WM_CONTEXTMENU) {
        return iconRect(window);
    }
    TrayMenuAnchor where;
    const int x = GET_X_LPARAM(wParam);
    const int y = GET_Y_LPARAM(wParam);
    if (MonitorFromPoint(POINT{x, y}, MONITOR_DEFAULTTONULL) != nullptr) {
        where.x = x;
        where.y = y;
        where.valid = true;
        return where;
    }
    return iconRect(window);
}

}

struct TrayNotice::Impl {
    std::function<void()> clicked;
    std::function<void()> activated;
    std::function<void(TrayMenuAnchor)> menuRequested;
    std::wstring tip = L"GameScrcpy";
    HWND window = nullptr;
    bool added = false;

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        auto* impl = reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (impl != nullptr && message == kCallback) {
            impl->handle(LOWORD(lParam), wParam);
            return 0;
        }
        if (const UINT created = taskbarCreated(); impl != nullptr && created != 0 && message == created && impl->added) {
            impl->added = false;
            impl->add();
            return 0;
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    void handle(UINT event, WPARAM wParam)
    {
        if (event == NIN_BALLOONUSERCLICK) {
            call(clicked);
        } else if (event == WM_LBUTTONUP || event == NIN_SELECT || event == NIN_KEYSELECT) {
            call(activated ? activated : clicked);
        } else if (event == WM_CONTEXTMENU) {
            if (!bringForward(reinterpret_cast<std::uintptr_t>(window))) {
                log::warning("tray", "windows did not let the notification area window take the foreground");
            }
            if (menuRequested) {
                const TrayMenuAnchor where = anchorFrom(window, event, wParam);
                const std::function<void(TrayMenuAnchor)> kept = menuRequested;
                kept(where);
            }
        }
    }

    [[nodiscard]] NOTIFYICONDATAW icon() const
    {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = window;
        data.uID = kIconId;
        return data;
    }

    bool add()
    {
        NOTIFYICONDATAW data = icon();
        data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        data.uCallbackMessage = kCallback;
        data.hIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), L"IDI_ICON1", IMAGE_ICON,
                                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                                   LR_DEFAULTCOLOR | LR_SHARED));
        if (data.hIcon == nullptr) {
            data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        }
        wcsncpy_s(data.szTip, tip.c_str(), _TRUNCATE);
        if (Shell_NotifyIconW(NIM_ADD, &data) == FALSE) {
            return false;
        }
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
        added = true;
        return true;
    }
};

TrayNotice::TrayNotice(std::function<void()> clicked) : m_impl(std::make_unique<Impl>())
{
    m_impl->clicked = std::move(clicked);
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &Impl::windowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kWindowClass;
    if (RegisterClassExW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return;
    }
    m_impl->window =
        CreateWindowExW(WS_EX_TOOLWINDOW, kWindowClass, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, m_impl.get());
}

TrayNotice::~TrayNotice()
{
    if (m_impl->added) {
        NOTIFYICONDATAW data = m_impl->icon();
        Shell_NotifyIconW(NIM_DELETE, &data);
    }
    if (m_impl->window != nullptr) {
        DestroyWindow(m_impl->window);
    }
}

bool TrayNotice::show(const std::wstring& title, const std::wstring& text)
{
    if (!showIcon()) {
        return false;
    }
    NOTIFYICONDATAW data = m_impl->icon();
    data.uFlags = NIF_INFO;
    wcsncpy_s(data.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(data.szInfo, text.empty() ? L" " : text.c_str(), _TRUNCATE);
    data.dwInfoFlags = NIIF_INFO | NIIF_RESPECT_QUIET_TIME;
    return Shell_NotifyIconW(NIM_MODIFY, &data) != FALSE;
}

bool TrayNotice::showIcon()
{
    return m_impl->window != nullptr && (m_impl->added || m_impl->add());
}

void TrayNotice::setActivated(std::function<void()> activated)
{
    m_impl->activated = std::move(activated);
}

void TrayNotice::setToolTip(std::wstring text)
{
    if (text == m_impl->tip) {
        return;
    }
    m_impl->tip = std::move(text);
    if (!m_impl->added) {
        return;
    }
    NOTIFYICONDATAW data = m_impl->icon();
    data.uFlags = NIF_TIP | NIF_SHOWTIP;
    wcsncpy_s(data.szTip, m_impl->tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

void TrayNotice::setMenuRequested(std::function<void(TrayMenuAnchor)> requested)
{
    m_impl->menuRequested = std::move(requested);
}

bool TrayNotice::bringForward(std::uintptr_t window)
{
    const auto handle = reinterpret_cast<HWND>(window);
    return handle != nullptr && SetForegroundWindow(handle) != FALSE;
}

}
