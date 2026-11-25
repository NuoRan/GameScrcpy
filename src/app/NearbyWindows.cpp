#include "NearbyWindows.h"

#include <gs/base/Log.h>

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windns.h>

#include <QString>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

constexpr std::string_view kLog = "nearby";

constexpr wchar_t kConnectService[] = L"_adb-tls-connect._tcp.local";
constexpr wchar_t kPairingService[] = L"_adb-tls-pairing._tcp.local";

struct BrowseEntry {
    DNS_SERVICE_BROWSE_REQUEST request{};
    DNS_SERVICE_CANCEL cancel{};
    QString service;
};

struct ResolveEntry {
    DNS_SERVICE_RESOLVE_REQUEST request{};
    DNS_SERVICE_CANCEL cancel{};
    QString instance;
    std::wstring query;
};

struct Control {
    std::mutex mutex;
    NearbyBrowser::Sink sink;
    std::vector<std::unique_ptr<BrowseEntry>> browses;
    std::map<QString, std::unique_ptr<ResolveEntry>> resolves;
    std::uintptr_t key = 0;

    void deliver(NearbyBrowser::Event event)
    {
        NearbyBrowser::Sink into;
        {
            const std::scoped_lock gate(mutex);
            into = sink;
        }
        if (into) {
            into(std::move(event));
        }
    }
};

std::mutex g_registryMutex;
std::map<std::uintptr_t, std::shared_ptr<Control>> g_registry;
std::uintptr_t g_nextKey = 1;

std::uintptr_t adopt(const std::shared_ptr<Control>& control)
{
    const std::scoped_lock lock(g_registryMutex);
    const std::uintptr_t key = g_nextKey++;
    control->key = key;
    g_registry.emplace(key, control);
    return key;
}

void abandon(const std::uintptr_t key)
{
    const std::scoped_lock lock(g_registryMutex);
    g_registry.erase(key);
}

std::shared_ptr<Control> controlOf(const PVOID context)
{
    const auto key = reinterpret_cast<std::uintptr_t>(context);
    const std::scoped_lock lock(g_registryMutex);
    const auto found = g_registry.find(key);
    return found == g_registry.end() ? nullptr : found->second;
}

QString wideText(const wchar_t* text)
{
    return text == nullptr ? QString() : QString::fromWCharArray(text);
}

NearbyKind kindOfInstance(const QString& fqdn)
{
    return fqdn.contains(QStringLiteral("_adb-tls-connect"), Qt::CaseInsensitive) ? NearbyKind::Connect
                                                                                : NearbyKind::Pairing;
}

QString ipv4Text(const IP4_ADDRESS address, const unsigned short port)
{
    in_addr value{};
    value.S_un.S_addr = address;
    std::array<char, INET_ADDRSTRLEN> text{};
    if (InetNtopA(AF_INET, &value, text.data(), static_cast<DWORD>(text.size())) == nullptr) {
        return {};
    }
    return QStringLiteral("%1:%2").arg(QString::fromLatin1(text.data())).arg(port);
}

std::string statusText(const std::uint32_t status)
{
    return QStringLiteral("a DNS-SD call finished with status %1").arg(status).toStdString();
}

void WINAPI resolveFinished(const DWORD status, const PVOID context, PDNS_SERVICE_INSTANCE instance)
{
    const std::shared_ptr<Control> control = controlOf(context);
    if (control == nullptr) {
        if (instance != nullptr) {
            DnsServiceFreeInstance(instance);
        }
        return;
    }
    if (status == static_cast<DWORD>(ERROR_CANCELLED)) {
        if (instance != nullptr) {
            DnsServiceFreeInstance(instance);
        }
        return;
    }
    NearbyBrowser::Event event;
    if (instance == nullptr) {
        event.change = NearbyBrowser::Change::Unresolved;
        event.problem = statusText(status);
        control->deliver(std::move(event));
        return;
    }
    const QString name = wideText(instance->pszInstanceName);
    event.service.instance = name;
    event.service.kind = kindOfInstance(name);
    if (instance->ip4Address == nullptr) {
        event.change = NearbyBrowser::Change::Unresolved;
        event.problem = status == ERROR_SUCCESS ? std::string("the service answered without an IPv4 address")
                                                : statusText(status);
    } else {
        event.change = NearbyBrowser::Change::Found;
        event.service.address = ipv4Text(*instance->ip4Address, instance->wPort);
    }
    DnsServiceFreeInstance(instance);
    {
        const std::scoped_lock gate(control->mutex);
        control->resolves.erase(name);
    }
    control->deliver(std::move(event));
}

void startResolve(const std::shared_ptr<Control>& control, const QString& instance)
{
    auto entry = std::make_unique<ResolveEntry>();
    entry->instance = instance;
    entry->query = instance.toStdWString();
    entry->request.Version = DNS_QUERY_REQUEST_VERSION1;
    entry->request.InterfaceIndex = 0;
    entry->request.QueryName = entry->query.data();
    entry->request.pResolveCompletionCallback = &resolveFinished;
    entry->request.pQueryContext = reinterpret_cast<PVOID>(control->key);
    ResolveEntry* live = entry.get();
    {
        const std::scoped_lock gate(control->mutex);
        if (control->resolves.contains(instance)) {
            return;
        }
        control->resolves.emplace(instance, std::move(entry));
    }
    if (DnsServiceResolve(&live->request, &live->cancel) != static_cast<DNS_STATUS>(DNS_REQUEST_PENDING)) {
        const std::scoped_lock gate(control->mutex);
        control->resolves.erase(instance);
    }
}

