#include "DevicePresentation.h"

#include "ConnectionFlow.h"

#include <doctest/doctest.h>

#include <optional>

using gs::adb::DeviceState;
using gs::app::ConnectionStage;
using gs::app::DevicePresentation;
using gs::app::DeviceReach;
using gs::session::FailureKind;
using gs::session::SessionFailure;
using gs::session::SessionPhase;
using Tone = DevicePresentation::Tone;

TEST_CASE("a mirroring device is live, first, with nothing to step through")
{
    const auto shown = DevicePresentation::of(SessionPhase::Streaming, std::nullopt, DeviceReach::Online);
    CHECK(shown.tone == Tone::Live);
    CHECK(shown.stage == -1);
    CHECK_FALSE(shown.failed);
    CHECK(shown.rank == 0);
    CHECK(DevicePresentation::toneName(shown.tone) == "live");
}

TEST_CASE("connecting goes through the stepper's stages")
{
    const std::pair<SessionPhase, int> stages[] = {
        {SessionPhase::Deploying, 0},
        {SessionPhase::Launching, 1},
        {SessionPhase::Connecting, 2},
        {SessionPhase::Handshaking, 3},
    };
    for (const auto& [phase, stage] : stages) {
        const auto shown = DevicePresentation::of(phase, std::nullopt, DeviceReach::Online);
        CHECK(shown.stage == stage);
        CHECK(shown.tone == Tone::Warn);
        CHECK(shown.rank == 1);
        CHECK_FALSE(shown.failed);
    }
}

TEST_CASE("a failure points at the stage it stopped in")
{
    SessionFailure failure;
    failure.kind = FailureKind::TunnelFailed;
    failure.phase = SessionPhase::Connecting;
    const auto shown = DevicePresentation::of(SessionPhase::Failed, failure, DeviceReach::Online);
    CHECK(shown.failed);
    CHECK(shown.stage == 2);
    CHECK(shown.tone == Tone::Bad);
    CHECK(shown.rank == 3);

    failure.kind = FailureKind::ConnectionLost;
    failure.phase = SessionPhase::Streaming;
    CHECK(DevicePresentation::of(SessionPhase::Failed, failure, DeviceReach::Online).stage == -1);
}

TEST_CASE("without a session, the reach says what the card shows")
{
    using gs::app::deviceReachOf;
    const auto online = DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Online);
    CHECK(online.tone == Tone::Ok);
    CHECK(online.rank == 2);
    CHECK(DevicePresentation::of(SessionPhase::Stopped, std::nullopt, DeviceReach::Online).tone == Tone::Ok);

    const auto unauthorized = DevicePresentation::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Unauthorized));
    CHECK(unauthorized.tone == Tone::Warn);
    CHECK(unauthorized.rank == 3);

    const auto offline = DevicePresentation::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Offline));
    CHECK(offline.tone == Tone::Bad);
    CHECK(offline.rank == 4);

    const auto gone = DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Missing);
    CHECK(gone.tone == Tone::Idle);
    CHECK(gone.rank == 4);
    CHECK(gone.stage == -1);
}

TEST_CASE("R12: adb's own state maps to one reach, so an unauthorized phone is not the same as a missing one")
{
    using gs::app::deviceReachOf;
    CHECK(deviceReachOf(DeviceState::Device) == DeviceReach::Online);
    CHECK(deviceReachOf(DeviceState::Unauthorized) == DeviceReach::Unauthorized);
    CHECK(deviceReachOf(DeviceState::Authorizing) == DeviceReach::Unauthorized);
    CHECK(deviceReachOf(DeviceState::Offline) == DeviceReach::Offline);
    for (const DeviceState other : {DeviceState::Connecting, DeviceState::Recovery, DeviceState::Sideload,
                                    DeviceState::Bootloader, DeviceState::NoPermissions, DeviceState::Host,
                                    DeviceState::Unknown}) {
        CAPTURE(static_cast<int>(other));
        CHECK(deviceReachOf(other) == DeviceReach::Unusable);
    }

    const DevicePresentation notDetected = DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Missing);
    const DevicePresentation waiting =
        DevicePresentation::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Unauthorized));
    CHECK(waiting.pill == QStringLiteral("Waiting for authorization"));
    CHECK(waiting.tone == Tone::Warn);
    CHECK(waiting.rank == 3);
    CHECK(waiting.pill != notDetected.pill);

    const DevicePresentation offline =
        DevicePresentation::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Offline));
    CHECK(offline.tone == Tone::Bad);
    CHECK(offline.pill == QStringLiteral("Offline"));

    const DevicePresentation unusable =
        DevicePresentation::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::NoPermissions));
    CHECK(unusable.pill == QStringLiteral("Unavailable"));
    CHECK(unusable.pill != notDetected.pill);
}

