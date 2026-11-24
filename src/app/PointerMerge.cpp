#include "PointerMerge.h"

#include <algorithm>
#include <utility>

namespace gs::app {

PointerMerge::PointerMerge(Microseconds tick)
    : m_tick(tick)
{
}

PointerMerge::PointerMerge(Microseconds tick, const Clock& clock)
    : m_clock(&clock)
    , m_tick(tick)
{
}

bool PointerMerge::holding() const noexcept
{
    return m_state.phase != Phase::Idle;
}

int PointerMerge::delta(int value) noexcept
{
    return std::clamp(value, -kMostMouseDelta, kMostMouseDelta);
}

bool PointerMerge::busy() const noexcept
{
    switch (m_state.phase) {
    case Phase::Hold:
        return true;
    case Phase::Parked:
        return m_state.corner;
    case Phase::Idle:
        break;
    }
    return m_state.dx != 0 || m_state.dy != 0 || m_state.wheel != 0 || m_state.heldCount > 0;
}

bool PointerMerge::due(Microseconds now) const noexcept
{
    if (m_state.heldCount > 0) {
        return true;
    }
    if (m_tick <= Microseconds{0}) {
        return true;
    }
    return !m_state.last.has_value() || now - *m_state.last >= m_tick;
}

void PointerMerge::addMotion(int dx, int dy, int wheel)
{
    if (dx == 0 && dy == 0 && wheel == 0) {
        return;
    }
    m_state.dx += dx;
    m_state.dy += dy;
    m_state.wheel += wheel;
}

void PointerMerge::setButtons(std::uint32_t buttons)
{
    if (buttons == wanted()) {
        return;
    }
    if (m_state.heldCount < m_state.held.size()) {
        m_state.held[m_state.heldCount] = buttons;
        ++m_state.heldCount;
        return;
    }
    m_state.held.back() = buttons;
}

std::uint32_t PointerMerge::wanted() const noexcept
{
    return m_state.heldCount > 0 ? m_state.held[m_state.heldCount - 1] : m_state.buttons;
}

void PointerMerge::recenter(int x, int y)
{
    if (m_state.phase != Phase::Parked) {
        m_state.corner = true;
    }
    m_state.phase = Phase::Hold;
    m_state.targetX = x;
    m_state.targetY = y;
    m_state.dx = 0;
    m_state.dy = 0;
}

void PointerMerge::park()
{
    const std::uint32_t last = wanted();
    m_state.heldCount = 0;
    m_state.replay = 0;
    if (last != m_state.buttons) {
        m_state.held[0] = last;
        m_state.heldCount = 1;
    }
    m_state.phase = Phase::Parked;
    m_state.corner = true;
    m_state.dx = 0;
    m_state.dy = 0;
    m_state.wheel = 0;
    m_state.targetX = 0;
    m_state.targetY = 0;
}

void PointerMerge::reset()
{
    m_state = State{};
    m_before.reset();
}

std::optional<MouseStep> PointerMerge::take()
{
    m_before = m_state;
    std::optional<MouseStep> step = next(m_clock != nullptr ? m_clock->now() : m_wall.now());
    if (!step.has_value()) {
        m_before.reset();
    }
    return step;
}

void PointerMerge::restore()
{
    if (!m_before.has_value()) {
        return;
    }
    const std::optional<Microseconds> tried = m_state.last;
    m_state = *std::exchange(m_before, std::nullopt);
    m_state.last = tried;
}

std::optional<MouseStep> PointerMerge::next(Microseconds now)
{
    if (m_state.corner) {
        m_state.corner = false;
        m_state.cornerAt = now;
        m_state.last = now;
        return MouseStep{.dx = -kMostMouseDelta, .dy = -kMostMouseDelta, .wheel = 0, .buttons = m_state.buttons};
    }
    if (m_state.phase == Phase::Parked) {
        return std::nullopt;
    }
    if (m_state.phase == Phase::Hold) {
        if (now < m_state.cornerAt + kRecenterPause) {
            return std::nullopt;
        }
        m_state.phase = Phase::Idle;
        m_state.replay = m_state.heldCount;
        if (std::optional<MouseStep> step = back(now)) {
            return step;
        }
    }
    while (m_state.replay > 0) {
        --m_state.replay;
        if (std::optional<MouseStep> held = popHeld(now)) {
            return held;
        }
    }
    if (!due(now)) {
        return std::nullopt;
    }
    if (m_state.dx != 0 || m_state.dy != 0 || m_state.wheel != 0) {
        const MouseStep step{.dx = delta(m_state.dx),
                             .dy = delta(m_state.dy),
                             .wheel = std::clamp(m_state.wheel, -kMostMouseWheel, kMostMouseWheel),
                             .buttons = m_state.buttons};
        m_state.dx -= step.dx;
        m_state.dy -= step.dy;
        m_state.wheel -= step.wheel;
        m_state.last = now;
        return step;
    }
    while (m_state.heldCount > 0) {
        if (std::optional<MouseStep> held = popHeld(now)) {
            return held;
        }
    }
    return std::nullopt;
}

std::optional<MouseStep> PointerMerge::back(Microseconds now)
{
    const int targetX = std::exchange(m_state.targetX, 0) + std::exchange(m_state.dx, 0);
    const int targetY = std::exchange(m_state.targetY, 0) + std::exchange(m_state.dy, 0);
    if (targetX == 0 && targetY == 0) {
        return std::nullopt;
    }
    const MouseStep step{.dx = delta(targetX), .dy = delta(targetY), .wheel = 0, .buttons = m_state.buttons};
    m_state.dx = targetX - step.dx;
    m_state.dy = targetY - step.dy;
    m_state.last = now;
    return step;
}

std::optional<MouseStep> PointerMerge::popHeld(Microseconds now)
{
    if (m_state.heldCount == 0) {
        return std::nullopt;
    }
    const std::uint32_t first = m_state.held[0];
    for (std::size_t i = 1; i < m_state.heldCount; ++i) {
        m_state.held[i - 1] = m_state.held[i];
    }
    --m_state.heldCount;
    if (first == m_state.buttons) {
        return std::nullopt;
    }
    m_state.buttons = first;
    m_state.last = now;
    return MouseStep{.dx = 0, .dy = 0, .wheel = 0, .buttons = first};
}

}
