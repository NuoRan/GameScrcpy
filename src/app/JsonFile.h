#pragma once

#include "Settings.h"

#include <gs/base/Log.h>
#include <gs/platform/AtomicFile.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace gs::app {

enum class SaveProblem : std::uint8_t { None, Unreadable, ReadOnly, Busy, Failed };

enum class StateFileKind : std::uint8_t { None, FolderGrants, HardwareGrants, ExtensionHealth, ExtensionUpdates };

struct StateFileProblem {
    StateFileKind kind = StateFileKind::None;
    SaveProblem problem = SaveProblem::None;
};

void reportStateFile(const void* key, StateFileProblem problem, std::function<void()> retry);
void forgetStateFile(const void* key) noexcept;
[[nodiscard]] std::optional<StateFileProblem> firstStateFileProblem();
void retryStateFiles();
void setStateFileListener(std::function<void()> listener);

template <typename Document>
struct JsonRead {
    Document document;
    std::vector<settings::Diagnostic> diagnostics;
    std::string problem;
    bool usable = true;
    bool newer = false;
};

template <typename Document>
struct JsonCodec {
    std::string_view category = "settings";
    StateFileKind kind = StateFileKind::None;
    std::size_t mostBytes = 1024 * 1024;
    bool setAsideWhenUnreadable = false;
    std::function<JsonRead<Document>(std::string_view)> read;
    std::function<std::string(const Document&)> write;
};

template <typename Document>
concept SettingDocument = std::is_same_v<Document, settings::Settings> || std::is_same_v<Document, settings::Devices>;

template <SettingDocument Document>
[[nodiscard]] JsonCodec<Document> settingsCodec()
{
    return JsonCodec<Document>{
        .category = "settings",
        .kind = StateFileKind::None,
        .mostBytes = 1024 * 1024,
        .setAsideWhenUnreadable = true,
        .read =
            [](std::string_view json) {
                settings::Loaded<Document> loaded = settings::load<Document>(json);
                JsonRead<Document> read;
                read.document = std::move(loaded.document);
                read.diagnostics = std::move(loaded.diagnostics);
                read.usable = loaded.usable;
                read.newer = loaded.newer;
                return read;
            },
        .write = [](const Document& document) { return settings::save(document); }};
}

template <typename Document>
class JsonFile
{
public:
    JsonFile(std::filesystem::path path, JsonCodec<Document> codec,
             std::chrono::milliseconds debounce = std::chrono::milliseconds(500), std::function<void()> busy = {},
             std::function<void()> problemChanged = {}, std::function<void()> reloaded = {})
        : m_path(std::move(path))
        , m_debounce(debounce)
        , m_busy(std::move(busy))
        , m_problemChanged(std::move(problemChanged))
        , m_codec(std::move(codec))
        , m_reloaded(std::move(reloaded))
    {
        load();
        m_writer = std::jthread([this](const std::stop_token& stop) { run(stop); });
    }

    explicit JsonFile(std::filesystem::path path, std::chrono::milliseconds debounce = std::chrono::milliseconds(500),
                      std::function<void()> busy = {}, std::function<void()> problemChanged = {})
        requires SettingDocument<Document>
        : JsonFile(std::move(path), settingsCodec<Document>(), debounce, std::move(busy), std::move(problemChanged))
    {
    }

    ~JsonFile()
    {
        m_writer.request_stop();
        m_wake.notify_all();
        forgetStateFile(this);
    }

    JsonFile(const JsonFile&) = delete;
    JsonFile& operator=(const JsonFile&) = delete;

    [[nodiscard]] const Document& document() const noexcept { return m_document; }
    [[nodiscard]] const std::vector<settings::Diagnostic>& loadDiagnostics() const noexcept { return m_diagnostics; }
    [[nodiscard]] bool readOnly() const noexcept { return m_readOnly.load(std::memory_order_relaxed); }

    [[nodiscard]] bool unreadable() const
    {
        const std::lock_guard lock(m_mutex);
        return m_problem == SaveProblem::Unreadable;
    }

