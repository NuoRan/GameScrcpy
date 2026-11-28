#include "AdbConsole.h"

#include "ProblemText.h"

#include <QSaveFile>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace gs::app {

namespace {

constexpr std::size_t kMostOutput = 1U << 20U;

bool separates(QChar c)
{
    return c.isSpace() || QStringView(u";&|()<>'\"`$").contains(c);
}

std::vector<QStringView> wordsOf(QStringView command)
{
    std::vector<QStringView> words;
    qsizetype at = 0;
    while (at < command.size()) {
        while (at < command.size() && separates(command[at])) {
            ++at;
        }
        const qsizetype start = at;
        while (at < command.size() && !separates(command[at])) {
            ++at;
        }
        if (at > start) {
            words.push_back(command.sliced(start, at - start));
        }
    }
    return words;
}

bool hasWord(const std::vector<QStringView>& words, QStringView wanted)
{
    return std::ranges::any_of(words, [wanted](QStringView word) { return word == wanted; });
}

bool hasPair(const std::vector<QStringView>& words, QStringView first, QStringView second)
{
    for (std::size_t i = 0; i + 1 < words.size(); ++i) {
        if (words[i] == first && words[i + 1] == second) {
            return true;
        }
    }
    return false;
}

bool removes(QStringView word)
{
    if (!word.startsWith(u'-')) {
        return false;
    }
    if (word == u"--recursive" || word == u"--force" || word == u"--no-preserve-root") {
        return true;
    }
    const QStringView letters = word.mid(1);
    return letters.contains(u'r') || letters.contains(u'R') || letters.contains(u'f');
}

bool digits(QStringView text)
{
    return !text.isEmpty() && std::ranges::all_of(text, [](QChar c) { return c >= u'0' && c <= u'9'; });
}

QString summaryOf(const adb::AdbError& error)
{
    std::string_view code = "adb.unexpected";
    switch (error.kind) {
    case adb::AdbErrorKind::ServerUnavailable:
    case adb::AdbErrorKind::LaunchFailed:
    case adb::AdbErrorKind::ServerTooOld:
        code = "adb.not-running";
        break;
    case adb::AdbErrorKind::Rejected:
        code = "adb.refused";
        break;
    case adb::AdbErrorKind::Io:
        code = "adb.connection-lost";
        break;
    case adb::AdbErrorKind::TimedOut:
        code = "adb.timeout";
        break;
    case adb::AdbErrorKind::Cancelled:
        code = "adb.cancelled";
        break;
    case adb::AdbErrorKind::LocalFile:
        code = "adb.local-file";
        break;
    case adb::AdbErrorKind::Protocol:
        break;
    }
    return ProblemText::of(code).summary;
}

}

DangerKind dangerOf(QStringView command)
{
    const std::vector<QStringView> words = wordsOf(command);
    if (words.empty()) {
        return DangerKind::None;
    }
    if (hasWord(words, u"reboot")) {
        return DangerKind::Reboot;
    }
    if (hasWord(words, u"rm") && std::ranges::any_of(words, removes)) {
        return DangerKind::Remove;
    }
    if (hasPair(words, u"pm", u"clear")) {
        return DangerKind::ClearData;
    }
    if (hasPair(words, u"pm", u"uninstall")) {
        return DangerKind::Uninstall;
    }
    if (std::ranges::any_of(words, [](QStringView word) { return word == u"wipe" || word.startsWith(u"wipe_"); })) {
        return DangerKind::Wipe;
    }
    if (hasWord(words, u"format")) {
        return DangerKind::Format;
    }
    if (hasWord(words, u"dd")) {
        return DangerKind::DiskWrite;
    }
    if (hasWord(words, u"setprop") &&
        std::ranges::any_of(words, [](QStringView word) { return word.startsWith(u"persist."); })) {
        return DangerKind::Persist;
    }
    if (hasPair(words, u"svc", u"power")) {
        return DangerKind::Power;
    }
    return DangerKind::None;
}

