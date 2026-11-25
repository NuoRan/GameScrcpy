#include "IdSpaces.h"

#include <algorithm>
#include <utility>

namespace gs::app {

quint64 ShownIds::add(ShownEntry entry)
{
    ++m_last;
    if (m_last == 0) {
        ++m_last;
    }
    m_shown.insert_or_assign(m_last, std::move(entry));
    return m_last;
}

std::optional<ShownEntry> ShownIds::take(quint64 shown)
{
    const auto found = m_shown.find(shown);
    if (found == m_shown.end()) {
        return std::nullopt;
    }
    ShownEntry entry = found->second;
    m_shown.erase(found);
    return entry;
}

std::optional<ShownEntry> ShownIds::find(quint64 shown) const
{
    const auto found = m_shown.find(shown);
    if (found == m_shown.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::optional<quint64> ShownIds::shownFor(ShownKind kind, quint64 owner, quint64 request) const
{
    for (const auto& [shown, kept] : m_shown) {
        if (kept.kind == kind && kept.owner == owner && kept.request == request) {
            return shown;
        }
    }
    return std::nullopt;
}

std::optional<quint64> ShownIds::shownOn(ShownKind kind, const QString& serial, quint64 request) const
{
    for (const auto& [shown, kept] : m_shown) {
        if (kept.kind == kind && kept.serial == serial && kept.request == request) {
            return shown;
        }
    }
    return std::nullopt;
}

quint64 ShownIds::known(ShownKind kind, const QString& serial, quint64 request)
{
    if (const std::optional<quint64> kept = shownOn(kind, serial, request); kept) {
        return *kept;
    }
    return add(ShownEntry{.kind = kind, .owner = 0, .serial = serial, .request = request});
}

quint64 ShownIds::knownOn(ShownKind kind, quint64 owner, quint64 request)
{
    if (const std::optional<quint64> kept = shownFor(kind, owner, request); kept) {
        return *kept;
    }
    return add(ShownEntry{.kind = kind, .owner = owner, .request = request});
}

std::vector<quint64> ShownIds::drop(ShownKind kind, quint64 owner)
{
    std::vector<quint64> dropped;
    for (auto it = m_shown.begin(); it != m_shown.end();) {
        if (it->second.kind == kind && it->second.owner == owner) {
            dropped.push_back(it->first);
            it = m_shown.erase(it);
        } else {
            ++it;
        }
    }
    return dropped;
}

std::vector<quint64> ShownIds::dropOn(ShownKind kind, const QString& serial)
{
    std::vector<quint64> dropped;
    for (auto it = m_shown.begin(); it != m_shown.end();) {
        if (it->second.kind == kind && it->second.serial == serial) {
            dropped.push_back(it->first);
            it = m_shown.erase(it);
        } else {
            ++it;
        }
    }
    return dropped;
}

void ShownIds::clear()
{
    m_shown.clear();
}

std::uint32_t BulkIds::reserve()
{
    ++m_last;
    if (m_last == 0) {
        ++m_last;
    }
    m_ids.insert_or_assign(m_last, BulkEntry{});
    return m_last;
}

void BulkIds::record(std::uint32_t id, BulkEntry entry)
{
    if (id == 0) {
        return;
    }
    m_ids.insert_or_assign(id, std::move(entry));
}

std::optional<BulkEntry> BulkIds::take(std::uint32_t id)
{
    const auto found = m_ids.find(id);
    if (found == m_ids.end()) {
        return std::nullopt;
    }
    BulkEntry entry = found->second;
    m_ids.erase(found);
    return entry;
}

std::optional<BulkEntry> BulkIds::find(std::uint32_t id) const
{
    const auto found = m_ids.find(id);
    if (found == m_ids.end()) {
        return std::nullopt;
    }
    return found->second;
}

void BulkIds::release(std::uint32_t id)
{
    m_ids.erase(id);
}

void BulkIds::forget(const QString& serial)
{
    std::erase_if(m_ids, [&serial](const auto& kept) {
        return kept.second.kind != BulkKind::Reserved && kept.second.serial == serial;
    });
}

void BulkIds::clear()
{
    m_ids.clear();
}

}