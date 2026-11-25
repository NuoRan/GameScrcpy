#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

class QJSEngine;
class QNetworkAccessManager;
class QNetworkReply;
class QQmlEngine;

namespace gs::app {

class AppSettings;

struct AppRelease {
    std::string version;
    std::string note;
    std::string url;

    friend bool operator==(const AppRelease&, const AppRelease&) = default;
};

class AppUpdates final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged FINAL)
    Q_PROPERTY(QVariantMap release READ release NOTIFY releaseChanged FINAL)

public:
    using Route = std::function<QUrl(const QUrl&)>;

    static constexpr std::string_view kLatestRelease = "https://api.github.com/repos/NuoRan/GameScrcpy/releases/latest";

    explicit AppUpdates(AppSettings& settings, QObject* parent = nullptr);
    ~AppUpdates() override;
    AppUpdates(const AppUpdates&) = delete;
    AppUpdates& operator=(const AppUpdates&) = delete;

    static AppUpdates* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static AppUpdates* instance() noexcept { return s_instance; }

    void setRoute(Route route);
    void checkWhenDue();
    Q_INVOKABLE void check();

    [[nodiscard]] bool checking() const noexcept { return m_reply != nullptr; }
    [[nodiscard]] QVariantMap release() const;
    [[nodiscard]] std::optional<AppRelease> offered() const noexcept { return m_offered; }
    Q_INVOKABLE void skip(const QString& version);
    Q_INVOKABLE void download(const QString& url) const;

    [[nodiscard]] static std::optional<AppRelease> readLatest(const QByteArray& body, std::string_view currentVersion);

signals:
    void checkingChanged();
    void releaseChanged();
    void found(const QString& version, const QString& note, const QString& url);

private:
    void finish(QNetworkReply* reply);

    static inline AppUpdates* s_instance = nullptr;

    AppSettings& m_settings;
    Route m_route;
    QNetworkAccessManager* m_network = nullptr;
    QPointer<QNetworkReply> m_reply;
    std::optional<AppRelease> m_offered;
};

}