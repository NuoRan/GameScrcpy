#include "gs/session/Session.h"

#include "Handshake.h"
#include "KeyFrameGate.h"
#include "ReceiverStats.h"
#include "SendDelayStats.h"

#include "gs/base/Log.h"
#include "gs/base/ThreadChecker.h"
#include "gs/platform/Crypto.h"
#include "gs/platform/Thread.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <format>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace gs::session {

namespace {

constexpr std::string_view kLog = "session";
constexpr std::int64_t kProbeSpacingUs = 100'000;
constexpr std::int64_t kTouchWaitLimitUs = 5'000;

using SteadyClock = std::chrono::steady_clock;

std::int64_t nowMicros() noexcept
{
    return std::chrono::duration_cast<std::chrono::microseconds>(SteadyClock::now().time_since_epoch()).count();
}

SessionFailure failure(FailureKind kind, std::string detail)
{
    SessionFailure result;
    result.kind = kind;
    result.detail = std::move(detail);
    return result;
}

bool isFinal(const SessionFailure& failure) noexcept
{
    return failure.kind == FailureKind::HandshakeRejected || failure.kind == FailureKind::ProtocolError ||
           failure.kind == FailureKind::ServerEnded;
}

bool transportKindOf(const SessionFailure& failure) noexcept
{
    switch (failure.kind) {
    case FailureKind::AdbUnavailable:
    case FailureKind::DeviceNotFound:
    case FailureKind::DeviceUnauthorized:
    case FailureKind::DeviceOffline:
    case FailureKind::ConnectionLost:
    case FailureKind::TunnelFailed:
    case FailureKind::DirectNoAddress:
    case FailureKind::DirectUnreachable:
        return true;
    case FailureKind::UnsupportedAndroid:
    case FailureKind::DeployFailed:
    case FailureKind::LaunchFailed:
    case FailureKind::ConnectFailed:
    case FailureKind::HandshakeRejected:
    case FailureKind::ProtocolError:
    case FailureKind::Timeout:
    case FailureKind::ServerEnded:
    case FailureKind::DisplaySizeUnknown:
        break;
    }
    return false;
}

template <typename T>
T take(std::optional<T>& slot)
{
    T value = std::move(*slot);
    slot.reset();
    return value;
}

class ClockFilter
{
public:
    Heartbeat add(std::int64_t roundTripUs, std::int64_t offsetUs, std::int64_t receivedUs) noexcept
    {
        m_samples[m_next] = {roundTripUs, offsetUs, receivedUs};
        m_next = (m_next + 1) % m_samples.size();
        m_count = std::min(m_count + 1, m_samples.size());
        const Sample* best = nullptr;
        for (std::size_t i = 0; i < m_count; ++i) {
            const Sample& sample = m_samples[i];
            if (receivedUs - sample.receivedUs > kWindowUs) {
                continue;
            }
            if (best == nullptr || sample.roundTripUs < best->roundTripUs) {
                best = &sample;
            }
        }
        Heartbeat heartbeat;
        heartbeat.roundTrip = std::chrono::microseconds(roundTripUs);
        heartbeat.clockOffset = std::chrono::microseconds(best != nullptr ? best->offsetUs : offsetUs);
        return heartbeat;
    }

private:
    static constexpr std::int64_t kWindowUs = 16'000'000;

    struct Sample {
        std::int64_t roundTripUs = 0;
        std::int64_t offsetUs = 0;
        std::int64_t receivedUs = 0;
    };

    std::array<Sample, 64> m_samples{};
    std::size_t m_next = 0;
    std::size_t m_count = 0;
};

}

class Session::Impl final : private ServerHost::Events
{
public:
    Impl(std::unique_ptr<ServerHost> host, SessionOptions options, SessionListener& listener)
        : m_host(std::move(host)), m_options(std::move(options)), m_listener(listener)
    {
        platform::randomBytes(m_params.token);
        std::array<std::uint8_t, 8> name{};
        platform::randomBytes(name);
        m_id = platform::toHex(name);
        m_params.socketName = "gamescrcpy_" + m_id;
        m_params.linger = m_options.linger;
        m_params.logLevel = m_options.serverLogLevel;
        m_params.stayAwake = m_options.stayAwake;
        m_videoConfig = m_options.video;
        m_onSessionThread.detach();
    }

    ~Impl()
    {
        m_stop.request_stop();
        if (m_sessionThread.joinable()) {
            m_sessionThread.join();
        }
    }

    [[nodiscard]] bool waitStopped(std::chrono::milliseconds limit)
    {
        const auto deadline = SteadyClock::now() + limit;
        std::unique_lock lock(m_finishMutex);
        if (!m_finish.wait_until(lock, deadline, [this] { return m_finished; })) {
            return false;
        }
        lock.unlock();
        if (m_sessionThread.joinable()) {
            m_sessionThread.join();
        }
        return true;
    }

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    void start()
    {
        if (!m_sessionThread.joinable()) {
            m_sessionThread = std::jthread([this] { run(m_stop.get_token()); });
        }
    }

    void stop() noexcept { m_stop.request_stop(); }

    [[nodiscard]] SessionPhase phase() const noexcept { return m_phase.load(std::memory_order_acquire); }

    [[nodiscard]] std::size_t controlBacklog() const noexcept
    {
        return m_backlogBytes.load(std::memory_order_relaxed);
    }

    void setTouchWaitLimit(std::chrono::microseconds limit) noexcept
    {
        m_touchWaitLimitUs.store(std::max<std::int64_t>(0, limit.count()), std::memory_order_relaxed);
    }

    bool askForKeyFrameIfDue()
    {
        const std::int64_t nowUs = nowMicros();
        {
            const std::lock_guard lock(m_keyFrameMutex);
            if (!m_keyFrameGate || !m_keyFrameGate->requestDue(nowUs)) {
                return false;
            }
            m_keyFrameGate->noteRequest(nowUs);
        }
        return send(protocol::RequestKeyFrame{});
    }

    [[nodiscard]] std::optional<std::int64_t> keyFrameRequestUs()
    {
        const std::lock_guard lock(m_keyFrameMutex);
        if (!m_keyFrameGate) {
            return std::nullopt;
        }
        return m_keyFrameGate->nextRequestUs();
    }

    bool needKeyFrame()
    {
        bool ask = false;
        {
            const std::lock_guard lock(m_keyFrameMutex);
            if (!m_keyFrameGate) {
                return false;
            }
            const std::int64_t nowUs = nowMicros();
            if (m_keyFrameGate->need(nowUs)) {
                ask = true;
            } else if (m_keyFrameGate->requestDue(nowUs)) {
                m_keyFrameGate->noteRequest(nowUs);
                ask = true;
            }
        }
        m_wake.notify_all();
        if (!ask) {
            return true;
        }
        return send(protocol::RequestKeyFrame{});
    }

