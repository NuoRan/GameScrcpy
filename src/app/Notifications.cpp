#include "Notifications.h"

#include "AppSettings.h"
#include "AppUpdates.h"
#include "McpServer.h"

#include <gs/base/Log.h>

#include <QJSEngine>

#include <string>
#include <string_view>
#include <utility>

namespace gs::app {

namespace {

constexpr QLatin1StringView kMcp("mcp");
constexpr QLatin1StringView kRecording("recording");
constexpr QLatin1StringView kLogic("logic");
constexpr QLatin1StringView kUpdate("update");
constexpr QLatin1StringView kTray("tray");
constexpr QLatin1StringView kGeneral("notice");

std::string_view kindName(NoticeKind kind) noexcept
{
    switch (kind) {
    case NoticeKind::Mcp:
        return "mcp";
    case NoticeKind::Recording:
        return "recording";
    case NoticeKind::Logic:
        return "logic";
    case NoticeKind::Update:
        return "update";
    case NoticeKind::Tray:
        return "tray";
    case NoticeKind::General:
        break;
    }
    return "notice";
}

QString tagOf(NoticeKind kind)
{
    switch (kind) {
    case NoticeKind::Mcp:
        return QString(kMcp);
    case NoticeKind::Recording:
        return QString(kRecording);
    case NoticeKind::Logic:
        return QString(kLogic);
    case NoticeKind::Update:
        return QString(kUpdate);
    case NoticeKind::General:
        return {};
    case NoticeKind::Tray:
        break;
    }
    return QString(kTray);
}

QString launchOf(NoticeKind kind, const NoticeTarget& target)
{
    if (kind == NoticeKind::Logic) {
        return QString(kLogic) + u':' + target.serial;
    }
    if (kind != NoticeKind::General) {
        return {};
    }
    switch (target.kind) {
    case NoticeTarget::Kind::Phone:
        return QString(kGeneral) + u":phone:" + target.serial;
    case NoticeTarget::Kind::Task:
        return QString(kGeneral) + u":task:" + target.task;
    case NoticeTarget::Kind::Main:
        break;
    }
    return QString(kGeneral) + u":main";
}

QString payloadOf(const QString& action)
{
    const qsizetype at = action.indexOf(u':');
    if (at < 0) {
        return {};
    }
    const qsizetype next = action.indexOf(u':', at + 1);
    return next < 0 ? QString() : action.mid(next + 1);
}

}

bool noticeAllowed(const settings::NoticeSwitches& switches, NoticeKind kind) noexcept
{
    switch (kind) {
    case NoticeKind::Mcp:
        return switches.mcp;
    case NoticeKind::Recording:
        return switches.clip;
    case NoticeKind::Logic:
        return switches.logic;
    case NoticeKind::Update:
        return switches.update;
    case NoticeKind::General:
    case NoticeKind::Tray:
        break;
    }
    return true;
}

Notifications::Notifications(AppSettings& settings, QObject* parent) : QObject(parent), m_settings(settings)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
}

Notifications::~Notifications()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

Notifications* Notifications::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void Notifications::useSystem(bool available, Transport transport)
{
    const bool was = m_available;
    m_available = available;
    m_transport = std::move(transport);
    if (was != m_available) {
        emit availableChanged();
    }
}

void Notifications::useTray(Tray tray)
{
    m_tray = std::move(tray);
}

void Notifications::useOpener(Opener opener)
{
    m_opener = std::move(opener);
}

void Notifications::useMirrorCount(MirrorCount count)
{
    m_mirrors = std::move(count);
}

void Notifications::attachMcp(McpServer& mcp)
{
    m_mcp = &mcp;
    connect(&mcp, &McpServer::approvalChanged, this, [this] {
        if (m_mcp != nullptr) {
            static_cast<void>(announceMcp(m_mcp->approval()));
        }
    });
}

void Notifications::attachUpdates(AppUpdates& updates)
{
    m_updates = &updates;
    connect(&updates, &AppUpdates::found, this, [this](const QString& version, const QString& note,
                                                       const QString& url) {
        static_cast<void>(offerUpdate(version, note, url));
    });
}