TEST_CASE("R12: a wireless phone that turns offline and then leaves adb's list keeps waiting until its grace is over")
{
    using gs::app::deviceReachOf;
    using gs::app::ReachChange;
    using gs::app::ReachStep;
    using gs::app::reachStepOf;
    const DeviceReach offline = deviceReachOf(DeviceState::Offline);

    const ReachStep turnedOffline = reachStepOf(DeviceReach::Online, offline, true, false);
    CHECK(turnedOffline == ReachStep{DeviceReach::Reconnecting, ReachChange::Waiting});
    const ReachStep left = reachStepOf(turnedOffline.reach, DeviceReach::Missing, true, false);
    CHECK(left == ReachStep{DeviceReach::Reconnecting, ReachChange::Waiting});
    CHECK(reachStepOf(left.reach, deviceReachOf(DeviceState::Device), true, false) ==
          ReachStep{DeviceReach::Online, ReachChange::Connected});
    CHECK(reachStepOf(left.reach, DeviceReach::Missing, true, true) ==
          ReachStep{DeviceReach::Missing, ReachChange::Disconnected});
    CHECK(reachStepOf(left.reach, offline, true, true) == ReachStep{DeviceReach::Offline, ReachChange::Disconnected});
    CHECK(reachStepOf(left.reach, DeviceReach::Missing, false, false) ==
          ReachStep{DeviceReach::Missing, ReachChange::Disconnected});

    CHECK(reachStepOf(DeviceReach::Online, offline, false, false) ==
          ReachStep{DeviceReach::Offline, ReachChange::Disconnected});
    CHECK(reachStepOf(DeviceReach::Online, deviceReachOf(DeviceState::Unauthorized), true, false) ==
          ReachStep{DeviceReach::Unauthorized, ReachChange::Disconnected});
    CHECK(reachStepOf(DeviceReach::Online, deviceReachOf(DeviceState::Recovery), true, false) ==
          ReachStep{DeviceReach::Unusable, ReachChange::Disconnected});
    CHECK(reachStepOf(DeviceReach::Online, DeviceReach::Online, true, false) ==
          ReachStep{DeviceReach::Online, ReachChange::None});
    CHECK(reachStepOf(DeviceReach::Missing, deviceReachOf(DeviceState::Device), false, false) ==
          ReachStep{DeviceReach::Online, ReachChange::Connected});
    CHECK(reachStepOf(DeviceReach::Unauthorized, offline, true, false) ==
          ReachStep{DeviceReach::Offline, ReachChange::None});
    CHECK(reachStepOf(DeviceReach::Missing, DeviceReach::Missing, true, false) ==
          ReachStep{DeviceReach::Missing, ReachChange::None});
}

TEST_CASE("R12: an unauthorized phone that adb still lists waits for the tap that allows this computer")
{
    using gs::app::deviceReachOf;
    const ConnectionStage waiting =
        ConnectionStage::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Unauthorized), false);
    REQUIRE_FALSE(waiting.empty());
    CHECK(waiting.step == 0);
    CHECK(waiting.waiting);
    CHECK_FALSE(waiting.done);
    CHECK_FALSE(waiting.failed);
    CHECK(waiting.text == ConnectionStage::of(SessionPhase::Idle, std::nullopt, DeviceReach::Unauthorized, false).text);

    CHECK(ConnectionStage::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Offline), false).empty());
    CHECK(ConnectionStage::of(SessionPhase::Idle, std::nullopt, deviceReachOf(DeviceState::Device), false).empty());
}

TEST_CASE("R12: a screenshot needs a phone whose control channel is open, and a demo or a capture card never has one")
{
    const auto channel = [](bool phone, bool streaming, bool controller, bool appDisplay, bool bulkReady,
                            bool capability) {
        return gs::app::ScreenshotChannel{.phone = phone,
                                          .streaming = streaming,
                                          .controller = controller,
                                          .appDisplay = appDisplay,
                                          .bulkReady = bulkReady,
                                          .capability = capability};
    };
    using gs::app::ScreenshotProblem;
    CHECK(gs::app::screenshotProblem(channel(true, true, true, false, true, true)) == ScreenshotProblem::None);
    CHECK(gs::app::screenshotPossible(channel(true, true, true, false, true, true)));
    CHECK(gs::app::screenshotProblem(channel(false, true, true, false, true, true)) == ScreenshotProblem::NotAPhone);
    CHECK(gs::app::screenshotProblem(channel(true, false, true, false, true, true)) ==
          ScreenshotProblem::NotMirroring);
    CHECK(gs::app::screenshotProblem(channel(true, true, false, false, true, true)) ==
          ScreenshotProblem::NoControlChannel);
    CHECK(gs::app::screenshotProblem(channel(true, true, true, true, true, true)) == ScreenshotProblem::AppDisplay);
    CHECK(gs::app::screenshotProblem(channel(true, true, true, false, false, true)) ==
          ScreenshotProblem::ChannelNotOpen);
    CHECK(gs::app::screenshotProblem(channel(true, true, true, false, true, false)) ==
          ScreenshotProblem::NoCapability);
    CHECK_FALSE(gs::app::screenshotPossible(channel(false, false, false, false, false, false)));
}

