#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gs::platform {

struct TrayMenuItem {
    std::wstring text;
    std::function<void()> chosen;
    bool checked = false;
    bool enabled = true;
    bool separator = false;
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
    void setMenuSource(std::function<std::vector<TrayMenuItem>()> source);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}
