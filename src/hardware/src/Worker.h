#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace gs::hardware::detail {

class Worker
{
public:
    using Task = std::function<void()>;
    using Enter = std::function<bool()>;

    explicit Worker(Enter enter = {}, Task leave = {});
    ~Worker();
    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;

    bool post(Task task, Task abandoned = {});
    void stop();

private:
    struct Pending {
        Task task;
        Task abandoned;
    };

    void run();

    Enter m_enter;
    Task m_leave;
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::deque<Pending> m_tasks;
    bool m_stopping = false;
    std::thread m_thread;
};

}