#include "NoticeGate.h"
#include "SyncGroups.h"

#include <doctest/doctest.h>

#include <QString>

#include <chrono>
#include <memory>

using gs::app::NoticeGate;
using gs::app::SyncFollower;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

TEST_CASE("R11: a notice keeps the repeats it held back and says how many came while it was quiet")
{
    NoticeGate gate;
    int held = -1;
    const Clock::time_point start{};
    CHECK(gate.due(start, held));
    CHECK(held == 0);
    for (int repeat = 0; repeat < 4; ++repeat) {
        held = -1;
        CHECK_FALSE(gate.due(start + 1s * (repeat + 1), held));
        CHECK(held == -1);
    }
    CHECK(gate.due(start + NoticeGate::kWindow, held));
    CHECK(held == 4);
    held = -1;
    CHECK_FALSE(gate.due(start + NoticeGate::kWindow + 1s, held));
    CHECK(held == -1);
    CHECK(gate.due(start + 2 * NoticeGate::kWindow + 1s, held));
    CHECK(held == 1);
}

TEST_CASE("R11: a notice gate that is reset speaks at once and forgets what it held")
{
    NoticeGate gate;
    int held = -1;
    const Clock::time_point start{};
    CHECK(gate.due(start, held));
    CHECK_FALSE(gate.due(start + 1s, held));
    gate.reset();
    held = -1;
    CHECK(gate.due(start + 2s, held));
    CHECK(held == 0);
}

TEST_CASE("R11: two sync snapshots are the same when the same phones follow with the same channel and profile")
{
    const auto channel = std::make_shared<gs::app::ControlChannel>();
    const auto profile = std::make_shared<const gs::input::Profile>();
    SyncFollower first{.serial = QStringLiteral("A"), .channel = channel, .profile = profile};
    SyncFollower second{.serial = QStringLiteral("B"), .channel = channel, .profile = profile};
    CHECK(first.sameAs(first));
    CHECK_FALSE(first.sameAs(second));
    SyncFollower named = first;
    named.channel = std::make_shared<gs::app::ControlChannel>();
    CHECK_FALSE(first.sameAs(named));
    SyncFollower otherProfile = first;
    otherProfile.profile = std::make_shared<const gs::input::Profile>();
    CHECK_FALSE(first.sameAs(otherProfile));
    SyncFollower otherActions = first;
    otherActions.actions = {.touches = true, .keys = false};
    CHECK_FALSE(first.sameAs(otherActions));
    CHECK(second.sameAs(SyncFollower{.serial = QStringLiteral("B"), .channel = channel, .profile = profile}));
}
