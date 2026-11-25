#include "HardwareClaims.h"

#include <QThread>

#include <algorithm>
#include <utility>

namespace gs::app {

namespace {

std::string keyOf(std::string_view resource)
{
    constexpr std::string_view kHid = "hid:";
    constexpr std::string_view kDevicePrefix = "\\\\?\\";
    std::string key(resource);
    std::ranges::transform(key, key.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    if (key.starts_with(kHid) && std::string_view(key).substr(kHid.size()).starts_with(kDevicePrefix)) {
        key.erase(kHid.size(), kDevicePrefix.size());
    }
    return key;
}

QString timeoutProblem(const QString& holder, const QString& resource)
{
    return QString::fromStdString(std::string(HardwareClaims::kTimeoutCode)) + u' ' + holder + u' ' +
           QStringLiteral("did not let go of %1 within %2 seconds")
               .arg(resource)
               .arg(HardwareClaims::kYieldWait.count() / 1000);
}

}

HardwareClaims::HardwareClaims(QObject* parent)
    : QObject(parent)
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
}

HardwareClaims::~HardwareClaims()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
    std::vector<Waiter> waiters;
    {
        const std::scoped_lock lock(m_waitersMutex);
        waiters.swap(m_waiters);
    }
    for (Waiter& waiter : waiters) {
        waiter.answered->store(true);
    }
    {
        const std::scoped_lock lock(m_mutex);
        m_closing = true;
    }
    m_freed.notify_all();
    waiters.clear();
}

exthost::ClaimResult HardwareClaims::claim(std::string_view resource, const ClaimHolder& holder, bool wait,
                                           QString* problem)
{
    if (!exthost::validResource(resource) || holder.id.empty()) {
        return exthost::ClaimResult::BadArgument;
    }
    const std::string key = keyOf(resource);
    std::function<bool(const std::string&, const QString&)> ask;
    QString askedResource;
    QString askedName;
    std::string askedHolder;
    {
        const std::scoped_lock lock(m_mutex);
        if (m_closing) {
            return exthost::ClaimResult::Busy;
        }
        const auto found = m_held.find(key);
        if (found != m_held.end() && found->second.holder == holder.id) {
            found->second.name = holder.name;
            found->second.wanted = holder.wanted;
            return exthost::ClaimResult::Claimed;
        }
        if (found != m_held.end()) {
            if (!wait || !found->second.wanted || QThread::isMainThread()) {
                return exthost::ClaimResult::Busy;
            }
            ask = found->second.wanted;
            askedResource = QString::fromStdString(found->second.resource);
            askedName = found->second.name;
            askedHolder = found->second.holder;
        } else {
            m_held.emplace(key, Held{std::string(resource), holder.id, holder.name, holder.wanted});
        }
    }
    if (ask) {
        if (!ask(askedResource.toStdString(), holder.name)) {
            return exthost::ClaimResult::Busy;
        }
        std::unique_lock lock(m_mutex);
        const bool freed = m_freed.wait_for(lock, kYieldWait, [this, &key, &askedHolder] {
            const auto found = m_held.find(key);
            return m_closing || found == m_held.end() || found->second.holder != askedHolder;
        });
        if (m_closing) {
            return exthost::ClaimResult::Busy;
        }
        if (!freed || m_held.contains(key)) {
            if (problem != nullptr) {
                *problem = timeoutProblem(askedName, askedResource);
            }
            return exthost::ClaimResult::Busy;
        }
        m_held.emplace(key, Held{std::string(resource), holder.id, holder.name, holder.wanted});
    }
    emit changed();
    return exthost::ClaimResult::Claimed;
}

void HardwareClaims::claimLater(std::string resource, ClaimHolder holder, Done done)
{
    const exthost::ClaimResult now = claim(resource, holder, false);
    if (now != exthost::ClaimResult::Busy) {
        if (done) {
            done(now, QString());
        }
        return;
    }
    const std::string group = holder.extension.empty() ? holder.id : holder.extension;
    bool full = false;
    {
        const std::scoped_lock lock(m_waitersMutex);
        std::erase_if(m_waiters, [](const Waiter& waiter) { return waiter.finished->load(); });
        const auto waiting = std::ranges::count_if(
            m_waiters, [&group](const Waiter& waiter) { return waiter.group == group; });
        if (waiting >= static_cast<std::ptrdiff_t>(kMostWaiters)) {
            full = true;
        } else {
            auto finished = std::make_shared<std::atomic<bool>>(false);
            auto answered = std::make_shared<std::atomic<bool>>(false);
            std::jthread thread([this, resource = std::move(resource), holder = std::move(holder),
                                 done = std::move(done), finished, answered] {
                QString problem;
                const exthost::ClaimResult result = claim(resource, holder, true, &problem);
                if (done && !answered->exchange(true)) {
                    done(result, problem);
                }
                finished->store(true);
            });
            m_waiters.push_back(Waiter{std::move(thread), std::move(finished), group, std::move(answered)});
        }
    }
    if (full) {
        if (done) {
            done(exthost::ClaimResult::Busy, QString());
        }
    }
}

void HardwareClaims::release(std::string_view resource, std::string_view holder)
{
    bool released = false;
    {
        const std::scoped_lock lock(m_mutex);
        const auto found = m_held.find(keyOf(resource));
        if (found != m_held.end() && found->second.holder == holder) {
            m_held.erase(found);
            released = true;
        }
    }
    if (released) {
        m_freed.notify_all();
        emit changed();
    }
}

void HardwareClaims::releaseAll(std::string_view holder)
{
    bool released = false;
    {
        const std::scoped_lock lock(m_mutex);
        released = std::erase_if(m_held, [holder](const auto& entry) { return entry.second.holder == holder; }) > 0;
    }
    if (released) {
        m_freed.notify_all();
        emit changed();
    }
}

QString HardwareClaims::holderName(std::string_view resource) const
{
    const std::scoped_lock lock(m_mutex);
    const auto found = m_held.find(keyOf(resource));
    return found != m_held.end() ? found->second.name : QString();
}

bool HardwareClaims::holds(std::string_view resource, std::string_view holder) const
{
    const std::scoped_lock lock(m_mutex);
    const auto found = m_held.find(keyOf(resource));
    return found != m_held.end() && found->second.holder == holder;
}

}
