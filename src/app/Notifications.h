#pragma once

#include "Settings.h"
#include "TrayNotices.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class AppSettings;
class AppUpdates;
class McpServer;

enum class NoticeKind : std::uint8_t { Mcp, Recording, Logic, Update, Tray };

enum class NoticeResult : std::uint8_t { Shown, Suppressed, Unavailable };

struct NoticeButton {
    QString label;
    QString action;
};

struct Notice {
    NoticeKind kind = NoticeKind::Logic;
    NoticeTarget target;
    QString title;
    QString body;
    QString tag;
    QString launch;
    QList<NoticeButton> buttons;
};

[[nodiscard]] bool noticeAllowed(const settings::NoticeSwitches& switches, NoticeKind kind) noexcept;

class Notifications final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool available READ available NOTIFY availableChanged FINAL)
    Q_PROPERTY(QVariantMap pendingUpdate READ pendingUpdate NOTIFY pendingUpdateChanged FINAL)

public:
    using Transport = std::function<bool(const Notice&, std::function<void(const QString& action)>)>;
    using Tray = std::function<bool(const QString& title, const QString& body, const NoticeTarget& target)>;
    using Opener = std::function<void(const NoticeTarget& target)>;
    using MirrorCount = std::function<int()>;

    explicit Notifications(AppSettings& settings, QObject* parent = nullptr);
    ~Notifications() override;
    Notifications(const Notifications&) = delete;
    Notifications& operator=(const Notifications&) = delete;

    static Notifications* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static Notifications* instance() noexcept { return s_instance; }

    void useSystem(bool available, Transport transport);
    void useTray(Tray tray);
    void useOpener(Opener opener);
    void useMirrorCount(MirrorCount count);
    void attachMcp(McpServer& mcp);
    void attachUpdates(AppUpdates& updates);

    [[nodiscard]] bool available() const noexcept { return m_available; }
    [[nodiscard]] bool allowed(NoticeKind kind) const;
    [[nodiscard]] settings::NoticeSwitches switches() const;
    [[nodiscard]] QVariantMap pendingUpdate() const { return m_pendingUpdate; }
    Q_INVOKABLE void dismissUpdate();

    [[nodiscard]] NoticeResult send(const Notice& notice);
    [[nodiscard]] NoticeResult sendNotice(NoticeKind kind, const QString& title, const QString& body,
                                          const NoticeTarget& target, const QString& action = {});
    [[nodiscard]] NoticeResult sendRecording(const QVariantMap& info);
    [[nodiscard]] NoticeResult offerUpdate(const QString& version, const QString& note, const QString& url);
    [[nodiscard]] NoticeResult sendStillInTray();
    [[nodiscard]] NoticeResult announceMcp(const QString& client);
    Q_INVOKABLE void refuseMcp();

    void handleAction(const QString& action);

signals:
    void availableChanged();
    void pendingUpdateChanged();
    void mcpApprovalWanted();
    void recordingOpenWanted(const QString& folder);
    void recordingRevealWanted(const QString& folder);
    void updateDownloadWanted(const QString& url);
    void stillInTrayWanted();

private:
    [[nodiscard]] bool mirrorsOn() const;

    static inline Notifications* s_instance = nullptr;

    AppSettings& m_settings;
    bool m_available = false;
    Transport m_transport;
    Tray m_tray;
    Opener m_opener;
    MirrorCount m_mirrors;
    QPointer<McpServer> m_mcp;
    QPointer<AppUpdates> m_updates;
    QVariantMap m_pendingUpdate;
    QString m_mcpClient;
};

}