    [[nodiscard]] std::optional<VideoStall> keyFrameWait() const
    {
        const std::lock_guard lock(m_keyFrameMutex);
        if (!m_keyFrameGate) {
            return std::nullopt;
        }
        return m_keyFrameGate->waitingFor(nowMicros());
    }

    [[nodiscard]] std::size_t mergedInputs() const noexcept
    {
        return m_mergedNotified.load(std::memory_order_relaxed);
    }

    bool enqueue(std::span<const std::uint8_t> frame, bool input, bool moveOnly, const SendKeep& keep)
    {
        {
            const std::lock_guard lock(m_sendMutex);
            if (!m_sendable) {
                if (!m_keeping || (keep.kind != SendKeep::Kind::Key && keep.kind != SendKeep::Kind::Text)) {
                    return false;
                }
                keepLocked(keep, frame);
                return true;
            }
            if (!appendLocked(frame, input, moveOnly, keep)) {
                return false;
            }
            holdLocked(keep, frame);
        }
        m_sendReady.notify_one();
        return true;
    }

    bool appendLocked(std::span<const std::uint8_t> frame, bool input, bool moveOnly, const SendKeep& keep)
    {
        const std::int64_t now = nowMicros();
        if (moveOnly && m_moveQueuedUs != 0) {
            const std::int64_t limitUs = m_touchWaitLimitUs.load(std::memory_order_relaxed);
            if (limitUs > 0 && now - m_moveQueuedUs > limitUs) {
                return false;
            }
        }
        if (m_outgoingBytes >= m_options.controlQueueLimit && coalesceLocked(keep, frame)) {
            m_backlogBytes.store(m_outgoingBytes, std::memory_order_relaxed);
            return true;
        }
        appendFrameLocked(frame, keep, now);
        if (moveOnly && m_moveQueuedUs == 0) {
            m_moveQueuedUs = now;
        }
        if (input && now - m_lastProbeUs >= kProbeSpacingUs) {
            protocol::Ping ping;
            ping.nonce = m_pingNonce.fetch_add(1, std::memory_order_relaxed) + 1;
            ping.clientTimeUs = static_cast<std::uint64_t>(now);
            std::array<std::uint8_t, 32> buffer;
            if (const auto written = protocol::encodeFrameInto(ping, buffer)) {
                appendFrameLocked(std::span<const std::uint8_t>(buffer).first(*written), {}, now);
                m_lastProbeUs = now;
            }
        }
        m_backlogBytes.store(m_outgoingBytes, std::memory_order_relaxed);
        return true;
    }

