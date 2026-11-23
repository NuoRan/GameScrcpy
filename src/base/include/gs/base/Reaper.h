#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace gs::base {

class Reaper
{
public:
    Reaper();
    ~Reaper();

    Reaper(const Reaper&) = delete;
    Reaper& operator=(const Reaper&) = delete;

    void retire(std::function<void()> work);

    template <typename T>
    void retire(std::unique_ptr<T> object)
    {
        if (object != nullptr) {
            auto owned = std::make_shared<std::unique_ptr<T>>(std::move(object));
            retire([owned] { owned->reset(); });
        }
    }

    void retireThread(std::jthread& thread);

    void drain();
    [[nodiscard]] std::size_t pending() const;

    static Reaper& shared();

private:
    void run(const std::stop_token& stop);

    mutable std::mutex m_mutex;
    std::condition_variable_any m_changed;
    std::vector<std::function<void()>> m_queue;
    std::size_t m_running = 0;
    bool m_stopping = false;
    std::jthread m_worker;
};

}
