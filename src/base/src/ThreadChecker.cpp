#include "gs/base/ThreadChecker.h"

#include "gs/base/Log.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string_view>

namespace gs::detail {

namespace {

std::atomic<ThreadCheckFailureHandler> g_handler{nullptr};

#if defined(NDEBUG)
constexpr std::size_t kMostReportedSites = 64;
std::array<std::string_view, kMostReportedSites> g_reportedSites{};
std::mutex g_reportedMutex;

bool firstReportFrom(std::string_view site) noexcept
{
    const std::scoped_lock lock(g_reportedMutex);
    for (const std::string_view reported : g_reportedSites) {
        if (!reported.empty() && reported == site) {
            return false;
        }
    }
    for (std::string_view& reported : g_reportedSites) {
        if (reported.empty()) {
            reported = site;
            return true;
        }
    }
    return false;
}
#endif

}

void threadCheckFailed(const char* file, int line) noexcept
{
    if (const ThreadCheckFailureHandler handler = g_handler.load(std::memory_order_acquire)) {
        handler(file, line);
        return;
    }
#if defined(NDEBUG)
    if (firstReportFrom(file)) {
        log::error("thread", "{}: called on a thread that does not own the object", file);
    }
#else
    std::fprintf(stderr, "%s(%d): called on a thread that does not own the object\n", file, line);
    std::abort();
#endif
}

ThreadCheckFailureHandler setThreadCheckFailureHandler(ThreadCheckFailureHandler handler) noexcept
{
    return g_handler.exchange(handler, std::memory_order_acq_rel);
}

}
