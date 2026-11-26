#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace gs::platform {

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
    void setMenuRequested(std::function<void()> requested);

    static bool bringForward(std::uintptr_t window);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}
