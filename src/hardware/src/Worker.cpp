#include "Worker.h"

#include <utility>

namespace gs::hardware::detail {

Worker::Worker(Enter enter, Task leave)
    : m_enter(std::move(enter))
    , m_leave(std::move(leave))
    , m_thread([this] { run(); })
{
}

Worker::~Worker()
{
    stop();
}

bool Worker::post(Task task, Task abandoned)
{
    {
        const std::scoped_lock lock(m_mutex);
        if (m_stopping) {
            return false;
        }
        m_tasks.push_back(Pending{std::move(task), std::move(abandoned)});
    }
    m_wake.notify_one();
    return true;
}

void Worker::stop()
{
    {
        const std::scoped_lock lock(m_mutex);
        m_stopping = true;
    }
    m_wake.notify_one();
    if (m_thread.joinable()) {
        m_thread.join();
    }
}

void Worker::run()
{
    if (m_enter) {
        if (!m_enter()) {
            std::deque<Pending> left;
            {
                const std::scoped_lock lock(m_mutex);
                m_stopping = true;
                left.swap(m_tasks);
            }
            for (const Pending& pending : left) {
                if (pending.abandoned) {
                    pending.abandoned();
                }
            }
            return;
        }
    }
    for (;;) {
        Pending next;
        std::deque<Pending> left;
        bool stopping = false;
        {
            std::unique_lock lock(m_mutex);
            m_wake.wait(lock, [this] { return m_stopping || !m_tasks.empty(); });
            stopping = m_stopping;
            if (stopping) {
                left.swap(m_tasks);
            } else {
                next = std::move(m_tasks.front());
                m_tasks.pop_front();
            }
        }
        for (const Pending& pending : left) {
            if (pending.abandoned) {
                pending.abandoned();
            }
        }
        if (stopping) {
            break;
        }
        next.task();
    }
    if (m_leave) {
        m_leave();
    }
}

}