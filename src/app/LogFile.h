#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace gs::app {

enum class ClipboardLogLine : std::uint8_t { Other, Retry, GiveUp };

[[nodiscard]] ClipboardLogLine clipboardLogLine(std::string_view message) noexcept;

class LogFile
{
public:
    LogFile(std::filesystem::path directory, std::string name, std::uintmax_t maxBytes = 4u << 20, int keep = 3);
    ~LogFile();
    LogFile(const LogFile&) = delete;
    LogFile& operator=(const LogFile&) = delete;

    void append(std::string line) noexcept;
    void flush();

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return m_path; }
    [[nodiscard]] std::string problem() const;

private:
    static constexpr std::size_t kQueueLimit = 10'000;

    void run(const std::stop_token& stop);
    [[nodiscard]] bool open(bool empty);
    void putDown(const std::string& line);
    [[nodiscard]] bool writeLine(const std::string& line);
    void rotate();
    void reportOpenProblem(std::string text);
    void reportRotationProblem(std::string text);
    [[nodiscard]] std::filesystem::path rotated(int index) const;

    const std::filesystem::path m_directory;
    const std::string m_name;
    const std::filesystem::path m_path;
    const std::uintmax_t m_maxBytes;
    const int m_keep;

    mutable std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::condition_variable m_progress;
    std::vector<std::string> m_queue;
    std::uint64_t m_dropped = 0;
    std::uint64_t m_appended = 0;
    std::uint64_t m_handled = 0;
    std::uint64_t m_missed = 0;
    std::string m_openProblem;
    std::string m_rotationProblem;

    std::ofstream m_file;
    std::uintmax_t m_size = 0;
    std::uintmax_t m_rotateAgainAt = 0;

    std::jthread m_writer;
};

}
