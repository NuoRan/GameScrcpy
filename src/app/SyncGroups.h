#pragma once

#include "ControlChannel.h"
#include "DeviceReach.h"

#include <gs/input/Profile.h>

#include <QString>
#include <QStringList>

#include <memory>
#include <vector>

namespace gs::app {

struct SyncActions {
    bool touches = true;
    bool keys = true;

    friend bool operator==(const SyncActions&, const SyncActions&) = default;
};

struct SyncGroup {
    QString master;
    QStringList followers;
    int tone = 0;
    SyncActions actions;

    friend bool operator==(const SyncGroup&, const SyncGroup&) = default;
};

struct SyncFollower {
    QString serial;
    std::shared_ptr<ControlChannel> channel;
    std::shared_ptr<const input::Profile> profile;
    SyncActions actions;

    [[nodiscard]] bool sameAs(const SyncFollower& other) const noexcept;
};

enum class SyncReach { Unusable, Unauthorized, Online, ControlOnly, Mirroring };

struct SyncPhoneFacts {
    bool local = false;
    bool plainPhone = false;
    bool adbReady = false;
    DeviceReach reach = DeviceReach::Missing;
    bool sessionActive = false;
    bool mirroring = false;
};

[[nodiscard]] SyncReach syncReachOf(const SyncPhoneFacts& facts) noexcept;
[[nodiscard]] bool syncCanLead(SyncReach reach) noexcept;
[[nodiscard]] bool syncCanFollow(SyncReach reach) noexcept;
[[nodiscard]] bool syncKeepsFollowing(SyncReach reach) noexcept;
[[nodiscard]] QString syncReachName(SyncReach reach);

class SyncGroups
{
public:
    bool setFollowers(const QString& master, const QStringList& followers);
    bool setActions(const QString& master, const SyncActions& actions);
    bool keepOnly(const QStringList& present);
    bool keepOnly(const QStringList& leaders, const QStringList& following);

    [[nodiscard]] const std::vector<SyncGroup>& groups() const noexcept { return m_groups; }
    [[nodiscard]] const SyncGroup* groupOf(const QString& serial) const;
    [[nodiscard]] QString masterOf(const QString& follower) const;
    [[nodiscard]] QStringList followersOf(const QString& master) const;
    [[nodiscard]] SyncActions actionsOf(const QString& master) const;
    [[nodiscard]] bool leads(const QString& serial) const;
    [[nodiscard]] bool canFollow(const QString& serial, const QString& master) const;

private:
    [[nodiscard]] int freeTone() const;

    std::vector<SyncGroup> m_groups;
};

}
