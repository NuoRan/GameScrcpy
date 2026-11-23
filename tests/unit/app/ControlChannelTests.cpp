#include "ControlChannel.h"

#include <gs/protocol/Messages.h>

#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>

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

    bool send(const gs::protocol::Key&) override { return true; }
    bool send(const gs::protocol::Scroll&) override { return true; }
    bool send(const gs::protocol::Text&) override { return true; }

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

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    std::condition_variable m_release;
    bool m_entered = false;
    bool m_go = false;
};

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
