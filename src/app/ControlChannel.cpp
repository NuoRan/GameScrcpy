#include "ControlChannel.h"

#include <gs/input/TouchFrameBuilder.h>
#include <gs/session/Session.h>

#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <utility>

namespace gs::app {

namespace {

constexpr std::chrono::microseconds kTouchWaitFloor{5'000};

std::int64_t steadyMicros() noexcept
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

class TouchTrace
{
public:
    static TouchTrace& instance()
    {
        static TouchTrace trace;
        return trace;
    }

    void frame(const protocol::TouchFrame& frame, bool sent)
    {
        if (!m_enabled.load(std::memory_order_relaxed)) {
            return;
        }
        const std::lock_guard guard(m_mutex);
        const std::int64_t now = steadyMicros();
        for (const protocol::TouchPoint& point : frame.points) {
            m_out << now << ' ' << (sent ? 's' : 'x') << ' ' << static_cast<int>(point.pointerId) << ' '
                  << static_cast<int>(point.action) << ' ' << point.x << ' ' << point.y << '\n';
        }
    }

private:
    TouchTrace()
    {
        const QString path = qEnvironmentVariable("GS_TOUCH_TRACE");
        if (!path.isEmpty()) {
            m_out.open(std::filesystem::path(path.toStdWString()), std::ios::out | std::ios::app);
            m_enabled.store(m_out.is_open(), std::memory_order_relaxed);
        }
    }

    std::mutex m_mutex;
    std::atomic<bool> m_enabled{false};
    std::ofstream m_out;
};

}

void ControlChannel::noteTouchWait(std::int64_t waitedUs) noexcept
{
    m_touchWaitSumUs.fetch_add(waitedUs, std::memory_order_relaxed);
    m_touchWaitFrames.fetch_add(1, std::memory_order_relaxed);
    std::int64_t longest = m_touchWaitMaxUs.load(std::memory_order_relaxed);
    while (waitedUs > longest &&
           !m_touchWaitMaxUs.compare_exchange_weak(longest, waitedUs, std::memory_order_relaxed)) {
    }
}

ControlChannel::TouchWait ControlChannel::takeTouchWait() noexcept
{
    TouchWait wait;
    wait.frames = m_touchWaitFrames.exchange(0, std::memory_order_relaxed);
    wait.sumUs = m_touchWaitSumUs.exchange(0, std::memory_order_relaxed);
    wait.maxUs = m_touchWaitMaxUs.exchange(0, std::memory_order_relaxed);
    return wait;
}

bool SessionControlSink::send(const protocol::TouchFrame& frame)
{
    return m_session.send(frame);
}

void SessionControlSink::setTouchWaitLimit(std::chrono::microseconds limit)
{
    m_session.setTouchWaitLimit(limit);
}

bool SessionControlSink::send(const protocol::Key& key)
{
    return m_session.send(key);
}

bool SessionControlSink::send(const protocol::Scroll& scroll)
{
    return m_session.send(scroll);
}

bool SessionControlSink::send(const protocol::Text& text)
{
    return m_session.send(text);
}

bool SessionControlSink::padFeature(const protocol::UhidFeature& feature)
{
    return m_session.send(feature);
}

bool SessionControlSink::padCreate(const protocol::UhidCreate& create)
{
    return m_session.send(create);
}

bool SessionControlSink::padInput(const protocol::UhidInput& input)
{
    return m_session.send(input);
}

bool SessionControlSink::padDestroy(const protocol::UhidDestroy& destroy)
{
    return m_session.send(destroy);
}

void ControlChannel::attach(ControlSink& sink)
{
    ControlSink* replaced = nullptr;
    std::chrono::microseconds limit{};
    {
        std::unique_lock lock(m_mutex);
        m_sendersDone.wait(lock, [this] { return m_senders == 0; });
        replaced = std::exchange(m_sink, &sink);
        limit = touchWaitLimit();
        ++m_senders;
    }
    if (replaced != nullptr && replaced != &sink) {
        replaced->detached();
    }
    if (replaced != &sink) {
        m_sinkEpoch.fetch_add(1, std::memory_order_acq_rel);
    }
    sink.setTouchWaitLimit(limit);
    giveBackSink();
    changed();
}

void ControlChannel::detach()
{
    ControlSink* sink = nullptr;
    {
        std::unique_lock lock(m_mutex);
        sink = std::exchange(m_sink, nullptr);
        if (sink != nullptr) {
            ++m_senders;
        }
    }
    if (sink != nullptr) {
        sink->detached();
        giveBackSink();
    }
    {
        std::unique_lock lock(m_mutex);
        m_sendersDone.wait(lock, [this] { return m_senders == 0; });
    }
    if (sink != nullptr) {
        m_sinkEpoch.fetch_add(1, std::memory_order_acq_rel);
    }
    changed();
}

ControlSink* ControlChannel::borrowSink() const
{
    const std::scoped_lock lock(m_mutex);
    if (m_sink == nullptr || !m_inputAllowed) {
        return nullptr;
    }
    ++m_senders;
    return m_sink;
}

void ControlChannel::giveBackSink() const
{
    const std::scoped_lock lock(m_mutex);
    if (--m_senders == 0) {
        m_sendersDone.notify_all();
    }
}

void ControlChannel::setVideo(std::uint16_t videoSession, std::uint16_t width, std::uint16_t height)
{
    ScreenObserver observer;
    {
        const std::scoped_lock lock(m_mutex);
        if (width == 0 || height == 0) {
            m_screen.reset();
        } else {
            InputScreen next;
            next.videoSession = videoSession;
            next.geometry.width = width;
            next.geometry.height = height;
            next.refreshHz = m_refreshHz;
            m_screen = next;
        }
        observer = m_screenObserver;
    }
    changed();
    if (observer) {
        observer();
    }
}

void ControlChannel::setRefreshHz(double hz)
{
    if (!(hz > 0.0)) {
        return;
    }
    {
        const std::scoped_lock lock(m_mutex);
        if (hz == m_refreshHz) {
            return;
        }
        m_refreshHz = hz;
        if (m_screen) {
            m_screen->refreshHz = hz;
        }
        if (m_sink != nullptr) {
            m_sink->setTouchWaitLimit(touchWaitLimit());
        }
    }
    m_pacing.fetch_add(1, std::memory_order_acq_rel);
}

void ControlChannel::setTouchRateHz(int hz)
{
    const int rate = std::max(hz, 0);
    {
        const std::scoped_lock lock(m_mutex);
        if (rate == m_touchRateHz) {
            return;
        }
        m_touchRateHz = rate;
        if (m_sink != nullptr) {
            m_sink->setTouchWaitLimit(touchWaitLimit());
        }
    }
    m_pacing.fetch_add(1, std::memory_order_acq_rel);
}

std::chrono::microseconds ControlChannel::touchWaitLimit() const noexcept
{
    return std::max(input::pacingTickFor(m_refreshHz, m_touchRateHz), kTouchWaitFloor);
}

double ControlChannel::refreshHz() const
{
    const std::scoped_lock lock(m_mutex);
    return m_refreshHz;
}

int ControlChannel::touchRateHz() const
{
    const std::scoped_lock lock(m_mutex);
    return m_touchRateHz;
}

void ControlChannel::setInputAllowed(bool allowed)
{
    {
        const std::scoped_lock lock(m_mutex);
        if (allowed == m_inputAllowed) {
            return;
        }
        m_inputAllowed = allowed;
    }
    changed();
}

bool ControlChannel::inputAllowed() const
{
    const std::scoped_lock lock(m_mutex);
    return m_inputAllowed;
}

std::optional<InputScreen> ControlChannel::screen() const
{
    const std::scoped_lock lock(m_mutex);
    return m_screen;
}

bool ControlChannel::attached() const
{
    const std::scoped_lock lock(m_mutex);
    return m_sink != nullptr;
}

SinkCapabilities ControlChannel::capabilities() const
{
    const std::scoped_lock lock(m_mutex);
    return m_sink != nullptr ? m_sink->capabilities() : SinkCapabilities{};
}

void ControlChannel::setTouchObserver(TouchObserver observer)
{
    const std::scoped_lock lock(m_mutex);
    m_touchObserver = std::move(observer);
}

void ControlChannel::setScreenObserver(ScreenObserver observer)
{
    const std::scoped_lock lock(m_mutex);
    m_screenObserver = std::move(observer);
}

void ControlChannel::setOperationObserver(std::shared_ptr<OperationObserver> observer)
{
    const std::scoped_lock lock(m_mutex);
    m_operations = std::move(observer);
}

bool ControlChannel::send(const protocol::TouchFrame& frame)
{
    ControlSink* sink = nullptr;
    TouchObserver observer;
    std::shared_ptr<OperationObserver> operations;
    {
        const std::scoped_lock lock(m_mutex);
        if (m_sink == nullptr || !m_screen.has_value() || !m_inputAllowed) {
            TouchTrace::instance().frame(frame, false);
            return false;
        }
        sink = m_sink;
        observer = m_touchObserver;
        operations = m_operations;
        ++m_senders;
    }
    const bool sent = sink->send(frame);
    TouchTrace::instance().frame(frame, sent);
    if (sent && observer) {
        observer(frame, steadyMicros());
    }
    if (sent && operations != nullptr) {
        operations->touched(frame);
    }
    {
        const std::scoped_lock lock(m_mutex);
        if (--m_senders == 0) {
            m_sendersDone.notify_all();
        }
    }
    return sent;
}

bool ControlChannel::send(const protocol::Key& key)
{
    ControlSink* sink = nullptr;
    std::shared_ptr<OperationObserver> operations;
    {
        const std::scoped_lock lock(m_mutex);
        if (m_sink == nullptr || !m_inputAllowed) {
            return false;
        }
        sink = m_sink;
        operations = m_operations;
        ++m_senders;
    }
    const bool sent = sink->send(key);
    if (sent && operations != nullptr) {
        operations->keyed(key);
    }
    {
        const std::scoped_lock lock(m_mutex);
        if (--m_senders == 0) {
            m_sendersDone.notify_all();
        }
    }
    return sent;
}

bool ControlChannel::pressKey(std::uint32_t keycode)
{
    protocol::Key key;
    key.keycode = keycode;
    key.action = protocol::KeyAction::Down;
    const bool down = send(key);
    key.action = protocol::KeyAction::Up;
    const bool up = send(key);
    return down && up;
}

bool ControlChannel::scroll(input::Vec2 position, std::int16_t horizontal, std::int16_t vertical)
{
    ControlSink* sink = nullptr;
    std::shared_ptr<OperationObserver> operations;
    protocol::Scroll message;
    {
        const std::scoped_lock lock(m_mutex);
        if (m_sink == nullptr || !m_screen || !m_inputAllowed) {
            return false;
        }
        message.x = input::fixedCoordinate(position.x);
        message.y = input::fixedCoordinate(position.y);
        message.videoSession = m_screen->videoSession;
        message.hScroll = horizontal;
        message.vScroll = vertical;
        sink = m_sink;
        operations = m_operations;
        ++m_senders;
    }
    const bool sent = sink->send(message);
    if (sent && operations != nullptr) {
        operations->scrolled(message);
    }
    {
        const std::scoped_lock lock(m_mutex);
        if (--m_senders == 0) {
            m_sendersDone.notify_all();
        }
    }
    return sent;
}

bool ControlChannel::type(std::string_view utf8)
{
    constexpr std::size_t kMostTextBytes = 4096;
    ControlSink* sink = nullptr;
    std::shared_ptr<OperationObserver> operations;
    std::size_t characters = 0;
    {
        const std::scoped_lock lock(m_mutex);
        if (m_sink == nullptr || !m_inputAllowed) {
            return false;
        }
        sink = m_sink;
        operations = m_operations;
        characters = static_cast<std::size_t>(
            std::ranges::count_if(utf8, [](char c) { return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U; }));
        ++m_senders;
    }
    bool sent = true;
    while (!utf8.empty()) {
        std::size_t size = std::min(utf8.size(), kMostTextBytes);
        while (size > 0 && size < utf8.size() && (static_cast<unsigned char>(utf8[size]) & 0xC0) == 0x80) {
            --size;
        }
        if (size == 0) {
            size = std::min(utf8.size(), kMostTextBytes);
        }
        protocol::Text message;
        message.text.assign(utf8.substr(0, size));
        sent = sink->send(message) && sent;
        utf8.remove_prefix(size);
    }
    if (sent && characters > 0 && operations != nullptr) {
        operations->typed(characters);
    }
    {
        const std::scoped_lock lock(m_mutex);
        if (--m_senders == 0) {
            m_sendersDone.notify_all();
        }
    }
    return sent;
}

bool ControlChannel::setPadLink(PadLink link)
{
    const std::scoped_lock lock(m_mutex);
    if (link == m_padLink) {
        return false;
    }
    m_padLink = link;
    return true;
}

PadLink ControlChannel::padLink() const
{
    const std::scoped_lock lock(m_mutex);
    return m_padLink;
}

bool ControlChannel::padFeature(const protocol::UhidFeature& feature)
{
    ControlSink* sink = borrowSink();
    if (sink == nullptr) {
        return false;
    }
    const bool done = sink->padFeature(feature);
    giveBackSink();
    return done;
}

bool ControlChannel::padCreate(const protocol::UhidCreate& create)
{
    ControlSink* sink = borrowSink();
    if (sink == nullptr) {
        return false;
    }
    const bool done = sink->padCreate(create);
    giveBackSink();
    return done;
}

bool ControlChannel::padInput(const protocol::UhidInput& input)
{
    ControlSink* sink = borrowSink();
    if (sink == nullptr) {
        return false;
    }
    const bool done = sink->padInput(input);
    giveBackSink();
    return done;
}

bool ControlChannel::padDestroy(const protocol::UhidDestroy& destroy)
{
    ControlSink* sink = borrowSink();
    if (sink == nullptr) {
        return false;
    }
    const bool done = sink->padDestroy(destroy);
    giveBackSink();
    return done;
}

bool ControlChannel::externalPad() const
{
    ControlSink* sink = borrowSink();
    if (sink == nullptr) {
        return false;
    }
    const bool done = sink->capabilities().gamepad;
    giveBackSink();
    return done;
}

bool ControlChannel::padExternal(const input::PadPassState& state)
{
    ControlSink* sink = borrowSink();
    if (sink == nullptr) {
        return false;
    }
    const bool done = sink->padExternal(state);
    giveBackSink();
    return done;
}

}
