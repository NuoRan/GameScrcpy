#include <gs/platform/Diagnostics.h>

#include <doctest/doctest.h>

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {

HANDLE g_release = nullptr;
HANDLE g_locked = nullptr;
HANDLE g_unlocked = nullptr;
HANDLE g_hold = nullptr;
std::atomic<std::uint32_t> g_sleeperThread{0};
std::atomic<std::uint32_t> g_heapHolderThread{0};
std::atomic<bool> g_waiting{false};
std::atomic<bool> g_heapUnlocked{false};

void waitOnPurpose()
{
    g_sleeperThread.store(::GetCurrentThreadId());
    g_waiting.store(true);
    ::WaitForSingleObject(g_release, 30'000);
    g_waiting.store(false);
}

void holdHeapForAMoment()
{
    g_heapHolderThread.store(::GetCurrentThreadId());
    ::HeapLock(::GetProcessHeap());
    ::SetEvent(g_locked);
    ::WaitForSingleObject(g_hold, 1'000);
    g_heapUnlocked.store(::HeapUnlock(::GetProcessHeap()) != FALSE);
    ::SetEvent(g_unlocked);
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
    while (!g_waiting.load()) {
        std::this_thread::sleep_for(10ms);
    }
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

TEST_CASE("R12: prewarming the symbol reader twice is harmless and the walked stack carries frames")
{
    gs::platform::prepareStackWalk();
    gs::platform::prepareStackWalk();
    CHECK(gs::platform::currentThreadId() == ::GetCurrentThreadId());
    const std::vector<gs::platform::StackFrame> frames =
        gs::platform::stackOfThread(gs::platform::currentThreadId(), 8);
    REQUIRE_FALSE(frames.empty());
    CHECK(hasModule(frames, "gs_platform_tests"));
}

TEST_CASE("R12: no thread id and a limit of zero give no frames")
{
    CHECK(gs::platform::stackOfThread(0, 8).empty());
    CHECK(gs::platform::stackOfThread(::GetCurrentThreadId(), 0).empty());
}

TEST_CASE("R12: a thread that holds the process heap lock is walked and left running")
{
    g_locked = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_unlocked = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_hold = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    REQUIRE(g_locked != nullptr);
    REQUIRE(g_unlocked != nullptr);
    REQUIRE(g_hold != nullptr);
    g_heapUnlocked.store(false);
    gs::platform::prepareStackWalk();
    static_cast<void>(gs::platform::stackOfThread(::GetCurrentThreadId(), 8));

    std::thread holder(holdHeapForAMoment);
    REQUIRE(::WaitForSingleObject(g_locked, 10'000) == WAIT_OBJECT_0);

    const auto walked = std::make_shared<std::promise<std::vector<gs::platform::StackFrame>>>();
    std::future<std::vector<gs::platform::StackFrame>> frames = walked->get_future();
    std::thread walker([walked] {
        try {
            walked->set_value(gs::platform::stackOfThread(g_heapHolderThread.load(), 16));
        } catch (...) {
            walked->set_exception(std::current_exception());
        }
    });

    const std::future_status status = frames.wait_for(20s);
    const DWORD unlocked = ::WaitForSingleObject(g_unlocked, 30'000);
    walker.join();
    holder.join();
    ::CloseHandle(g_locked);
    ::CloseHandle(g_unlocked);
    ::CloseHandle(g_hold);

    REQUIRE(unlocked == WAIT_OBJECT_0);
    CHECK(g_heapUnlocked.load());
    REQUIRE(status == std::future_status::ready);
    const std::vector<gs::platform::StackFrame> stack = frames.get();
    REQUIRE_FALSE(stack.empty());
    CHECK(hasModule(stack, "gs_platform_tests"));
}
