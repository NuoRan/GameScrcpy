#include "UiStallProbe.h"

#include <gs/platform/Diagnostics.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QStringList>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using gs::app::UiStallProbe;

namespace {

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

std::mutex g_messagesMutex;
QStringList g_messages;

void collectWarnings(QtMsgType type, const QMessageLogContext&, const QString& text)
{
    if (type != QtWarningMsg) {
        return;
    }
    const std::lock_guard lock(g_messagesMutex);
    g_messages.push_back(text);
}

bool warnedAbout(const QString& needle)
{
    const std::lock_guard lock(g_messagesMutex);
    return std::any_of(g_messages.begin(), g_messages.end(),
                       [&needle](const QString& text) { return text.contains(needle); });
}

bool spinUntil(const std::function<bool()>& done, std::chrono::milliseconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!done() && std::chrono::steady_clock::now() < deadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    QCoreApplication::processEvents();
    return done();
}

}

TEST_CASE("R10: an interface thread blocked for 1.5 s is reported by the stall probe")
{
    const Application application;
    {
        const std::lock_guard lock(g_messagesMutex);
        g_messages.clear();
    }
    const QtMessageHandler previous = qInstallMessageHandler(&collectWarnings);
    {
        UiStallProbe probe;
        probe.start();
        spinUntil([] { return false; }, 500ms);
        std::this_thread::sleep_for(1500ms);
        CHECK(spinUntil([] { return warnedAbout(QStringLiteral("has not answered")); }, 5s));
    }
    qInstallMessageHandler(previous);
    CHECK(warnedAbout(QStringLiteral("has not answered")));
}

TEST_CASE("R12: the probe watches from the start, while the stack reader is still being prepared")
{
    const Application application;
    {
        const std::lock_guard lock(g_messagesMutex);
        g_messages.clear();
    }
    std::promise<void> release;
    const std::shared_future<void> released = release.get_future().share();
    const QtMessageHandler previous = qInstallMessageHandler(&collectWarnings);
    {
        UiStallProbe probe;
        probe.setPreparation([released] { released.wait(); });
        probe.start();
        spinUntil([] { return false; }, 500ms);
        std::this_thread::sleep_for(1500ms);
        CHECK(spinUntil([] { return warnedAbout(QStringLiteral("has not answered")); }, 5s));
        release.set_value();
    }
    qInstallMessageHandler(previous);
}

TEST_CASE("R12: a probe stopped when the event loop ends says nothing while the rest of main shuts down")
{
    const Application application;
    {
        const std::lock_guard lock(g_messagesMutex);
        g_messages.clear();
    }
    const QtMessageHandler previous = qInstallMessageHandler(&collectWarnings);
    {
        UiStallProbe probe;
        probe.start();
        spinUntil([] { return false; }, 500ms);
        probe.stop();
        probe.stop();
        std::this_thread::sleep_for(1500ms);
        spinUntil([] { return false; }, 300ms);
    }
    qInstallMessageHandler(previous);
    CHECK_FALSE(warnedAbout(QStringLiteral("has not answered")));
    CHECK_FALSE(warnedAbout(QStringLiteral("still stalled")));
}

TEST_CASE("R12: a stall line names the last window message and whether a UI automation client is listening")
{
    using gs::app::describeStall;

    CHECK(describeStall(1043, false, 0x0113, false) ==
          "the interface thread has not answered for 1043 ms; the last window message was 0x0113; no UI automation "
          "client is listening");
    CHECK(describeStall(5088, true, 0x0047, true) ==
          "the interface thread is still stalled after 5088 ms; the last window message was 0x0047; a UI automation "
          "client is listening");
    CHECK(describeStall(1200, false, 0, true) ==
          "the interface thread has not answered for 1200 ms; no window message has been seen yet; a UI automation "
          "client is listening");
    CHECK(describeStall(6000, true, 0, false) ==
          "the interface thread is still stalled after 6000 ms; no window message has been seen yet; no UI automation "
          "client is listening");
    CHECK(describeStall(1043, false, 0x0113, std::nullopt) ==
          "the interface thread has not answered for 1043 ms; the last window message was 0x0113; whether a UI "
          "automation client is listening could not be read");
    CHECK(describeStall(5088, true, 0, std::nullopt) ==
          "the interface thread is still stalled after 5088 ms; no window message has been seen yet; whether a UI "
          "automation client is listening could not be read");
}

TEST_CASE("R12: a stack line names the module and the offset, and the symbol when there is one")
{
    using gs::app::describeStackFrame;
    gs::platform::StackFrame frame;
    frame.module = "GameScrcpy.exe";
    frame.moduleOffset = 0x1a2b;
    CHECK(describeStackFrame(frame) == "GameScrcpy.exe+0x1a2b");

    frame.symbol = "gs::app::DeviceManager::quitFromMainWindow";
    CHECK(describeStackFrame(frame) == "GameScrcpy.exe+0x1a2b gs::app::DeviceManager::quitFromMainWindow");

    frame.symbolOffset = 0x1c;
    CHECK(describeStackFrame(frame) ==
          "GameScrcpy.exe+0x1a2b gs::app::DeviceManager::quitFromMainWindow+0x1c");

    gs::platform::StackFrame bare;
    bare.address = 0x7ff612345678ULL;
    CHECK(describeStackFrame(bare) == "0x7ff612345678");
}

TEST_CASE("R12: the stack of the interface thread is read once, on the second stage only")
{
    const Application application;
    {
        const std::lock_guard lock(g_messagesMutex);
        g_messages.clear();
    }
    std::atomic<int> reads{0};
    const QtMessageHandler previous = qInstallMessageHandler(&collectWarnings);
    {
        UiStallProbe probe;
        probe.setStackSource([&reads] {
            reads.fetch_add(1);
            gs::platform::StackFrame frame;
            frame.module = "GameScrcpy.exe";
            frame.moduleOffset = 0x1a2b;
            return std::vector<gs::platform::StackFrame>{frame};
        });
        probe.start();
        spinUntil([] { return false; }, 300ms);
        std::this_thread::sleep_for(1200ms);
        CHECK(spinUntil([] { return warnedAbout(QStringLiteral("has not answered")); }, 3s));
        CHECK(reads.load() == 0);
        CHECK_FALSE(warnedAbout(QStringLiteral("GameScrcpy.exe+0x1a2b")));
        std::this_thread::sleep_for(5600ms);
        CHECK(spinUntil([] { return warnedAbout(QStringLiteral("still stalled")); }, 3s));
        CHECK(spinUntil([] { return warnedAbout(QStringLiteral("GameScrcpy.exe+0x1a2b")); }, 3s));
        CHECK(reads.load() == 1);
    }
    qInstallMessageHandler(previous);
}
