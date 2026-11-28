#include "SyncGroups.h"

#include <doctest/doctest.h>

#include <QString>
#include <QStringList>

using gs::app::SyncActions;
using gs::app::SyncGroups;

namespace {

const QString kA = QStringLiteral("A");
const QString kB = QStringLiteral("B");
const QString kC = QStringLiteral("C");
const QString kD = QStringLiteral("D");

}

TEST_CASE("a master keeps the phones that may follow it, and a phone follows one master at a time (ADR-0096)")
{
    SyncGroups groups;
    CHECK(groups.setFollowers(kA, {kB, kC, kA, kB, QString()}));
    REQUIRE(groups.groups().size() == 1);
    CHECK(groups.followersOf(kA) == QStringList{kB, kC});
    CHECK(groups.masterOf(kB) == kA);
    CHECK(groups.masterOf(kA).isEmpty());
    CHECK(groups.leads(kA));
    CHECK_FALSE(groups.leads(kB));
    CHECK_FALSE(groups.setFollowers(kA, {kB, kC}));

    CHECK_FALSE(groups.setFollowers(kD, {kB, kA, kC}));
    CHECK(groups.groups().size() == 1);
    CHECK(groups.masterOf(kB) == kA);
    CHECK_FALSE(groups.setFollowers(kB, {kD}));
    CHECK_FALSE(groups.leads(kB));

    CHECK(groups.canFollow(kD, kA));
    CHECK(groups.canFollow(kB, kA));
    CHECK_FALSE(groups.canFollow(kB, kD));
    CHECK_FALSE(groups.canFollow(kA, kD));
    CHECK_FALSE(groups.canFollow(kA, kA));

    CHECK(groups.setFollowers(kA, {kC, kD}));
    CHECK(groups.followersOf(kA) == QStringList{kC, kD});
    CHECK(groups.masterOf(kB).isEmpty());
}

TEST_CASE("R12: a sync carries touches and keys until the user picks what it carries, and a dead sync forgets it")
{
    SyncGroups groups;
    REQUIRE(groups.setFollowers(kA, {kB, kC}));
    CHECK(groups.actionsOf(kA) == SyncActions{});

    CHECK(groups.setActions(kA, {.touches = true, .keys = false}));
    CHECK(groups.actionsOf(kA) == SyncActions{.touches = true, .keys = false});
    CHECK_FALSE(groups.setActions(kA, {.touches = true, .keys = false}));
    CHECK(groups.actionsOf(kB) == SyncActions{});

    CHECK(groups.setActions(kA, {.touches = false, .keys = true}));
    REQUIRE(groups.setFollowers(kA, {kC}));
    CHECK(groups.actionsOf(kA) == SyncActions{.touches = false, .keys = true});

    CHECK_FALSE(groups.setActions(kB, {.touches = false, .keys = true}));
    CHECK(groups.setFollowers(kA, {}));
    CHECK(groups.actionsOf(kA) == SyncActions{});
    REQUIRE(groups.setFollowers(kA, {kB}));
    CHECK(groups.actionsOf(kA) == SyncActions{});
    CHECK_FALSE(groups.setActions(QStringLiteral("E"), {.touches = false, .keys = true}));
}

TEST_CASE("stopping or phones that stop mirroring end a sync, and a new sync takes the first free colour (ADR-0096)")
{
    SyncGroups groups;
    REQUIRE(groups.setFollowers(kA, {kB}));
    REQUIRE(groups.setFollowers(kC, {kD}));
    REQUIRE(groups.groupOf(kA) != nullptr);
    CHECK(groups.groupOf(kA)->tone == 0);
    CHECK(groups.groupOf(kB)->tone == 0);
    CHECK(groups.groupOf(kD)->tone == 1);
    CHECK(groups.groupOf(QStringLiteral("E")) == nullptr);

    CHECK(groups.setFollowers(kA, {}));
    CHECK(groups.groupOf(kB) == nullptr);
    CHECK(groups.masterOf(kB).isEmpty());
    CHECK_FALSE(groups.setFollowers(kA, {}));
    REQUIRE(groups.setFollowers(kB, {kA}));
    CHECK(groups.groupOf(kB)->tone == 0);
    CHECK(groups.groupOf(kC)->tone == 1);

    CHECK_FALSE(groups.keepOnly({kA, kB, kC, kD}));
    CHECK(groups.keepOnly({kB, kC}));
    CHECK(groups.groups().empty());

    REQUIRE(groups.setFollowers(kA, {kB, kC}));
    CHECK(groups.keepOnly({kB, kC}));
    CHECK(groups.groups().empty());

    REQUIRE(groups.setFollowers(kA, {kB, kC}));
    CHECK(groups.keepOnly({kA, kC}));
    CHECK(groups.followersOf(kA) == QStringList{kC});
    CHECK(groups.masterOf(kB).isEmpty());
}

