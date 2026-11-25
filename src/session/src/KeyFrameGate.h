#pragma once

#include "gs/protocol/Codec.h"
#include "gs/session/Session.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>

namespace gs::session::detail {

class KeyFrameGate
{
public:
    struct Decision {
        bool deliver = true;
        bool askKeyFrame = false;
        std::optional<bool> keyFrameWait;
        std::optional<VideoStall> stall;
    };

    static constexpr std::int64_t kRequestSpacingUs = 500'000;
    static constexpr std::int64_t kStallDeadlineUs = 2'000'000;

    [[nodiscard]] Decision admit(const protocol::MediaHeader& header, std::uint32_t lostBefore,
                                 std::int64_t nowUs) noexcept
    {
        const bool frame = header.kind == protocol::MediaKind::Frame;
        const bool keyFrame = frame && header.keyFrame;
        Decision decision;
        if (!m_waiting) {
            if (lostBefore == 0 || keyFrame) {
                return decision;
            }
            need(nowUs);
            decision.keyFrameWait = true;
            decision.askKeyFrame = true;
        } else if (!keyFrame && requestDue(nowUs)) {
            ask(decision, nowUs);
        }
        m_lost = static_cast<std::uint32_t>(
            std::min<std::uint64_t>(std::uint64_t{m_lost} + lostBefore, std::numeric_limits<std::uint32_t>::max()));
        if (keyFrame) {
            m_waiting = false;
            decision.keyFrameWait = false;
            decision.stall = VideoStall{.waited = std::chrono::microseconds(nowUs - m_sinceUs),
                                        .lostPackets = m_lost,
                                        .keyFrameRequests = m_requests};
            return decision;
        }
        decision.deliver = !frame;
        return decision;
    }

    [[nodiscard]] bool requestDue(std::int64_t nowUs) const noexcept
    {
        return m_waiting && nowUs - m_askedUs >= kRequestSpacingUs;
    }

    [[nodiscard]] std::optional<std::int64_t> nextRequestUs() const noexcept
    {
        if (!m_waiting) {
            return std::nullopt;
        }
        return m_askedUs + kRequestSpacingUs;
    }

    bool need(std::int64_t nowUs) noexcept
    {
        if (m_waiting) {
            return false;
        }
        m_waiting = true;
        m_sinceUs = nowUs;
        m_lost = 0;
        m_requests = 0;
        noteRequest(nowUs);
        return true;
    }

    void noteRequest(std::int64_t nowUs) noexcept
    {
        m_askedUs = nowUs;
        ++m_requests;
    }

    [[nodiscard]] bool waiting() const noexcept { return m_waiting; }

    [[nodiscard]] std::optional<std::int64_t> stallAtUs(std::int64_t deadlineUs) const noexcept
    {
        if (!m_waiting) {
            return std::nullopt;
        }
        return m_sinceUs + deadlineUs;
    }

    [[nodiscard]] bool stalled(std::int64_t nowUs, std::int64_t deadlineUs) const noexcept
    {
        return m_waiting && nowUs - m_sinceUs >= deadlineUs;
    }

    void restartWait(std::int64_t nowUs) noexcept
    {
        if (!m_waiting) {
            return;
        }
        m_sinceUs = nowUs;
        m_lost = 0;
        m_requests = 0;
        noteRequest(nowUs);
    }

    [[nodiscard]] std::optional<VideoStall> waitingFor(std::int64_t nowUs) const noexcept
    {
        if (!m_waiting) {
            return std::nullopt;
        }
        return VideoStall{.waited = std::chrono::microseconds(nowUs - m_sinceUs),
                          .lostPackets = m_lost,
                          .keyFrameRequests = m_requests};
    }

private:
    void ask(Decision& decision, std::int64_t nowUs) noexcept
    {
        decision.askKeyFrame = true;
        noteRequest(nowUs);
    }

    bool m_waiting = false;
    std::int64_t m_sinceUs = 0;
    std::int64_t m_askedUs = 0;
    std::uint32_t m_lost = 0;
    std::uint32_t m_requests = 0;
};

}
