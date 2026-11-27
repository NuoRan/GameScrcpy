#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace gs::platform {

struct TrayMenuAnchor {
    int x = 0;
    int y = 0;
    bool valid = false;

    friend bool operator==(const TrayMenuAnchor&, const TrayMenuAnchor&) = default;
};

class TrayNotice
{
public:
    explicit TrayNotice(std::function<void()> clicked);
    ~TrayNotice();
    TrayNotice(const TrayNotice&) = delete;
    TrayNotice& operator=(const TrayNotice&) = delete;

    bool show(const std::wstring& title, const std::wstring& text);
    bool showIcon();
    void setActivated(std::function<void()> activated);
    void setToolTip(std::wstring text);
    void setMenuRequested(std::function<void(TrayMenuAnchor)> requested);

    static bool bringForward(std::uintptr_t window);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}
