#pragma once

#include "JsonFile.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gs::app {

enum class HealthKind : std::uint8_t { Crashed, Stopped, ModulesFailed };

struct HealthEvent {
    std::chrono::sys_seconds at{};
    std::string version;
    HealthKind kind = HealthKind::Crashed;
    std::uint32_t code = 0;
    int stop = -1;
    std::string report;

    friend bool operator==(const HealthEvent&, const HealthEvent&) = default;
};

struct HealthRecord {
    std::vector<HealthEvent> events;
    std::optional<HealthKind> off;

    friend bool operator==(const HealthRecord&, const HealthRecord&) = default;
};

struct HealthBook {
    std::map<std::string, HealthRecord, std::less<>> records;

    friend bool operator==(const HealthBook&, const HealthBook&) = default;
};

class ExtensionHealth
{
public:
    static constexpr std::size_t kMostEvents = 20;
    static constexpr std::size_t kMostExtensions = 64;
    static constexpr std::size_t kMostBytes = std::size_t{512} * 1024;

    explicit ExtensionHealth(std::filesystem::path file = {});
    ~ExtensionHealth();

    ExtensionHealth(const ExtensionHealth&) = delete;
    ExtensionHealth& operator=(const ExtensionHealth&) = delete;

    void record(std::string_view id, HealthEvent event);
    void clearOff(std::string_view id);
    void clear(std::string_view id);
    [[nodiscard]] const HealthRecord* find(std::string_view id) const;
    [[nodiscard]] std::size_t crashesSince(std::string_view id, std::chrono::sys_seconds since) const;
    [[nodiscard]] std::string text() const;

    [[nodiscard]] bool unreadable() const;
    [[nodiscard]] SaveProblem saveProblem() const;
    void retrySave();

    [[nodiscard]] static std::string_view kindName(HealthKind kind) noexcept;
    [[nodiscard]] static std::string timeText(std::chrono::sys_seconds at);

private:
    static JsonCodec<HealthBook> codec();
    void take(const HealthBook& book);

    std::filesystem::path m_file;
    std::unique_ptr<JsonFile<HealthBook>> m_store;
    std::map<std::string, HealthRecord, std::less<>> m_records;
};

}
