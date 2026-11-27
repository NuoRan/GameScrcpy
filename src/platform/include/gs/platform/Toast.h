#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gs::platform {

enum class ToastAvailability : std::uint8_t { Ready, NoIdentity, OffForApp, OffForUser, OffByPolicy, Unsupported };

[[nodiscard]] std::string_view toastAvailabilityName(ToastAvailability availability) noexcept;

struct ToastButton {
    std::wstring label;
    std::wstring action;
};

struct ToastContent {
    std::wstring title;
    std::wstring body;
    std::wstring tag;
    std::wstring launch;
    std::vector<ToastButton> buttons;
};

[[nodiscard]] bool prepareApplicationIdentity(std::wstring_view applicationId);

class Toast
{
public:
    explicit Toast(std::wstring applicationId);
    ~Toast();
    Toast(const Toast&) = delete;
    Toast& operator=(const Toast&) = delete;

    [[nodiscard]] ToastAvailability availability() const;
    bool show(const ToastContent& content, std::function<void(std::wstring action)> chosen);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}