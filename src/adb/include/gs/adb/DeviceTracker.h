#pragma once

#include "gs/adb/DeviceList.h"
#include "gs/adb/AdbClient.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>
#include <vector>

namespace gs::adb {

struct TrackerUpdate {
    bool serverAvailable = false;
    std::vector<DeviceEntry> devices;
    std::optional<AdbError> problem;
};

class DeviceTracker
{
public:
    using Callback = std::function<void(const TrackerUpdate&)>;

    static constexpr std::chrono::milliseconds kMinBackoff{250};
    static constexpr std::chrono::milliseconds kMaxBackoff{2000};

    DeviceTracker(std::uint16_t port, Callback callback);
    ~DeviceTracker();

    DeviceTracker(const DeviceTracker&) = delete;
    DeviceTracker& operator=(const DeviceTracker&) = delete;

private:
    struct FollowResult {
        bool served = false;
        std::optional<AdbError> problem;
    };

    void run(const std::stop_token& stop);
    FollowResult follow(const std::stop_token& stop);
    void report(TrackerUpdate update);

    std::uint16_t m_port;
    Callback m_callback;
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::optional<bool> m_lastAvailable;
    std::optional<AdbError> m_lastProblem;
    std::jthread m_thread;
};

}
