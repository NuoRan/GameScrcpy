#include "DeviceMemory.h"

#include <algorithm>
#include <utility>

namespace gs::app {

std::optional<QString> autoConnectTarget(const QString& lastPhone, const std::vector<KnownPhone>& phones)
{
    if (lastPhone.isEmpty()) {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(phones, [&lastPhone](const KnownPhone& phone) {
        return phone.ready && (phone.serial == lastPhone || phone.deviceId == lastPhone);
    });
    if (found == phones.end()) {
        return std::nullopt;
    }
    return found->serial;
}

QString profileToRestore(const QString& applied, const QString& remembered, bool known)
{
    if (!applied.isEmpty() || !known) {
        return {};
    }
    return remembered;
}

QString profileShown(const QString& applied, const QString& remembered, bool mirroring)
{
    return !applied.isEmpty() || mirroring ? applied : remembered;
}

std::vector<ProfileApplyStep> planProfileApply(const QStringList& serials,
                                               const std::vector<ProfileTarget>& phones,
                                               const QString& missingProblem,
                                               const QString& unknownProblem)
{
    std::vector<ProfileApplyStep> steps;
    steps.reserve(static_cast<std::size_t>(serials.size()));
    for (const QString& serial : serials) {
        if (serial.isEmpty() || std::ranges::any_of(steps, [&serial](const ProfileApplyStep& step) {
                return step.serial == serial;
            })) {
            continue;
        }
        const auto found = std::ranges::find(phones, serial, &ProfileTarget::serial);
        if (found == phones.end()) {
            steps.push_back({.serial = serial, .name = serial, .problem = missingProblem});
            continue;
        }
        steps.push_back({.serial = serial,
                         .name = found->name,
                         .problem = found->inList ? QString() : unknownProblem});
    }
    return steps;
}

QString ForgottenPhones::add(ForgottenPhone phone)
{
    while (m_records.size() >= kMaxKept && !m_records.empty()) {
        m_records.erase(m_records.begin());
    }
    const QString token = QStringLiteral("forget-%1").arg(++m_next);
    m_records.insert_or_assign(token, std::move(phone));
    return token;
}

std::optional<ForgottenPhone> ForgottenPhones::take(const QString& token)
{
    const auto found = m_records.find(token);
    if (found == m_records.end()) {
        return std::nullopt;
    }
    ForgottenPhone record = std::move(found->second);
    m_records.erase(found);
    return record;
}

}