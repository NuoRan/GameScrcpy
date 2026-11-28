#include "SyncGroups.h"

#include <algorithm>

namespace gs::app {

bool SyncFollower::sameAs(const SyncFollower& other) const noexcept
{
    return serial == other.serial && channel == other.channel && profile == other.profile &&
           actions == other.actions;
}

bool SyncGroups::setFollowers(const QString& master, const QStringList& followers)
{
    if (master.isEmpty() || !masterOf(master).isEmpty()) {
        return false;
    }
    QStringList accepted;
    for (const QString& serial : followers) {
        if (!serial.isEmpty() && !accepted.contains(serial) && canFollow(serial, master)) {
            accepted.append(serial);
        }
    }
    const auto found = std::ranges::find(m_groups, master, &SyncGroup::master);
    if (accepted.isEmpty()) {
        if (found == m_groups.end()) {
            return false;
        }
        m_groups.erase(found);
        return true;
    }
    if (found != m_groups.end()) {
        if (found->followers == accepted) {
            return false;
        }
        found->followers = accepted;
        return true;
    }
    m_groups.push_back({.master = master, .followers = accepted, .tone = freeTone()});
    return true;
}

bool SyncGroups::setActions(const QString& master, const SyncActions& actions)
{
    const auto found = std::ranges::find(m_groups, master, &SyncGroup::master);
    if (found == m_groups.end()) {
        return false;
    }
    if (found->actions == actions) {
        return false;
    }
    found->actions = actions;
    return true;
}

SyncReach syncReachOf(const SyncPhoneFacts& facts) noexcept
{
    if (!facts.local) {
        return SyncReach::Unusable;
    }
    if (facts.mirroring) {
        return SyncReach::Mirroring;
    }
    if (!facts.plainPhone) {
        return SyncReach::Unusable;
    }
    if (facts.sessionActive) {
        return SyncReach::ControlOnly;
    }
    if (!facts.adbReady) {
        return SyncReach::Unusable;
    }
    if (facts.reach == DeviceReach::Online) {
        return SyncReach::Online;
    }
    return facts.reach == DeviceReach::Unauthorized ? SyncReach::Unauthorized : SyncReach::Unusable;
}

bool syncCanLead(SyncReach reach) noexcept
{
    return reach == SyncReach::Mirroring;
}

bool syncCanFollow(SyncReach reach) noexcept
{
    return reach == SyncReach::Mirroring || reach == SyncReach::ControlOnly || reach == SyncReach::Online;
}

bool syncKeepsFollowing(SyncReach reach) noexcept
{
    return reach == SyncReach::Mirroring || reach == SyncReach::ControlOnly;
}

QString syncReachName(SyncReach reach)
{
    switch (reach) {
    case SyncReach::Mirroring:
        return QStringLiteral("mirroring");
    case SyncReach::ControlOnly:
    case SyncReach::Online:
        return QStringLiteral("online");
    case SyncReach::Unauthorized:
        return QStringLiteral("unauthorized");
    case SyncReach::Unusable:
        break;
    }
    return {};
}

bool SyncGroups::keepOnly(const QStringList& present)
{
    return keepOnly(present, present);
}

bool SyncGroups::keepOnly(const QStringList& leaders, const QStringList& following)
{
    bool changed = false;
    for (auto group = m_groups.begin(); group != m_groups.end();) {
        if (!leaders.contains(group->master)) {
            group = m_groups.erase(group);
            changed = true;
            continue;
        }
        const qsizetype before = group->followers.size();
        group->followers.removeIf([&following](const QString& serial) { return !following.contains(serial); });
        changed = changed || group->followers.size() != before;
        if (group->followers.isEmpty()) {
            group = m_groups.erase(group);
            continue;
        }
        ++group;
    }
    return changed;
}

const SyncGroup* SyncGroups::groupOf(const QString& serial) const
{
    const auto found = std::ranges::find_if(m_groups, [&serial](const SyncGroup& group) {
        return group.master == serial || group.followers.contains(serial);
    });
    return found != m_groups.end() ? &*found : nullptr;
}

QString SyncGroups::masterOf(const QString& follower) const
{
    const auto found = std::ranges::find_if(
        m_groups, [&follower](const SyncGroup& group) { return group.followers.contains(follower); });
    return found != m_groups.end() ? found->master : QString();
}

QStringList SyncGroups::followersOf(const QString& master) const
{
    const auto found = std::ranges::find(m_groups, master, &SyncGroup::master);
    return found != m_groups.end() ? found->followers : QStringList();
}

SyncActions SyncGroups::actionsOf(const QString& master) const
{
    const auto found = std::ranges::find(m_groups, master, &SyncGroup::master);
    return found != m_groups.end() ? found->actions : SyncActions{};
}

bool SyncGroups::leads(const QString& serial) const
{
    return std::ranges::any_of(m_groups, [&serial](const SyncGroup& group) { return group.master == serial; });
}

bool SyncGroups::canFollow(const QString& serial, const QString& master) const
{
    if (serial == master || leads(serial)) {
        return false;
    }
    const QString current = masterOf(serial);
    return current.isEmpty() || current == master;
}

int SyncGroups::freeTone() const
{
    int tone = 0;
    while (std::ranges::any_of(m_groups, [tone](const SyncGroup& group) { return group.tone == tone; })) {
        ++tone;
    }
    return tone;
}

}
