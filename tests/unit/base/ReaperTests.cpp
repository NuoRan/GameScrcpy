#include "gs/base/Reaper.h"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using gs::base::Reaper;

namespace {

struct SlowObject {
    std::atomic<bool>* destroyed = nullptr;
    std::thread::id* destroyedOn = nullptr;
};

struct SlowDeath {
    explicit SlowDeath(const std::shared_ptr<SlowObject>& seen) : m_seen(seen) {}

    ~SlowDeath()
    {
        std::this_thread::sleep_for(2s);
        if (m_seen->destroyedOn != nullptr) {
            *m_seen->destroyedOn = std::this_thread::get_id();
        }
        m_seen->destroyed->store(true);
    }

    std::shared_ptr<SlowObject> m_seen;
};

}

TEST_CASE("R10: the reaper destroys an object on its own thread while the caller returns at once")
{
    Reaper reaper;
    auto seen = std::make_shared<SlowObject>();
    std::atomic<bool> destroyed{false};
    std::thread::id destroyedOn;
    seen->destroyed = &destroyed;
    seen->destroyedOn = &destroyedOn;

    const auto before = std::chrono::steady_clock::now();
    reaper.retire(std::make_unique<SlowDeath>(seen));
    const auto spent = std::chrono::steady_clock::now() - before;

    CHECK(spent < 500ms);
    CHECK_FALSE(destroyed.load());
    reaper.drain();
    CHECK(destroyed.load());
    CHECK(destroyedOn != std::this_thread::get_id());
}

TEST_CASE("R10: the reaper joins a thread off the calling thread")
{
    Reaper reaper;
    std::atomic<bool> done{false};
    std::thread::id endedOn;
    std::jthread worker([&done, &endedOn](std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::this_thread::sleep_for(10ms);
        }
        std::this_thread::sleep_for(1s);
        endedOn = std::this_thread::get_id();
        done.store(true);
    });

    const auto before = std::chrono::steady_clock::now();
    reaper.retireThread(worker);
    const auto spent = std::chrono::steady_clock::now() - before;

    CHECK(spent < 500ms);
    CHECK_FALSE(worker.joinable());
    reaper.drain();
    CHECK(done.load());
    CHECK(endedOn != std::this_thread::get_id());
}

TEST_CASE("R10: what is handed to the reaper is destroyed in the order it was handed over")
{
    Reaper reaper;
    std::vector<int> order;
    reaper.retire([&order] { order.push_back(1); });
    reaper.retire([&order] { order.push_back(2); });
    reaper.retire([&order] { order.push_back(3); });
    reaper.drain();
    CHECK(order == std::vector<int>{1, 2, 3});
    CHECK(reaper.pending() == 0);
}
