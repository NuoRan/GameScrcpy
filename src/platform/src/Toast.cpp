#include "gs/platform/Toast.h"

#include "gs/base/Log.h"

#include <windows.h>

#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Notifications.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

namespace gs::platform {

namespace {

namespace notifications = winrt::Windows::UI::Notifications;
using winrt::Windows::Data::Xml::Dom::XmlDocument;

constexpr HRESULT kElementNotFound = static_cast<HRESULT>(0x80070490L);

std::string hexOf(HRESULT result)
{
    char text[16]{};
    std::snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(result));
    return text;
}

std::wstring escaped(const std::wstring& text)
{
    std::wstring out;
    out.reserve(text.size());
    for (const wchar_t c : text) {
        switch (c) {
        case L'&':
            out += L"&amp;";
            break;
        case L'<':
            out += L"&lt;";
            break;
        case L'>':
            out += L"&gt;";
            break;
        case L'"':
            out += L"&quot;";
            break;
        case L'\'':
            out += L"&apos;";
            break;
        default:
            out.push_back(c);
        }
    }
    return out;
}

std::wstring xmlOf(const ToastContent& content)
{
    std::wstring xml = L"<toast";
    if (!content.launch.empty()) {
        xml += L" launch=\"" + escaped(content.launch) + L"\"";
    }
    xml += L" activationType=\"foreground\"><visual><binding template=\"ToastGeneric\"><text>" +
           escaped(content.title) + L"</text>";
    if (!content.body.empty()) {
        xml += L"<text>" + escaped(content.body) + L"</text>";
    }
    xml += L"</binding></visual>";
    if (!content.buttons.empty()) {
        xml += L"<actions>";
        for (const ToastButton& button : content.buttons) {
            xml += L"<action content=\"" + escaped(button.label) + L"\" arguments=\"" + escaped(button.action) +
                   L"\" activationType=\"foreground\"/>";
        }
        xml += L"</actions>";
    }
    xml += L"</toast>";
    return xml;
}

std::wstring argumentsOf(const winrt::Windows::Foundation::IInspectable& args)
{
    const notifications::ToastActivatedEventArgs shown = args.try_as<notifications::ToastActivatedEventArgs>();
    return shown != nullptr ? std::wstring(shown.Arguments()) : std::wstring();
}

class Apartment
{
public:
    Apartment()
    {
        try {
            winrt::init_apartment(winrt::apartment_type::single_threaded);
            m_joined = true;
        } catch (const winrt::hresult_error& error) {
            log::warning("toast", "the toast apartment is not joined: {}", hexOf(error.code().value));
        }
    }
    ~Apartment()
    {
        if (m_joined) {
            winrt::uninit_apartment();
        }
    }
    Apartment(const Apartment&) = delete;
    Apartment& operator=(const Apartment&) = delete;

private:
    bool m_joined = false;
};

}

struct Toast::Impl {
    explicit Impl(std::wstring application) : applicationId(std::move(application)) {}

    void prepare()
    {
        if (tried) {
            return;
        }
        tried = true;
        try {
            notifier = notifications::ToastNotificationManager::CreateToastNotifier(winrt::hstring(applicationId));
            switch (notifier.Setting()) {
            case notifications::NotificationSetting::Enabled:
                state = ToastAvailability::Ready;
                break;
            case notifications::NotificationSetting::DisabledForApplication:
                state = ToastAvailability::OffForApp;
                break;
            case notifications::NotificationSetting::DisabledForUser:
                state = ToastAvailability::OffForUser;
                break;
            case notifications::NotificationSetting::DisabledByGroupPolicy:
                state = ToastAvailability::OffByPolicy;
                break;
            case notifications::NotificationSetting::DisabledByManifest:
                state = ToastAvailability::Unsupported;
                break;
            }
            if (state != ToastAvailability::Ready) {
                log::info("toast", "windows notifications are off for GameScrcpy");
            }
        } catch (const winrt::hresult_error& error) {
            state = error.code().value == kElementNotFound ? ToastAvailability::NoIdentity
                                                           : ToastAvailability::Unsupported;
            log::info("toast", "windows notifications are unavailable: {}", hexOf(error.code().value));
        }
    }

    void forget(const notifications::ToastNotification& shown)
    {
        std::erase_if(alive, [&shown](const std::shared_ptr<notifications::ToastNotification>& kept) {
            return kept.get() == &shown;
        });
    }

    Apartment apartment;
    std::wstring applicationId;
    bool tried = false;
    ToastAvailability state = ToastAvailability::Unsupported;
    notifications::ToastNotifier notifier{nullptr};
    std::vector<std::shared_ptr<notifications::ToastNotification>> alive;
};

Toast::Toast(std::wstring applicationId) : m_impl(std::make_unique<Impl>(std::move(applicationId))) {}

Toast::~Toast() = default;

ToastAvailability Toast::availability() const
{
    m_impl->prepare();
    return m_impl->state;
}

bool Toast::show(const ToastContent& content, std::function<void(std::wstring action)> chosen)
{
    m_impl->prepare();
    if (m_impl->state != ToastAvailability::Ready) {
        return false;
    }
    try {
        XmlDocument document;
        document.LoadXml(winrt::hstring(xmlOf(content)));
        auto toast = std::make_shared<notifications::ToastNotification>(document);
        if (!content.tag.empty()) {
            toast->Tag(winrt::hstring(content.tag));
        }
        toast->Activated([this, chosen](const notifications::ToastNotification& shown,
                                        const winrt::Windows::Foundation::IInspectable& args) {
            std::wstring action = argumentsOf(args);
            m_impl->forget(shown);
            if (chosen) {
                chosen(std::move(action));
            }
        });
        toast->Dismissed(
            [this](const notifications::ToastNotification& shown, const notifications::ToastDismissedEventArgs&) {
                m_impl->forget(shown);
            });
        toast->Failed(
            [this](const notifications::ToastNotification& shown, const notifications::ToastFailedEventArgs&) {
                m_impl->forget(shown);
            });
        m_impl->notifier.Show(*toast);
        m_impl->alive.push_back(std::move(toast));
        return true;
    } catch (const winrt::hresult_error& error) {
        log::warning("toast", "a notification is not shown: {}", hexOf(error.code().value));
        return false;
    }
}

bool prepareApplicationIdentity(std::wstring_view applicationId)
{
    if (applicationId.empty()) {
        return false;
    }
    const HRESULT named = ::SetCurrentProcessExplicitAppUserModelID(std::wstring(applicationId).c_str());
    if (FAILED(named)) {
        log::warning("toast", "the process keeps no application id: {}", hexOf(named));
        return false;
    }
    return true;
}

}