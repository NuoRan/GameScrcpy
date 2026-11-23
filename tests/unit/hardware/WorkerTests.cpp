#include "Worker.h"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using gs::hardware::detail::Worker;

TEST_CASE("R11: a worker that has stopped tells every task still waiting that the device was closed")
{
    Worker worker;
    std::mutex mutex;
    std::vector<std::string> done;
    std::atomic<bool> busy{false};
    std::atomic<bool> release{false};
    REQUIRE(worker.post([&] {
        busy.store(true, std::memory_order_release);
        while (!release.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }));
    while (!busy.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    for (int at = 0; at < 3; ++at) {
        CHECK(worker.post([] {}, [&] {
            const std::scoped_lock lock(mutex);
            done.emplace_back("the device was closed");
        }));
    }
    release.store(true, std::memory_order_release);
    worker.stop();
    const std::scoped_lock lock(mutex);
    CHECK(done.size() == 3);
    for (const std::string& problem : done) {
        CHECK(problem == "the device was closed");
    }
}

TEST_CASE("R11: a worker already stopped accepts no more work")
{
    Worker worker;
    worker.stop();
    bool ran = false;
    CHECK_FALSE(worker.post([&] { ran = true; }));
    CHECK_FALSE(ran);
}

TEST_CASE("R11: a worker whose enter step fails does not take work either")
{
    std::atomic<int> entered{0};
    Worker worker([&entered] {
        entered.fetch_add(1, std::memory_order_acq_rel);
        return false;
    });
    worker.stop();
    CHECK(entered.load(std::memory_order_acquire) == 1);
    CHECK_FALSE(worker.post([] {}));
}