#pragma once

#include "gs/protocol/Codec.h"
#include "gs/session/ServerHost.h"
#include "gs/session/SessionState.h"

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace gs::session {

struct SessionOptions {
    std::string clientVersion;
    std::chrono::milliseconds linger{15000};
    std::string serverLogLevel = "info";
    std::optional<protocol::ConfigureVideo> video;
    std::optional<protocol::ConfigureAudio> audio;
    bool bulk = false;
    bool stayAwake = false;

    std::chrono::milliseconds handshakeTimeout{5000};
    std::chrono::milliseconds pingInterval{1000};
    std::chrono::milliseconds reportInterval{200};
    std::chrono::milliseconds pongTimeout{6000};
    std::chrono::milliseconds stopGrace{2000};
    std::chrono::milliseconds stallDeadline{2000};

    std::size_t controlQueueLimit = 8 * 1024;
};

struct Heartbeat {
    std::chrono::microseconds roundTrip{};
    std::chrono::microseconds clockOffset{};
    std::chrono::microseconds sendDelay{};
    std::chrono::microseconds sendDelayMean{};
    std::int64_t sentUs = 0;
    std::int64_t serverTimeUs = 0;
};

struct VideoStall {
    std::chrono::microseconds waited{};
    std::uint32_t lostPackets = 0;
    std::uint32_t keyFrameRequests = 0;
};

enum class VideoDownsizeCause : std::uint8_t { EncoderFailure, Stuck };

struct VideoDownsize {
    VideoDownsizeCause cause = VideoDownsizeCause::Stuck;
    std::uint16_t fromLongSide = 0;
    std::uint16_t toLongSide = 0;
};

template <typename M>
inline constexpr bool kIsInput = std::is_same_v<M, protocol::TouchFrame> || std::is_same_v<M, protocol::Key> ||
                                 std::is_same_v<M, protocol::Text> || std::is_same_v<M, protocol::Scroll> ||
                                 std::is_same_v<M, protocol::BackOrScreenOn> ||
                                 std::is_same_v<M, protocol::UhidInput>;

struct SendKeep {
    enum class Kind : std::uint8_t { None, Key, Text, Touch, Uhid };

    Kind kind = Kind::None;
    std::uint32_t keycode = 0;
    std::uint32_t metaState = 0;
    bool keyDown = true;
    std::uint16_t uhidId = 0;
};

class SessionListener
{
public:
    virtual ~SessionListener() = default;

    virtual void onStateChanged(const SessionState&) {}
    virtual void onTransport(TransportKind) {}
    virtual void onWelcome(const protocol::Welcome&) {}
    virtual void onMessage(const protocol::ToClientMessage&) {}
    virtual void onHeartbeat(const Heartbeat&) {}
    virtual void onVideoOpened() {}
    virtual void onVideoClosed() {}
    virtual void onVideoPacket(const protocol::MediaPacket&) {}
    virtual void onVideoStall(const VideoStall&) {}
    virtual void onVideoRestarting() {}
    virtual void onVideoDownsized(const VideoDownsize&) {}
    virtual void onKeyFrameWait(bool) {}
    virtual void onAudioOpened() {}
    virtual void onAudioClosed() {}
    virtual void onAudioPacket(const protocol::MediaPacket&) {}
    virtual void onAudioLost(std::uint32_t) {}
    virtual void onAudioUnavailable(std::string_view) {}
    virtual void onBulkUnavailable(std::string_view) {}
    virtual void onBulkOpened() {}
    virtual void onBulkClosed() {}
    virtual void onRestarted() {}
};

class Session
{
public:
    Session(std::unique_ptr<ServerHost> host, SessionOptions options, SessionListener& listener);
    ~Session();

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void start();
    void stop() noexcept;

    [[nodiscard]] bool waitStopped(std::chrono::milliseconds limit);

    [[nodiscard]] SessionPhase phase() const noexcept;

    void setTouchWaitLimit(std::chrono::microseconds limit) noexcept;

    bool needKeyFrame();

    [[nodiscard]] std::optional<VideoStall> keyFrameWait() const;

    bool downsizeVideo(VideoDownsizeCause cause);

    [[nodiscard]] std::size_t controlBacklog() const noexcept;

    [[nodiscard]] std::size_t mergedInputs() const noexcept;

    template <typename M>
    bool send(const M& message)
    {
        constexpr auto type = static_cast<std::uint16_t>(M::kType);
        static_assert(protocol::directionOf(type) == protocol::Direction::ToServer &&
                          protocol::contextOf(type) == protocol::FrameContext::Control,
                      "only control messages travel to the server");
        if constexpr (std::is_same_v<M, protocol::ConfigureVideo> || std::is_same_v<M, protocol::SetVideoBitrate> ||
                      std::is_same_v<M, protocol::SetMaxFps> || std::is_same_v<M, protocol::SetVideoPaused> ||
                      std::is_same_v<M, protocol::SetVideoPriority>) {
            rememberVideo(message);
        }
        bool moveOnly = false;
        if constexpr (std::is_same_v<M, protocol::TouchFrame>) {
            moveOnly = true;
            for (const protocol::TouchPoint& point : message.points) {
                if (point.action != protocol::TouchAction::Move) {
                    moveOnly = false;
                    break;
                }
            }
        }
        std::array<std::uint8_t, 512> buffer;
        if (const auto written = protocol::encodeFrameInto(message, buffer)) {
            return sendFrame(std::span<const std::uint8_t>(buffer).first(*written), kIsInput<M>, moveOnly,
                             keepOf(message));
        }
        const auto frame = protocol::encodeFrame(message);
        return frame && sendFrame(*frame, kIsInput<M>, moveOnly, keepOf(message));
    }

private:
    class Impl;

    template <typename M>
    [[nodiscard]] static SendKeep keepOf(const M& message) noexcept
    {
        if constexpr (std::is_same_v<M, protocol::Key>) {
            return {.kind = SendKeep::Kind::Key,
                    .keycode = message.keycode,
                    .metaState = message.metaState,
                    .keyDown = message.action == protocol::KeyAction::Down};
        } else if constexpr (std::is_same_v<M, protocol::Text>) {
            return {.kind = SendKeep::Kind::Text};
        } else if constexpr (std::is_same_v<M, protocol::TouchFrame>) {
            return {.kind = SendKeep::Kind::Touch};
        } else if constexpr (std::is_same_v<M, protocol::UhidInput>) {
            return {.kind = SendKeep::Kind::Uhid, .uhidId = message.id};
        } else {
            static_cast<void>(message);
            return {};
        }
    }

    bool sendFrame(std::span<const std::uint8_t> frame, bool input, bool moveOnly, const SendKeep& keep);
    void rememberVideo(const protocol::ConfigureVideo& message);
    void rememberVideo(const protocol::SetVideoBitrate& message);
    void rememberVideo(const protocol::SetMaxFps& message);
    void rememberVideo(const protocol::SetVideoPaused& message);
    void rememberVideo(const protocol::SetVideoPriority& message);

    std::unique_ptr<Impl> m_impl;
};

}
