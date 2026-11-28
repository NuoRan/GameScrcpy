#pragma once

#include "JsonFile.h"

#include <gs/ext/Version.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class QFile;
class QJSEngine;
class QNetworkAccessManager;
class QQmlEngine;

namespace gs::app {

class AppSettings;
class ExtensionHost;
class UpdateTransfer;

struct ExtensionUpdatePaths {
    std::filesystem::path state;
    std::filesystem::path staging;
    std::filesystem::path extensions;
};

struct UpdateOffer {
    std::string version;
    std::string url;
    std::string sha256;
    std::uint64_t size = 0;
    std::string publisher;
    std::string released;
    std::string notes;
    std::vector<std::string> permissions;

    friend bool operator==(const UpdateOffer&, const UpdateOffer&) = default;
};

struct UpdateState {
    std::string index;
    std::optional<std::chrono::sys_seconds> checked;
    std::string problem;
    std::optional<UpdateOffer> offer;
    std::string skipped;

    friend bool operator==(const UpdateState&, const UpdateState&) = default;
};

using UpdateStates = std::map<std::string, UpdateState, std::less<>>;

struct UpdateBook {
    std::optional<std::chrono::sys_seconds> lastCheck;
    UpdateStates states;

    friend bool operator==(const UpdateBook&, const UpdateBook&) = default;
};

[[nodiscard]] bool updateCheckDue(bool enabled, std::optional<std::chrono::sys_seconds> last,
                                  std::chrono::sys_seconds now);

class ExtensionUpdates final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantMap states READ states NOTIFY statesChanged FINAL)
    Q_PROPERTY(int sources READ sources NOTIFY statesChanged FINAL)
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged FINAL)
    Q_PROPERTY(QString downloading READ downloading NOTIFY downloadChanged FINAL)
    Q_PROPERTY(qreal progress READ progress NOTIFY downloadChanged FINAL)
    Q_PROPERTY(int queued READ queued NOTIFY queueChanged FINAL)
    Q_PROPERTY(bool updatingAll READ updatingAll NOTIFY queueChanged FINAL)
    Q_PROPERTY(QString saveProblem READ saveProblemText NOTIFY saveProblemChanged FINAL)

public:
    using Route = std::function<QUrl(const QUrl&)>;

    static constexpr int kIdleMilliseconds = 30000;
    static constexpr int kMostRedirects = 8;
    static constexpr std::chrono::hours kCheckEvery{24};

    ExtensionUpdates(ExtensionHost& host, AppSettings& settings, ExtensionUpdatePaths paths,
                     QObject* parent = nullptr);
    ~ExtensionUpdates() override;
    ExtensionUpdates(const ExtensionUpdates&) = delete;
    ExtensionUpdates& operator=(const ExtensionUpdates&) = delete;

    static ExtensionUpdates* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static ExtensionUpdates* instance() noexcept { return s_instance; }

    bool checkWhenDue();
    void setRoute(Route route);

    [[nodiscard]] const UpdateStates& entries() const noexcept { return m_book.states; }
    [[nodiscard]] std::optional<std::chrono::sys_seconds> lastCheck() const noexcept { return m_book.lastCheck; }
    [[nodiscard]] QVariantMap states() const;
    [[nodiscard]] int sources() const;
    [[nodiscard]] bool checking() const noexcept { return !m_lists.empty(); }
    [[nodiscard]] QString downloading() const { return m_updating; }
    [[nodiscard]] qreal progress() const noexcept;
    [[nodiscard]] int queued() const;
    [[nodiscard]] bool updatingAll() const noexcept { return !m_current.empty(); }

    Q_INVOKABLE void check();
    Q_INVOKABLE void update(const QString& id);
    Q_INVOKABLE void updateAll();
    Q_INVOKABLE void skip(const QString& id);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void release();
    [[nodiscard]] bool unreadable() const;
    [[nodiscard]] SaveProblem saveProblemKind() const;
    [[nodiscard]] QString saveProblemText() const;
    Q_INVOKABLE void retrySave();

signals:
    void statesChanged();
    void checkingChanged();
    void downloadChanged();
    void queueChanged();
    void packageReady(const QString& fileUrl, const QString& source);
    void failed(const QString& message);
    void checkFinished(int offered, int problems, bool manual);
    void saveProblemChanged();

private:
    struct Candidate {
        std::string id;
        ext::Version version;
        std::string index;
    };

    [[nodiscard]] std::vector<Candidate> candidates() const;
    [[nodiscard]] QNetworkAccessManager& network();
    void start(bool manual);
    void settle(const std::string& index, QString problem, const QByteArray& body);
    void finishCheck();
    bool beginUpdate(const std::string& id);
    void advance();
    void stopQueue();
    void dropReady();
    void queueInstalled(const QVariantMap& result);
    void downloaded(const QString& problem, const QUrl& from);
    [[nodiscard]] QString verify(const std::filesystem::path& package, const std::string& id,
                                 const UpdateOffer& offer) const;
    [[nodiscard]] QString installedVersionOf(const std::string& id) const;
    [[nodiscard]] QVariantMap newPermissionsOf(const std::string& id,
                                               const std::vector<std::string>& listed) const;
    void follow();
    void dropFile();
    void load();
    void save() const;
    void take(const UpdateBook& book);
    [[nodiscard]] static JsonCodec<UpdateBook> codecOf();

    static inline ExtensionUpdates* s_instance = nullptr;

    ExtensionHost& m_host;
    AppSettings& m_settings;
    ExtensionUpdatePaths m_paths;
    Route m_route;
    std::unique_ptr<QNetworkAccessManager> m_network;
    std::unique_ptr<JsonFile<UpdateBook>> m_store;
    UpdateBook m_book;
    std::map<std::string, QPointer<UpdateTransfer>, std::less<>> m_lists;
    std::map<std::string, QByteArray, std::less<>> m_bodies;
    bool m_manual = false;
    int m_offered = 0;
    int m_problems = 0;
    QPointer<UpdateTransfer> m_download;
    std::unique_ptr<QFile> m_file;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    UpdateOffer m_offer;
    QString m_updating;
    QString m_ready;
    std::vector<std::string> m_queue;
    std::string m_current;
    qint64 m_received = 0;
};

}