std::string_view dangerName(DangerKind kind) noexcept
{
    switch (kind) {
    case DangerKind::Reboot:
        return "reboot";
    case DangerKind::Remove:
        return "remove";
    case DangerKind::ClearData:
        return "clearData";
    case DangerKind::Uninstall:
        return "uninstall";
    case DangerKind::Wipe:
        return "wipe";
    case DangerKind::Format:
        return "format";
    case DangerKind::DiskWrite:
        return "diskWrite";
    case DangerKind::Persist:
        return "persist";
    case DangerKind::Power:
        return "power";
    case DangerKind::None:
        break;
    }
    return "none";
}

std::optional<LogLevel> logLevelFromLetter(QChar letter) noexcept
{
    switch (letter.unicode()) {
    case u'V':
        return LogLevel::Verbose;
    case u'D':
        return LogLevel::Debug;
    case u'I':
        return LogLevel::Info;
    case u'W':
        return LogLevel::Warn;
    case u'E':
        return LogLevel::Error;
    case u'F':
        return LogLevel::Fatal;
    default:
        return std::nullopt;
    }
}

QChar logLevelLetter(LogLevel level) noexcept
{
    switch (level) {
    case LogLevel::Verbose:
        return u'V';
    case LogLevel::Debug:
        return u'D';
    case LogLevel::Info:
        return u'I';
    case LogLevel::Warn:
        return u'W';
    case LogLevel::Error:
        return u'E';
    case LogLevel::Fatal:
        return u'F';
    }
    return u'V';
}

std::optional<LogcatLine> parseLogcatLine(QStringView text)
{
    qsizetype at = 0;
    const auto token = [&text, &at] {
        while (at < text.size() && text[at] == u' ') {
            ++at;
        }
        const qsizetype start = at;
        while (at < text.size() && text[at] != u' ') {
            ++at;
        }
        return text.sliced(start, at - start);
    };
    const QStringView date = token();
    const QStringView time = token();
    const QStringView pid = token();
    const QStringView tid = token();
    const QStringView levelText = token();
    if (date.size() != 5 || date[2] != u'-' || !digits(date.first(2)) || !digits(date.sliced(3, 2))) {
        return std::nullopt;
    }
    if (time.size() < 9 || time[2] != u':' || time[5] != u':' || time[8] != u'.') {
        return std::nullopt;
    }
    if (!digits(pid) || !digits(tid) || levelText.size() != 1) {
        return std::nullopt;
    }
    const std::optional<LogLevel> level = logLevelFromLetter(levelText.front());
    if (!level) {
        return std::nullopt;
    }
    while (at < text.size() && text[at] == u' ') {
        ++at;
    }
    const QStringView rest = text.sliced(at);
    qsizetype split = -1;
    for (qsizetype i = 0; i < rest.size(); ++i) {
        if (rest[i] != u':') {
            continue;
        }
        if (i + 1 == rest.size() || rest[i + 1] == u' ') {
            split = i;
            break;
        }
    }
    if (split < 0) {
        return std::nullopt;
    }
    LogcatLine line;
    line.time = date.toString() + u' ' + time.toString();
    line.level = level;
    line.tag = rest.first(split).trimmed().toString();
    qsizetype messageAt = split + 1;
    if (messageAt < rest.size() && rest[messageAt] == u' ') {
        ++messageAt;
    }
    line.message = rest.sliced(messageAt).toString();
    return line;
}

AdbLogModel::AdbLogModel(QObject* parent) : QAbstractListModel(parent) {}

int AdbLogModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_visible.size());
}

const LogcatLine& AdbLogModel::lineAt(int row) const
{
    return m_lines[static_cast<std::size_t>(m_visible[static_cast<std::size_t>(row)] - m_first)];
}

