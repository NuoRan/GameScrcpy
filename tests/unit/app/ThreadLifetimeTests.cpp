#include "DeviceIdentifier.h"
#include "WorkerLifetime.h"

#include "unit/adb/FakeAdbServer.h"

#include <gs/base/Reaper.h>

#include <doctest/doctest.h>

#include <QObject>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>

using namespace std::chrono_literals;
using gs::adb::AdbClient;
using gs::adb::test::FakeAdbServer;
using gs::adb::test::FakeConnection;
using gs::app::CallbackGate;
using gs::app::DeviceIdentifier;
using gs::app::ThreadSlot;
using gs::base::Reaper;

namespace {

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

    bool awaitFor(std::chrono::milliseconds limit)
    {
        std::unique_lock lock(m_mutex);
        return m_wake.wait_for(lock, limit, [this] { return m_open; });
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

struct HostedReaper {
    Reaper reaper;
    HostedReaper() { Reaper::installHost(&reaper); }
    ~HostedReaper() { Reaper::installHost(nullptr); }
};

struct OpenOnExit {
    std::shared_ptr<Latch> latch;
    ~OpenOnExit() { latch->open(); }
};

}

TEST_CASE("R12: a thread slot hands the thread it replaces to the reaper instead of waiting for it")
{
    HostedReaper hosted;
    auto entered = std::make_shared<Latch>();
    auto held = std::make_shared<Latch>();
    auto replaced = std::make_shared<Latch>();
    std::atomic<bool> replacedEnded{false};
    std::atomic<bool> replacementEnded{false};
    const OpenOnExit release{held};

    ThreadSlot slot("a phone that ignores its stop token");
    slot.restart([entered, held, &replacedEnded](const std::stop_token&) {
        entered->open();
        held->await();
        replacedEnded.store(true);
    });
    REQUIRE(entered->awaitFor(10s));

    const auto before = std::chrono::steady_clock::now();
    slot.restart([&replacementEnded, replaced](const std::stop_token&) {
        replacementEnded.store(true);
        replaced->open();
    });
    const auto spent = std::chrono::steady_clock::now() - before;

    CHECK(spent < 500ms);
    CHECK(hosted.reaper.pending() != 0);
    CHECK_FALSE(replacedEnded.load());
    REQUIRE(replaced->awaitFor(10s));

    held->open();
    CHECK_FALSE(hosted.reaper.drain(10s).has_value());
    CHECK(replacedEnded.load());
    CHECK(replacementEnded.load());
    CHECK(hosted.reaper.pending() == 0);
}

TEST_CASE("R12: the device identifier is destroyed on the reaper's thread")
{
    HostedReaper hosted;
    auto asked = std::make_shared<Latch>();

    FakeAdbServer server([asked](FakeConnection& connection) {
        connection.readRequest();
        asked->open();
        connection.waitForClientClose();
    });

    auto identifier = std::make_unique<DeviceIdentifier>(AdbClient(server.port()),
                                                         [](const std::string&, const auto&) {});
    identifier->identify("stuck-0001");
    REQUIRE(asked->awaitFor(10s));

    const auto before = std::chrono::steady_clock::now();
    Reaper::shared().retire(std::move(identifier), "the device identifier");
    const auto spent = std::chrono::steady_clock::now() - before;

    CHECK(spent < 500ms);
    CHECK_FALSE(hosted.reaper.drain(10s).has_value());
    CHECK(hosted.reaper.pending() == 0);
}

TEST_CASE("R12: a closed callback gate drops what a worker would post")
{
    QObject owner;
    bool posted = false;
    CallbackGate gate(&owner);
    gate.close();
    CHECK_FALSE(gate.post([&posted] { posted = true; }));
    CHECK_FALSE(posted);
}