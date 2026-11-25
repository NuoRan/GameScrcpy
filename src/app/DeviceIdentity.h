#pragma once

#include "Settings.h"

#include <QString>

#include <cstdint>
#include <map>
#include <string>

namespace gs::app {

enum class RowSource : std::uint8_t { Adb, Aoa, Capture, Provided, Transported, Demo, AppDisplay };

[[nodiscard]] QString rowSourceName(RowSource source) noexcept;

struct DeviceRef {
    RowSource source = RowSource::Adb;
    QString serial;
    QString usbSerial;
};

[[nodiscard]] QString settingsSerialOf(const DeviceRef& ref) noexcept;
[[nodiscard]] QString deviceIdFor(const settings::DeviceMap& devices, const DeviceRef& ref,
                                  const std::map<QString, QString>& known);

}