QVariant AdbLogModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const LogcatLine& line = lineAt(index.row());
    switch (role) {
    case TimeRole:
        return line.time;
    case LevelRole:
        return line.level ? QString(logLevelLetter(*line.level)) : QString();
    case TagRole:
        return line.tag;
    case MessageRole:
        return line.message;
    default:
        return {};
    }
}

QHash<int, QByteArray> AdbLogModel::roleNames() const
{
    return {{TimeRole, "time"}, {LevelRole, "level"}, {TagRole, "tag"}, {MessageRole, "message"}};
}

bool AdbLogModel::shown(const LogcatLine& line) const
{
    if (line.level && static_cast<int>(*line.level) < m_minimumLevel) {
        return false;
    }
    if (m_filter.isEmpty()) {
        return true;
    }
    return line.tag.contains(m_filter, Qt::CaseInsensitive) || line.message.contains(m_filter, Qt::CaseInsensitive);
}

void AdbLogModel::append(std::vector<LogcatLine> lines)
{
    if (m_paused || lines.empty()) {
        return;
    }
    std::vector<quint64> added;
    added.reserve(lines.size());
    quint64 number = m_next;
    for (const LogcatLine& line : lines) {
        if (shown(line)) {
            added.push_back(number);
        }
        m_lines.push_back(line);
        ++number;
    }
    if (!added.empty()) {
        beginInsertRows({}, static_cast<int>(m_visible.size()), static_cast<int>(m_visible.size() + added.size() - 1));
        m_visible.insert(m_visible.end(), added.begin(), added.end());
        endInsertRows();
    }
    m_next = number;
    const auto excess = static_cast<quint64>(m_lines.size()) > static_cast<quint64>(kMostLines)
                            ? m_lines.size() - static_cast<std::size_t>(kMostLines)
                            : 0;
    if (excess == 0) {
        return;
    }
    const quint64 firstKept = m_first + excess;
    std::size_t dropped = 0;
    while (dropped < m_visible.size() && m_visible[dropped] < firstKept) {
        ++dropped;
    }
    if (dropped > 0) {
        beginRemoveRows({}, 0, static_cast<int>(dropped - 1));
    }
    m_visible.erase(m_visible.begin(), m_visible.begin() + static_cast<qsizetype>(dropped));
    m_lines.erase(m_lines.begin(), m_lines.begin() + static_cast<qsizetype>(excess));
    m_first = firstKept;
    if (dropped > 0) {
        endRemoveRows();
    }
}

void AdbLogModel::clear()
{
    beginResetModel();
    m_lines.clear();
    m_visible.clear();
    m_first = m_next;
    endResetModel();
}

void AdbLogModel::setMinimumLevel(int level)
{
    if (level == m_minimumLevel) {
        return;
    }
    m_minimumLevel = level;
    rebuild();
}

void AdbLogModel::setTextFilter(const QString& text)
{
    if (text == m_filter) {
        return;
    }
    m_filter = text;
    rebuild();
}

void AdbLogModel::setPaused(bool paused)
{
    m_paused = paused;
}

void AdbLogModel::rebuild()
{
    beginResetModel();
    m_visible.clear();
    for (quint64 number = m_first; number < m_next; ++number) {
        if (shown(m_lines[static_cast<std::size_t>(number - m_first)])) {
            m_visible.push_back(number);
        }
    }
    endResetModel();
}

QString AdbLogModel::text() const
{
    QString text;
    for (const quint64 number : m_visible) {
        const LogcatLine& line = m_lines[static_cast<std::size_t>(number - m_first)];
        text += line.time + u' ' + (line.level ? QString(logLevelLetter(*line.level)) : QString(u' ')) + u' '
                + line.tag + QStringLiteral(": ") + line.message + u'\n';
    }
    return text;
}

AdbConsole::AdbConsole(adb::AdbClient adb, QString serial, QString phoneName, Availability availability,
                       QObject* parent)
    : QObject(parent)
    , m_adb(adb)
    , m_serial(std::move(serial))
    , m_phoneName(std::move(phoneName))
    , m_availability(std::move(availability))
    , m_worker([this](const std::stop_token& stop) { work(stop); })
{
    m_online = m_availability ? m_availability() : false;
}