TEST_CASE("R12: a sync lists every phone that can take actions, and only a mirrored phone leads one")
{
    using gs::app::DeviceReach;
    using gs::app::SyncPhoneFacts;
    using gs::app::SyncReach;
    using gs::app::syncReachOf;
    const SyncPhoneFacts idle{.local = true, .plainPhone = true, .adbReady = true, .reach = DeviceReach::Online};
    CHECK(syncReachOf(idle) == SyncReach::Online);
    CHECK(syncReachOf({.local = true, .plainPhone = true, .adbReady = true, .reach = DeviceReach::Unauthorized}) ==
          SyncReach::Unauthorized);
    CHECK(syncReachOf({.local = true, .plainPhone = true, .reach = DeviceReach::Online}) == SyncReach::Unusable);
    CHECK(syncReachOf({.local = true, .plainPhone = true, .adbReady = true}) == SyncReach::Unusable);
    CHECK(syncReachOf({.local = true,
                       .plainPhone = true,
                       .adbReady = true,
                       .reach = DeviceReach::Online,
                       .sessionActive = true}) == SyncReach::ControlOnly);
    CHECK(syncReachOf({.local = true, .plainPhone = true, .sessionActive = true}) == SyncReach::ControlOnly);
    CHECK(syncReachOf({.local = true,
                       .plainPhone = true,
                       .adbReady = true,
                       .reach = DeviceReach::Online,
                       .sessionActive = true,
                       .mirroring = true}) == SyncReach::Mirroring);
    CHECK(syncReachOf({.local = true, .sessionActive = true, .mirroring = true}) == SyncReach::Mirroring);
    CHECK(syncReachOf({.local = true, .adbReady = true, .reach = DeviceReach::Online}) == SyncReach::Unusable);
    CHECK(syncReachOf({.plainPhone = true, .adbReady = true, .reach = DeviceReach::Online, .mirroring = true}) ==
          SyncReach::Unusable);

    CHECK(gs::app::syncCanLead(SyncReach::Mirroring));
    for (const SyncReach reach : {SyncReach::Unusable, SyncReach::Unauthorized, SyncReach::Online,
                                  SyncReach::ControlOnly}) {
        CHECK_FALSE(gs::app::syncCanLead(reach));
    }
    CHECK(gs::app::syncCanFollow(SyncReach::Online));
    CHECK(gs::app::syncCanFollow(SyncReach::ControlOnly));
    CHECK(gs::app::syncCanFollow(SyncReach::Mirroring));
    CHECK_FALSE(gs::app::syncCanFollow(SyncReach::Unauthorized));
    CHECK_FALSE(gs::app::syncCanFollow(SyncReach::Unusable));
    CHECK_FALSE(gs::app::syncKeepsFollowing(SyncReach::Online));
    CHECK(gs::app::syncKeepsFollowing(SyncReach::ControlOnly));

    CHECK(gs::app::syncReachName(SyncReach::Mirroring) == QStringLiteral("mirroring"));
    CHECK(gs::app::syncReachName(SyncReach::ControlOnly) == QStringLiteral("online"));
    CHECK(gs::app::syncReachName(SyncReach::Online) == QStringLiteral("online"));
    CHECK(gs::app::syncReachName(SyncReach::Unauthorized) == QStringLiteral("unauthorized"));
    CHECK(gs::app::syncReachName(SyncReach::Unusable).isEmpty());
}

TEST_CASE("R12: a follower without a mirror stays in its sync while its master keeps mirroring")
{
    SyncGroups groups;
    REQUIRE(groups.setFollowers(kA, {kB, kC}));
    CHECK_FALSE(groups.keepOnly({kA}, {kA, kB, kC}));
    CHECK(groups.followersOf(kA) == QStringList{kB, kC});
    CHECK(groups.keepOnly({kA}, {kA, kC}));
    CHECK(groups.followersOf(kA) == QStringList{kC});
    CHECK(groups.keepOnly({kB}, {kA, kB, kC}));
    CHECK(groups.groups().empty());
}

TEST_CASE("R12: a phone adb lists as unauthorized is offered to a sync as unauthorized, not left out")
{
    using gs::adb::DeviceState;
    using gs::app::DeviceReach;
    using gs::app::deviceReachOf;
    using gs::app::SyncPhoneFacts;
    using gs::app::SyncReach;
    using gs::app::syncReachOf;
    const auto reachOf = [](DeviceState state) {
        return syncReachOf(
            SyncPhoneFacts{.local = true, .plainPhone = true, .adbReady = true, .reach = deviceReachOf(state)});
    };
    CHECK(reachOf(DeviceState::Device) == SyncReach::Online);
    CHECK(reachOf(DeviceState::Unauthorized) == SyncReach::Unauthorized);
    CHECK(reachOf(DeviceState::Authorizing) == SyncReach::Unauthorized);
    CHECK(reachOf(DeviceState::Offline) == SyncReach::Unusable);
    CHECK(reachOf(DeviceState::Recovery) == SyncReach::Unusable);
    CHECK(syncReachOf({.local = true, .plainPhone = true, .adbReady = true, .reach = DeviceReach::Reconnecting}) ==
          SyncReach::Unusable);
    CHECK(syncReachOf({.local = true, .plainPhone = true, .reach = deviceReachOf(DeviceState::Unauthorized)}) ==
          SyncReach::Unusable);
}
