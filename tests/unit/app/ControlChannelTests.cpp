#include "ControlChannel.h"

#include <gs/protocol/Messages.h>

#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using gs::app::ControlChannel;
using gs::app::ControlSink;

namespace {

class BlockingSink final : public ControlSink
{
public:
    bool send(const gs::protocol::TouchFrame&) override
    {
        std::unique_lock lock(m_mutex);
        m_entered = true;
        m_changed.notify_all();
        m_release.wait(lock, [this] { return m_go; });
        return true;
    }

    bool send(const gs::protocol::Key&) override { keys.push_back(true); return true; }
    bool send(const gs::protocol::Scroll&) override { return true; }
    bool send(const gs::protocol::Text&) override { return true; }

    void detached() override
    {
        ++detaches;
        if (m_nested) {
            m_nested();
        }
    }

    [[nodiscard]] gs::app::SinkCapabilities capabilities() const override { return m_capabilities; }

    bool padCreate(const gs::protocol::UhidCreate&) override
    {
        if (m_nested) {
            m_nested();
        }
        return true;
    }

    bool waitUntilSending(std::chrono::milliseconds timeout = 5s)
    {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, timeout, [this] { return m_entered; });
    }

    void release()
    {
        const std::lock_guard lock(m_mutex);
        m_go = true;
        m_release.notify_all();
    }

    std::function<void()> m_nested;
    gs::app::SinkCapabilities m_capabilities;
    std::vector<bool> keys;
    int detaches = 0;

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    std::condition_variable m_release;
    bool m_entered = false;
    bool m_go = false;
};

}

TEST_CASE("R11: a sink that asks the channel about itself while taking a pad report does not deadlock")
{
    ControlChannel channel;
    BlockingSink sink;
    channel.attach(sink);
    channel.setVideo(1, 1080, 2400);
    static_cast<void>(channel.setPadLink({.route = gs::app::PadRoute::Uhid, .epoch = 1, .reports = true}));

    std::future<std::optional<gs::app::InputScreen>> asked;
    sink.m_nested = [&channel, &asked] {
        asked = std::async(std::launch::async, [&channel] { return channel.screen(); });
        asked.wait();
    };
    gs::protocol::UhidCreate create;
    create.id = 1;
    CHECK(channel.padCreate(create));
    CHECK(asked.valid());
    CHECK(asked.get().has_value());
}

TEST_CASE("R11: a sink's detached() sees a channel that no longer points at it")
{
    ControlChannel channel;
    BlockingSink sink;
    channel.attach(sink);
    channel.setVideo(1, 1080, 2400);

    std::optional<gs::app::SinkCapabilities> seen;
    sink.m_nested = [&channel, &seen] { seen = channel.capabilities(); };
    BlockingSink next;
    next.m_capabilities.maxContacts = 2;
    next.m_capabilities.keys = false;
    channel.attach(next);
    CHECK(sink.detaches == 1);
    REQUIRE(seen.has_value());
    CHECK(*seen == next.m_capabilities);
    CHECK(channel.screen().has_value());
    channel.detach();
    CHECK(next.detaches == 1);
}

TEST_CASE("R10: a frame waiting in a slow sink does not hold up the rest of the control channel")
{
    ControlChannel channel;
    BlockingSink sink;
    channel.attach(sink);
    channel.setVideo(1, 1080, 2400);

    gs::protocol::TouchFrame frame;
    std::promise<bool> sent;
    std::future<bool> result = sent.get_future();
    std::jthread worker([&channel, &frame, &sent] { sent.set_value(channel.send(frame)); });
    const bool sending = sink.waitUntilSending();
    CHECK(sending);

    auto reading = std::async(std::launch::async, [&channel] {
        const std::optional<gs::app::InputScreen> screen = channel.screen();
        return screen.has_value() && screen->videoSession == 1 && channel.refreshHz() == 60.0;
    });
    const bool quick = reading.wait_for(1s) == std::future_status::ready;
    sink.release();
    CHECK(quick);
    CHECK(reading.get());

    CHECK(result.wait_for(5s) == std::future_status::ready);
    CHECK(result.get());
}

TEST_CASE("R12: a session that takes no input sends none of it from the channel whichever way it was asked")
{
    ControlChannel channel;
    BlockingSink sink;
    channel.attach(sink);
    channel.setVideo(1, 1080, 2400);
    channel.setInputAllowed(false);
    CHECK_FALSE(channel.inputAllowed());

    gs::protocol::TouchFrame frame;
    CHECK_FALSE(channel.send(frame));
    gs::protocol::Key key;
    CHECK_FALSE(channel.send(key));
    CHECK_FALSE(channel.pressKey(4));
    CHECK_FALSE(channel.scroll({0.5, 0.5}, 0, -1));
    CHECK_FALSE(channel.type("hello"));
    gs::protocol::UhidCreate create;
    CHECK_FALSE(channel.padCreate(create));

    channel.setInputAllowed(true);
    CHECK(channel.inputAllowed());
    CHECK(channel.send(key));
    CHECK(sink.keys.size() == 1);
}
