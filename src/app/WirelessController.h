#pragma once

#include "NearbyPhones.h"

#include <gs/adb/AdbClient.h>

#include <QMetaObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

class QJSEngine;
class QQmlEngine;
class QTcpSocket;

namespace gs::app {

class AppSettings;

class WirelessController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString pendingAddress READ pendingAddress NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString problem READ problem NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString problemCode READ problemCode NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString action READ action NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString detail READ detail NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString connectedAddress READ connectedAddress NOTIFY stateChanged FINAL)

    Q_PROPERTY(QString pairingAddress READ pairingAddress NOTIFY pairingChanged FINAL)
    Q_PROPERTY(QString pairProblem READ pairProblem NOTIFY pairingChanged FINAL)
    Q_PROPERTY(QString pairProblemCode READ pairProblemCode NOTIFY pairingChanged FINAL)
    Q_PROPERTY(QString pairAction READ pairAction NOTIFY pairingChanged FINAL)
    Q_PROPERTY(QString pairDetail READ pairDetail NOTIFY pairingChanged FINAL)
    Q_PROPERTY(QString pairedAddress READ pairedAddress NOTIFY pairingChanged FINAL)

    Q_PROPERTY(QVariantList nearby READ nearby NOTIFY nearbyChanged FINAL)
    Q_PROPERTY(gs::app::NearbyPhones* nearbyPhones READ nearbyPhones CONSTANT FINAL)
    Q_PROPERTY(bool discovering READ discovering WRITE setDiscovering NOTIFY discoveringChanged FINAL)

    Q_PROPERTY(QString qrText READ qrText NOTIFY qrChanged FINAL)
    Q_PROPERTY(int qrSize READ qrSize NOTIFY qrChanged FINAL)
    Q_PROPERTY(QString qrPath READ qrPath NOTIFY qrChanged FINAL)
    Q_PROPERTY(QString qrProblem READ qrProblem NOTIFY qrChanged FINAL)

    Q_PROPERTY(QString networkState READ networkState NOTIFY networkChanged FINAL)
    Q_PROPERTY(QString networkPhone READ networkPhone NOTIFY networkChanged FINAL)
    Q_PROPERTY(QString networkAddress READ networkAddress NOTIFY networkChanged FINAL)
    Q_PROPERTY(QString networkDetail READ networkDetail NOTIFY networkChanged FINAL)

public:
    static constexpr std::uint16_t kNetworkPort = 5555;

    WirelessController(adb::AdbClient adb, AppSettings& settings,
                       NearbyPhones::Factory nearby = makeNearbyBrowser, QObject* parent = nullptr);
    ~WirelessController() override;

    static WirelessController* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    [[nodiscard]] QString pendingAddress() const { return m_pending; }
    [[nodiscard]] QString problem() const { return m_problem; }
    [[nodiscard]] QString problemCode() const { return m_problemCode; }
    [[nodiscard]] QString action() const { return m_action; }
    [[nodiscard]] QString detail() const { return m_detail; }
    [[nodiscard]] QString connectedAddress() const { return m_connected; }
    [[nodiscard]] QString pairingAddress() const { return m_pairing; }
    [[nodiscard]] QString pairProblem() const { return m_pairProblem; }
    [[nodiscard]] QString pairProblemCode() const { return m_pairProblemCode; }
    [[nodiscard]] QString pairAction() const { return m_pairAction; }
    [[nodiscard]] QString pairDetail() const { return m_pairDetail; }
    [[nodiscard]] QString pairedAddress() const { return m_paired; }
    [[nodiscard]] QVariantList nearby() const { return m_nearby; }
    [[nodiscard]] gs::app::NearbyPhones* nearbyPhones() const { return m_nearbyPhones; }
    [[nodiscard]] bool discovering() const { return m_discovering; }
    void setDiscovering(bool discovering);
    void setKnownPhones(QStringList serials);
    [[nodiscard]] QString qrText() const { return m_qrText; }
    [[nodiscard]] int qrSize() const { return m_qrSize; }
    [[nodiscard]] QString qrPath() const { return m_qrPath; }
    [[nodiscard]] QString qrProblem() const { return m_qrProblem; }
    [[nodiscard]] QString networkState() const { return m_networkState; }
    [[nodiscard]] QString networkPhone() const { return m_networkPhone; }
    [[nodiscard]] QString networkAddress() const { return m_networkAddress; }
    [[nodiscard]] QString networkDetail() const { return m_networkDetail; }

    Q_INVOKABLE void connectTo(const QString& address);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void disconnectDevice(const QString& serial);
    Q_INVOKABLE void pair(const QString& address, const QString& code);
    Q_INVOKABLE void cancelPairing();
    Q_INVOKABLE void showQrCode();
    Q_INVOKABLE void hideQrCode();
    Q_INVOKABLE void cancelQrPairing();
    Q_INVOKABLE void connectOverNetwork(const QString& serial, const QString& name);
    Q_INVOKABLE void stopNetworkSearch();
    Q_INVOKABLE bool looksLikeAddress(const QString& address) const;
    Q_INVOKABLE void clearProblem();
    Q_INVOKABLE void clearPairProblem();
    void retranslate();