    [[nodiscard]] SaveProblem saveProblem() const
    {
        const std::lock_guard lock(m_mutex);
        return m_problem;
    }

    bool update(const Document& document)
    {
        if (document == m_document) {
            return true;
        }
        if (m_path.empty()) {
            m_document = document;
            return true;
        }
        {
            const std::lock_guard lock(m_mutex);
            if (m_problem == SaveProblem::Unreadable) {
                return false;
            }
            m_document = document;
            if (readOnly()) {
                return true;
            }
        }
        enqueue(m_codec.write(document));
        return true;
    }

    template <typename Match>
    bool forgetDiagnostics(Match matches)
    {
        if (std::erase_if(m_diagnostics, matches) == 0) {
            return false;
        }
        if (!m_path.empty() && !readOnly() && !unreadable()) {
            enqueue(m_codec.write(m_document));
        }
        return true;
    }

    bool retry()
    {
        if (m_path.empty() || saveProblem() == SaveProblem::None) {
            return true;
        }
        if (unreadable()) {
            load();
            if (unreadable()) {
                return false;
            }
            if (m_reloaded) {
                m_reloaded();
            }
            return true;
        }
        if (readOnly()) {
            std::string text;
            const std::error_code error = platform::readFile(m_path, m_codec.mostBytes, text);
            if (error && !platform::fileMissing(error)) {
                return false;
            }
            if (!error && !m_codec.read(text).usable) {
                return false;
            }
            const std::lock_guard lock(m_mutex);
            m_readOnly.store(false, std::memory_order_relaxed);
        }
        enqueue(m_codec.write(m_document));
        return true;
    }

    void flush()
    {
        std::unique_lock lock(m_mutex);
        const std::uint64_t generation = m_generation;
        if (m_writtenGeneration >= generation) {
            return;
        }
        m_flushNow = true;
        m_wake.notify_all();
        m_written.wait(lock, [&] { return m_writtenGeneration >= generation; });
    }

    [[nodiscard]] std::uint64_t writes() const
    {
        const std::lock_guard lock(m_mutex);
        return m_writes;
    }

private:
    static constexpr int kAttempts = 3;

    void load()
    {
        if (m_path.empty()) {
            return;
        }
        std::string contents;
        const std::error_code error = platform::readFile(m_path, m_codec.mostBytes, contents);
        if (error) {
            if (platform::fileMissing(error)) {
                m_diagnostics.clear();
                setProblem(SaveProblem::None);
                return;
            }
            m_diagnostics.clear();
            log::warning(m_codec.category, "{} cannot be opened (error {}); it is kept, and nothing is written over it",
                         utf8(m_path), error.value());
            setProblem(SaveProblem::Unreadable);
            return;
        }
        JsonRead<Document> read = m_codec.read(contents);
        for (const settings::Diagnostic& diagnostic : read.diagnostics) {
            log::warning(m_codec.category, "{}: {} at {} {}", utf8(m_path), settings::problemName(diagnostic.problem),
                         diagnostic.path, diagnostic.detail);
        }
        m_diagnostics = std::move(read.diagnostics);
        const std::string problem = std::move(read.problem);
        if (read.usable) {
            m_document = std::move(read.document);
            setProblem(SaveProblem::None);
            return;
        }
        if (read.newer) {
            m_readOnly.store(true, std::memory_order_relaxed);
            log::warning(m_codec.category, "{} comes from a newer GameScrcpy; it is kept, and nothing is written over it",
                         utf8(m_path));
            setProblem(SaveProblem::ReadOnly);
            return;
        }
        if (m_codec.setAsideWhenUnreadable) {
            std::filesystem::path aside = m_path;
            aside += ".bad";
            std::error_code moved;
            std::filesystem::rename(m_path, aside, moved);
            log::warning(m_codec.category, "{} cannot be read ({}): the defaults are used; the file {}",
                         utf8(m_path), problem.empty() ? std::string("unreadable") : problem,
                         moved ? std::string("stays where it is") : "is kept as " + utf8(aside.filename()));
            setProblem(SaveProblem::None);
            return;
        }
        log::warning(m_codec.category, "{} cannot be read ({}); it is kept, and nothing is written over it",
                     utf8(m_path), problem.empty() ? std::string("unreadable") : problem);
        setProblem(SaveProblem::Unreadable);
    }

