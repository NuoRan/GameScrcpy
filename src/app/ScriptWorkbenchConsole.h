#pragma once

#include <gs/base/Log.h>
#include <gs/script/Report.h>

#include <QDateTime>
#include <QString>

#include <cstddef>
#include <deque>
#include <map>
#include <vector>

namespace gs::app {

struct LogicReport {
    script::ReportKind kind = script::ReportKind::Log;
    log::Level level = log::Level::Info;
    script::StopReason stop = script::StopReason::None;
    QString code;
    QString text;
    QString summary;
    QString file;
    int line = 0;
    int column = 0;
    QString folder;
    QDateTime time;
};

struct LogicPhone {
    QString serial;
    QString name;
    QString folder;
    bool started = false;
    bool running = false;
    bool halted = false;
    QString error;
};

struct LogicLines {
    std::deque<LogicReport> lines;
    std::size_t dropped = 0;
};

class LogicConsole
{
public:
    static constexpr std::size_t kMostLines = 1000;

    void append(const QString& serial, LogicReport report);
    [[nodiscard]] std::vector<LogicReport> lines(const QString& serial, const QString& folder) const;
    [[nodiscard]] std::size_t size(const QString& serial) const;
    [[nodiscard]] std::size_t dropped(const QString& serial, const QString& folder) const;
    void clear(const QString& serial, const QString& folder);

private:
    std::map<QString, std::map<QString, LogicLines>> m_kept;
};

[[nodiscard]] QString folderKey(const QString& folder);
[[nodiscard]] bool sameFolder(const QString& first, const QString& second);

}
