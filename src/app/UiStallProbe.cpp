#include "UiStallProbe.h"

#include <QCoreApplication>

#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace gs::app {

namespace {

std::int64_t nowUs() noexcept
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

}

UiStallProbe::UiStallProbe(QObject* parent) : QObject(parent)
{
    m_beat.setInterval(kBeatIntervalMs); // source-rule-allow R9: the heartbeat is what the stall probe measures
    m_beat.setTimerType(Qt::CoarseTimer);
    connect(&m_beat, &QTimer::timeout, this, &UiStallProbe::beat);
}

UiStallProbe::~UiStallProbe()
{
    stop();
}

void UiStallProbe::start()
{
    if (m_running.exchange(true)) {
        return;
    }
    if (QCoreApplication* application = QCoreApplication::instance(); application != nullptr) {
        application->installNativeEventFilter(this);
    }
    m_beat.start();
    m_watchdog = std::jthread([this](std::stop_token stop) { watch(std::move(stop)); });
}

void UiStallProbe::stop()
{
    if (!m_running.exchange(false)) {
        return;
    }
    m_beat.stop();
    if (QCoreApplication* application = QCoreApplication::instance(); application != nullptr) {
        application->removeNativeEventFilter(this);
    }
    m_watchdog.request_stop();
    m_wake.notify_all();
    if (m_watchdog.joinable()) {
        m_watchdog.join();
    }
}

bool UiStallProbe::nativeEventFilter(const QByteArray&, void* message, qintptr*)
{
#if defined(_WIN32)
    if (message != nullptr && m_running.load(std::memory_order_relaxed)) {
        const auto* native = static_cast<const MSG*>(message);
        m_lastMessage.store(static_cast<std::uint32_t>(native->message), std::memory_order_relaxed);
    }
#else
    (void)message;
#endif
    return false;
}

void UiStallProbe::beat()
{
    m_lastBeatUs.store(nowUs(), std::memory_order_relaxed);
}

void UiStallProbe::watch(std::stop_token stop)
{
    std::unique_lock lock(m_mutex);
    int stage = 0;
    while (!stop.stop_requested()) {
        m_wake.wait_for(lock, stop, std::chrono::milliseconds(kCheckIntervalMs), [] { return false; });
        if (stop.stop_requested()) {
            return;
        }
        const std::int64_t last = m_lastBeatUs.load(std::memory_order_relaxed);
        if (last <= 0) {
            continue;
        }
        const std::int64_t gap = nowUs() - last;
        if (gap >= kStillStalledAfterUs && stage < 2) {
            stage = 2;
            report(gap, true);
        } else if (gap >= kStallAfterUs && stage < 1) {
            stage = 1;
            report(gap, false);
        } else if (gap < kStallAfterUs) {
            stage = 0;
        }
    }
}

void UiStallProbe::report(std::int64_t gapUs, bool still)
{
    const auto millis = static_cast<long long>(gapUs / 1000);
    const std::uint32_t message = m_lastMessage.load(std::memory_order_relaxed);
    if (message == 0) {
        if (still) {
            qWarning("the interface thread is still stalled after %lld ms; no window message has been seen yet",
                     millis);
        } else {
            qWarning("the interface thread has not answered for %lld ms; no window message has been seen yet",
                     millis);
        }
        return;
    }
    if (still) {
        qWarning("the interface thread is still stalled after %lld ms; the last window message was 0x%04x", millis,
                 message);
    } else {
        qWarning("the interface thread has not answered for %lld ms; the last window message was 0x%04x", millis,
                 message);
    }
}

}