    [[nodiscard]] static std::string utf8(const std::filesystem::path& path)
    {
        const std::u8string text = path.u8string();
        return {text.begin(), text.end()};
    }

    void enqueue(std::string contents)
    {
        {
            const std::lock_guard lock(m_mutex);
            m_pending = std::move(contents);
            m_unsaved.reset();
            m_due = std::chrono::steady_clock::now() + m_debounce;
            ++m_generation;
            m_attempts = 0;
        }
        m_wake.notify_all();
    }

    void setProblem(SaveProblem problem)
    {
        {
            const std::lock_guard lock(m_mutex);
            if (problem == m_problem) {
                return;
            }
            m_problem = problem;
        }
        if (m_codec.kind != StateFileKind::None) {
            reportStateFile(this, StateFileProblem{.kind = m_codec.kind, .problem = problem},
                            [this] { retry(); });
        }
        if (m_problemChanged) {
            m_problemChanged();
        }
    }

    void run(const std::stop_token& stop)
    {
        std::unique_lock lock(m_mutex);
        bool lastChance = false;
        for (;;) {
            m_wake.wait(lock, stop, [this] { return m_pending.has_value(); });
            if (!m_pending) {
                if (!stop.stop_requested() || !m_unsaved || std::exchange(lastChance, true)) {
                    return;
                }
                m_pending = std::exchange(m_unsaved, std::nullopt);
            }
            while (!stop.stop_requested() && !m_flushNow && std::chrono::steady_clock::now() < m_due) {
                m_wake.wait_until(lock, stop, m_due, [this] { return m_flushNow; });
            }
            std::string contents = std::move(*m_pending);
            m_pending.reset();
            m_flushNow = false;
            const std::uint64_t generation = m_generation;

            lock.unlock();
            const std::error_code error = write(contents);
            const bool busy = platform::fileBusy(error);
            if (busy && m_busy) {
                m_busy();
            }
            if (error) {
                log::warning(m_codec.category, "could not save {}{} (error {})", utf8(m_path),
                             busy ? ": another program is using it" : "", error.value());
            }
            setProblem(error ? (busy ? SaveProblem::Busy : SaveProblem::Failed) : SaveProblem::None);
            lock.lock();

            if (!error) {
                ++m_writes;
                m_unsaved.reset();
            } else if (busy) {
                if (!m_pending) {
                    m_unsaved = std::move(contents);
                }
            } else if (!m_pending && ++m_attempts < kAttempts && !stop.stop_requested()) {
                m_pending = std::move(contents);
                m_due = std::chrono::steady_clock::now() + m_debounce;
            }
            m_writtenGeneration = generation;
            m_written.notify_all();
        }
    }

    [[nodiscard]] std::error_code write(const std::string& contents) const
    {
        std::error_code error;
        std::filesystem::create_directories(m_path.parent_path(), error);
        return platform::writeFileAtomically(m_path, contents, platform::WhenBusy::Wait);
    }

    const std::filesystem::path m_path;
    const std::chrono::milliseconds m_debounce;
    const std::function<void()> m_busy;
    const std::function<void()> m_problemChanged;
    const JsonCodec<Document> m_codec;
    const std::function<void()> m_reloaded;
    Document m_document;
    std::vector<settings::Diagnostic> m_diagnostics;
    std::atomic<bool> m_readOnly{false};

    mutable std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::condition_variable m_written;
    std::optional<std::string> m_pending;
    std::optional<std::string> m_unsaved;
    std::chrono::steady_clock::time_point m_due;
    std::uint64_t m_generation = 0;
    std::uint64_t m_writtenGeneration = 0;
    bool m_flushNow = false;
    int m_attempts = 0;
    std::uint64_t m_writes = 0;
    SaveProblem m_problem = SaveProblem::None;

    std::jthread m_writer;
};

extern template class JsonFile<settings::Settings>;
extern template class JsonFile<settings::Devices>;

}
