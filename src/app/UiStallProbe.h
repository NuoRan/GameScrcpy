#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QTimer>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <stop_token>
#include <thread>

namespace gs::app {

class UiStallProbe final : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT

public:
    explicit UiStallProbe(QObject* parent = nullptr);
    ~UiStallProbe() override;

    void start();
    void stop();

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    static constexpr int kBeatIntervalMs = 200;
    static constexpr int kCheckIntervalMs = 100;
    static constexpr std::int64_t kStallAfterUs = 1'000'000;
    static constexpr std::int64_t kStillStalledAfterUs = 5'000'000;

    void beat();
    void watch(std::stop_token stop);
    void report(std::int64_t gapUs, bool still);

    QTimer m_beat;
    std::jthread m_watchdog;
    std::atomic<std::int64_t> m_lastBeatUs{0};
    std::atomic<std::uint32_t> m_lastMessage{0};
    std::atomic<bool> m_running{false};
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
};

}
