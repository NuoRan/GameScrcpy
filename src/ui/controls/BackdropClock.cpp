#include "BackdropClock.h"

#include <QtCore/QMetaObject>
#include <QtCore/QRandomGenerator>

#include <algorithm>
#include <array>

#include <windows.h>
#include <dwmapi.h>

namespace {

std::vector<BackdropClock*>& clocks()
{
    static std::vector<BackdropClock*> all;
    return all;
}

void CALLBACK windowEvent(HWINEVENTHOOK, DWORD, HWND window, LONG object, LONG child, DWORD, DWORD)
{
    if (window == nullptr || object != OBJID_WINDOW || child != CHILDID_SELF ||
        GetAncestor(window, GA_ROOT) != window) {
        return;
    }
    for (BackdropClock* clock : clocks()) {
        clock->windowsMoved();
    }
}

bool cloaked(HWND window)
{
    BOOL hidden = FALSE;
    return SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &hidden, sizeof(hidden))) && hidden != FALSE;
}

RECT boundsOf(HWND window)
{
    RECT bounds{};
    if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds)))) {
        GetWindowRect(window, &bounds);
    }
    return bounds;
}

bool opaque(HWND window)
{
    const LONG_PTR extended = GetWindowLongPtrW(window, GWL_EXSTYLE);
    if ((extended & WS_EX_TRANSPARENT) != 0) {
        return false;
    }
    if ((extended & WS_EX_LAYERED) == 0) {
        return true;
    }
    BYTE alpha = 0;
    DWORD flags = 0;
    return GetLayeredWindowAttributes(window, nullptr, &alpha, &flags) != FALSE && (flags & LWA_ALPHA) != 0 &&
           alpha == 255;
}

bool hidesBelow(HWND window)
{
    return IsWindowVisible(window) != FALSE && IsIconic(window) == FALSE && !cloaked(window) && opaque(window);
}

}

BackdropClock::BackdropClock(QObject* parent) : QObject(parent)
{
    m_clock.start();
    const std::optional<quint32> chosen = seedFrom(qgetenv("GS_BACKDROP_SEED"));
    m_seed = chosen.has_value() ? *chosen : QRandomGenerator::global()->generate();
    m_fixedTime = timeFrom(qgetenv("GS_BACKDROP_TIME"));
    clocks().push_back(this);
    constexpr std::array<std::pair<DWORD, DWORD>, 6> kEvents{{
        {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
        {EVENT_SYSTEM_MOVESIZEEND, EVENT_SYSTEM_MOVESIZEEND},
        {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND},
        {EVENT_OBJECT_SHOW, EVENT_OBJECT_HIDE},
        {EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE},
        {EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED},
    }};
    for (const auto& [first, last] : kEvents) {
        if (HWINEVENTHOOK hook = SetWinEventHook(first, last, nullptr, windowEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
            hook != nullptr) {
            m_hooks.push_back(hook);
        }
    }
}

BackdropClock::~BackdropClock()
{
    for (void* hook : m_hooks) {
        UnhookWinEvent(static_cast<HWINEVENTHOOK>(hook));
    }
    std::erase(clocks(), this);
}

std::optional<quint32> BackdropClock::seedFrom(const QByteArray& text)
{
    bool ok = false;
    const qulonglong value = text.trimmed().toULongLong(&ok);
    if (!ok || value > 0xFFFFFFFFull) {
        return std::nullopt;
    }
    return static_cast<quint32>(value);
}

std::optional<double> BackdropClock::timeFrom(const QByteArray& text)
{
    bool ok = false;
    const double value = text.trimmed().toDouble(&ok);
    if (!ok || !qIsFinite(value) || value < 0) {
        return std::nullopt;
    }
    return value;
}

double BackdropClock::now() const
{
    if (m_fixedTime.has_value()) {
        return *m_fixedTime;
    }
    return static_cast<double>(m_clock.nsecsElapsed()) / 1e9;
}

bool BackdropClock::covered(QWindow* window)
{
    if (window == nullptr) {
        return false;
    }
    const auto found = std::find_if(m_watched.begin(), m_watched.end(),
                                    [window](const Watched& kept) { return kept.window == window; });
    if (found != m_watched.end()) {
        return found->covered;
    }
    m_watched.push_back({window, coveredNow(window)});
    connect(window, &QWindow::visibilityChanged, this, &BackdropClock::windowsMoved);
    connect(window, &QObject::destroyed, this, [this] {
        std::erase_if(m_watched, [](const Watched& kept) { return kept.window.isNull(); });
    });
    return m_watched.back().covered;
}

void BackdropClock::windowsMoved()
{
    if (m_recheckQueued || m_watched.empty()) {
        return;
    }
    m_recheckQueued = true;
    QMetaObject::invokeMethod(this, &BackdropClock::recheck, Qt::QueuedConnection);
}

void BackdropClock::recheck()
{
    m_recheckQueued = false;
    bool moved = false;
    for (Watched& kept : m_watched) {
        if (kept.window.isNull()) {
            continue;
        }
        const bool now = coveredNow(kept.window);
        moved = moved || now != kept.covered;
        kept.covered = now;
    }
    if (moved) {
        ++m_revision;
        emit coverChanged();
    }
}

bool BackdropClock::coveredNow(const QWindow* window)
{
    if (window == nullptr || !window->isVisible() || window->visibility() == QWindow::Minimized) {
        return true;
    }
    auto* own = reinterpret_cast<HWND>(window->winId());
    if (own == nullptr || IsWindowVisible(own) == FALSE || IsIconic(own) != FALSE || cloaked(own)) {
        return true;
    }
    const RECT bounds = boundsOf(own);
    const int left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const RECT desktop{left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN), top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    RECT shown{};
    if (IntersectRect(&shown, &bounds, &desktop) == FALSE) {
        return true;
    }
    HRGN uncovered = CreateRectRgnIndirect(&shown);
    if (uncovered == nullptr) {
        return false;
    }
    bool gone = false;
    for (HWND above = GetWindow(own, GW_HWNDPREV); above != nullptr && !gone; above = GetWindow(above, GW_HWNDPREV)) {
        if (!hidesBelow(above)) {
            continue;
        }
        const RECT over = boundsOf(above);
        HRGN cut = CreateRectRgnIndirect(&over);
        if (cut == nullptr) {
            continue;
        }
        gone = CombineRgn(uncovered, uncovered, cut, RGN_DIFF) == NULLREGION;
        DeleteObject(cut);
    }
    DeleteObject(uncovered);
    return gone;
}
