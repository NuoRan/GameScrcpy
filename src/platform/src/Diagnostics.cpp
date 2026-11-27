#include "gs/platform/Diagnostics.h"

#include <windows.h>

#include <dbghelp.h>

#include <array>
#include <mutex>
#include <string_view>
#include <utility>

namespace gs::platform {

namespace {

constexpr std::size_t kMaxFrames = 64;

std::string utf8Of(std::wstring_view text)
{
    if (text.empty()) {
        return {};
    }
    const int size =
        ::WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string text8(static_cast<std::size_t>(size), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), text8.data(), size, nullptr, nullptr);
    return text8;
}

std::mutex& symbolMutex()
{
    static std::mutex mutex;
    return mutex;
}

bool symbolsReady()
{
    static const bool ready = [] {
        const HANDLE process = ::GetCurrentProcess();
        ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS |
                        SYMOPT_IGNORE_NT_SYMPATH);
        return ::SymInitializeW(process, nullptr, TRUE) != FALSE;
    }();
    return ready;
}

std::string moduleAt(std::uintptr_t address, std::uint64_t& offset)
{
    offset = 0;
    HMODULE module = nullptr;
    if (::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                             reinterpret_cast<LPCWSTR>(address), &module) == FALSE) {
        return {};
    }
    std::array<wchar_t, MAX_PATH> path{};
    const DWORD length = ::GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || static_cast<std::size_t>(length) >= path.size()) {
        return {};
    }
    offset = address - reinterpret_cast<std::uintptr_t>(module);
    const std::wstring_view full(path.data(), length);
    return utf8Of(full.substr(full.find_last_of(L"\\/") + 1));
}

std::string symbolAt(std::uint64_t address, std::uint64_t& offset)
{
    offset = 0;
    SYMBOL_INFO_PACKAGEW package{};
    package.si.SizeOfStruct = sizeof(SYMBOL_INFOW);
    package.si.MaxNameLen = MAX_SYM_NAME;
    DWORD64 displacement = 0;
    if (::SymFromAddrW(::GetCurrentProcess(), address, &displacement, &package.si) == FALSE ||
        package.si.NameLen == 0) {
        return {};
    }
    offset = displacement;
    return utf8Of(std::wstring_view(package.si.Name, package.si.NameLen));
}

class ThreadHandle
{
public:
    explicit ThreadHandle(HANDLE handle) noexcept : m_handle(handle) {}
    ~ThreadHandle()
    {
        if (m_handle != nullptr) {
            ::CloseHandle(m_handle);
        }
    }
    ThreadHandle(const ThreadHandle&) = delete;
    ThreadHandle& operator=(const ThreadHandle&) = delete;

    [[nodiscard]] HANDLE get() const noexcept { return m_handle; }

private:
    HANDLE m_handle;
};

std::size_t walkStack(HANDLE thread, std::array<std::uint64_t, kMaxFrames>& addresses) noexcept
{
    CONTEXT context{};
    context.ContextFlags = CONTEXT_FULL;
    if (::GetThreadContext(thread, &context) == FALSE) {
        return 0;
    }
    STACKFRAME64 frame{};
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Mode = AddrModeFlat;
#if defined(_M_ARM64)
    constexpr DWORD kMachine = IMAGE_FILE_MACHINE_ARM64;
    frame.AddrPC.Offset = context.Pc;
    frame.AddrFrame.Offset = context.Fp;
    frame.AddrStack.Offset = context.Sp;
#else
    constexpr DWORD kMachine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = context.Rip;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrStack.Offset = context.Rsp;
#endif
    std::size_t count = 0;
    while (count < addresses.size()) {
        if (::StackWalk64(kMachine, ::GetCurrentProcess(), thread, &frame, &context, nullptr, SymFunctionTableAccess64,
                          SymGetModuleBase64, nullptr) == FALSE) {
            break;
        }
        if (frame.AddrPC.Offset == 0) {
            break;
        }
        addresses[count++] = frame.AddrPC.Offset;
    }
    return count;
}

}

std::uint32_t currentThreadId() noexcept
{
    return ::GetCurrentThreadId();
}

void prepareStackWalk() noexcept
{
    const std::lock_guard lock(symbolMutex());
    if (symbolsReady()) {
        static_cast<void>(::SymRefreshModuleList(::GetCurrentProcess()));
    }
}

std::vector<StackFrame> stackOfThread(std::uint32_t threadId, std::size_t limit)
{
    std::vector<StackFrame> frames;
    if (limit == 0) {
        return frames;
    }
    {
        const std::lock_guard lock(symbolMutex());
        if (!symbolsReady()) {
            return frames;
        }
    }
    std::array<std::uint64_t, kMaxFrames> addresses{};
    std::size_t count = 0;
    {
        const ThreadHandle thread(
            ::OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, threadId));
        if (thread.get() == nullptr) {
            return frames;
        }
        if (::SuspendThread(thread.get()) == static_cast<DWORD>(-1)) {
            return frames;
        }
        count = walkStack(thread.get(), addresses);
        ::ResumeThread(thread.get());
    }

    const std::lock_guard lock(symbolMutex());
    frames.reserve(count < limit ? count : limit);
    for (std::size_t i = 0; i < count && frames.size() < limit; ++i) {
        StackFrame entry;
        entry.address = addresses[i];
        entry.module = moduleAt(static_cast<std::uintptr_t>(addresses[i]), entry.moduleOffset);
        if (symbolsReady()) {
            entry.symbol = symbolAt(addresses[i], entry.symbolOffset);
        }
        frames.push_back(std::move(entry));
    }
    return frames;
}

}