AdbConsole::~AdbConsole()
{
    {
        const std::lock_guard lock(m_processMutex);
        if (m_process != nullptr) {
            m_process->interrupt();
        }
        if (m_logProcess != nullptr) {
            m_logProcess->interrupt();
        }
    }
    m_worker.request_stop();
    if (m_worker.joinable()) {
        m_worker.join();
    }
    m_logWorker.request_stop();
    if (m_logWorker.joinable()) {
        m_logWorker.join();
    }
}

void AdbConsole::refreshAvailability()
{
    const bool online = m_availability ? m_availability() : false;
    if (online == m_online) {
        return;
    }
    m_online = online;
    emit onlineChanged();
    if (!online) {
        stop();
        stopLog();
    }
}

void AdbConsole::run(const QString& command)
{
    const QString trimmed = command.trimmed();
    if (trimmed.isEmpty() || m_running || !m_online) {
        return;
    }
    const std::string serial = m_serial.toStdString();
    const std::string text = trimmed.toStdString();
    m_running = true;
    m_stopRequested.store(false, std::memory_order_release);
    emit runningChanged();
    emit outputAdded(QStringLiteral("command"), QStringLiteral("$ ") + trimmed);
    post([this, serial, text] { execute(serial, text); });
}

void AdbConsole::stop()
{
    if (!m_running) {
        return;
    }
    m_stopRequested.store(true, std::memory_order_release);
    const std::lock_guard lock(m_processMutex);
    if (m_process != nullptr) {
        m_process->interrupt();
    }
}

void AdbConsole::startLog()
{
    if (m_logging || !m_online) {
        return;
    }
    if (m_logWorker.joinable()) {
        m_logWorker.request_stop();
        m_logWorker.join();
    }
    m_logging = true;
    m_logProblem.clear();
    m_logStopped.store(false, std::memory_order_release);
    const std::string serial = m_serial.toStdString();
    emit loggingChanged();
    m_logWorker = std::jthread([this, serial](const std::stop_token& stop) { pumpLog(stop, serial); });
}

void AdbConsole::stopLog()
{
    if (!m_logging) {
        return;
    }
    m_logStopped.store(true, std::memory_order_release);
    {
        const std::lock_guard lock(m_processMutex);
        if (m_logProcess != nullptr) {
            m_logProcess->interrupt();
        }
    }
    m_logWorker.request_stop();
}

void AdbConsole::clearLog()
{
    m_logModel.clear();
    emit logCountChanged();
}

void AdbConsole::setLogLevel(int level)
{
    m_logModel.setMinimumLevel(level);
    emit logCountChanged();
}

void AdbConsole::setLogFilter(const QString& text)
{
    m_logModel.setTextFilter(text);
    emit logCountChanged();
}

void AdbConsole::setLogPaused(bool paused)
{
    if (paused == m_logModel.paused()) {
        return;
    }
    m_logModel.setPaused(paused);
    emit logPausedChanged();
}

bool AdbConsole::saveLog(const QUrl& file)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (path.isEmpty()) {
        return false;
    }
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    const QByteArray bytes = m_logModel.text().toUtf8();
    if (out.write(bytes) != bytes.size() || !out.commit()) {
        return false;
    }
    return true;
}

QString AdbConsole::dangerKind(const QString& command) const
{
    const std::string_view name = dangerName(dangerOf(command));
    return QString::fromLatin1(name.data(), static_cast<qsizetype>(name.size()));
}

