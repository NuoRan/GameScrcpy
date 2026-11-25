#include "AppUpdates.h"

#include "AiNetwork.h"
#include "AppSettings.h"
#include "QtConversions.h"

#include <gs/base/BuildInfo.h>

#include <QDateTime>
#include <QDesktopServices>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QVariantMap>

#include <array>
#include <charconv>
#include <chrono>
#include <utility>

namespace gs::app {

namespace {

constexpr std::chrono::hours kCheckEvery{24};

bool secureUrl(const QUrl& url)
{
    return url.isValid() && url.scheme() == QStringLiteral("https") && !url.host().isEmpty();
}

std::array<int, 3> numbersOf(std::string_view version)
{
    std::array<int, 3> numbers{};
    std::size_t at = 0;
    for (std::size_t index = 0; index < numbers.size() && at <= version.size(); ++index) {
        std::size_t end = version.find('.', at);
        if (end == std::string_view::npos) {
            end = version.size();
        }
        std::string_view part = version.substr(at, end - at);
        while (!part.empty() && (part.back() < '0' || part.back() > '9')) {
            part.remove_suffix(1);
        }
        int value = 0;
        static_cast<void>(std::from_chars(part.data(), part.data() + part.size(), value));
        numbers[index] = value;
        at = end + 1;
    }
    return numbers;
}

}

AppUpdates::AppUpdates(AppSettings& settings, QObject* parent) : QObject(parent), m_settings(settings)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
}

AppUpdates::~AppUpdates()
{
    if (m_reply != nullptr) {
        m_reply->abort();
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

AppUpdates* AppUpdates::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void AppUpdates::setRoute(Route route)
{
    m_route = std::move(route);
}

void AppUpdates::checkWhenDue()
{
    if (m_reply != nullptr || !m_settings.effective({}).updates.app) {
        return;
    }
    const QString last = m_settings.lastUpdateCheck();
    const QDateTime when = QDateTime::fromString(last, Qt::ISODate);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (when.isValid() && when.secsTo(now) < std::chrono::seconds(kCheckEvery).count() && when <= now) {
        return;
    }
    m_settings.setLastUpdateCheck(now.toString(Qt::ISODate));
    check();
}

void AppUpdates::check()
{
    if (m_reply != nullptr || !m_settings.effective({}).updates.app) {
        return;
    }
    if (m_network == nullptr) {
        m_network = new QNetworkAccessManager(this);
        aiUseSystemProxy(*m_network);
    }
    const QUrl url(QString::fromLatin1(kLatestRelease));
    QNetworkRequest request(m_route ? m_route(url) : url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(30000);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("GameScrcpy/") + toQString(gs::buildInfo().version));
    QNetworkReply* reply = m_network->get(request);
    m_reply = reply;
    emit checkingChanged();
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finish(reply); });
}

void AppUpdates::finish(QNetworkReply* reply)
{
    if (m_reply != reply) {
        reply->deleteLater();
        return;
    }
    m_reply = nullptr;
    const QByteArray body = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString problem = reply->error() == QNetworkReply::NoError ? QString() : reply->errorString();
    reply->deleteLater();
    emit checkingChanged();
    if (!problem.isEmpty() || status != 200) {
        qInfo("updates: the release page gave nothing (%d, %s)", status, qUtf8Printable(problem));
        return;
    }
    const std::optional<AppRelease> latest = readLatest(body, std::string(gs::buildInfo().version));
    if (!latest || (m_offered && *m_offered == *latest)) {
        return;
    }
    m_offered = latest;
    emit releaseChanged();
    emit found(toQString(latest->version), toQString(latest->note), toQString(latest->url));
}

std::optional<AppRelease> AppUpdates::readLatest(const QByteArray& body, std::string_view currentVersion)
{
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    const QString tag = root.value(QStringLiteral("tag_name")).toString();
    QString name = tag.startsWith(u'v') ? tag.mid(1) : tag;
    if (name.isEmpty()) {
        name = root.value(QStringLiteral("name")).toString();
    }
    const QUrl page(root.value(QStringLiteral("html_url")).toString());
    if (name.isEmpty() || !secureUrl(page) || page.host() != QStringLiteral("github.com")) {
        return std::nullopt;
    }
    const std::string version = name.toStdString();
    if (!(numbersOf(version) > numbersOf(currentVersion))) {
        return std::nullopt;
    }
    QString note = root.value(QStringLiteral("body")).toString().section(u'\n', 0, 0).trimmed();
    while (!note.isEmpty() && (note.front() == u'#' || note.front() == u'*' || note.front() == u'-')) {
        note.remove(0, 1);
        note = note.trimmed();
    }
    if (note.size() > 96) {
        note = note.left(96);
    }
    return AppRelease{.version = version, .note = note.toStdString(), .url = page.toString().toStdString()};
}

QVariantMap AppUpdates::release() const
{
    if (!m_offered) {
        return {};
    }
    return {{QStringLiteral("version"), toQString(m_offered->version)},
            {QStringLiteral("note"), toQString(m_offered->note)},
            {QStringLiteral("url"), toQString(m_offered->url)}};
}

void AppUpdates::skip(const QString& version)
{
    if (m_offered && toQString(m_offered->version) == version) {
        m_offered.reset();
        emit releaseChanged();
    }
    static_cast<void>(m_settings);
}

void AppUpdates::download(const QString& url) const
{
    const QUrl page(url);
    if (secureUrl(page) && page.host() == QStringLiteral("github.com")) {
        QDesktopServices::openUrl(page);
    }
}

}