signals:
    void stateChanged();
    void pairingChanged();
    void nearbyChanged();
    void discoveringChanged();
    void qrChanged();
    void networkChanged();

private:
    template <typename F>
    void post(F&& work)
    {
        const std::lock_guard gate(m_postMutex);
        if (m_closing) {
            return;
        }
        QMetaObject::invokeMethod(this, std::forward<F>(work), Qt::QueuedConnection);
    }

    void finished(std::uint64_t attempt, const adb::AdbResult<std::string>& serial);
    void startPairing(const QString& address, const QString& code, bool byQrCode);
    void paired(std::uint64_t attempt, const QString& address, bool byQrCode, const adb::AdbResult<std::string>& result);
    void clearPairingOutcome();
    void refreshNearby();
    void networkEnabled(std::uint64_t attempt, const std::string& id, const std::optional<adb::AdbError>& problem);
    void networkTick();
    void probe();
    void startProbes();
    void expireProbes(std::chrono::steady_clock::time_point now);
    void finishProbe(QTcpSocket* socket);
    [[nodiscard]] std::vector<std::uint32_t> takeConnectedProbes();
    void dropProbes();
    void identify(std::vector<std::uint32_t> open);
    void identified(std::uint64_t attempt, const QString& found, const std::vector<std::uint32_t>& rejected);
    void setNetwork(const QString& state, const QString& detail = {});

    static inline WirelessController* s_instance = nullptr;

    adb::AdbClient m_adb;
    AppSettings& m_settings;
    std::uint64_t m_attempt = 0;
    QString m_pending;
    std::optional<adb::AdbError> m_connectError;
    QString m_problem;
    QString m_problemCode;
    QString m_action;
    QString m_detail;
    QString m_connected;
    std::uint64_t m_pairAttempt = 0;
    QString m_pairing;
    std::optional<adb::AdbError> m_pairError;
    bool m_pairErrorByQr = false;
    QString m_pairProblem;
    QString m_pairProblemCode;
    QString m_pairAction;
    QString m_pairDetail;
    QString m_paired;
    QVariantList m_nearby;
    NearbyPhones* m_nearbyPhones = nullptr;
    bool m_discovering = false;
    QString m_qrName;
    QString m_qrPassword;
    QString m_qrText;
    int m_qrSize = 0;
    QString m_qrPath;
    QString m_qrProblem;
    bool m_qrPairingStarted = false;
    std::uint64_t m_networkAttempt = 0;
    QString m_networkState;
    QString m_networkPhone;
    QString m_networkAddress;
    QString m_networkDetail;
    std::string m_networkId;
    QTimer m_networkRounds;
    std::chrono::steady_clock::time_point m_networkDeadline;
    struct Probe {
        QTcpSocket* socket = nullptr;
        std::chrono::steady_clock::time_point startedAt;
    };
    std::vector<Probe> m_probes;
    std::vector<std::uint32_t> m_probeQueue;
    std::vector<std::uint32_t> m_answered;
    std::size_t m_probeCount = 0;
    std::vector<std::uint32_t> m_rejected;
    bool m_identifying = false;
    std::mutex m_postMutex;
    bool m_closing = false;
    std::jthread m_disconnecting;
    std::jthread m_pairingTask;
    std::jthread m_connecting;
    std::jthread m_networkTask;
    std::jthread m_identifyTask;
};

}
