#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace gs::base {

class Reaper
{
public:
    struct Stall {
        std::string name;
        std::string step;
        std::chrono::milliseconds waited{};
        std::size_t pending = 0;
    };

    class Step
    {
    public:
        explicit Step(std::string_view what);
        ~Step();

        Step(const Step&) = delete;
        Step& operator=(const Step&) = delete;
        Step(Step&&) = delete;
        Step& operator=(Step&&) = delete;

    private:
        Reaper* m_reaper = nullptr;
        std::string m_previous;
    };

    Reaper();
    ~Reaper();

    Reaper(const Reaper&) = delete;
    Reaper& operator=(const Reaper&) = delete;

    void retire(std::function<void()> work, std::string_view name);

    template <typename T>
    void retire(std::unique_ptr<T> object, std::string_view name)
    {
        if (object != nullptr) {
            auto owned = std::make_shared<std::unique_ptr<T>>(std::move(object));
            retireWork([owned] { owned->reset(); }, name, "destroying the object");
        }
    }

    void retireThread(std::jthread& thread, std::string_view name);

    [[nodiscard]] std::optional<Stall> drain(std::chrono::milliseconds limit);
    [[nodiscard]] std::size_t pending() const;

    static Reaper& shared();
    static void installHost(Reaper* reaper) noexcept;

private:
    struct Item {
        std::string name;
        std::string step;
        std::function<void()> work;
    };

    struct Current {
        std::string name;
        std::string step;
        std::chrono::steady_clock::time_point started;
    };

    static thread_local Reaper* s_retiring;

    void retireWork(std::function<void()> work, std::string_view name, std::string_view step);
    void run(const std::stop_token& stop);

    mutable std::mutex m_mutex;
    std::condition_variable_any m_changed;
    std::vector<Item> m_queue;
    std::optional<Current> m_current;
    std::string m_step;
    std::size_t m_running = 0;
    bool m_stopping = false;
    std::jthread m_worker;

    friend class Step;
};

}
