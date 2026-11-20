#pragma once

#include <QString>
#include <QStringList>

#include <set>
#include <vector>

namespace gs::app {

struct AutoMirrorDevice {
    QString serial;
    bool usb = false;
    bool ready = false;
    QString deviceId;

    friend bool operator==(const AutoMirrorDevice&, const AutoMirrorDevice&) = default;
};

class AutoMirror
{
public:
    [[nodiscard]] QStringList arrivals(bool enabled, const std::vector<AutoMirrorDevice>& devices,
                                       const std::set<QString>& busy);
    void noteClosed(const QString& serial);

private:
    [[nodiscard]] static const AutoMirrorDevice* find(const std::vector<AutoMirrorDevice>& devices,
                                                      const QString& serial);

    std::vector<AutoMirrorDevice> m_seen;
    QStringList m_pending;
    std::set<QString> m_closed;
};

}
