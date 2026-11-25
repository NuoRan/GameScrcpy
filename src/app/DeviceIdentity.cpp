#include "DeviceIdentity.h"

#include <QString>

#include <cstdint>
#include <map>

namespace gs::app {

QString rowSourceName(RowSource source) noexcept
{
    switch (source) {
    case RowSource::Adb:
        return QStringLiteral("adb");
    case RowSource::Aoa:
        return QStringLiteral("aoa");
    case RowSource::Capture:
        return QStringLiteral("capture");
    case RowSource::Provided:
        return QStringLiteral("touch-box");
    case RowSource::Transported:
        return QStringLiteral("transport");
    case RowSource::Demo:
        return QStringLiteral("demo");
    case RowSource::AppDisplay:
        return QStringLiteral("app-display");
    }
    return {};
}

QString settingsSerialOf(const DeviceRef& ref) noexcept
{
    return ref.usbSerial.isEmpty() ? ref.serial : ref.usbSerial;
}

QString deviceIdFor(const settings::DeviceMap& devices, const DeviceRef& ref, const std::map<QString, QString>& known)
{
    if (const auto found = known.find(ref.serial); found != known.end()) {
        return found->second;
    }
    const std::string id = settings::deviceIdForUsbSerial(devices, settingsSerialOf(ref).toStdString());
    return id.empty() ? ref.serial : QString::fromStdString(id);
}

}