#include "UiStallProbe.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QStringList>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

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