settings::NoticeSwitches Notifications::switches() const
{
    return m_settings.effective({}).noticeSwitches;
}

bool Notifications::allowed(NoticeKind kind) const
{
    return noticeAllowed(switches(), kind);
}

bool Notifications::mirrorsOn() const
{
    return m_mirrors && m_mirrors() > 0;
}

NoticeResult Notifications::announceMcp(const QString& client)
{
    if (client.isEmpty()) {
        m_mcpClient.clear();
        log::debug("notice", "mcp: nobody is waiting for an approval");
        return NoticeResult::Suppressed;
    }
    if (client == m_mcpClient) {
        log::debug("notice", "mcp: {} was already announced", client.toStdString());
        return NoticeResult::Suppressed;
    }
    Notice notice;
    notice.kind = NoticeKind::Mcp;
    notice.title = tr("%1 wants to use GameScrcpy").arg(client);
    notice.body = tr("Connects through MCP");
    notice.tag = tagOf(NoticeKind::Mcp);
    notice.launch = QStringLiteral("mcp:open");
    notice.buttons = {{tr("View"), QStringLiteral("mcp:open")}, {tr("Refuse"), QStringLiteral("mcp:refuse")}};
    const NoticeResult result = send(notice);
    if (result == NoticeResult::Shown) {
        m_mcpClient = client;
    }
    return result;
}

void Notifications::refuseMcp()
{
    if (m_mcp != nullptr && !m_mcpClient.isEmpty()) {
        m_mcp->approve(m_mcpClient, false, false);
    }
    m_mcpClient.clear();
}

NoticeResult Notifications::send(const Notice& notice)
{
    if (!allowed(notice.kind)) {
        log::info("notice", "{}: turned off in settings", kindName(notice.kind));
        return NoticeResult::Suppressed;
    }
    if (m_available && m_transport) {
        if (m_transport(notice, [this](const QString& action) { handleAction(action); })) {
            m_unavailableLogged = false;
            log::info("notice", "{}: shown by windows", kindName(notice.kind));
            return NoticeResult::Shown;
        }
        log::message(m_unavailableLogged ? log::Level::Debug : log::Level::Warning, "notice",
                     "{}: windows did not show it", kindName(notice.kind));
    }
    if (m_tray && m_tray(notice.title, notice.body, notice.target)) {
        m_unavailableLogged = false;
        log::info("notice", "{}: shown as a notification area balloon", kindName(notice.kind));
        return NoticeResult::Shown;
    }
    const std::string_view why = m_available
                                     ? "neither windows nor the notification area showed it"
                                     : "windows notifications are unavailable and the notification area refused it";
    if (m_unavailableLogged) {
        log::debug("notice", "{}: {}: \"{}\"", kindName(notice.kind), why, notice.title.toStdString());
    } else {
        m_unavailableLogged = true;
        log::warning("notice", "{}: {}: \"{}\"; until a notice is shown, the next ones that fail are debug lines",
                     kindName(notice.kind), why, notice.title.toStdString());
    }
    return NoticeResult::Unavailable;
}

NoticeResult Notifications::sendNotice(NoticeKind kind, const QString& title, const QString& body,
                                       const NoticeTarget& target, const QString& action)
{
    Notice notice;
    notice.kind = kind;
    notice.title = title;
    notice.body = body;
    notice.tag = tagOf(kind);
    notice.target = target;
    notice.launch = action.isEmpty() ? launchOf(kind, target) : action;
    return send(notice);
}

