#pragma once

#include "Settings.h"

#include <QString>
#include <QStringList>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace gs::app {

struct KnownPhone {
    QString serial;
    QString deviceId;
    bool ready = false;

    friend bool operator==(const KnownPhone&, const KnownPhone&) = default;
};

[[nodiscard]] std::optional<QString> autoConnectTarget(const QString& lastPhone,
                                                       const std::vector<KnownPhone>& phones);

struct ProfileTarget {
    QString serial;
    QString name;
    bool inList = true;

    friend bool operator==(const ProfileTarget&, const ProfileTarget&) = default;
};

struct ProfileApplyStep {
    QString serial;
    QString name;
    QString problem;

    friend bool operator==(const ProfileApplyStep&, const ProfileApplyStep&) = default;
};

[[nodiscard]] std::vector<ProfileApplyStep> planProfileApply(const QStringList& serials,
                                                             const std::vector<ProfileTarget>& phones,
                                                             const QString& missingProblem,
                                                             const QString& unknownProblem);

[[nodiscard]] QString profileToRestore(const QString& applied, const QString& remembered, bool known);

[[nodiscard]] QString profileShown(const QString& applied, const QString& remembered, bool mirroring);

struct ForgottenPhone {
    QString deviceId;
    QStringList keys;
    std::map<QString, settings::DeviceSettings, std::less<>> records;
    QString recentAddress;
    std::optional<settings::RecentConnection> recent;
    QString wasLastPhone;

    [[nodiscard]] bool empty() const noexcept
    {
        return records.empty() && !recent.has_value() && wasLastPhone.isEmpty();
    }
};

class ForgottenPhones
{
public:
    static constexpr std::size_t kMaxKept = 16;

    [[nodiscard]] QString add(ForgottenPhone phone);
    [[nodiscard]] std::optional<ForgottenPhone> take(const QString& token);
    [[nodiscard]] std::size_t size() const noexcept { return m_records.size(); }

private:
    std::map<QString, ForgottenPhone, std::less<>> m_records;
    quint64 m_next = 0;
};

}