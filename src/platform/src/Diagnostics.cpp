#include "gs/platform/Diagnostics.h"

#include <windows.h>

#include <dbghelp.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::platform {

namespace {

constexpr std::size_t kMaxFrames = 64;
constexpr std::size_t kStackCopyLimit = 512 * 1024;
constexpr ULONG kThreadBasicInformation = 0;

struct ThreadBasicInformation {
    LONG exitStatus;
    void* tebBase;
    void* uniqueProcess;
    void* uniqueThread;
    ULONG_PTR affinityMask;
    LONG priority;
    LONG basePriority;
};

struct ThreadInformationBlock {
    void* exceptionList;
    void* stackBase;
};

using QueryThreadInformation = LONG(NTAPI*)(HANDLE, ULONG, void*, ULONG, ULONG*);

struct StackCopy {
    const std::byte* bytes = nullptr;
    std::uint64_t base = 0;
    std::size_t size = 0;
};

struct SuspendedStack {
    CONTEXT context{};
    std::size_t copied = 0;
};

std::vector<std::byte> g_stackCopy;
StackCopy g_copy;

std::mutex& walkMutex()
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

void reserveStackCopy() noexcept
{
    try {
        if (g_stackCopy.size() < kStackCopyLimit) {
            g_stackCopy.assign(kStackCopyLimit, std::byte{});
        }
    } catch (...) {
    }
}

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
    ::WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), text8.data(), size, nullptr,
                          nullptr);
    return text8;
}

QueryThreadInformation queryThreadInformation() noexcept
{
    static const QueryThreadInformation entry = [] {
        const HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
        if (ntdll == nullptr) {
            return static_cast<QueryThreadInformation>(nullptr);
        }
        return reinterpret_cast<QueryThreadInformation>(
            reinterpret_cast<void*>(::GetProcAddress(ntdll, "NtQueryInformationThread")));
    }();
    return entry;
}

std::uint64_t stackBaseOf(HANDLE thread) noexcept
{
    const QueryThreadInformation query = queryThreadInformation();
    if (query == nullptr) {
        return 0;
    }
    ThreadBasicInformation basic{};
    if (query(thread, kThreadBasicInformation, &basic, sizeof(basic), nullptr) < 0 || basic.tebBase == nullptr) {
        return 0;
    }
    ThreadInformationBlock tib{};
    SIZE_T read = 0;
    if (::ReadProcessMemory(::GetCurrentProcess(), basic.tebBase, &tib, sizeof(tib), &read) == FALSE ||
        read != sizeof(tib)) {
        return 0;
    }
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(tib.stackBase));
}

std::uint64_t stackPointerOf(const CONTEXT& context) noexcept
{
#if defined(_M_ARM64)
    return context.Sp;
#else
    return context.Rsp;
#endif
}

std::size_t copyStack(std::uint64_t stackPointer, std::uint64_t stackBase) noexcept
{
    g_copy = StackCopy{};
    if (stackPointer == 0 || g_stackCopy.empty()) {
        return 0;
    }
    const std::uint64_t top = stackBase > stackPointer ? stackBase : stackPointer + kStackCopyLimit;
    std::size_t size = static_cast<std::size_t>(top - stackPointer);
    if (size > g_stackCopy.size()) {
        size = g_stackCopy.size();
    }
    SIZE_T read = 0;
    if (::ReadProcessMemory(::GetCurrentProcess(), reinterpret_cast<LPCVOID>(stackPointer), g_stackCopy.data(), size,
                            &read) == FALSE ||
        read == 0) {
        return 0;
    }
    g_copy = StackCopy{g_stackCopy.data(), stackPointer, read};
    return read;
}

SuspendedStack suspendAndCopy(HANDLE thread, std::uint64_t stackBase) noexcept
{
    SuspendedStack stack;
    if (::SuspendThread(thread) == static_cast<DWORD>(-1)) {
        return stack;
    }
    stack.context.ContextFlags = CONTEXT_FULL;
    if (::GetThreadContext(thread, &stack.context) != FALSE) {
        stack.copied = copyStack(stackPointerOf(stack.context), stackBase);
    }
    if (::ResumeThread(thread) == static_cast<DWORD>(-1)) {
        return SuspendedStack{};
    }
    return stack;
}

BOOL WINAPI readMemory(HANDLE process, DWORD64 address, PVOID buffer, DWORD size, LPDWORD read) noexcept
{
    if (read != nullptr) {
        *read = 0;
    }
    if (g_copy.bytes != nullptr && address >= g_copy.base && address - g_copy.base + size <= g_copy.size) {
        std::memcpy(buffer, g_copy.bytes + (address - g_copy.base), size);
        if (read != nullptr) {
            *read = size;
        }
        return TRUE;
    }
    SIZE_T got = 0;
    if (::ReadProcessMemory(process, reinterpret_cast<LPCVOID>(address), buffer, size, &got) == FALSE) {
        return FALSE;
    }
    if (read != nullptr) {
        *read = static_cast<DWORD>(got);
    }
    return TRUE;
}

std::wstring modulePath(HMODULE module)
{
    std::wstring path(64, L'\0');
    for (;;) {
        const DWORD length = ::GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) {
            return {};
        }
        if (static_cast<std::size_t>(length) < path.size()) {
            path.resize(length);
            return path;
        }
        if (path.size() >= 32'768) {
            return {};
        }
        path.resize(path.size() * 2);
    }
}

std::string moduleAt(std::uintptr_t address, std::uint64_t& offset)
{
    offset = 0;
    HMODULE module = nullptr;
    if (::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                             reinterpret_cast<LPCWSTR>(address), &module) == FALSE) {
        return {};
    }
    const std::wstring path = modulePath(module);
    if (path.empty()) {
        return {};
    }
    offset = address - reinterpret_cast<std::uintptr_t>(module);
    const std::wstring_view full(path.data(), path.size());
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

std::size_t walkStack(HANDLE thread, const CONTEXT& context,
                      std::array<std::uint64_t, kMaxFrames>& addresses) noexcept
{
    CONTEXT copy = context;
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
        if (::StackWalk64(kMachine, ::GetCurrentProcess(), thread, &frame, &copy, &readMemory,
                          SymFunctionTableAccess64, SymGetModuleBase64, nullptr) == FALSE) {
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
    const std::lock_guard lock(walkMutex());
    reserveStackCopy();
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
    const std::lock_guard lock(walkMutex());
    if (!symbolsReady()) {
        return frames;
    }
    reserveStackCopy();
    if (g_stackCopy.size() < kStackCopyLimit) {
        return frames;
    }
    const ThreadHandle thread(
        ::OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, threadId));
    if (thread.get() == nullptr) {
        return frames;
    }
    const std::uint64_t stackBase = stackBaseOf(thread.get());
    const SuspendedStack suspended = suspendAndCopy(thread.get(), stackBase);

    std::array<std::uint64_t, kMaxFrames> addresses{};
    const std::size_t count = suspended.copied != 0 ? walkStack(thread.get(), suspended.context, addresses) : 0;
    g_copy = StackCopy{};
    frames.reserve(count < limit ? count : limit);
    for (std::size_t i = 0; i < count && frames.size() < limit; ++i) {
        StackFrame entry;
        entry.address = addresses[i];
        entry.module = moduleAt(static_cast<std::uintptr_t>(addresses[i]), entry.moduleOffset);
        entry.symbol = symbolAt(addresses[i], entry.symbolOffset);
        frames.push_back(std::move(entry));
    }
    return frames;
}

}
