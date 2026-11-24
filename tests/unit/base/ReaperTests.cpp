#include "gs/base/Reaper.h"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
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

class Latch
{
public:
    void open()
    {
        {
            const std::lock_guard lock(m_mutex);
            m_open = true;
        }
        m_wake.notify_all();
    }

    void await()
    {
        std::unique_lock lock(m_mutex);
        m_wake.wait(lock, [this] { return m_open; });
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_wake;
    bool m_open = false;
};

struct StuckUntilOpened {
    explicit StuckUntilOpened(std::shared_ptr<Latch> gate) : latch(std::move(gate)) {}
    StuckUntilOpened(const StuckUntilOpened&) = delete;
    StuckUntilOpened& operator=(const StuckUntilOpened&) = delete;

    ~StuckUntilOpened() { latch->await(); }

    std::shared_ptr<Latch> latch;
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
    reaper.retire(std::make_unique<SlowDeath>(seen), "a slow object");
    const auto spent = std::chrono::steady_clock::now() - before;

    CHECK(spent < 500ms);
    CHECK_FALSE(destroyed.load());
    CHECK_FALSE(reaper.drain(10s).has_value());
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
    reaper.retireThread(worker, "a worker thread");
    const auto spent = std::chrono::steady_clock::now() - before;

    CHECK(spent < 500ms);
    CHECK_FALSE(worker.joinable());
    CHECK_FALSE(reaper.drain(10s).has_value());
    CHECK(done.load());
    CHECK(endedOn != std::this_thread::get_id());
}

TEST_CASE("R10: what is handed to the reaper is destroyed in the order it was handed over")
{
    Reaper reaper;
    std::vector<int> order;
    reaper.retire([&order] { order.push_back(1); }, "the first");
    reaper.retire([&order] { order.push_back(2); }, "the second");
    reaper.retire([&order] { order.push_back(3); }, "the third");
    CHECK_FALSE(reaper.drain(10s).has_value());
    CHECK(order == std::vector<int>{1, 2, 3});
    CHECK(reaper.pending() == 0);
}

TEST_CASE("R11: a drain that runs out of time names the object it is destroying and the call it waits in")
{
    Reaper reaper;
    auto latch = std::make_shared<Latch>();
    std::atomic<bool> destroyed{false};

    reaper.retire(
        [latch, &destroyed] {
            const Reaper::Step step("waiting for the fake device to let go");
            latch->await();
            destroyed.store(true);
        },
        "a session that will not let go");

    const auto before = std::chrono::steady_clock::now();
    const std::optional<Reaper::Stall> stall = reaper.drain(150ms);
    const auto spent = std::chrono::steady_clock::now() - before;

    REQUIRE(stall.has_value());
    CHECK(stall->name == "a session that will not let go");
    CHECK(stall->step == "waiting for the fake device to let go");
    CHECK(stall->pending == 1);
    CHECK(stall->waited >= 100ms);
    CHECK(spent < 2s);
    CHECK_FALSE(destroyed.load());

    latch->open();
    CHECK_FALSE(reaper.drain(5s).has_value());
    CHECK(destroyed.load());
}

TEST_CASE("R11: an object destroyed in the reaper says it was being destroyed when its destructor blocks")
{
    Reaper reaper;
    auto latch = std::make_shared<Latch>();
    std::atomic<bool> destroyed{false};

    reaper.retire(std::make_unique<StuckUntilOpened>(latch), "a phone that will not let go");

    const std::optional<Reaper::Stall> stall = reaper.drain(150ms);
    REQUIRE(stall.has_value());
    CHECK(stall->name == "a phone that will not let go");
    CHECK(stall->step == "destroying the object");

    latch->open();
    CHECK_FALSE(reaper.drain(5s).has_value());
    CHECK(reaper.pending() == 0);
}

TEST_CASE("R11: a stop token wakes a thread whose stop path blocks, so the reaper reclaims it in bounded time")
{
    Reaper reaper;
    auto entered = std::make_shared<Latch>();
    std::atomic<bool> stopped{false};

    std::jthread worker([entered, &stopped](std::stop_token stop) {
        entered->open();
        std::mutex mutex;
        std::condition_variable_any wake;
        std::unique_lock lock(mutex);
        wake.wait(lock, stop, [] { return false; });
        stopped.store(true);
    });
    entered->await();
    reaper.retireThread(worker, "a phone whose session thread must be joined");

    const auto before = std::chrono::steady_clock::now();
    CHECK_FALSE(reaper.drain(5s).has_value());
    const auto spent = std::chrono::steady_clock::now() - before;
    const bool woke = stopped.load();

    CHECK(woke);
    CHECK(spent < 1500ms);
    CHECK(reaper.pending() == 0);
}

TEST_CASE("R11: the shared reaper is the one the program installed, so its lifetime is the program's and not a "
          "static's")
{
    Reaper outside;
    Reaper::installHost(&outside);
    CHECK(&Reaper::shared() == &outside);
    outside.retire([] {}, "a claim that never runs");
    CHECK(outside.pending() == 1);
    CHECK_FALSE(outside.drain(5s).has_value());
    Reaper::installHost(nullptr);
    CHECK(&Reaper::shared() != &outside);
}