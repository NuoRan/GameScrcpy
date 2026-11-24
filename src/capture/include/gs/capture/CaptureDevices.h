#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace gs::capture {

enum class CaptureBus : std::uint8_t { Usb, Pci, Software, Root, Other };

enum class CaptureCategory : std::uint8_t { VideoCamera, Capture, Unknown };

struct CaptureDeviceInfo {
    std::wstring link;
    std::string name;
    std::wstring container;
    std::wstring instance;
    bool panelLocated = false;
    bool removable = true;
    bool virtualCamera = false;
    CaptureCategory category = CaptureCategory::Unknown;

    friend bool operator==(const CaptureDeviceInfo&, const CaptureDeviceInfo&) = default;
};

struct CaptureDeviceList {
    std::vector<CaptureDeviceInfo> devices;
    std::string problem;
};

[[nodiscard]] CaptureBus captureBusOf(std::wstring_view instanceId) noexcept;
[[nodiscard]] bool hardwareCaptureDevice(std::wstring_view instanceId, bool virtualCamera) noexcept;
[[nodiscard]] bool builtInCamera(const CaptureDeviceInfo& device) noexcept;
[[nodiscard]] std::string shortHash(std::wstring_view text);
[[nodiscard]] CaptureDeviceList listCaptureDevices();

class DeviceWatcher
{
public:
    using Changed = std::function<void()>;

    explicit DeviceWatcher(Changed changed);
    ~DeviceWatcher();
    DeviceWatcher(const DeviceWatcher&) = delete;
    DeviceWatcher& operator=(const DeviceWatcher&) = delete;

    [[nodiscard]] bool started() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}
