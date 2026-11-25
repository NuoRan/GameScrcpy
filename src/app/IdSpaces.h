#pragma once

#include <QString>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace gs::app {

enum class ShownKind : std::uint8_t {
    LogicPrompt,
    LogicSave,
    ReadAsk,
    TaskPrompt,
    TaskSave,
    LogicDrawing,
    TaskDrawing,
    ExtensionPrompt,
    ExtensionDrawing,
};

struct ShownEntry {
    ShownKind kind = ShownKind::LogicPrompt;
    quint64 owner = 0;
    QString serial;
    quint64 request = 0;

    friend bool operator==(const ShownEntry&, const ShownEntry&) = default;
};

class ShownIds
{
public:
    [[nodiscard]] quint64 add(ShownEntry entry);
    [[nodiscard]] std::optional<ShownEntry> take(quint64 shown);
    [[nodiscard]] std::optional<ShownEntry> find(quint64 shown) const;
    [[nodiscard]] std::optional<quint64> shownFor(ShownKind kind, quint64 owner, quint64 request) const;
    [[nodiscard]] std::optional<quint64> shownOn(ShownKind kind, const QString& serial, quint64 request) const;
    [[nodiscard]] quint64 known(ShownKind kind, const QString& serial, quint64 request);
    [[nodiscard]] quint64 knownOn(ShownKind kind, quint64 owner, quint64 request);
    [[nodiscard]] std::vector<quint64> drop(ShownKind kind, quint64 owner);
    [[nodiscard]] std::vector<quint64> dropOn(ShownKind kind, const QString& serial);
    void clear();
    [[nodiscard]] std::size_t size() const noexcept { return m_shown.size(); }

private:
    quint64 m_last = 0;
    std::map<quint64, ShownEntry> m_shown;
};

enum class BulkKind : std::uint8_t { Reserved, AppList, AppIcon, Screenshot };

struct BulkEntry {
    BulkKind kind = BulkKind::Reserved;
    QString serial;

    friend bool operator==(const BulkEntry&, const BulkEntry&) = default;
};

class BulkIds
{
public:
    [[nodiscard]] std::uint32_t reserve();
    void record(std::uint32_t id, BulkEntry entry);
    [[nodiscard]] std::optional<BulkEntry> take(std::uint32_t id);
    [[nodiscard]] std::optional<BulkEntry> find(std::uint32_t id) const;
    void release(std::uint32_t id);
    void forget(const QString& serial);
    void clear();
    [[nodiscard]] std::size_t size() const noexcept { return m_ids.size(); }

private:
    std::uint32_t m_last = 0;
    std::map<std::uint32_t, BulkEntry> m_ids;
};

}