void forgetResolve(const std::shared_ptr<Control>& control, const QString& instance)
{
    std::unique_ptr<ResolveEntry> retired;
    {
        const std::scoped_lock gate(control->mutex);
        const auto found = control->resolves.find(instance);
        if (found == control->resolves.end()) {
            return;
        }
        retired = std::move(found->second);
        control->resolves.erase(found);
    }
    if (retired != nullptr) {
        (void)DnsServiceResolveCancel(&retired->cancel);
    }
}

void WINAPI browseFinished(const DWORD status, const PVOID context, PDNS_RECORD records)
{
    const std::shared_ptr<Control> control = controlOf(context);
    if (control == nullptr) {
        if (records != nullptr) {
            DnsRecordListFree(records, DnsFreeRecordList);
        }
        return;
    }
    if (status == static_cast<DWORD>(ERROR_CANCELLED) || records == nullptr) {
        if (records != nullptr) {
            DnsRecordListFree(records, DnsFreeRecordList);
        }
        if (status != ERROR_SUCCESS && status != static_cast<DWORD>(ERROR_CANCELLED)) {
            NearbyBrowser::Event event;
            event.change = NearbyBrowser::Change::BrowseFailed;
            event.problem = statusText(status);
            control->deliver(std::move(event));
        }
        return;
    }
    std::vector<std::pair<QString, bool>> changes;
    for (PDNS_RECORD record = records; record != nullptr; record = record->pNext) {
        if (record->wType != DNS_TYPE_PTR || record->Data.PTR.pNameHost == nullptr) {
            continue;
        }
        const QString instance = wideText(record->Data.PTR.pNameHost);
        if (!instance.isEmpty()) {
            changes.emplace_back(instance, record->dwTtl == 0);
        }
    }
    DnsRecordListFree(records, DnsFreeRecordList);
    for (const auto& [instance, gone] : changes) {
        if (!gone) {
            startResolve(control, instance);
            continue;
        }
        NearbyBrowser::Event event;
        event.change = NearbyBrowser::Change::Lost;
        event.service.instance = instance;
        event.service.kind = kindOfInstance(instance);
        forgetResolve(control, instance);
        control->deliver(std::move(event));
    }
}

class WindowsBrowse final : public NearbyBrowser
{
public:
    WindowsBrowse() = default;
    ~WindowsBrowse() override { stop(); }

    WindowsBrowse(const WindowsBrowse&) = delete;
    WindowsBrowse& operator=(const WindowsBrowse&) = delete;

    void start(Sink sink) override;
    void stop() override;

private:
    void listen(const wchar_t* service);

    std::shared_ptr<Control> m_control;
};

void WindowsBrowse::start(Sink sink)
{
    if (m_control != nullptr) {
        return;
    }
    auto control = std::make_shared<Control>();
    control->sink = std::move(sink);
    adopt(control);
    m_control = std::move(control);
    listen(kConnectService);
    listen(kPairingService);
    log::info(kLog, "listening for wireless debugging services on this network");
}

void WindowsBrowse::listen(const wchar_t* service)
{
    auto entry = std::make_unique<BrowseEntry>();
    entry->service = QString::fromWCharArray(service);
    entry->request.Version = DNS_QUERY_REQUEST_VERSION1;
    entry->request.InterfaceIndex = 0;
    entry->request.QueryName = service;
    entry->request.pBrowseCallback = &browseFinished;
    entry->request.pQueryContext = reinterpret_cast<PVOID>(m_control->key);
    if (DnsServiceBrowse(&entry->request, &entry->cancel) != static_cast<DNS_STATUS>(DNS_REQUEST_PENDING)) {
        NearbyBrowser::Event event;
        event.change = NearbyBrowser::Change::BrowseFailed;
        event.problem = "the service " + entry->service.toStdString() + " cannot be looked for";
        m_control->deliver(std::move(event));
        return;
    }
    const std::scoped_lock gate(m_control->mutex);
    m_control->browses.push_back(std::move(entry));
}

void WindowsBrowse::stop()
{
    const std::shared_ptr<Control> control = std::move(m_control);
    m_control.reset();
    if (control == nullptr) {
        return;
    }
    std::vector<std::unique_ptr<BrowseEntry>> browses;
    std::map<QString, std::unique_ptr<ResolveEntry>> resolves;
    {
        const std::scoped_lock gate(control->mutex);
        control->sink = {};
        browses = std::move(control->browses);
        resolves = std::move(control->resolves);
    }
    abandon(control->key);
    for (const std::unique_ptr<BrowseEntry>& entry : browses) {
        (void)DnsServiceBrowseCancel(&entry->cancel);
    }
    for (const auto& [instance, entry] : resolves) {
        (void)DnsServiceResolveCancel(&entry->cancel);
    }
    log::info(kLog, "stopped listening for wireless debugging services");
}

}

std::unique_ptr<NearbyBrowser> makeWindowsNearbyBrowser()
{
    return std::make_unique<WindowsBrowse>();
}

}