QString AdbConsole::dangerSummary(const QString& command) const
{
    switch (dangerOf(command)) {
    case DangerKind::Reboot:
        return tr("The phone restarts now.");
    case DangerKind::Remove:
        return tr("These files or folders are deleted for good.");
    case DangerKind::ClearData:
        return tr("All data of this app is wiped.");
    case DangerKind::Uninstall:
        return tr("This app is removed from the phone.");
    case DangerKind::Wipe:
        return tr("The phone's data is erased.");
    case DangerKind::Format:
        return tr("This storage is formatted, and everything on it is erased.");
    case DangerKind::DiskWrite:
        return tr("This writes raw bytes over a disk or a file.");
    case DangerKind::Persist:
        return tr("This setting stays on the phone after a restart.");
    case DangerKind::Power:
        return tr("This switches the phone off or restarts it.");
    case DangerKind::None:
        break;
    }
    return {};
}

void AdbConsole::post(std::function<void()> task)
{
    {
        const std::lock_guard lock(m_mutex);
        m_tasks.push_back(std::move(task));
    }
    m_wake.notify_one();
}

void AdbConsole::work(const std::stop_token& stop)
{
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_mutex);
            if (!m_wake.wait(lock, stop, [this] { return !m_tasks.empty(); })) {
                return;
            }
            task = std::move(m_tasks.front());
            m_tasks.pop_front();
        }
        task();
        if (stop.stop_requested()) {
            return;
        }
    }
}

void AdbConsole::execute(const std::string& serial, const std::string& command)
{
    adb::AdbResult<adb::ShellProcess> process = m_adb.spawn(serial, command);
    if (!process) {
        qInfo("adb console on %s: %s could not start: %s", serial.c_str(), command.c_str(),
              process.error().message.c_str());
        const QString problem = summaryOf(process.error());
        QMetaObject::invokeMethod(this, [this, problem] {
            emit outputAdded(QStringLiteral("error"), problem);
            finishCommand();
        }, Qt::QueuedConnection);
        return;
    }
    {
        const std::lock_guard lock(m_processMutex);
        m_process = &*process;
    }
    QString out;
    QString err;
    int exitCode = -1;
    bool ended = false;
    bool tooMuch = false;
    for (;;) {
        const std::optional<adb::ShellPacket> packet = process->read();
        if (!packet) {
            break;
        }
        const std::span<const std::uint8_t> data = packet->data;
        const QString text = QString::fromUtf8(reinterpret_cast<const char*>(data.data()),
                                               static_cast<qsizetype>(data.size()));
        const auto id = static_cast<adb::ShellPacketId>(packet->id);
        if (id == adb::ShellPacketId::Stdout) {
            out += text;
        } else if (id == adb::ShellPacketId::Stderr) {
            err += text;
        } else if (id == adb::ShellPacketId::Exit) {
            exitCode = packet->data.empty() ? 0 : static_cast<int>(packet->data.front());
            ended = true;
            break;
        }
        if (static_cast<std::size_t>(out.size() + err.size()) > kMostOutput) {
            tooMuch = true;
            process->interrupt();
            break;
        }
    }
    {
        const std::lock_guard lock(m_processMutex);
        m_process = nullptr;
    }
    const bool stopped = m_stopRequested.load(std::memory_order_acquire);
    QMetaObject::invokeMethod(this, [this, out, err, exitCode, stopped, ended, tooMuch] {
        if (!out.isEmpty()) {
            emit outputAdded(QStringLiteral("out"), out);
        }
        if (!err.isEmpty()) {
            emit outputAdded(QStringLiteral("error"), err);
        }
        if (tooMuch) {
            emit outputAdded(QStringLiteral("error"), tr("The command wrote more output than the console can show"));
        } else if (!stopped && !ended) {
            emit outputAdded(QStringLiteral("error"), ProblemText::of("adb.connection-lost").summary);
        } else if (!stopped && exitCode != 0) {
            emit outputAdded(QStringLiteral("exit"), tr("Exit code %1").arg(exitCode));
        }
        finishCommand();
    }, Qt::QueuedConnection);
}

void AdbConsole::finishCommand()
{
    m_running = false;
    m_stopRequested.store(false, std::memory_order_release);
    emit runningChanged();
}