    bool coalesceLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        switch (keep.kind) {
        case SendKeep::Kind::Key:
            return coalesceKeyLocked(keep, frame);
        case SendKeep::Kind::Text:
            return coalesceTextLocked(keep, frame);
        case SendKeep::Kind::Touch:
            return coalesceTouchLocked(keep, frame);
        case SendKeep::Kind::Uhid:
            return coalesceUhidLocked(keep, frame);
        case SendKeep::Kind::None:
            break;
        }
        return false;
    }

    void countMergedLocked(std::size_t merged)
    {
        if (merged == 0) {
            return;
        }
        if (m_mergedInputs == 0) {
            log::warning(kLog, "[{}] the control link is behind; from now on input is merged by kind: a key keeps its "
                               "last state, only the newest text is typed, UHID keeps its newest report and touches "
                               "keep their newest position",
                         m_id);
        }
        m_mergedInputs += merged;
        m_mergedNotified.store(m_mergedInputs, std::memory_order_relaxed);
    }

    bool coalesceKeyLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        const auto mine = [&keep](const Queued& queued) {
            return queued.keep.kind == SendKeep::Kind::Key && queued.keep.keycode == keep.keycode &&
                   queued.keep.metaState == keep.metaState;
        };
        const auto at = std::ranges::find_if(m_outgoing, mine);
        if (at == m_outgoing.end()) {
            return false;
        }
        const std::size_t index = static_cast<std::size_t>(at - m_outgoing.begin());
        const bool downOnPhone = downOnPhoneLocked(keep);
        std::size_t removed = 0;
        for (auto it = m_outgoing.begin(); it != m_outgoing.end();) {
            if (mine(*it)) {
                m_outgoingBytes -= it->frame.size();
                it = m_outgoing.erase(it);
                ++removed;
                continue;
            }
            ++it;
        }
        if (!keep.keyDown && !downOnPhone) {
            countMergedLocked(removed);
            return true;
        }
        Queued entry;
        entry.frame.assign(frame.begin(), frame.end());
        entry.keep = keep;
        m_outgoingBytes += entry.frame.size();
        m_outgoing.insert(m_outgoing.begin() + static_cast<std::ptrdiff_t>(std::min(index, m_outgoing.size())),
                          std::move(entry));
        countMergedLocked(removed);
        return true;
    }

    bool coalesceTextLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        std::size_t at = m_outgoing.size();
        std::size_t removed = 0;
        for (std::size_t i = 0; i < m_outgoing.size(); ++i) {
            if (m_outgoing[i].keep.kind != SendKeep::Kind::Text) {
                continue;
            }
            if (at == m_outgoing.size()) {
                at = i;
            }
            ++removed;
        }
        if (removed == 0) {
            return false;
        }
        std::erase_if(m_outgoing, [this](const Queued& queued) {
            if (queued.keep.kind != SendKeep::Kind::Text) {
                return false;
            }
            m_outgoingBytes -= queued.frame.size();
            return true;
        });
        Queued entry;
        entry.frame.assign(frame.begin(), frame.end());
        entry.keep = keep;
        m_outgoingBytes += entry.frame.size();
        m_outgoing.insert(m_outgoing.begin() + static_cast<std::ptrdiff_t>(std::min(at, m_outgoing.size())),
                          std::move(entry));
        countMergedLocked(removed);
        return true;
    }

    bool coalesceUhidLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        std::size_t at = m_outgoing.size();
        std::size_t removed = 0;
        for (std::size_t i = 0; i < m_outgoing.size(); ++i) {
            const Queued& queued = m_outgoing[i];
            if (queued.keep.kind != SendKeep::Kind::Uhid || queued.keep.uhidId != keep.uhidId) {
                continue;
            }
            if (at == m_outgoing.size()) {
                at = i;
            }
            ++removed;
        }
        if (removed == 0) {
            return false;
        }
        std::erase_if(m_outgoing, [this, &keep](const Queued& queued) {
            if (queued.keep.kind != SendKeep::Kind::Uhid || queued.keep.uhidId != keep.uhidId) {
                return false;
            }
            m_outgoingBytes -= queued.frame.size();
            return true;
        });
        Queued entry;
        entry.frame.assign(frame.begin(), frame.end());
        entry.keep = keep;
        m_outgoingBytes += entry.frame.size();
        m_outgoing.insert(m_outgoing.begin() + static_cast<std::ptrdiff_t>(std::min(at, m_outgoing.size())),
                          std::move(entry));
        countMergedLocked(removed);
        return true;
    }

    [[nodiscard]] static bool onlyMoves(const protocol::TouchFrame& frame) noexcept
    {
        return std::ranges::all_of(
            frame.points, [](const protocol::TouchPoint& point) { return point.action == protocol::TouchAction::Move; });
    }

    bool coalesceTouchLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        const auto incoming = decodeTouchLocked(frame);
        if (!incoming) {
            return false;
        }
        std::size_t at = m_outgoing.size();
        std::size_t removed = 0;
        for (std::size_t i = 0; i < m_outgoing.size(); ++i) {
            const Queued& queued = m_outgoing[i];
            if (queued.keep.kind != SendKeep::Kind::Touch) {
                continue;
            }
            if (!queued.hasTouch) {
                return false;
            }
            if (at == m_outgoing.size()) {
                at = i;
            }
            ++removed;
        }
        if (removed == 0) {
            return false;
        }

        struct Pointer {
            std::uint8_t id = 0;
            std::uint16_t x = 0;
            std::uint16_t y = 0;
            std::uint16_t pressure = 0;
            bool onPhone = false;
            bool pressed = false;
            protocol::TouchPoint down;
            bool lifted = false;
            protocol::TouchAction lift = protocol::TouchAction::Up;
            bool moved = false;
        };
        std::vector<Pointer> pointers;
        const auto pointerOf = [&pointers](std::uint8_t id) {
            auto found = std::ranges::find(pointers, id, &Pointer::id);
            if (found == pointers.end()) {
                pointers.push_back(Pointer{.id = id});
                found = std::prev(pointers.end());
            }
            return found;
        };
        for (const PhoneTouch& touch : m_phoneTouches) {
            Pointer& pointer = *pointerOf(touch.pointer);
            pointer.onPhone = true;
            pointer.x = touch.x;
            pointer.y = touch.y;
            pointer.pressure = touch.pressure;
        }
        const auto apply = [&](const protocol::TouchFrame& touch) {
            for (const protocol::TouchPoint& point : touch.points) {
                Pointer& pointer = *pointerOf(point.pointerId);
                if (point.action == protocol::TouchAction::Down) {
                    if (!pointer.onPhone && !pointer.pressed) {
                        pointer.pressed = true;
                        pointer.down = point;
                    }
                    pointer.lifted = false;
                    pointer.x = point.x;
                    pointer.y = point.y;
                    pointer.pressure = point.pressure;
                } else if (point.action == protocol::TouchAction::Up || point.action == protocol::TouchAction::Cancel) {
                    if (pointer.pressed) {
                        pointer.pressed = false;
                        pointer.lifted = false;
                    } else if (pointer.onPhone) {
                        pointer.lifted = true;
                        pointer.lift = point.action;
                    }
                    pointer.x = point.x;
                    pointer.y = point.y;
                } else {
                    if (pointer.x != point.x || pointer.y != point.y) {
                        pointer.moved = true;
                    }
                    pointer.x = point.x;
                    pointer.y = point.y;
                    pointer.pressure = point.pressure;
                }
            }
        };
        for (const Queued& queued : m_outgoing) {
            if (queued.keep.kind == SendKeep::Kind::Touch) {
                apply(queued.touch);
            }
        }
        apply(*incoming);

        protocol::TouchFrame merged;
        merged.videoSession = incoming->videoSession;
        std::ranges::sort(pointers, {}, &Pointer::id);
        for (const Pointer& pointer : pointers) {
            protocol::TouchPoint point;
            if (pointer.lifted) {
                point = protocol::TouchPoint{
                    .action = pointer.lift, .pointerId = pointer.id, .x = pointer.x, .y = pointer.y, .pressure = 0};
            } else if (pointer.pressed) {
                point = pointer.down;
                point.x = pointer.x;
                point.y = pointer.y;
            } else if (pointer.onPhone && pointer.moved) {
                point = protocol::TouchPoint{.action = protocol::TouchAction::Move,
                                             .pointerId = pointer.id,
                                             .x = pointer.x,
                                             .y = pointer.y,
                                             .pressure = pointer.pressure};
            } else {
                continue;
            }
            if (merged.points.full()) {
                return false;
            }
            merged.points.push_back(point);
        }

        std::erase_if(m_outgoing, [this](const Queued& queued) {
            if (queued.keep.kind != SendKeep::Kind::Touch) {
                return false;
            }
            m_outgoingBytes -= queued.frame.size();
            return true;
        });
        if (!merged.points.empty()) {
            const auto encoded = protocol::encodeFrame(merged);
            if (!encoded) {
                return false;
            }
            Queued entry;
            entry.frame.assign(encoded->begin(), encoded->end());
            entry.keep = keep;
            entry.touch = merged;
            entry.hasTouch = true;
            m_outgoingBytes += entry.frame.size();
            m_outgoing.insert(m_outgoing.begin() + static_cast<std::ptrdiff_t>(std::min(at, m_outgoing.size())),
                              std::move(entry));
        }
        countMergedLocked(removed);
        return true;
    }

    void appendFrameLocked(std::span<const std::uint8_t> frame, const SendKeep& keep, std::int64_t now)
    {
        Queued entry;
        entry.frame.assign(frame.begin(), frame.end());
        entry.keep = keep;
        if (keep.kind == SendKeep::Kind::Touch) {
            if (const auto touch = decodeTouchLocked(frame)) {
                entry.touch = *touch;
                entry.hasTouch = true;
            }
        }
        m_outgoingBytes += entry.frame.size();
        m_outgoingSinceUs = m_outgoing.empty() ? now : m_outgoingSinceUs;
        m_outgoing.push_back(std::move(entry));
    }

    [[nodiscard]] static std::optional<protocol::TouchFrame> decodeTouchLocked(std::span<const std::uint8_t> frame)
    {
        if (frame.size() < protocol::kFrameHeaderSize) {
            return std::nullopt;
        }
        const auto header = protocol::decodeFrameHeader(protocol::FrameContext::Control, protocol::Direction::ToServer,
                                                        frame.first(protocol::kFrameHeaderSize));
        if (!header || header->type != static_cast<std::uint16_t>(protocol::MessageType::TouchFrame)) {
            return std::nullopt;
        }
        const std::size_t total = protocol::kFrameHeaderSize + static_cast<std::size_t>(header->length);
        if (total > frame.size()) {
            return std::nullopt;
        }
        const auto decoded =
            protocol::decodeToServerPayload(header->type, frame.subspan(protocol::kFrameHeaderSize, header->length));
        if (!decoded) {
            return std::nullopt;
        }
        if (const auto* touch = std::get_if<protocol::TouchFrame>(&*decoded)) {
            return *touch;
        }
        return std::nullopt;
    }

    void holdLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        if (keep.kind != SendKeep::Kind::Key) {
            return;
        }
        std::erase_if(m_heldKeys, [&keep](const Held& held) {
            return held.keycode == keep.keycode && held.metaState == keep.metaState;
        });
        if (keep.keyDown) {
            m_heldKeys.push_back({keep.keycode, keep.metaState, {frame.begin(), frame.end()}});
        }
    }

    void noteSentLocked(const Queued& queued)
    {
        if (queued.keep.kind == SendKeep::Kind::Key) {
            const SendKeep& keep = queued.keep;
            std::erase_if(m_phoneDown, [&keep](const PhoneKey& key) {
                return key.keycode == keep.keycode && key.metaState == keep.metaState;
            });
            if (keep.keyDown) {
                m_phoneDown.push_back({keep.keycode, keep.metaState});
            }
            return;
        }
        if (queued.keep.kind != SendKeep::Kind::Touch || !queued.hasTouch) {
            return;
        }
        for (const protocol::TouchPoint& point : queued.touch.points) {
            const auto found = std::ranges::find(m_phoneTouches, point.pointerId, &PhoneTouch::pointer);
            if (point.action == protocol::TouchAction::Down) {
                if (found == m_phoneTouches.end()) {
                    m_phoneTouches.push_back({point.pointerId, point.x, point.y, point.pressure});
                } else {
                    found->x = point.x;
                    found->y = point.y;
                    found->pressure = point.pressure;
                }
            } else if (point.action == protocol::TouchAction::Up || point.action == protocol::TouchAction::Cancel) {
                if (found != m_phoneTouches.end()) {
                    m_phoneTouches.erase(found);
                }
            } else if (found != m_phoneTouches.end()) {
                found->x = point.x;
                found->y = point.y;
                found->pressure = point.pressure;
            }
        }
    }

    [[nodiscard]] bool downOnPhoneLocked(const SendKeep& keep) const
    {
        return std::ranges::any_of(m_phoneDown, [&keep](const PhoneKey& key) {
            return key.keycode == keep.keycode && key.metaState == keep.metaState;
        });
    }

    void keepLocked(const SendKeep& keep, std::span<const std::uint8_t> frame)
    {
        if (keep.kind == SendKeep::Kind::Text) {
            m_keptText.assign(frame.begin(), frame.end());
            return;
        }
        holdLocked(keep, frame);
    }

    void replayKeptLocked()
    {
        const bool wasEmpty = m_outgoing.empty();
        for (const Held& held : m_heldKeys) {
            appendFrameLocked(held.frame,
                              {.kind = SendKeep::Kind::Key, .keycode = held.keycode, .metaState = held.metaState},
                              nowMicros());
        }
        if (!m_keptText.empty()) {
            appendFrameLocked(m_keptText, {.kind = SendKeep::Kind::Text}, nowMicros());
            m_keptText.clear();
        }
        if (wasEmpty && !m_outgoing.empty()) {
            m_outgoingSinceUs = nowMicros();
        }
        m_backlogBytes.store(m_outgoingBytes, std::memory_order_relaxed);
    }

    void keepUnsentLocked()
    {
        for (const Queued& queued : m_outgoing) {
            const std::span<const std::uint8_t> frame(queued.frame);
            if (frame.size() < protocol::kFrameHeaderSize) {
                continue;
            }
            const auto header = protocol::decodeFrameHeader(protocol::FrameContext::Control,
                                                            protocol::Direction::ToServer,
                                                            frame.first(protocol::kFrameHeaderSize));
            if (header && static_cast<protocol::MessageType>(header->type) == protocol::MessageType::Text) {
                m_keptText.assign(frame.begin(), frame.end());
            }
        }
    }

    void dropKeptLocked()
    {
        m_heldKeys.clear();
        m_keptText.clear();
    }

    void rememberVideo(const protocol::ConfigureVideo& message)
    {
        const std::lock_guard lock(m_videoMutex);
        m_videoConfig = message;
    }

    void rememberVideo(const protocol::SetVideoBitrate& message)
    {
        const std::lock_guard lock(m_videoMutex);
        if (m_videoConfig) {
            m_videoConfig->bitrate = message.bitrate;
        }
    }

    void rememberVideo(const protocol::SetMaxFps& message)
    {
        const std::lock_guard lock(m_videoMutex);
        if (m_videoConfig) {
            m_videoConfig->maxFps = message.maxFps;
        }
    }

    void rememberVideo(const protocol::SetVideoPaused& message)
    {
        const std::lock_guard lock(m_videoMutex);
        m_videoPaused = message.paused;
    }

    void rememberVideo(const protocol::SetVideoPriority& message)
    {
        const std::lock_guard lock(m_videoMutex);
        m_videoPriority = message.priority;
    }

