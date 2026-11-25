#pragma once

#include <gs/base/Reaper.h>

#include <QMetaObject>
#include <QObject>

#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace gs::app {

class ThreadSlot
{
public:
    explicit ThreadSlot(std::string_view name) : m_name(name) {}
    ~ThreadSlot() { retire(); }

    ThreadSlot(const ThreadSlot&) = delete;
    ThreadSlot& operator=(const ThreadSlot&) = delete;
    ThreadSlot(ThreadSlot&& other) noexcept : m_name(std::move(other.m_name)), m_thread(std::move(other.m_thread)) {}

    ThreadSlot& operator=(ThreadSlot&& other) noexcept
    {
        if (this != &other) {
            retire();
            m_name = std::move(other.m_name);
            m_thread = std::move(other.m_thread);
        }
        return *this;
    }

    template <typename Work>
    void restart(Work&& work)
    {
        retire();
        m_thread = std::jthread(std::forward<Work>(work));
    }

    void retire() { base::Reaper::shared().retireThread(m_thread, m_name); }

private:
    std::string m_name;
    std::jthread m_thread;
};

class CallbackGate
{
public:
    explicit CallbackGate(QObject* owner) noexcept : m_owner(owner) {}

    CallbackGate(const CallbackGate&) = delete;
    CallbackGate& operator=(const CallbackGate&) = delete;

    template <typename Work>
    bool post(Work&& work)
    {
        const std::lock_guard lock(m_mutex);
        if (!m_open) {
            return false;
        }
        QMetaObject::invokeMethod(m_owner, std::forward<Work>(work), Qt::QueuedConnection);
        return true;
    }

    void close()
    {
        const std::lock_guard lock(m_mutex);
        m_open = false;
    }

private:
    QObject* m_owner;
    std::mutex m_mutex;
    bool m_open = true;
};

}