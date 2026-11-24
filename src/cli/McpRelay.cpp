#include "McpRelay.h"

#include <gs/base/JsonNesting.h>
#include <gs/base/Reaper.h>
#include <gs/platform/PipeName.h>

#include <nlohmann/json.hpp>

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <format>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace gs::cli {

namespace {

using Json = nlohmann::json;

constexpr int kSuccess = 0;
constexpr int kProblems = 1;
constexpr int kUsage = 2;
constexpr DWORD kChunkBytes = 64 * 1024;
constexpr std::chrono::milliseconds kBusyBudget{1500};
constexpr std::size_t kMostLineBytes = std::size_t{32} << 20;
constexpr int kRefused = -32001;

struct Shared {
    std::mutex mutex;
    long long outstanding = 0;
    bool inputEnded = false;
};

class Event
{
public:
    Event()
        : m_handle(CreateEventW(nullptr, TRUE, FALSE, nullptr))
    {
    }
    ~Event()
    {
        if (m_handle != nullptr) {
            CloseHandle(m_handle);
        }
    }
    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    [[nodiscard]] HANDLE handle() const noexcept { return m_handle; }

private:
    HANDLE m_handle;
};

std::wstring pipePath()
{
    return L"\\\\.\\pipe\\" + gs::platform::mcpPipeName();
}

HANDLE connectTo(const std::wstring& path, DWORD& error)
{
    const auto deadline = std::chrono::steady_clock::now() + kBusyBudget;
    for (;;) {
        const HANDLE pipe = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                        FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            error = ERROR_SUCCESS;
            return pipe;
        }
        error = GetLastError();
        if (error != ERROR_PIPE_BUSY) {
            return INVALID_HANDLE_VALUE;
        }
        const auto left =
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
        if (left.count() <= 0) {
            return INVALID_HANDLE_VALUE;
        }
        if (WaitNamedPipeW(path.c_str(), static_cast<DWORD>(left.count())) == FALSE) {
            error = GetLastError();
            return INVALID_HANDLE_VALUE;
        }
    }
}

std::string systemSaid(DWORD error)
{
    wchar_t* text = nullptr;
    const DWORD length = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                            FORMAT_MESSAGE_IGNORE_INSERTS,
                                        nullptr, error, 0, reinterpret_cast<wchar_t*>(&text), 0, nullptr);
    std::wstring message;
    if (length > 0 && text != nullptr) {
        message.assign(text, length);
        LocalFree(text);
    }
    while (!message.empty() && (message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ')) {
        message.pop_back();
    }
    if (message.empty()) {
        return std::format("error {}", error);
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, message.data(), static_cast<int>(message.size()), nullptr, 0,
                                         nullptr, nullptr);
    std::string utf8(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, message.data(), static_cast<int>(message.size()), utf8.data(), size, nullptr,
                        nullptr);
    return utf8;
}

DWORD chunkOf(std::size_t size)
{
    return static_cast<DWORD>(std::min<std::size_t>(size, kChunkBytes));
}

bool writeAll(HANDLE handle, const char* data, std::size_t size)
{
    while (size > 0) {
        DWORD written = 0;
        if (WriteFile(handle, data, chunkOf(size), &written, nullptr) == FALSE || written == 0) {
            return false;
        }
        data += written;
        size -= written;
    }
    return true;
}

bool writePipe(HANDLE pipe, const Event& event, const char* data, std::size_t size)
{
    while (size > 0) {
        OVERLAPPED overlapped{};
        overlapped.hEvent = event.handle();
        DWORD written = 0;
        if (WriteFile(pipe, data, chunkOf(size), nullptr, &overlapped) == FALSE && GetLastError() != ERROR_IO_PENDING) {
            return false;
        }
        if (GetOverlappedResult(pipe, &overlapped, &written, TRUE) == FALSE || written == 0) {
            return false;
        }
        data += written;
        size -= written;
    }
    return true;
}

long long expectedReplies(std::string_view line)
{
    const Json message = Json::parse(line, nullptr, false);
    if (!message.is_object() || !message.contains("method")) {
        return 0;
    }
    if (message.contains("id")) {
        return 1;
    }
    const Json& method = message["method"];
    return method.is_string() && method.get_ref<const std::string&>() == "notifications/cancelled" ? -1 : 0;
}

class Replies
{
public:
    long long count(const char* data, std::size_t size)
    {
        long long answered = 0;
        for (std::size_t index = 0; index < size; ++index) {
            const char c = data[index];
            if (c != '\n') {
                if (m_head.size() < kSniffBytes) {
                    m_head += c;
                } else {
                    m_long = true;
                }
                continue;
            }
            answered += (m_long || answers(m_head)) ? 1 : 0;
            m_head.clear();
            m_long = false;
        }
        return answered;
    }

private:
    static constexpr std::size_t kSniffBytes = 4096;

    static bool answers(std::string_view line)
    {
        const Json message = Json::parse(line, nullptr, false);
        return !message.is_object() || !message.contains("method");
    }

    std::string m_head;
    bool m_long = false;
};

std::string refuseText(DWORD error, const std::wstring& pipe)
{
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, pipe.data(), static_cast<int>(pipe.size()), nullptr, 0, nullptr,
                                          nullptr);
    std::string name(bytes > 0 ? static_cast<std::size_t>(bytes) : 0, '\0');
    if (bytes > 0) {
        WideCharToMultiByte(CP_UTF8, 0, pipe.data(), static_cast<int>(pipe.size()), name.data(), bytes, nullptr,
                            nullptr);
    }
    const std::string said = systemSaid(error);
    if (error == ERROR_FILE_NOT_FOUND) {
        return std::format("no GameScrcpy AI connection at {} ({}). Either GameScrcpy is not running, or AI "
                           "connection (MCP) is off; turn on Settings > AI connection (MCP) > Allow AI to connect "
                           "through MCP, then start this server again from the same data directory.",
                           name, said);
    }
    if (error == ERROR_ACCESS_DENIED) {
        return std::format("GameScrcpy does not let this program use its AI connection at {} ({}). Start gs mcp as "
                           "the user who runs GameScrcpy.",
                           name, said);
    }
    if (error == ERROR_PIPE_BUSY) {
        return std::format("GameScrcpy's AI connection at {} was busy for {} ms and did not answer ({}); try again.",
                           name, kBusyBudget.count(), said);
    }
    return std::format("GameScrcpy's AI connection at {} cannot be opened ({}).", name, said);
}

