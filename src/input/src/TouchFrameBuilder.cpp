#include "gs/input/TouchFrameBuilder.h"

#include <algorithm>
#include <cmath>

namespace gs::input {

namespace {

using protocol::TouchAction;
using protocol::TouchPoint;

constexpr std::uint16_t kFullPressure = 0xFFFF;

TouchPoint* findPoint(protocol::TouchFrame& frame, std::uint8_t pointerId) noexcept
{
    for (TouchPoint& point : frame.points) {
        if (point.pointerId == pointerId) {
            return &point;
        }
    }
    return nullptr;
}

bool merge(TouchPoint& existing, const TouchPoint& next) noexcept
{
    if (existing.action != TouchAction::Move || next.action != TouchAction::Move) {
        return false;
    }
    existing.x = next.x;
    existing.y = next.y;
    return true;
}

}

Microseconds pacingTickFor(double refreshHz, int touchRateHz) noexcept
{
    const double hz = touchRateHz > 0 ? std::clamp(static_cast<double>(touchRateHz), static_cast<double>(kMinTouchRateHz),
                                                   static_cast<double>(kMaxTouchRateHz))
                                      : std::clamp(2.0 * refreshHz, 120.0, 480.0);
    return Microseconds{static_cast<long long>(1'000'000.0 / hz)};
}

TouchFrameBuilder::TouchFrameBuilder(Microseconds tick) noexcept
    : m_tick(tick)
{
}

TouchFrameBuilder::TouchFrameBuilder(Microseconds tick, const Clock& clock) noexcept
    : m_clock(&clock)
    , m_tick(tick)
{
}

Microseconds TouchFrameBuilder::stamp() const noexcept
{
    return m_clock != nullptr ? m_clock->now() : m_wall.now();
}

void TouchFrameBuilder::down(std::uint8_t pointerId, Vec2 position)
{
    add(TouchAction::Down, pointerId, position);
}

void TouchFrameBuilder::move(std::uint8_t pointerId, Vec2 position)
{
    add(TouchAction::Move, pointerId, position);
}

void TouchFrameBuilder::up(std::uint8_t pointerId, Vec2 position)
{
    add(TouchAction::Up, pointerId, position);
}

void TouchFrameBuilder::cancel(std::uint8_t pointerId, Vec2 position)
{
    add(TouchAction::Cancel, pointerId, position);
}

void TouchFrameBuilder::add(TouchAction action, std::uint8_t pointerId, Vec2 position)
{
    const bool lifting = action == TouchAction::Up || action == TouchAction::Cancel;
    const TouchPoint next{.action = action,
                          .pointerId = pointerId,
                          .x = fixedCoordinate(position.x),
                          .y = fixedCoordinate(position.y),
                          .pressure = lifting ? std::uint16_t{0} : kFullPressure};
    if (TouchPoint* existing = findPoint(m_open, pointerId)) {
        if (merge(*existing, next)) {
            return;
        }
        closeOpenFrame();
    }
    if (m_open.points.empty()) {
        m_openSince = stamp();
    }
    m_open.points.push_back(next);
}

void TouchFrameBuilder::closeOpenFrame()
{
    if (m_open.points.empty()) {
        return;
    }
    m_open.videoSession = m_videoSession;
    m_ready.push_back({.frame = m_open, .since = m_openSince});
    m_open.points.clear();
}

bool TouchFrameBuilder::openFrameHasOnlyMoves() const noexcept
{
    return onlyMoves(m_open);
}

bool TouchFrameBuilder::onlyMoves(const protocol::TouchFrame& frame) noexcept
{
    return std::all_of(frame.points.begin(), frame.points.end(),
                       [](const TouchPoint& point) { return point.action == TouchAction::Move; });
}

bool TouchFrameBuilder::moveDue(Microseconds now) const noexcept
{
    return m_tick.count() == 0 || !m_lastMove || now - *m_lastMove >= m_tick;
}

void TouchFrameBuilder::keepNewest(const protocol::TouchFrame& frame, Microseconds since)
{
    if (m_open.points.empty()) {
        m_openSince = since;
    }
    for (const TouchPoint& point : frame.points) {
        if (liftingAhead(point.pointerId)) {
            continue;
        }
        if (findPoint(m_open, point.pointerId) == nullptr) {
            m_open.points.push_back(point);
        }
    }
}

bool TouchFrameBuilder::liftingAhead(std::uint8_t pointerId) const noexcept
{
    const auto lifts = [pointerId](const protocol::TouchFrame& frame) {
        return std::any_of(frame.points.begin(), frame.points.end(), [pointerId](const TouchPoint& point) {
            return point.pointerId == pointerId &&
                   (point.action == TouchAction::Up || point.action == TouchAction::Cancel);
        });
    };
    if (lifts(m_open)) {
        return true;
    }
    return std::any_of(m_ready.begin(), m_ready.end(),
                       [&lifts](const Queued& queued) { return lifts(queued.frame); });
}

void TouchFrameBuilder::sent(const protocol::TouchFrame& frame, Microseconds now) noexcept
{
    if (onlyMoves(frame)) {
        m_lastMove = now;
        return;
    }
    m_lastMove.reset();
}

void TouchFrameBuilder::flush(Microseconds now, TouchFrameSink& sink)
{
    m_blocked = false;
    if (!m_open.points.empty() && (!openFrameHasOnlyMoves() || moveDue(now))) {
        closeOpenFrame();
    }
    while (!m_ready.empty()) {
        Queued& queued = m_ready.front();
        const bool movesOnly = onlyMoves(queued.frame);
        if (sink.trySend(queued.frame)) {
            sink.frameWaited(now > queued.since ? now - queued.since : Microseconds{0});
            sent(queued.frame, now);
            m_ready.pop_front();
            continue;
        }
        if (movesOnly) {
            const Queued dropped = std::move(queued);
            m_ready.pop_front();
            keepNewest(dropped.frame, dropped.since);
            m_lastMove = now;
            continue;
        }
        m_blocked = true;
        m_blockedSince = now;
        if (m_ready.size() == 1 && m_open.points.empty()) {
            m_open = std::move(queued.frame);
            m_openSince = queued.since;
            m_ready.pop_front();
        }
        return;
    }
}

std::optional<Microseconds> TouchFrameBuilder::nextWakeup() const noexcept
{
    if (m_blocked) {
        if (m_tick.count() > 0) {
            return m_blockedSince + m_tick;
        }
        return std::nullopt;
    }
    if (!m_ready.empty() || (!m_open.points.empty() && !openFrameHasOnlyMoves())) {
        return Microseconds{0};
    }
    if (m_open.points.empty()) {
        return std::nullopt;
    }
    if (!m_lastMove) {
        return Microseconds{0};
    }
    return *m_lastMove + m_tick;
}

}
