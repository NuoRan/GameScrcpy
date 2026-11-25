#include "ScriptWorkbenchConsole.h"

#include <QDir>

#include <utility>

namespace gs::app {

QString folderKey(const QString& folder)
{
    QString key = QDir::cleanPath(QDir::fromNativeSeparators(folder));
    while (key.size() > 3 && key.endsWith(u'/')) {
        key.chop(1);
    }
    return key.toCaseFolded();
}

bool sameFolder(const QString& first, const QString& second)
{
    return !first.isEmpty() && !second.isEmpty() && folderKey(first) == folderKey(second);
}

void LogicConsole::append(const QString& serial, LogicReport report)
{
    const QString key = folderKey(report.folder);
    LogicLines& kept = m_kept[serial][key];
    kept.lines.push_back(std::move(report));
    while (kept.lines.size() > kMostLines) {
        ++kept.dropped;
        kept.lines.pop_front();
    }
}

std::vector<LogicReport> LogicConsole::lines(const QString& serial, const QString& folder) const
{
    std::vector<LogicReport> shown;
    const auto phone = m_kept.find(serial);
    if (phone == m_kept.end()) {
        return shown;
    }
    const auto kept = phone->second.find(folderKey(folder));
    if (kept == phone->second.end()) {
        return shown;
    }
    shown.assign(kept->second.lines.begin(), kept->second.lines.end());
    return shown;
}

std::size_t LogicConsole::size(const QString& serial) const
{
    const auto phone = m_kept.find(serial);
    if (phone == m_kept.end()) {
        return 0;
    }
    std::size_t total = 0;
    for (const auto& [folder, kept] : phone->second) {
        total += kept.lines.size();
    }
    return total;
}

std::size_t LogicConsole::dropped(const QString& serial, const QString& folder) const
{
    const auto phone = m_kept.find(serial);
    if (phone == m_kept.end()) {
        return 0;
    }
    const auto kept = phone->second.find(folderKey(folder));
    return kept == phone->second.end() ? 0 : kept->second.dropped;
}

void LogicConsole::clear(const QString& serial, const QString& folder)
{
    const auto phone = m_kept.find(serial);
    if (phone == m_kept.end()) {
        return;
    }
    phone->second.erase(folderKey(folder));
    if (phone->second.empty()) {
        m_kept.erase(phone);
    }
}

}