void report(const std::string& text)
{
    std::cerr << "gs mcp: " << text << '\n';
}

int refuse(const std::string& reason)
{
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    std::string buffer;
    std::vector<char> chunk(kChunkBytes);
    for (;;) {
        for (std::size_t newline = buffer.find('\n'); newline != std::string::npos; newline = buffer.find('\n')) {
            const std::string line = buffer.substr(0, newline);
            buffer.erase(0, newline + 1);
            if (!jsonNestingWithin(line, kMostJsonNesting)) {
                continue;
            }
            const Json message = Json::parse(line, nullptr, false);
            if (message.is_object() && message.contains("method") && message.contains("id")) {
                const Json reply = {{"jsonrpc", "2.0"},
                                    {"id", message.at("id")},
                                    {"error", {{"code", kRefused}, {"message", reason}}}};
                const std::string text = reply.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n";
                static_cast<void>(writeAll(output, text.data(), text.size()));
                report(reason);
                return kProblems;
            }
        }
        DWORD read = 0;
        if (buffer.size() > kMostLineBytes ||
            ReadFile(input, chunk.data(), kChunkBytes, &read, nullptr) == FALSE || read == 0) {
            report(reason);
            return kProblems;
        }
        buffer.append(chunk.data(), read);
    }
}

void forward(HANDLE pipe, std::shared_ptr<Shared> shared)
{
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    const Event event;
    std::vector<char> chunk(kChunkBytes);
    std::string line;
    for (;;) {
        DWORD read = 0;
        if (ReadFile(input, chunk.data(), kChunkBytes, &read, nullptr) == FALSE || read == 0) {
            break;
        }
        long long expected = 0;
        for (DWORD index = 0; index < read; ++index) {
            const char c = chunk[index];
            if (c != '\n') {
                if (line.size() <= kMostLineBytes) {
                    line += c;
                }
                continue;
            }
            expected += expectedReplies(line);
            line.clear();
        }
        {
            const std::scoped_lock lock(shared->mutex);
            shared->outstanding += expected;
        }
        if (!writePipe(pipe, event, chunk.data(), read)) {
            break;
        }
    }
    bool done = false;
    {
        const std::scoped_lock lock(shared->mutex);
        shared->inputEnded = true;
        done = shared->outstanding <= 0;
    }
    if (done) {
        CancelIoEx(pipe, nullptr);
    }
}

int relay(HANDLE pipe)
{
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    auto shared = std::make_shared<Shared>();
    std::jthread reader(forward, pipe, shared);
    const struct Joins {
        std::jthread& thread;
        std::shared_ptr<Shared> shared;

        ~Joins()
        {
            if (!thread.joinable()) {
                return;
            }
            bool ended = false;
            {
                const std::scoped_lock lock(shared->mutex);
                ended = shared->inputEnded;
            }
            if (ended) {
                thread.join();
                return;
            }
            CancelSynchronousIo(thread.native_handle());
            gs::base::Reaper::shared().retireThread(thread, "the stdin reader of gs mcp");
        }
    } joins{reader, shared};
    const Event event;
    std::vector<char> chunk(kChunkBytes);
    Replies replies;
    for (;;) {
        OVERLAPPED overlapped{};
        overlapped.hEvent = event.handle();
        DWORD read = 0;
        if (ReadFile(pipe, chunk.data(), kChunkBytes, nullptr, &overlapped) == FALSE && GetLastError() != ERROR_IO_PENDING) {
            break;
        }
        if (GetOverlappedResult(pipe, &overlapped, &read, TRUE) == FALSE || read == 0) {
            break;
        }
        if (!writeAll(output, chunk.data(), read)) {
            break;
        }
        const long long answered = replies.count(chunk.data(), read);
        const std::scoped_lock lock(shared->mutex);
        shared->outstanding -= answered;
        if (shared->inputEnded && shared->outstanding <= 0) {
            return kSuccess;
        }
    }
    const std::scoped_lock lock(shared->mutex);
    if (shared->inputEnded) {
        return kSuccess;
    }
    std::cerr << "gs mcp: GameScrcpy closed the connection\n";
    return kProblems;
}

}

int runMcpRelay(const std::vector<std::wstring_view>& args)
{
    if (!args.empty()) {
        std::cerr << "usage: gs mcp\n";
        return kUsage;
    }
    const std::wstring path = pipePath();
    DWORD error = ERROR_SUCCESS;
    const HANDLE pipe = connectTo(path, error);
    if (pipe == INVALID_HANDLE_VALUE) {
        return refuse(refuseText(error, path));
    }
    return relay(pipe);
}

}