private:
    struct Interruption {
        SessionFailure failure;
        bool fatal = false;
    };

    void hostPhase(SessionPhase phase) override { setPhase(phase); }
    void serverEnded(SessionFailure ended) override { reportFatal(std::move(ended)); }

    void run(std::stop_token stop)
    {
        platform::setCurrentThreadName("gs-session");
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        std::optional<SessionFailure> ended = establish(stop);
        while (!ended && !stop.stop_requested()) {
            std::optional<Interruption> interruption = stream(stop);
            if (!interruption) {
                break;
            }
            if (interruption->fatal) {
                ended = std::move(interruption->failure);
            } else {
                ended = resume(stop, std::move(interruption->failure));
            }
        }
        shutDown(stop, std::move(ended));
        {
            const std::lock_guard lock(m_finishMutex);
            m_finished = true;
        }
        m_finish.notify_all();
    }

    std::optional<SessionFailure> establish(const std::stop_token& stop)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        if (auto started = m_host->start(m_params, *this, stop); !started) {
            return std::move(started.error());
        }
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        m_transport = m_host->transport(m_options.handshakeTimeout);
        setPhase(SessionPhase::Handshaking);
        if (auto opened = openChannels(false, stop); !opened) {
            return std::move(opened.error());
        }
        setPhase(SessionPhase::Streaming);
        return std::nullopt;
    }

    std::optional<Interruption> stream(const std::stop_token& stop)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        auto nextPing = SteadyClock::now();
        auto nextReport = nextPing + m_options.reportInterval;
        while (true) {
            if (askForKeyFrameIfDue()) {
                log::debug(kLog, "[{}] still waiting for a key frame; asking again", m_id);
            }
            {
                std::unique_lock lock(m_eventMutex);
                auto deadline = std::min(nextPing, nextReport);
                if (const auto nextUs = keyFrameRequestUs()) {
                    const auto remaining =
                        std::chrono::microseconds(std::max<std::int64_t>(0, *nextUs - nowMicros()));
                    deadline = std::min(deadline, SteadyClock::now() + remaining);
                }
                m_wake.wait_until(lock, stop, deadline,
                                  [this] { return m_fatal.has_value() || m_lost.has_value(); });
                if (stop.stop_requested()) {
                    return std::nullopt;
                }
                if (m_fatal) {
                    return Interruption{take(m_fatal), true};
                }
                if (m_lost) {
                    return Interruption{take(m_lost), false};
                }
            }
            const auto now = SteadyClock::now();
            if (now >= nextReport) {
                if (m_video) {
                    if (const auto report = m_receiverStats.take(nowMicros())) {
                        send(*report);
                    }
                }
                nextReport = now + m_options.reportInterval;
            }
            if (now < nextPing) {
                continue;
            }
            const auto silence = std::chrono::microseconds(nowMicros() - m_lastPongUs.load(std::memory_order_acquire));
            if (silence > m_options.pongTimeout) {
                return Interruption{
                    failure(FailureKind::ConnectionLost,
                            std::format("no Pong for {} ms",
                                        std::chrono::duration_cast<std::chrono::milliseconds>(silence).count())),
                    false};
            }
            protocol::Ping ping;
            ping.nonce = m_pingNonce.fetch_add(1, std::memory_order_relaxed) + 1;
            ping.clientTimeUs = static_cast<std::uint64_t>(nowMicros());
            send(ping);
            nextPing = now + m_options.pingInterval;
        }
    }

    std::optional<SessionFailure> resume(const std::stop_token& stop, SessionFailure lost)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        closeChannels(true);
        setPhase(SessionPhase::Reconnecting, lost);
        const auto deadline = SteadyClock::now() + m_options.linger;
        const SessionFailure first = lost;
        SessionFailure last = std::move(lost);
        RestoreCause cause = RestoreCause::LinkLost;
        while (!stop.stop_requested()) {
            if (std::optional<SessionFailure> ended = takeFatal()) {
                return ended;
            }
            if (SteadyClock::now() >= deadline) {
                break;
            }
            Expected<void, SessionFailure> attempt = m_host->restore(cause, deadline, stop);
            if (attempt) {
                attempt = openChannels(true, stop);
            }
            if (attempt) {
                setPhase(SessionPhase::Streaming);
                return std::nullopt;
            }
            last = std::move(attempt.error());
            if (isFinal(last)) {
                return last;
            }
            if (!transportKindOf(last)) {
                cause = RestoreCause::ChannelOrHandshake;
            } else {
                cause = RestoreCause::TransportLost;
            }
        }
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        return failure(FailureKind::ConnectionLost,
                       std::format("not resumed within {} ms; first: {}; last: {}", m_options.linger.count(),
                                   first.detail, last.detail));
    }

    void shutDown(const std::stop_token& stop, std::optional<SessionFailure> ended)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        const bool requested = stop.stop_requested();
        if (requested) {
            setPhase(SessionPhase::Stopping);
        }
        protocol::Goodbye goodbye;
        if (!requested) {
            goodbye.reason = ended && ended->kind == FailureKind::ProtocolError ? protocol::ErrorCode::MalformedFrame
                                                                                 : protocol::ErrorCode::InternalError;
        }
        if (send(goodbye)) {
            const auto deadline = SteadyClock::now() + m_options.stopGrace;
            flush(deadline);
            finishControl(deadline);
        }
        closeChannels(false);
        m_host->stop(m_options.stopGrace);
        if (requested || !ended) {
            setPhase(SessionPhase::Stopped);
        } else {
            setPhase(SessionPhase::Failed, std::move(ended));
        }
    }

    Expected<void, SessionFailure> openChannels(bool resuming, const std::stop_token& stop)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        std::optional<protocol::ConfigureVideo> videoConfig;
        std::optional<bool> videoPaused;
        std::optional<protocol::VideoPriority> videoPriority;
        {
            const std::lock_guard lock(m_videoMutex);
            videoConfig = m_videoConfig;
            videoPaused = m_videoPaused;
            videoPriority = m_videoPriority;
        }
        auto link = m_transport->establish(m_params.token, m_options.clientVersion, stop);
        if (!link) {
            return makeUnexpected(std::move(link.error()));
        }
        const protocol::Welcome& welcome = (*link)->welcome();

        std::unique_ptr<MediaChannel> video;
        if (videoConfig) {
            auto opened = (*link)->openMedia(protocol::MediaChannel::Video, stop);
            if (!opened) {
                return makeUnexpected(std::move(opened.error()));
            }
            video = std::move(*opened);
        }
        std::unique_ptr<MediaChannel> audio;
        if (m_options.audio && welcome.audioStatus == protocol::AudioStatus::Available) {
            audio = openAudio(**link, stop);
        }
        std::unique_ptr<FrameChannel> bulk;
        if (m_options.bulk) {
            bulk = openBulk(**link, stop);
        }
        if (resuming && !welcome.resumed) {
            log::info(kLog, "[{}] the server started over instead of resuming", m_id);
            {
                const std::lock_guard lock(m_sendMutex);
                dropKeptLocked();
            }
            m_listener.onRestarted();
        }

        (*link)->control().setSendTimeout(m_options.pongTimeout);
        m_listener.onTransport((*link)->kind());
        m_listener.onWelcome(welcome);

        m_link = std::move(*link);
        m_video = std::move(video);
        m_audio = std::move(audio);
        m_bulk = std::move(bulk);
        m_lastPongUs.store(nowMicros(), std::memory_order_release);
        {
            const std::lock_guard lock(m_sendMutex);
            m_outgoing.clear();
            m_outgoingBytes = 0;
            m_backlogBytes.store(0, std::memory_order_relaxed);
            m_moveQueuedUs = 0;
            m_keeping = false;
            m_phoneDown.clear();
            m_phoneTouches.clear();
            replayKeptLocked();
            m_sendable = true;
            m_writerRunning = true;
        }
        {
            const std::lock_guard lock(m_eventMutex);
            m_controlReaderDone = false;
        }
        m_controlReader = std::jthread([this, &channel = m_link->control()] { readControl(channel); });
        m_controlWriter = std::jthread(
            [this, &channel = m_link->control()](std::stop_token token) { writeControl(token, channel); });
        if (m_video) {
            m_receiverStats.reset();
            m_videoReader = std::jthread(
                [this, &channel = *m_video] { readMedia(channel, protocol::MediaChannel::Video); });
        }
        if (m_audio) {
            m_audioReader = std::jthread(
                [this, &channel = *m_audio] { readMedia(channel, protocol::MediaChannel::Audio); });
        }
        if (m_bulk) {
            m_bulkReader = std::jthread([this, &channel = *m_bulk] { readBulk(channel); });
        }
        if (videoConfig) {
            send(*videoConfig);
        }
        if (videoPriority) {
            protocol::SetVideoPriority priority;
            priority.priority = *videoPriority;
            send(priority);
        }
        if (m_audio) {
            send(*m_options.audio);
        }
        if (videoPaused) {
            protocol::SetVideoPaused pause;
            pause.paused = *videoPaused;
            send(pause);
        }
        return {};
    }

    std::unique_ptr<MediaChannel> openAudio(Link& link, const std::stop_token& stop)
    {
        auto opened = link.openMedia(protocol::MediaChannel::Audio, stop);
        if (!opened) {
            log::warning(kLog, "[{}] no audio: {}", m_id, opened.error().detail);
            m_listener.onAudioUnavailable(opened.error().detail);
            return nullptr;
        }
        return std::move(*opened);
    }

    std::unique_ptr<FrameChannel> openBulk(Link& link, const std::stop_token& stop)
    {
        auto opened = link.openBulk(stop);
        if (!opened) {
            log::warning(kLog, "[{}] no bulk channel: {}", m_id, opened.error().detail);
            m_listener.onBulkUnavailable(opened.error().detail);
            return nullptr;
        }
        return std::move(*opened);
    }

    void closeChannels(bool keepInput)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        {
            const std::lock_guard lock(m_sendMutex);
            m_sendable = false;
            m_keeping = keepInput;
            if (keepInput) {
                keepUnsentLocked();
            } else {
                dropKeptLocked();
            }
            m_outgoing.clear();
            m_outgoingBytes = 0;
            m_backlogBytes.store(0, std::memory_order_relaxed);
            m_moveQueuedUs = 0;
            m_phoneDown.clear();
            m_phoneTouches.clear();
        }
        if (m_link) {
            m_link->control().interrupt();
        }
        if (m_video) {
            m_video->interrupt();
        }
        if (m_audio) {
            m_audio->interrupt();
        }
        if (m_bulk) {
            m_bulk->interrupt();
        }
        m_controlWriter = {};
        m_controlReader = {};
        m_videoReader = {};
        m_audioReader = {};
        m_bulkReader = {};
        m_video.reset();
        m_audio.reset();
        m_bulk.reset();
        m_link.reset();
        {
            const std::lock_guard lock(m_eventMutex);
            m_lost.reset();
        }
    }

    void flush(SteadyClock::time_point deadline)
    {
        std::unique_lock lock(m_sendMutex);
        m_sendDrained.wait_until(lock, deadline,
                                 [this] { return !m_writerRunning || (m_outgoing.empty() && !m_writing); });
    }

    void finishControl(SteadyClock::time_point deadline)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        if (!m_link) {
            return;
        }
        {
            const std::lock_guard lock(m_sendMutex);
            m_sendable = false;
        }
        std::unique_lock lock(m_eventMutex);
        if (!m_controlReaderDone) {
            m_wake.wait_until(lock, deadline, [this] { return m_controlReaderDone; });
            return;
        }
        lock.unlock();
        m_link->control().drain(deadline);
    }

    template <typename M>
    bool send(const M& message)
    {
        std::array<std::uint8_t, 64> buffer;
        if (const auto written = protocol::encodeFrameInto(message, buffer)) {
            return enqueue(std::span<const std::uint8_t>(buffer).first(*written), kIsInput<M>, false, {});
        }
        const auto frame = protocol::encodeFrame(message);
        return frame && enqueue(*frame, kIsInput<M>, false, {});
    }

    void setPhase(SessionPhase phase, std::optional<SessionFailure> reason = std::nullopt)
    {
        GS_ASSERT_ON_THREAD(m_onSessionThread);
        const SessionPhase previous = m_phase.exchange(phase, std::memory_order_acq_rel);
        if (reason) {
            if (reason->phase == SessionPhase::Idle) {
                reason->phase = previous;
            }
            log::warning(kLog, "[{}] {}: {} while {} ({})", m_id, phaseName(phase), failureName(reason->kind),
                         phaseName(reason->phase), reason->detail);
        } else {
            log::info(kLog, "[{}] {}", m_id, phaseName(phase));
        }
        SessionState state;
        state.phase = phase;
        state.failure = std::move(reason);
        state.mergedInputs = m_mergedNotified.load(std::memory_order_relaxed);
        m_listener.onStateChanged(state);
    }

    std::optional<SessionFailure> takeFatal()
    {
        const std::lock_guard lock(m_eventMutex);
        if (m_fatal) {
            return take(m_fatal);
        }
        return std::nullopt;
    }

    void readControl(FrameChannel& channel)
    {
        platform::setCurrentThreadName("gs-control-in");
        readControlMessages(channel);
        {
            const std::lock_guard lock(m_eventMutex);
            m_controlReaderDone = true;
        }
        m_wake.notify_all();
    }

    void readControlMessages(FrameChannel& channel)
    {
        while (true) {
            const auto frame = channel.receive();
            if (!frame) {
                readerFailed(frame.error(), "control");
                return;
            }
            auto message = protocol::decodeToClientFrame(protocol::FrameContext::Control, *frame);
            if (!message) {
                readerFailed({ChannelError::Malformed, message.error()}, "control");
                return;
            }
            if (const auto* pong = std::get_if<protocol::Pong>(&*message)) {
                onPong(*pong);
            } else if (const auto* goodbye = std::get_if<protocol::ServerGoodbye>(&*message)) {
                SessionFailure ended = failure(FailureKind::ServerEnded,
                                               std::format("the server said goodbye ({}): {}",
                                                           protocol::enumName(goodbye->reason), goodbye->message));
                ended.code = goodbye->reason;
                reportFatal(std::move(ended));
                return;
            } else {
                m_listener.onMessage(*message);
            }
        }
    }

    void readMedia(MediaChannel& source, protocol::MediaChannel channel)
    {
        const bool video = channel == protocol::MediaChannel::Video;
        const char* const name = video ? "video" : "audio";
        platform::setCurrentThreadName(video ? "gs-video-in" : "gs-audio-in");
        platform::setCurrentThreadRole(platform::ThreadRole::Media);
        video ? m_listener.onVideoOpened() : m_listener.onAudioOpened();
        struct Closed {
            Impl& impl;
            SessionListener& listener;
            bool video;
            ~Closed()
            {
                if (!video) {
                    listener.onAudioClosed();
                    return;
                }
                {
                    const std::lock_guard lock(impl.m_keyFrameMutex);
                    impl.m_keyFrameGate.reset();
                }
                listener.onVideoClosed();
            }
        } closed{*this, m_listener, video};
        if (video) {
            const std::lock_guard lock(m_keyFrameMutex);
            m_keyFrameGate.emplace();
        }
        while (true) {
            const auto received = source.receive();
            if (!received) {
                readerFailed(received.error(), name);
                return;
            }
            const std::int64_t arrivalUs = nowMicros();
            const auto packet = protocol::decodeMediaPacket(channel, received->bytes);
            if (!packet) {
                readerFailed({ChannelError::Malformed, packet.error()}, name);
                return;
            }
            if (!video) {
                if (received->lostBefore != 0) {
                    m_listener.onAudioLost(received->lostBefore);
                }
                m_listener.onAudioPacket(*packet);
                continue;
            }
            if (const auto loss = source.takeLossCounts(); loss.lost != 0 || loss.rebuilt != 0) {
                m_receiverStats.addLoss(loss.lost, loss.rebuilt);
            }
            if (const auto report = m_receiverStats.add(packet->header, received->bytes.size(), arrivalUs)) {
                send(*report);
            }
            detail::KeyFrameGate::Decision decision;
            {
                const std::lock_guard lock(m_keyFrameMutex);
                decision = m_keyFrameGate->admit(packet->header, received->lostBefore, arrivalUs);
            }
            if (decision.keyFrameWait) {
                m_listener.onKeyFrameWait(*decision.keyFrameWait);
                if (*decision.keyFrameWait) {
                    m_wake.notify_all();
                }
            }
            if (decision.askKeyFrame) {
                if (received->lostBefore != 0) {
                    log::debug(kLog, "[{}] {} video packets lost; asking for a key frame", m_id, received->lostBefore);
                } else {
                    log::debug(kLog, "[{}] no key frame yet; asking for one again", m_id);
                }
                send(protocol::RequestKeyFrame{});
            }
            if (decision.deliver) {
                m_listener.onVideoPacket(*packet);
            }
            if (decision.stall) {
                m_listener.onVideoStall(*decision.stall);
            }
        }
    }

    void readBulk(FrameChannel& channel)
    {
        platform::setCurrentThreadName("gs-bulk-in");
        m_listener.onBulkOpened();
        struct Closed {
            SessionListener& listener;
            ~Closed() { listener.onBulkClosed(); }
        } closed{m_listener};
        while (true) {
            const auto frame = channel.receive();
            if (!frame) {
                readerFailed(frame.error(), "bulk");
                return;
            }
            const auto message = protocol::decodeToClientFrame(protocol::FrameContext::Bulk, *frame);
            if (!message) {
                readerFailed({ChannelError::Malformed, message.error()}, "bulk");
                return;
            }
            m_listener.onMessage(*message);
        }
    }

    void writeControl(const std::stop_token& stop, FrameChannel& channel)
    {
        platform::setCurrentThreadName("gs-control-out");
        platform::setCurrentThreadRole(platform::ThreadRole::Input);
        std::vector<std::uint8_t> batch;
        while (true) {
            std::int64_t sinceUs = 0;
            {
                std::unique_lock lock(m_sendMutex);
                m_writing = false;
                m_sendDrained.notify_all();
                if (!m_sendReady.wait(lock, stop, [this] { return !m_outgoing.empty(); })) {
                    break;
                }
                batch.clear();
                batch.reserve(m_outgoingBytes);
                for (const Queued& queued : m_outgoing) {
                    batch.insert(batch.end(), queued.frame.begin(), queued.frame.end());
                    noteSentLocked(queued);
                }
                m_outgoing.clear();
                m_outgoingBytes = 0;
                sinceUs = m_outgoingSinceUs;
                m_moveQueuedUs = 0;
                m_backlogBytes.store(0, std::memory_order_relaxed);
                m_writing = true;
            }
            const bool written = channel.send(batch);
            batch.clear();
            if (!written) {
                if (!channel.interrupted()) {
                    std::string text = channel.writeTimedOut() ? "the phone did not take the control frames in time"
                                                               : "the control connection broke while sending";
                    if (const std::string why = channel.closedReason(); !why.empty()) {
                        text += ": " + why;
                    }
                    reportLost(failure(FailureKind::ConnectionLost, std::move(text)));
                }
                break;
            }
            recordSendDelay(nowMicros() - sinceUs);
        }
        const std::lock_guard lock(m_sendMutex);
        m_writing = false;
        m_writerRunning = false;
        m_sendable = false;
        m_sendDrained.notify_all();
    }

    void onPong(const protocol::Pong& pong)
    {
        const std::int64_t now = nowMicros();
        m_lastPongUs.store(now, std::memory_order_release);
        const auto sent = static_cast<std::int64_t>(pong.clientTimeUs);
        if (sent <= 0 || sent > now) {
            return;
        }
        const std::int64_t roundTrip = now - sent;
        m_receiverStats.setRoundTrip(roundTrip);
        const std::int64_t offset = static_cast<std::int64_t>(pong.serverTimeUs) - (sent + roundTrip / 2);
        Heartbeat heartbeat = m_clock.add(roundTrip, offset, now);
        const detail::SendDelay sendDelay = m_sendDelay.take();
        heartbeat.sendDelay = std::chrono::microseconds(sendDelay.maxUs);
        heartbeat.sendDelayMean = std::chrono::microseconds(sendDelay.meanUs);
        heartbeat.sentUs = sent;
        heartbeat.serverTimeUs = static_cast<std::int64_t>(pong.serverTimeUs);
        m_listener.onHeartbeat(heartbeat);
    }

    void recordSendDelay(std::int64_t delayUs) { m_sendDelay.add(delayUs); }

    void readerFailed(const ChannelFailure& failed, std::string_view channel)
    {
        if (failed.error == ChannelError::Interrupted) {
            return;
        }
        if (failed.error == ChannelError::Malformed) {
            reportFatal(failure(FailureKind::ProtocolError, std::format("malformed data on the {} channel: {}", channel,
                                                                        protocol::errorName(failed.decode))));
        } else {
            std::string text = std::format("the {} connection closed", channel);
            if (!failed.detail.empty()) {
                text += ": " + failed.detail;
            }
            reportLost(failure(FailureKind::ConnectionLost, std::move(text)));
        }
    }

    void reportLost(SessionFailure lost)
    {
        {
            const std::lock_guard lock(m_eventMutex);
            if (!m_lost) {
                m_lost = std::move(lost);
            }
        }
        m_wake.notify_all();
    }

    void reportFatal(SessionFailure fatal)
    {
        {
            const std::lock_guard lock(m_eventMutex);
            if (!m_fatal) {
                m_fatal = std::move(fatal);
            }
        }
        m_wake.notify_all();
    }

    std::unique_ptr<ServerHost> m_host;
    const SessionOptions m_options;
    SessionListener& m_listener;
    LaunchParams m_params;
    std::string m_id;
    std::atomic<SessionPhase> m_phase{SessionPhase::Idle};
    std::stop_source m_stop;
    ThreadChecker m_onSessionThread;

    std::unique_ptr<Transport> m_transport;
    std::unique_ptr<Link> m_link;
    std::unique_ptr<MediaChannel> m_video;
    std::unique_ptr<MediaChannel> m_audio;
    std::unique_ptr<FrameChannel> m_bulk;
    std::jthread m_controlReader;
    std::jthread m_controlWriter;
    std::jthread m_videoReader;
    std::jthread m_audioReader;
    std::jthread m_bulkReader;
    std::atomic<std::uint32_t> m_pingNonce{0};

    struct Queued {
        std::vector<std::uint8_t> frame;
        SendKeep keep;
        protocol::TouchFrame touch;
        bool hasTouch = false;
    };

    std::mutex m_sendMutex;
    std::condition_variable_any m_sendReady;
    std::condition_variable_any m_sendDrained;
    std::deque<Queued> m_outgoing;
    std::size_t m_outgoingBytes = 0;
    std::int64_t m_outgoingSinceUs = 0;
    std::int64_t m_moveQueuedUs = 0;
    std::atomic<std::int64_t> m_touchWaitLimitUs{kTouchWaitLimitUs};
    std::int64_t m_lastProbeUs = 0;
    std::atomic<std::size_t> m_backlogBytes{0};
    std::size_t m_mergedInputs = 0;
    std::atomic<std::size_t> m_mergedNotified{0};
    struct Held {
        std::uint32_t keycode = 0;
        std::uint32_t metaState = 0;
        std::vector<std::uint8_t> frame;
    };
    struct PhoneKey {
        std::uint32_t keycode = 0;
        std::uint32_t metaState = 0;
    };
    struct PhoneTouch {
        std::uint8_t pointer = 0;
        std::uint16_t x = 0;
        std::uint16_t y = 0;
        std::uint16_t pressure = 0;
    };
    std::vector<PhoneKey> m_phoneDown;
    std::vector<PhoneTouch> m_phoneTouches;
    std::vector<Held> m_heldKeys;
    std::vector<std::uint8_t> m_keptText;
    bool m_sendable = false;
    bool m_keeping = false;
    bool m_writing = false;
    bool m_writerRunning = false;
    detail::SendDelayStats m_sendDelay;

    ClockFilter m_clock;
    std::atomic<std::int64_t> m_lastPongUs{0};

    detail::ReceiverStats m_receiverStats;

    mutable std::mutex m_keyFrameMutex;
    std::optional<detail::KeyFrameGate> m_keyFrameGate;

    std::mutex m_videoMutex;
    std::optional<protocol::ConfigureVideo> m_videoConfig;
    std::optional<bool> m_videoPaused;
    std::optional<protocol::VideoPriority> m_videoPriority;

    std::mutex m_eventMutex;
    std::condition_variable_any m_wake;
    std::mutex m_finishMutex;
    std::condition_variable m_finish;
    bool m_finished = false;
    std::optional<SessionFailure> m_lost;
    std::optional<SessionFailure> m_fatal;
    bool m_controlReaderDone = true;

    std::jthread m_sessionThread;
};

