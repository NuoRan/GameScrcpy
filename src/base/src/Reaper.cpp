#include "gs/base/Reaper.h"

#include <utility>

namespace gs::base {

Reaper::Reaper() : m_worker([this](std::stop_token stop) { run(stop); }) {}

Reaper::~Reaper()
{
    {
        const std::lock_guard lock(m_mutex);
        m_stopping = true;
    }
    m_changed.notify_all();
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

void Reaper::retire(std::function<void()> work)
{
    if (!work) {
        return;
    }
    {
        const std::lock_guard lock(m_mutex);
        m_queue.push_back(std::move(work));
    }
    m_changed.notify_all();
}

void Reaper::retireThread(std::jthread& thread)
{
    if (!thread.joinable()) {
        return;
    }
    thread.request_stop();
    auto owned = std::make_shared<std::jthread>(std::move(thread));
    retire([owned] { owned->join(); });
}

void Reaper::drain()
{
    std::unique_lock lock(m_mutex);
    m_changed.wait(lock, [this] { return m_queue.empty() && m_running == 0; });
}

std::size_t Reaper::pending() const
{
    const std::lock_guard lock(m_mutex);
    return m_queue.size() + m_running;
}

Reaper& Reaper::shared()
{
    static Reaper reaper;
    return reaper;
}

void Reaper::run(const std::stop_token& stop)
{
    std::unique_lock lock(m_mutex);
    for (;;) {
        m_changed.wait(lock, stop, [this] { return !m_queue.empty() || m_stopping; });
        if (m_queue.empty()) {
            if (m_stopping || stop.stop_requested()) {
                return;
            }
            continue;
        }
        std::function<void()> work = std::move(m_queue.front());
        m_queue.erase(m_queue.begin());
        ++m_running;
        lock.unlock();
        work();
        work = {};
        lock.lock();
        --m_running;
        m_changed.notify_all();
    }
}

}
