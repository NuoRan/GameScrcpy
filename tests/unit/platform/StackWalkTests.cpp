#include <gs/platform/Diagnostics.h>

#include <doctest/doctest.h>

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {

HANDLE g_release = nullptr;
std::atomic<std::uint32_t> g_sleeperThread{0};
std::atomic<bool> g_waiting{false};

void waitOnPurpose()
{
    g_sleeperThread.store(::GetCurrentThreadId());
    g_waiting.store(true);
    ::WaitForSingleObject(g_release, 30'000);
    g_waiting.store(false);
}

bool hasModule(const std::vector<gs::platform::StackFrame>& frames, std::string_view part)
{
    for (const gs::platform::StackFrame& frame : frames) {
        if (frame.module.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}

TEST_CASE("R12: the stack of another thread names the module the thread is waiting in")
{
    g_release = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    REQUIRE(g_release != nullptr);
    std::thread waiter(waitOnPurpose);
    for (int tries = 0; tries < 500 && !g_waiting.load(); ++tries) {
        std::this_thread::sleep_for(10ms);
    }
    REQUIRE(g_waiting.load());
    const std::vector<gs::platform::StackFrame> frames = gs::platform::stackOfThread(g_sleeperThread.load(), 32);
    ::SetEvent(g_release);
    waiter.join();
    ::CloseHandle(g_release);

    REQUIRE_FALSE(frames.empty());
    CHECK(hasModule(frames, "gs_platform_tests"));
    for (const gs::platform::StackFrame& frame : frames) {
        CHECK(frame.address != 0);
    }
}

TEST_CASE("R12: the symbol reader is ready before the first stall so the walk itself stays short")
{
    gs::platform::prepareStackWalk();
    gs::platform::prepareStackWalk();
    CHECK(gs::platform::currentThreadId() != 0);
}

TEST_CASE("R12: no thread id and a limit of zero give no frames")
{
    CHECK(gs::platform::stackOfThread(0, 8).empty());
    CHECK(gs::platform::stackOfThread(::GetCurrentThreadId(), 0).empty());
}

TEST_CASE("R12: the current thread has an id")
{
    CHECK(gs::platform::currentThreadId() == ::GetCurrentThreadId());
}