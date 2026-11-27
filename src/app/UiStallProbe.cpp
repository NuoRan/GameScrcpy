#include "UiStallProbe.h"

#include <gs/platform/Accessibility.h>

#include <QCoreApplication>
#include <QDebug>
#include <QString>

#include <format>
#include <utility>

#if defined(_WIN32)
#include <windows.h>

#include <objbase.h>
#endif

namespace gs::app {

namespace {

std::int64_t nowUs() noexcept
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

#if defined(_WIN32)
class ComApartment
{
public:
    ComApartment() noexcept : m_owned(::CoInitializeEx(nullptr, COINIT_MULTITHREADED) == S_OK) {}
    ~ComApartment()
    {
        if (m_owned) {
            ::CoUninitialize();
        }
    }
    ComApartment(const ComApartment&) = delete;
    ComApartment& operator=(const ComApartment&) = delete;

private:
    bool m_owned;
};
#endif

}

std::string describeStall(long long millis, bool still, std::uint32_t lastMessage,
                          std::optional<bool> automationListening)
{
    std::string text = still ? std::format("the interface thread is still stalled after {} ms", millis)
                             : std::format("the interface thread has not answered for {} ms", millis);
    if (lastMessage == 0) {
        text += "; no window message has been seen yet";
    } else {
        text += std::format("; the last window message was 0x{:04x}", lastMessage);
    }
    text += automationListening.has_value()
                ? (*automationListening ? "; a UI automation client is listening"
                                        : "; no UI automation client is listening")
                : "; whether a UI automation client is listening could not be read";
    return text;
}

std::string describeStackFrame(const platform::StackFrame& frame)
{
    std::string text = frame.module.empty() ? std::format("0x{:x}", frame.address)
                                            : std::format("{}+0x{:x}", frame.module, frame.moduleOffset);
    if (!frame.symbol.empty()) {
        text += ' ';
        text += frame.symbol;
        if (frame.symbolOffset != 0) {
            text += std::format("+0x{:x}", frame.symbolOffset);
        }
    }
    return text;
}

UiStallProbe::UiStallProbe(QObject* parent) : QObject(parent)
{
    m_beat.setInterval(kBeatIntervalMs); // source-rule-allow R9: the heartbeat is what the stall probe measures
    m_beat.setTimerType(Qt::CoarseTimer);
    connect(&m_beat, &QTimer::timeout, this, &UiStallProbe::beat);
    m_stackSource = [this] {
        return platform::stackOfThread(m_thread.load(std::memory_order_relaxed), kStackFrames);
    };
    m_preparation = [] { platform::prepareStackWalk(); };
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
    m_thread.store(platform::currentThreadId(), std::memory_order_relaxed);
    if (QCoreApplication* application = QCoreApplication::instance(); application != nullptr) {
        application->installNativeEventFilter(this);
    }
    m_beat.start();
    if (m_preparation) {
        m_preparing = std::jthread(m_preparation);
    }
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
    if (m_preparing.joinable()) {
        m_preparing.join();
    }
}

void UiStallProbe::setStackSource(StackSource source)
{
    const std::lock_guard lock(m_sourceMutex);
    m_stackSource = std::move(source);
}

void UiStallProbe::setPreparation(Preparation preparation)
{
    m_preparation = std::move(preparation);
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
#if defined(_WIN32)
    const ComApartment com;
#endif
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
    qWarning().noquote() << QString::fromStdString(describeStall(
        static_cast<long long>(gapUs / 1000), still, m_lastMessage.load(std::memory_order_relaxed),
        platform::uiAutomationClientsListening()));
    if (!still) {
        return;
    }
    StackSource source;
    {
        const std::lock_guard lock(m_sourceMutex);
        source = m_stackSource;
    }
    const std::vector<platform::StackFrame> stack = source ? source() : std::vector<platform::StackFrame>();
    if (stack.empty()) {
        qWarning("the stack of the interface thread could not be read");
        return;
    }
    qWarning("the stack of the interface thread:");
    for (const platform::StackFrame& frame : stack) {
        qWarning().noquote() << QString::fromStdString("  " + describeStackFrame(frame));
    }
}

}