NoticeResult Notifications::sendRecording(const QVariantMap& info)
{
    const QString folder = info.value(QStringLiteral("folder")).toString();
    if (folder.isEmpty()) {
        log::warning("notice", "recording: no folder to open, so nothing is announced");
        return NoticeResult::Unavailable;
    }
    Notice notice;
    notice.kind = NoticeKind::Recording;
    notice.title = tr("Recording saved · %1").arg(info.value(QStringLiteral("duration")).toString());
    notice.body = tr("%1 · %2").arg(info.value(QStringLiteral("phone")).toString(),
                                    info.value(QStringLiteral("size")).toString());
    notice.tag = tagOf(NoticeKind::Recording);
    notice.launch = QStringLiteral("recording:open:") + folder;
    notice.buttons = {{tr("Open"), QStringLiteral("recording:open:") + folder},
                      {tr("Show in folder"), QStringLiteral("recording:reveal:") + folder}};
    return send(notice);
}

NoticeResult Notifications::offerUpdate(const QString& version, const QString& note, const QString& url)
{
    if (version.isEmpty() || url.isEmpty()) {
        log::warning("notice", "update: no version or download address, so nothing is announced");
        return NoticeResult::Unavailable;
    }
    Notice notice;
    notice.kind = NoticeKind::Update;
    notice.title = tr("New version %1").arg(version);
    notice.body = note;
    notice.tag = tagOf(NoticeKind::Update);
    notice.launch = QStringLiteral("update:download:") + url;
    notice.buttons = {{tr("Download"), QStringLiteral("update:download:") + url}};
    const NoticeResult result = send(notice);
    if (result == NoticeResult::Suppressed) {
        return result;
    }
    if (!mirrorsOn()) {
        m_pendingUpdate = {{QStringLiteral("version"), version},
                           {QStringLiteral("note"), note},
                           {QStringLiteral("url"), url}};
        emit pendingUpdateChanged();
    }
    return result;
}

NoticeResult Notifications::sendStillInTray()
{
    if (m_settings.stillRunningNoticeShown()) {
        log::info("notice", "tray: the first-stay-in-the-tray notice was already shown once");
        return NoticeResult::Suppressed;
    }
    Notice notice;
    notice.kind = NoticeKind::Tray;
    notice.title = tr("GameScrcpy is minimized to the tray");
    notice.body = tr("Mirroring and tasks keep running in the background");
    notice.tag = tagOf(NoticeKind::Tray);
    notice.launch = QStringLiteral("tray:show");
    const NoticeResult result = send(notice);
    if (result == NoticeResult::Shown) {
        m_settings.markStillRunningNoticeShown();
    }
    return result;
}

void Notifications::handleAction(const QString& action)
{
    const QString kind = action.section(u':', 0, 0);
    const QString verb = action.section(u':', 1, 1);
    if (kind == kMcp) {
        if (verb == u"open") {
            emit mcpApprovalWanted();
        } else if (verb == u"refuse") {
            refuseMcp();
        }
        return;
    }
    if (kind == kRecording) {
        const QString folder = payloadOf(action);
        if (folder.isEmpty()) {
            return;
        }
        if (verb == u"open" || verb == u"reveal") {
            emit recordingWanted(folder, verb == u"reveal");
        }
        return;
    }
    if (kind == kLogic) {
        const QString serial = action.section(u':', 1);
        NoticeTarget target{.kind = NoticeTarget::Kind::Phone, .serial = serial};
        if (serial.isEmpty()) {
            target = NoticeTarget{};
        }
        if (m_opener) {
            m_opener(target);
        }
        return;
    }
    if (kind == kGeneral) {
        NoticeTarget target;
        if (verb == u"phone") {
            target = NoticeTarget{.kind = NoticeTarget::Kind::Phone, .serial = payloadOf(action)};
        } else if (verb == u"task") {
            target = NoticeTarget{.kind = NoticeTarget::Kind::Task, .task = payloadOf(action)};
        }
        if (m_opener) {
            m_opener(target);
        }
        return;
    }
    if (kind == kUpdate && m_updates != nullptr) {
        const QString url = payloadOf(action);
        if (!url.isEmpty()) {
            m_updates->download(url);
        }
        return;
    }
    if (kind == kTray) {
        emit stillInTrayWanted();
    }
}

void Notifications::dismissUpdate()
{
    if (m_pendingUpdate.isEmpty()) {
        return;
    }
    m_pendingUpdate.clear();
    emit pendingUpdateChanged();
}

}