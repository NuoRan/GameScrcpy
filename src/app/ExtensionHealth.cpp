#include "ExtensionHealth.h"

#include <gs/base/Log.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <sstream>
#include <utility>

namespace gs::app {

namespace {

constexpr std::string_view kCategory = "extensions";
constexpr std::string_view kFormat = "gamescrcpy.extension-health";
constexpr int kVersion = 1;
constexpr std::array<std::string_view, 3> kKindNames{"crashed", "stopped", "modulesFailed"};
constexpr std::size_t kMostTextBytes = 256;

std::string textAt(const nlohmann::json& object, const char* key)
{
    if (!object.contains(key) || !object.at(key).is_string()) {
        return {};
    }
    const std::string& text = object.at(key).get_ref<const std::string&>();
    return text.size() <= kMostTextBytes ? text : std::string();
}

std::optional<HealthKind> kindNamed(std::string_view name)
{
    const auto found = std::ranges::find(kKindNames, name);
    return found == kKindNames.end() ? std::nullopt
                                     : std::optional<HealthKind>(static_cast<HealthKind>(found - kKindNames.begin()));
}

std::optional<std::chrono::sys_seconds> timeNamed(const std::string& text)
{
    std::istringstream in(text);
    std::chrono::sys_seconds at{};
    in >> std::chrono::parse("%FT%TZ", at);
    return in.fail() ? std::nullopt : std::optional<std::chrono::sys_seconds>(at);
}

bool plainName(std::string_view name)
{
    return name.find_first_of("/\\:") == std::string_view::npos && name != "." && name != "..";
}

std::chrono::sys_seconds lastOf(const HealthRecord& record)
{
    return record.events.empty() ? std::chrono::sys_seconds{} : record.events.back().at;
}

void trim(HealthRecord& record)
{
    if (record.events.size() > ExtensionHealth::kMostEvents) {
        record.events.erase(record.events.begin(),
                            record.events.begin() +
                                static_cast<std::ptrdiff_t>(record.events.size() - ExtensionHealth::kMostEvents));
    }
}

nlohmann::json jsonOf(const HealthBook& book)
{
    nlohmann::json extensions = nlohmann::json::object();
    for (const auto& [id, record] : book.records) {
        nlohmann::json events = nlohmann::json::array();
        for (const HealthEvent& event : record.events) {
            nlohmann::json entry{{"at", ExtensionHealth::timeText(event.at)},
                                 {"version", event.version},
                                 {"kind", ExtensionHealth::kindName(event.kind)}};
            if (event.code != 0) {
                entry["code"] = event.code;
            }
            if (!event.report.empty()) {
                entry["report"] = event.report;
            }
            if (event.stop >= 0) {
                entry["stop"] = event.stop;
            }
            events.push_back(std::move(entry));
        }
        nlohmann::json entry{{"events", std::move(events)}};
        if (record.off) {
            entry["off"] = ExtensionHealth::kindName(*record.off);
        }
        extensions[id] = std::move(entry);
    }
    return nlohmann::json{{"format", kFormat}, {"version", kVersion}, {"extensions", std::move(extensions)}};
}

}

ExtensionHealth::ExtensionHealth(std::filesystem::path file)
    : m_file(std::move(file))
{
    if (m_file.empty()) {
        return;
    }
    m_store = std::make_unique<JsonFile<HealthBook>>(m_file, codec(), std::chrono::milliseconds(500), nullptr,
                                                     nullptr, [this] { take(m_store->document()); });
    take(m_store->document());
}

ExtensionHealth::~ExtensionHealth() = default;

JsonCodec<HealthBook> ExtensionHealth::codec()
{
    return JsonCodec<HealthBook>{
        .category = std::string_view(kCategory),
        .kind = StateFileKind::ExtensionHealth,
        .mostBytes = kMostBytes,
        .setAsideWhenUnreadable = false,
        .read =
            [](std::string_view contents) {
                JsonRead<HealthBook> read;
                const nlohmann::json root = nlohmann::json::parse(contents, nullptr, false);
                if (!root.is_object() || textAt(root, "format") != kFormat || !root.contains("version") ||
                    !root.at("version").is_number_integer() || root.at("version").get<int>() != kVersion ||
                    !root.contains("extensions") || !root.at("extensions").is_object()) {
                    read.usable = false;
                    read.problem = "it is not one GameScrcpy writes";
                    return read;
                }
                for (const auto& [id, entry] : root.at("extensions").items()) {
                    if (read.document.records.size() >= kMostExtensions) {
                        break;
                    }
                    if (id.empty() || id.size() > kMostTextBytes || !entry.is_object()) {
                        continue;
                    }
                    HealthRecord record;
                    record.off = kindNamed(textAt(entry, "off"));
                    if (record.off == HealthKind::Crashed) {
                        record.off.reset();
                    }
                    if (entry.contains("events") && entry.at("events").is_array()) {
                        for (const nlohmann::json& item : entry.at("events")) {
                            if (!item.is_object()) {
                                continue;
                            }
                            const std::optional<HealthKind> kind = kindNamed(textAt(item, "kind"));
                            const std::optional<std::chrono::sys_seconds> at = timeNamed(textAt(item, "at"));
                            if (!kind || !at) {
                                continue;
                            }
                            HealthEvent event{
                                .at = *at, .version = textAt(item, "version"), .kind = *kind, .code = 0, .report = {}};
                            if (item.contains("code") && item.at("code").is_number_unsigned()) {
                                const auto code = item.at("code").get<std::uint64_t>();
                                event.code = code <= 0xFFFF'FFFFU ? static_cast<std::uint32_t>(code) : 0;
                            }
                            if (item.contains("stop") && item.at("stop").is_number_integer()) {
                                event.stop = item.at("stop").get<int>();
                            }
                            if (const std::string report = textAt(item, "report"); plainName(report)) {
                                event.report = report;
                            }
                            record.events.push_back(std::move(event));
                        }
                    }
                    trim(record);
                    if (!record.events.empty() || record.off) {
                        read.document.records.emplace(id, std::move(record));
                    }
                }
                return read;
            },
        .write = [](const HealthBook& book) { return jsonOf(book).dump(2); }};
}

void ExtensionHealth::take(const HealthBook& book)
{
    m_records = book.records;
}

void ExtensionHealth::record(std::string_view id, HealthEvent event)
{
    if (id.empty()) {
        return;
    }
    HealthBook next{.records = m_records};
    HealthRecord& record = next.records[std::string(id)];
    if (event.kind != HealthKind::Crashed) {
        record.off = event.kind;
    }
    record.events.push_back(std::move(event));
    trim(record);
    while (next.records.size() > kMostExtensions) {
        auto oldest = next.records.end();
        for (auto it = next.records.begin(); it != next.records.end(); ++it) {
            if (it->first != id && (oldest == next.records.end() || lastOf(it->second) < lastOf(oldest->second))) {
                oldest = it;
            }
        }
        next.records.erase(oldest);
    }
    if (m_store != nullptr) {
        if (!m_store->update(next)) {
            return;
        }
        m_store->flush();
    }
    m_records = std::move(next.records);
}

void ExtensionHealth::clearOff(std::string_view id)
{
    HealthBook next{.records = m_records};
    const auto found = next.records.find(id);
    if (found == next.records.end() || !found->second.off) {
        return;
    }
    found->second.off.reset();
    if (found->second.events.empty()) {
        next.records.erase(found);
    }
    if (m_store != nullptr) {
        if (!m_store->update(next)) {
            return;
        }
        m_store->flush();
    }
    m_records = std::move(next.records);
}

void ExtensionHealth::clear(std::string_view id)
{
    HealthBook next{.records = m_records};
    const auto found = next.records.find(id);
    if (found == next.records.end() || found->second.events.empty()) {
        return;
    }
    found->second.events.clear();
    if (!found->second.off) {
        next.records.erase(found);
    }
    if (m_store != nullptr) {
        if (!m_store->update(next)) {
            return;
        }
        m_store->flush();
    }
    m_records = std::move(next.records);
}

const HealthRecord* ExtensionHealth::find(std::string_view id) const
{
    const auto found = m_records.find(id);
    return found == m_records.end() ? nullptr : &found->second;
}

std::size_t ExtensionHealth::crashesSince(std::string_view id, std::chrono::sys_seconds since) const
{
    const HealthRecord* record = find(id);
    if (record == nullptr) {
        return 0;
    }
    return static_cast<std::size_t>(std::ranges::count_if(record->events, [since](const HealthEvent& event) {
        return event.kind == HealthKind::Crashed && event.at >= since;
    }));
}

std::string ExtensionHealth::text() const
{
    return jsonOf(HealthBook{.records = m_records}).dump(2);
}

bool ExtensionHealth::unreadable() const
{
    return m_store != nullptr && m_store->unreadable();
}

SaveProblem ExtensionHealth::saveProblem() const
{
    return m_store != nullptr ? m_store->saveProblem() : SaveProblem::None;
}

void ExtensionHealth::retrySave()
{
    if (m_store != nullptr && m_store->retry()) {
        m_store->flush();
    }
}

std::string_view ExtensionHealth::kindName(HealthKind kind) noexcept
{
    return kKindNames[static_cast<std::size_t>(kind)];
}

std::string ExtensionHealth::timeText(std::chrono::sys_seconds at)
{
    return std::format("{:%FT%TZ}", at);
}

}