Session::Session(std::unique_ptr<ServerHost> host, SessionOptions options, SessionListener& listener)
    : m_impl(std::make_unique<Impl>(std::move(host), std::move(options), listener))
{
}

Session::~Session() = default;

void Session::start()
{
    m_impl->start();
}

void Session::stop() noexcept
{
    m_impl->stop();
}

bool Session::waitStopped(std::chrono::milliseconds limit)
{
    return m_impl->waitStopped(limit);
}

SessionPhase Session::phase() const noexcept
{
    return m_impl->phase();
}

void Session::setTouchWaitLimit(std::chrono::microseconds limit) noexcept
{
    m_impl->setTouchWaitLimit(limit);
}

bool Session::needKeyFrame()
{
    return m_impl->needKeyFrame();
}

std::optional<VideoStall> Session::keyFrameWait() const
{
    return m_impl->keyFrameWait();
}

std::size_t Session::controlBacklog() const noexcept
{
    return m_impl->controlBacklog();
}

std::size_t Session::mergedInputs() const noexcept
{
    return m_impl->mergedInputs();
}

bool Session::sendFrame(std::span<const std::uint8_t> frame, bool input, bool moveOnly, const SendKeep& keep)
{
    return m_impl->enqueue(frame, input, moveOnly, keep);
}

void Session::rememberVideo(const protocol::ConfigureVideo& message)
{
    m_impl->rememberVideo(message);
}

void Session::rememberVideo(const protocol::SetVideoBitrate& message)
{
    m_impl->rememberVideo(message);
}

void Session::rememberVideo(const protocol::SetMaxFps& message)
{
    m_impl->rememberVideo(message);
}

void Session::rememberVideo(const protocol::SetVideoPaused& message)
{
    m_impl->rememberVideo(message);
}

void Session::rememberVideo(const protocol::SetVideoPriority& message)
{
    m_impl->rememberVideo(message);
}

}
