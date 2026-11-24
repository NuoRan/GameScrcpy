#include "gs/base/Reaper.h"

#include <atomic>
#include <utility>

namespace gs::base {

thread_local Reaper* Reaper::s_retiring = nullptr;

Reaper::Step::Step(std::string_view what)
{
    m_reaper = s_retiring;
    if (m_reaper != nullptr) {
        const std::lock_guard lock(m_reaper->m_mutex);
        m_previous = std::exchange(m_reaper->m_step, std::string(what));
    }
}

Reaper::Step::~Step()
{
    if (m_reaper != nullptr) {
        const std::lock_guard lock(m_reaper->m_mutex);
        m_reaper->m_step = std::move(m_previous);
    }
}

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

void Reaper::retire(std::function<void()> work, std::string_view name)
{
    retireWork(std::move(work), name, std::string_view());
}

void Reaper::retireWork(std::function<void()> work, std::string_view name, std::string_view step)
{
    if (!work) {
        return;
    }
    {
        const std::lock_guard lock(m_mutex);
        m_queue.push_back(Item{.name = std::string(name), .step = std::string(step), .work = std::move(work)});
    }
    m_changed.notify_all();
}

void Reaper::retireThread(std::jthread& thread, std::string_view name)
{
    if (!thread.joinable()) {
        return;
    }
    thread.request_stop();
    auto owned = std::make_shared<std::jthread>(std::move(thread));
    retireWork([owned] { owned->join(); }, name, "waiting for its thread to end");
}

std::optional<Reaper::Stall> Reaper::drain(std::chrono::milliseconds limit)
{
    const auto deadline = std::chrono::steady_clock::now() + limit;
    std::unique_lock lock(m_mutex);
    if (m_changed.wait_until(lock, deadline, [this] { return m_queue.empty() && m_running == 0; })) {
        return std::nullopt;
    }
    Stall stall;
    stall.pending = m_queue.size() + m_running;
    if (m_current) {
        stall.name = m_current->name;
        stall.step = m_current->step;
        stall.waited = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                            m_current->started);
        if (!m_step.empty()) {
            stall.step = m_step;
        }
    }
    return stall;
}

std::size_t Reaper::pending() const
{
    const std::lock_guard lock(m_mutex);
    return m_queue.size() + m_running;
}

namespace {

std::atomic<Reaper*>& hostPointer()
{
    static std::atomic<Reaper*> host{nullptr};
    return host;
}

}

Reaper& Reaper::shared()
{
    if (Reaper* const host = hostPointer().load(std::memory_order_acquire); host != nullptr) {
        return *host;
    }
    static Reaper fallback;
    return fallback;
}

void Reaper::installHost(Reaper* reaper) noexcept
{
    hostPointer().store(reaper, std::memory_order_release);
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
        Item item = std::move(m_queue.front());
        m_queue.erase(m_queue.begin());
        ++m_running;
        m_current = Current{.name = item.name, .step = item.step, .started = std::chrono::steady_clock::now()};
        lock.unlock();
        s_retiring = this;
        item.work();
        s_retiring = nullptr;
        item.work = {};
        lock.lock();
        m_current.reset();
        --m_running;
        m_changed.notify_all();
    }
}

}