void AdbConsole::pumpLog(const std::stop_token& stop, std::string serial)
{
    adb::AdbResult<adb::ShellProcess> process = m_adb.spawn(serial, "logcat -v threadtime");
    if (!process) {
        qInfo("adb console on %s: logcat could not start: %s", serial.c_str(), process.error().message.c_str());
        const QString problem = summaryOf(process.error());
        const QString said = QString::fromStdString(process.error().message).trimmed();
        const QString text = said.isEmpty() || said == problem ? problem : QStringLiteral("%1 (%2)").arg(problem, said);
        QMetaObject::invokeMethod(this, [this, text] { logEnded(text); }, Qt::QueuedConnection);
        return;
    }
    {
        const std::lock_guard lock(m_processMutex);
        m_logProcess = &*process;
    }
    std::string buffer;
    std::string errors;
    std::vector<LogcatLine> lines;
    bool told = false;
    int exitCode = 0;
    for (;;) {
        if (stop.stop_requested() || m_logStopped.load(std::memory_order_acquire)) {
            break;
        }
        const std::optional<adb::ShellPacket> packet = process->read();
        if (!packet) {
            break;
        }
        const auto id = static_cast<adb::ShellPacketId>(packet->id);
        if (id == adb::ShellPacketId::Exit) {
            told = true;
            exitCode = packet->data.empty() ? 0 : static_cast<int>(packet->data.front());
            break;
        }
        if (id == adb::ShellPacketId::Stderr) {
            errors.append(reinterpret_cast<const char*>(packet->data.data()), packet->data.size());
            continue;
        }
        if (id != adb::ShellPacketId::Stdout) {
            continue;
        }
        buffer.append(reinterpret_cast<const char*>(packet->data.data()), packet->data.size());
        std::size_t start = 0;
        for (;;) {
            const std::size_t end = buffer.find('\n', start);
            if (end == std::string::npos) {
                break;
            }
            const std::string_view text(buffer.data() + start, end - start);
            const QString line = QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())).trimmed();
            if (std::optional<LogcatLine> parsed = parseLogcatLine(line)) {
                lines.push_back(std::move(*parsed));
            }
            start = end + 1;
        }
        if (start > 0) {
            buffer.erase(0, start);
        }
        if (lines.size() >= 256) {
            QMetaObject::invokeMethod(this, [this, batch = std::move(lines)]() mutable {
                appendLog(std::move(batch));
            }, Qt::QueuedConnection);
            lines.clear();
        }
    }
    if (!lines.empty()) {
        QMetaObject::invokeMethod(this, [this, batch = std::move(lines)]() mutable {
            appendLog(std::move(batch));
        }, Qt::QueuedConnection);
    }
    {
        const std::lock_guard lock(m_processMutex);
        m_logProcess = nullptr;
    }
    const bool asked = stop.stop_requested() || m_logStopped.load(std::memory_order_acquire);
    const QString said = QString::fromUtf8(errors.data(), static_cast<qsizetype>(errors.size())).trimmed();
    QMetaObject::invokeMethod(this, [this, asked, told, exitCode, said] {
        logEnded(asked ? QString() : logProblemOf(told, exitCode, said));
    }, Qt::QueuedConnection);
}

void AdbConsole::appendLog(std::vector<LogcatLine> lines)
{
    const int before = m_logModel.total();
    m_logModel.append(std::move(lines));
    if (m_logModel.total() != before) {
        emit logCountChanged();
    }
}

void AdbConsole::logEnded(const QString& problem)
{
    m_logProblem = problem;
    m_logging = false;
    emit loggingChanged();
}

QString AdbConsole::logProblemOf(bool ended, int exitCode, const QString& said)
{
    if (!ended) {
        return tr("The phone stopped sending its log");
    }
    if (exitCode == 0) {
        return said.isEmpty() ? QString() : said;
    }
    const QString failed = tr("The log ended with exit code %1").arg(exitCode);
    return said.isEmpty() ? failed : QStringLiteral("%1: %2").arg(failed, said);
}

}