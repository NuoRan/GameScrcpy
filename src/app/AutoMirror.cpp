#include "AutoMirror.h"

#include <algorithm>
#include <iterator>

namespace gs::app {

const AutoMirrorDevice* AutoMirror::find(const std::vector<AutoMirrorDevice>& devices,
                                         const QString& serial)
{
    const auto found =
        std::find_if(devices.begin(), devices.end(),
                     [&serial](const AutoMirrorDevice& device) { return device.serial == serial; });
    return found == devices.end() ? nullptr : &*found;
}

QStringList AutoMirror::arrivals(bool enabled, const std::vector<AutoMirrorDevice>& devices,
                                 const std::set<QString>& busy)
{
    QStringList arrived;
    std::set<QString> present;
    for (const AutoMirrorDevice& device : devices) {
        present.insert(device.serial);
        if (!device.usb || !device.ready) {
            continue;
        }
        const AutoMirrorDevice* before = find(m_seen, device.serial);
        if (before == nullptr || !before->usb || !before->ready) {
            arrived.append(device.serial);
        }
    }
    for (auto closed = m_closed.begin(); closed != m_closed.end();) {
        closed = present.contains(*closed) ? std::next(closed) : m_closed.erase(closed);
    }
    m_seen = devices;
    if (!enabled) {
        m_pending.clear();
        return {};
    }
    for (auto pending = m_pending.begin(); pending != m_pending.end();) {
        const AutoMirrorDevice* device = find(devices, *pending);
        pending = device == nullptr || !device->usb || !device->ready || m_closed.contains(*pending)
                      ? m_pending.erase(pending)
                      : std::next(pending);
    }
    for (const QString& serial : arrived) {
        if (!m_pending.contains(serial)) {
            m_pending.append(serial);
        }
    }
    QStringList open;
    for (auto pending = m_pending.begin(); pending != m_pending.end();) {
        const QString serial = *pending;
        const AutoMirrorDevice* device = find(devices, serial);
        if (device == nullptr || !device->usb || !device->ready || m_closed.contains(serial)) {
            pending = m_pending.erase(pending);
            continue;
        }
        if (busy.contains(serial) ||
            (!device->deviceId.isEmpty() && busy.contains(device->deviceId))) {
            pending = m_pending.erase(pending);
            continue;
        }
        if (device->deviceId.isEmpty()) {
            ++pending;
            continue;
        }
        open.append(serial);
        pending = m_pending.erase(pending);
    }
    return open;
}

void AutoMirror::noteClosed(const QString& serial)
{
    if (!serial.isEmpty()) {
        m_closed.insert(serial);
    }
}

}
