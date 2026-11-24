#pragma once

#include <chrono>
#include <utility>

namespace gs::app {

class NoticeGate
{
public:
    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::seconds kWindow{60};

    [[nodiscard]] bool due(Clock::time_point now, int& held)
    {
        if (!m_shown || now - m_shownAt >= kWindow) {
            held = std::exchange(m_held, 0);
            m_shown = true;
            m_shownAt = now;
            return true;
        }
        ++m_held;
        return false;
    }

    void reset()
    {
        m_shown = false;
        m_held = 0;
    }

private:
    Clock::time_point m_shownAt{};
    int m_held = 0;
    bool m_shown = false;
};

}
