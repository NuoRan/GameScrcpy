#pragma once

#include "Settings.h"

#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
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

struct ForgottenPhone {
    QString deviceId;
    QStringList keys;
    std::map<QString, settings::DeviceSettings, std::less<>> records;
    std::map<QString, std::array<QString, 3>, std::less<>> names;
    std::map<QString, QString, std::less<>> ids;
    QString recentAddress;
    std::optional<settings::RecentConnection> recent;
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