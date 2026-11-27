#pragma once

#include <gs/platform/Diagnostics.h>

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QTimer>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace gs::app {

[[nodiscard]] std::string describeStall(long long millis, bool still, std::uint32_t lastMessage,
                                        std::optional<bool> automationListening);

[[nodiscard]] std::string describeStackFrame(const platform::StackFrame& frame);

class UiStallProbe final : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT

public:
    using StackSource = std::function<std::vector<platform::StackFrame>()>;
    using Preparation = std::function<void()>;

    explicit UiStallProbe(QObject* parent = nullptr);
    ~UiStallProbe() override;

    void start();
    void stop();
    void setStackSource(StackSource source);
    void setPreparation(Preparation preparation);

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    static constexpr int kBeatIntervalMs = 200;
    static constexpr int kCheckIntervalMs = 100;
    static constexpr std::int64_t kStallAfterUs = 1'000'000;
    static constexpr std::int64_t kStillStalledAfterUs = 5'000'000;
    static constexpr std::size_t kStackFrames = 16;

    void beat();
    void watch(std::stop_token stop);
    void report(std::int64_t gapUs, bool still);

    QTimer m_beat;
    std::jthread m_preparing;
    std::jthread m_watchdog;
    std::atomic<std::int64_t> m_lastBeatUs{0};
    std::atomic<std::uint32_t> m_lastMessage{0};
    std::atomic<bool> m_running{false};
    std::atomic<std::uint32_t> m_thread{0};
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::mutex m_sourceMutex;
    StackSource m_stackSource;
    Preparation m_preparation;
};

}
