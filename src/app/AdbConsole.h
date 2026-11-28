#pragma once

#include <gs/adb/AdbClient.h>

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringView>
#include <QVariant>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace gs::app {

enum class DangerKind : std::uint8_t {
    None,
    Reboot,
    Remove,
    ClearData,
    Uninstall,
    Wipe,
    Format,
    DiskWrite,
    Persist,
    Power,
};

[[nodiscard]] DangerKind dangerOf(QStringView command);
[[nodiscard]] std::string_view dangerName(DangerKind kind) noexcept;

enum class LogLevel : std::uint8_t { Verbose, Debug, Info, Warn, Error, Fatal };

struct LogcatLine {
    QString time;
    std::optional<LogLevel> level;
    QString tag;
    QString message;
};

[[nodiscard]] std::optional<LogcatLine> parseLogcatLine(QStringView text);
[[nodiscard]] std::optional<LogLevel> logLevelFromLetter(QChar letter) noexcept;
[[nodiscard]] QChar logLevelLetter(LogLevel level) noexcept;

class AdbLogModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    static constexpr int kMostLines = 20000;

    enum Role { TimeRole = Qt::UserRole + 1, LevelRole, TagRole, MessageRole };
    Q_ENUM(Role)

    explicit AdbLogModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void append(std::vector<LogcatLine> lines);
    void clear();
    void setMinimumLevel(int level);
    void setTextFilter(const QString& text);
    void setPaused(bool paused);

    [[nodiscard]] int total() const noexcept { return static_cast<int>(m_lines.size()); }
    [[nodiscard]] bool paused() const noexcept { return m_paused; }
    [[nodiscard]] QString text() const;

private:
    [[nodiscard]] const LogcatLine& lineAt(int row) const;
    [[nodiscard]] bool shown(const LogcatLine& line) const;
    void rebuild();

    std::deque<LogcatLine> m_lines;
    std::deque<quint64> m_visible;
    quint64 m_first = 0;
    quint64 m_next = 0;
    int m_minimumLevel = 0;
    QString m_filter;
    bool m_paused = false;
};

class AdbConsole final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The ADB console is opened from a phone")
    Q_PROPERTY(QString serial READ serial CONSTANT FINAL)
    Q_PROPERTY(QString phoneName READ phoneName CONSTANT FINAL)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged FINAL)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged FINAL)
    Q_PROPERTY(bool logging READ logging NOTIFY loggingChanged FINAL)
    Q_PROPERTY(bool logPaused READ logPaused NOTIFY logPausedChanged FINAL)
    Q_PROPERTY(int logCount READ logCount NOTIFY logCountChanged FINAL)
    Q_PROPERTY(QString logProblem READ logProblem NOTIFY loggingChanged FINAL)
    Q_PROPERTY(QAbstractItemModel* logLines READ logLines CONSTANT FINAL)

public:
    using Availability = std::function<bool()>;

    AdbConsole(adb::AdbClient adb, QString serial, QString phoneName, Availability availability,
               QObject* parent = nullptr);
    ~AdbConsole() override;
    AdbConsole(const AdbConsole&) = delete;
    AdbConsole& operator=(const AdbConsole&) = delete;

    [[nodiscard]] const QString& serial() const noexcept { return m_serial; }
    [[nodiscard]] const QString& phoneName() const noexcept { return m_phoneName; }
    [[nodiscard]] bool online() const noexcept { return m_online; }
    [[nodiscard]] bool running() const noexcept { return m_running; }
    [[nodiscard]] bool logging() const noexcept { return m_logging; }
    [[nodiscard]] bool logPaused() const noexcept { return m_logModel.paused(); }
    [[nodiscard]] int logCount() const noexcept { return m_logModel.total(); }
    [[nodiscard]] QString logProblem() const { return m_logProblem; }
    [[nodiscard]] QAbstractItemModel* logLines() { return &m_logModel; }
    [[nodiscard]] const AdbLogModel& logModel() const noexcept { return m_logModel; }

    void refreshAvailability();

    Q_INVOKABLE void run(const QString& command);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void startLog();
    Q_INVOKABLE void stopLog();
    Q_INVOKABLE void clearLog();
    Q_INVOKABLE void setLogLevel(int level);
    Q_INVOKABLE void setLogFilter(const QString& text);
    Q_INVOKABLE void setLogPaused(bool paused);
    [[nodiscard]] Q_INVOKABLE bool saveLog(const QUrl& file);
    [[nodiscard]] Q_INVOKABLE QString dangerKind(const QString& command) const;
    [[nodiscard]] Q_INVOKABLE QString dangerSummary(const QString& command) const;

signals:
    void onlineChanged();
    void runningChanged();
    void loggingChanged();
    void logPausedChanged();
    void logCountChanged();
    void outputAdded(const QString& kind, const QString& text);

private:
    void post(std::function<void()> task);
    void work(const std::stop_token& stop);
    void execute(const std::string& serial, const std::string& command);
    void pumpLog(const std::stop_token& stop, std::string serial);
    void appendLog(std::vector<LogcatLine> lines);
    void logEnded(const QString& problem);
    void finishCommand();
    [[nodiscard]] static QString logProblemOf(bool ended, int exitCode, const QString& said);

    const adb::AdbClient m_adb;
    const QString m_serial;
    const QString m_phoneName;
    const Availability m_availability;
    bool m_online = false;
    bool m_running = false;
    bool m_logging = false;
    QString m_logProblem;
    std::atomic<bool> m_stopRequested{false};
    std::atomic<bool> m_logStopped{false};
    AdbLogModel m_logModel;
    std::mutex m_processMutex;
    adb::ShellProcess* m_process = nullptr;
    adb::ShellProcess* m_logProcess = nullptr;
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::deque<std::function<void()>> m_tasks;
    std::jthread m_worker;
    std::jthread m_logWorker;
};

}