#include "gs/adb/DeviceTracker.h"

#include "HostProtocol.h"

#include <algorithm>
#include <utility>

namespace gs::adb {

DeviceTracker::DeviceTracker(std::uint16_t port, Callback callback)
    : m_port(port), m_callback(std::move(callback)), m_thread([this](std::stop_token stop) { run(stop); })
{
}

DeviceTracker::~DeviceTracker()
{
    m_thread.request_stop();
    m_thread.join();
}

void DeviceTracker::run(const std::stop_token& stop)
{
    std::chrono::milliseconds backoff = kMinBackoff;
    while (!stop.stop_requested()) {
        FollowResult followed = follow(stop);
        if (stop.stop_requested()) {
            break;
        }
        if (followed.served) {
            backoff = kMinBackoff;
        }
        TrackerUpdate update;
        update.problem = std::move(followed.problem);
        report(std::move(update));
        std::unique_lock lock(m_mutex);
        m_wake.wait_for(lock, stop, backoff, [] { return false; });
        backoff = std::min(backoff * 2, kMaxBackoff);
    }
}

DeviceTracker::FollowResult DeviceTracker::follow(const std::stop_token& stop)
{
    AdbResult<detail::TcpStream> stream = detail::connectServer(m_port, std::chrono::milliseconds::zero());
    if (!stream) {
        return {.served = false, .problem = std::move(stream.error())};
    }
    const std::stop_callback interrupt(stop, [&stream]() noexcept { stream->interrupt(); });
    if (AdbResult<void> tracked = detail::request(*stream, "host:track-devices-l"); !tracked) {
        return {.served = false, .problem = std::move(tracked.error())};
    }
    for (;;) {
        AdbResult<std::string> list = detail::readLengthPrefixed(*stream);
        if (!list) {
            return {.served = true, .problem = std::move(list.error())};
        }
        report(TrackerUpdate{.serverAvailable = true, .devices = parseDeviceList(*list), .problem = std::nullopt});
    }
}

void DeviceTracker::report(TrackerUpdate update)
{
    if (!update.serverAvailable && m_lastAvailable.has_value() && !*m_lastAvailable) {
        const bool sameProblem = m_lastProblem.has_value() == update.problem.has_value() &&
                                 (!update.problem || (m_lastProblem->kind == update.problem->kind &&
                                                      m_lastProblem->message == update.problem->message));
        if (sameProblem) {
            return;
        }
    }
    m_lastAvailable = update.serverAvailable;
    m_lastProblem = update.problem;
    m_callback(update);
}

}