TEST_CASE("a phone seen only over AOA is ready with its driver, asks for it without one, and follows its session "
          "(HID-003)")
{
    const auto ready = DevicePresentation::ofAoa(SessionPhase::Idle, std::nullopt, DeviceReach::Online, true);
    CHECK(ready.tone == Tone::Ok);
    CHECK(ready.rank == 2);
    CHECK(ready.pill == DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Online).pill);
    CHECK(DevicePresentation::ofAoa(SessionPhase::Stopped, std::nullopt, DeviceReach::Online, true).tone == Tone::Ok);

    const auto driverless = DevicePresentation::ofAoa(SessionPhase::Idle, std::nullopt, DeviceReach::Online, false);
    CHECK(driverless.tone == Tone::Warn);
    CHECK(driverless.rank == 3);
    CHECK_FALSE(driverless.failed);
    CHECK(driverless.pill != ready.pill);

    CHECK(DevicePresentation::ofAoa(SessionPhase::Idle, std::nullopt, DeviceReach::Missing, true).tone == Tone::Idle);
    CHECK(DevicePresentation::ofAoa(SessionPhase::Streaming, std::nullopt, DeviceReach::Online, true).tone == Tone::Live);
    CHECK(DevicePresentation::ofAoa(SessionPhase::Connecting, std::nullopt, DeviceReach::Online, true).stage == 2);
    SessionFailure failure;
    failure.kind = FailureKind::ConnectionLost;
    failure.phase = SessionPhase::Streaming;
    CHECK(DevicePresentation::ofAoa(SessionPhase::Failed, failure, DeviceReach::Online, true).failed);
}

TEST_CASE("R12: a session without a window says so, and is ready and live-toned without a stage")
{
    const auto shown = DevicePresentation::withoutWindow();
    CHECK(shown.tone == Tone::Ok);
    CHECK(shown.pill == QStringLiteral("Connected, not mirroring"));
    CHECK(shown.stage == -1);
    CHECK_FALSE(shown.failed);
    CHECK(shown.rank == 0);
    CHECK(shown.pill != DevicePresentation::of(SessionPhase::Streaming, std::nullopt, DeviceReach::Online).pill);
}

TEST_CASE("a device goes by its market name, else by its manufacturer and model")
{
    CHECK(DevicePresentation::nameOf("Redmi K70", "Xiaomi", "23113RKC6C") == "Redmi K70");
    CHECK(DevicePresentation::nameOf("", "Google", "Pixel 7") == "Google Pixel 7");
    CHECK(DevicePresentation::nameOf("", "samsung", "SM-S921B") == "samsung SM-S921B");
    CHECK(DevicePresentation::nameOf("", "OnePlus", "ONEPLUS A6003") == "ONEPLUS A6003");
    CHECK(DevicePresentation::nameOf("", "", "Pixel 7") == "Pixel 7");
    CHECK(DevicePresentation::nameOf("", "Google", "").isEmpty());
}

TEST_CASE("a phone found by mDNS goes by the serial in its service name")
{
    CHECK(DevicePresentation::serviceLabel("adb-R58M123ABC-AbCdEf") == "R58M123ABC");
    CHECK(DevicePresentation::serviceLabel("adb-HW-77AB-x1Y2z3") == "HW-77AB");
    CHECK(DevicePresentation::serviceLabel("adb-FAKE0001-AbCdEf") == "FAKE0001");
    CHECK(DevicePresentation::serviceLabel("Pixel 7") == "Pixel 7");
    CHECK(DevicePresentation::serviceLabel("adb-NOSUFFIX") == "adb-NOSUFFIX");
    CHECK(DevicePresentation::serviceLabel("adb--x") == "adb--x");
    CHECK(DevicePresentation::serviceLabel("adb-TRAILING-") == "adb-TRAILING-");
}

TEST_CASE("R11: a wireless phone in the reconnecting stage says so instead of online, and is never shown as online")
{
    const auto graced = DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Reconnecting);
    CHECK(graced.pill == DevicePresentation::of(SessionPhase::Reconnecting, std::nullopt, DeviceReach::Online).pill);
    CHECK(graced.tone == Tone::Warn);
    CHECK(graced.rank == 2);
    CHECK_FALSE(graced.failed);
    CHECK(graced.stage == -1);

    const auto online = DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Online);
    CHECK(online.tone == Tone::Ok);
    CHECK(online.pill != graced.pill);

    const auto gone = DevicePresentation::of(SessionPhase::Idle, std::nullopt, DeviceReach::Missing);
    CHECK(gone.tone == Tone::Idle);
    CHECK(gone.rank == 4);

    const auto aoa = DevicePresentation::ofAoa(SessionPhase::Idle, std::nullopt, DeviceReach::Reconnecting, true);
    CHECK(aoa.tone == Tone::Warn);
    CHECK(aoa.pill == graced.pill);
}
