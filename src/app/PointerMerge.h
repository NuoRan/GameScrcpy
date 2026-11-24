#pragma once

#include <gs/base/Clock.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace gs::app {

struct MouseStep {
    int dx = 0;
    int dy = 0;
    int wheel = 0;
    std::uint32_t buttons = 0;

    friend bool operator==(const MouseStep&, const MouseStep&) = default;
};

inline constexpr int kMostMouseDelta = 32767;
inline constexpr int kMostMouseWheel = 127;
inline constexpr std::size_t kMostHeldButtons = 8;
inline constexpr Microseconds kRecenterPause{550'000};

class PointerMerge final
{
public:
    explicit PointerMerge(Microseconds tick = Microseconds{0});
    PointerMerge(Microseconds tick, const Clock& clock);

    void setTick(Microseconds tick) noexcept { m_tick = tick; }
    [[nodiscard]] Microseconds tick() const noexcept { return m_tick; }
    [[nodiscard]] std::uint32_t buttons() const noexcept { return m_state.buttons; }
    [[nodiscard]] bool busy() const noexcept;
    [[nodiscard]] bool holding() const noexcept;

    void addMotion(int dx, int dy, int wheel = 0);
    void setButtons(std::uint32_t buttons);
    void recenter(int x, int y);
    void park();
    void reset();

    [[nodiscard]] std::optional<MouseStep> take();
    void restore();

private:
    enum class Phase : std::uint8_t { Idle, Hold, Parked };

    struct State {
        std::optional<Microseconds> last;
        Microseconds cornerAt{0};
        Phase phase = Phase::Idle;
        bool corner = false;
        int dx = 0;
        int dy = 0;
        int wheel = 0;
        std::uint32_t buttons = 0;
        std::array<std::uint32_t, kMostHeldButtons> held{};
        std::size_t heldCount = 0;
        std::size_t replay = 0;
        int targetX = 0;
        int targetY = 0;
    };

    [[nodiscard]] bool due(Microseconds now) const noexcept;
    [[nodiscard]] std::optional<MouseStep> next(Microseconds now);
    [[nodiscard]] std::optional<MouseStep> back(Microseconds now);
    [[nodiscard]] std::optional<MouseStep> popHeld(Microseconds now);
    [[nodiscard]] std::uint32_t wanted() const noexcept;
    [[nodiscard]] static int delta(int value) noexcept;

    SteadyClock m_wall;
    const Clock* m_clock = nullptr;
    Microseconds m_tick{0};
    State m_state;
    std::optional<State> m_before;
};

}
