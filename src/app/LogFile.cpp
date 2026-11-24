#include "LogFile.h"

#include <QDebug>

#include <format>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

std::string utf8(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

}

ClipboardLogLine clipboardLogLine(std::string_view message) noexcept
{
    if (message == "Retrying to obtain clipboard.") {
        return ClipboardLogLine::Retry;
    }
    if (message == "Unable to obtain clipboard.") {
        return ClipboardLogLine::GiveUp;
    }
    return ClipboardLogLine::Other;
}

LogFile::LogFile(std::filesystem::path directory, std::string name, std::uintmax_t maxBytes, int keep)
    : m_directory(std::move(directory)),
      m_name(std::move(name)),
      m_path(m_directory / (m_name + ".log")),
      m_maxBytes(maxBytes),
      m_keep(keep),
      m_writer([this](const std::stop_token& stop) { run(stop); })
{
}

LogFile::~LogFile()
{
    m_writer.request_stop();
    m_wake.notify_all();
}

void LogFile::append(std::string line) noexcept
{
    try {
        {
            const std::lock_guard lock(m_mutex);
            if (m_queue.size() >= kQueueLimit) {
                ++m_dropped;
                ++m_appended;
                ++m_handled;
                m_progress.notify_all();
                return;
            }
            m_queue.push_back(std::move(line));
            ++m_appended;
        }
        m_wake.notify_one();
    } catch (...) {
    }
}

void LogFile::flush()
{
    std::unique_lock lock(m_mutex);
    const std::uint64_t wanted = m_appended;
    if (m_handled >= wanted) {
        return;
    }
    m_progress.wait(lock, [this, wanted] { return m_handled >= wanted; });
}

std::string LogFile::problem() const
{
    const std::lock_guard lock(m_mutex);
    return m_openProblem.empty() ? m_rotationProblem : m_openProblem;
}

void LogFile::run(const std::stop_token& stop)
{
    static_cast<void>(open(false));
    std::vector<std::string> batch;
    for (;;) {
        std::uint64_t dropped = 0;
        {
            std::unique_lock lock(m_mutex);
            m_wake.wait(lock, stop, [this] { return !m_queue.empty(); });
            if (m_queue.empty()) {
                return;
            }
            m_queue.swap(batch);
            dropped = std::exchange(m_dropped, 0);
        }
        if (dropped > 0 && !writeLine(std::format("[log] {} lines dropped: logging outran the disk", dropped))) {
            m_missed += dropped;
        }
        for (std::size_t index = 0; index < batch.size(); ++index) {
            if (!writeLine(batch[index])) {
                m_missed += static_cast<std::uint64_t>(batch.size() - index - 1);
                break;
            }
        }
        if (m_file.is_open()) {
            m_file.flush();
        }
        {
            const std::lock_guard lock(m_mutex);
            m_handled += batch.size();
            m_progress.notify_all();
        }
        batch.clear();
    }
}

bool LogFile::open(bool empty)
{
    if (m_file.is_open()) {
        return true;
    }
    std::error_code error;
    std::filesystem::create_directories(m_directory, error);
    m_file.clear();
    m_file.open(m_path, (empty ? std::ios::trunc : std::ios::app) | std::ios::binary);
    if (!m_file.is_open()) {
        reportOpenProblem(std::format("the log file {} cannot be written, so the lines that follow are counted and "
                                      "written once it can be written again",
                                      utf8(m_path)));
        return false;
    }
    m_size = 0;
    if (!empty) {
        m_size = std::filesystem::file_size(m_path, error);
        if (error) {
            m_size = 0;
        }
    }
    reportOpenProblem({});
    const std::uint64_t missed = std::exchange(m_missed, 0);
    if (missed > 0) {
        putDown(std::format("[log] {} lines could not be written before the log file could be written again", missed));
        m_file.flush();
    }
    return true;
}

void LogFile::putDown(const std::string& line)
{
    m_file << line << '\n';
    m_size += line.size() + 1;
}

bool LogFile::writeLine(const std::string& line)
{
    if (!open(false)) {
        ++m_missed;
        return false;
    }
    putDown(line);
    if (m_size >= m_maxBytes && m_rotateAgainAt < m_size) {
        rotate();
    }
    return true;
}

void LogFile::rotate()
{
    m_file.close();
    std::error_code error;
    std::filesystem::remove(rotated(m_keep), error);
    for (int index = m_keep - 1; index >= 1; --index) {
        std::filesystem::rename(rotated(index), rotated(index + 1), error);
    }
    error.clear();
    std::filesystem::rename(m_path, rotated(1), error);
    const bool moved = !error;
    const std::string why = error.message();
    if (!open(moved)) {
        m_rotateAgainAt = 0;
        return;
    }
    if (moved) {
        m_rotateAgainAt = 0;
        reportRotationProblem({});
        return;
    }
    const std::string said = std::format("{}.1.log cannot be replaced ({}), so this file is kept and grows past its "
                                         "size",
                                         m_name, why);
    reportRotationProblem(said);
    putDown("[log] " + said);
    m_rotateAgainAt = m_size + m_maxBytes;
}

void LogFile::reportOpenProblem(std::string text)
{
    std::string tell;
    {
        const std::lock_guard lock(m_mutex);
        if (m_openProblem == text) {
            return;
        }
        m_openProblem = std::move(text);
        tell = m_openProblem;
    }
    if (!tell.empty()) {
        qWarning("%s", tell.c_str());
    }
}

void LogFile::reportRotationProblem(std::string text)
{
    std::string tell;
    {
        const std::lock_guard lock(m_mutex);
        if (m_rotationProblem == text) {
            return;
        }
        m_rotationProblem = std::move(text);
        tell = m_rotationProblem;
    }
    if (!tell.empty()) {
        qWarning("%s", tell.c_str());
    }
}

std::filesystem::path LogFile::rotated(int index) const
{
    return m_directory / std::format("{}.{}.log", m_name, index);
}

}
