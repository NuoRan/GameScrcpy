#include "WirelessController.h"

#include "AppSettings.h"
#include "DevicePresentation.h"
#include "FailureAdvice.h"
#include "LanHosts.h"
#include "QrPicture.h"

#include <gs/adb/DeviceIdentity.h>
#include <gs/base/Reaper.h>

#include <QDebug>
#include <QHostAddress>
#include <QJSEngine>
#include <QMetaObject>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpSocket>

#include <algorithm>
#include <chrono>
#include <format>
#include <memory>
#include <string_view>
#include <utility>

namespace gs::app {

namespace {

constexpr std::chrono::milliseconds kDiscoveryInterval{2000};
constexpr std::chrono::milliseconds kDeadlineCheck{250};
constexpr std::chrono::milliseconds kProbeBudget{4000};
constexpr std::chrono::minutes kNetworkSearch{5};
constexpr std::size_t kMostLanHosts = 1024;
constexpr std::size_t kMostProbes = 128;

std::vector<LanAddress> ownAddresses()
{
    std::vector<LanAddress> own;
    for (const QNetworkInterface& face : QNetworkInterface::allInterfaces()) {
        const QNetworkInterface::InterfaceFlags flags = face.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning)
            || flags.testFlag(QNetworkInterface::IsLoopBack) || flags.testFlag(QNetworkInterface::IsPointToPoint)
            || face.type() == QNetworkInterface::Virtual) {
            continue;
        }
        for (const QNetworkAddressEntry& entry : face.addressEntries()) {
            const QHostAddress ip = entry.ip();
            if (ip.protocol() == QAbstractSocket::IPv4Protocol) {
                own.push_back({.ip = ip.toIPv4Address(), .prefix = entry.prefixLength()});
            }
        }
    }
    return own;
}

}

WirelessController::WirelessController(adb::AdbClient adb, AppSettings& settings, QObject* parent)
    : QObject(parent),
      m_adb(adb),
      m_settings(settings)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
    m_discovery.setInterval(kDiscoveryInterval); // source-rule-allow R9: wireless adb services are looked up again; adb has no discovery event
    connect(&m_discovery, &QTimer::timeout, this, &WirelessController::poll);
    m_networkRounds.setInterval(kDeadlineCheck); // source-rule-allow R9: the search watches its own deadline; probe results arrive on the socket signals
    connect(&m_networkRounds, &QTimer::timeout, this, &WirelessController::networkTick);
}

WirelessController::~WirelessController()
{
    {
        const std::lock_guard gate(m_postMutex);
        m_closing = true;
    }
    m_discovery.stop();
    m_networkRounds.stop();
    dropProbes();
    for (std::jthread* task : {&m_connecting, &m_pairingTask, &m_lookup, &m_networkTask, &m_identifyTask,
                               &m_disconnecting}) {
        base::Reaper::shared().retireThread(*task, "a wireless adb call");
    }
    s_instance = nullptr;
}

WirelessController* WirelessController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void WirelessController::connectTo(const QString& address)
{
    const QString target = address.trimmed();
    if (target.isEmpty()) {
        return;
    }
    const std::uint64_t attempt = ++m_attempt;
    m_pending = target;
    m_connectError.reset();
    m_problem.clear();
    m_action.clear();
    m_detail.clear();
    m_connected.clear();
    emit stateChanged();
    clearPairProblem();
    base::Reaper::shared().retireThread(m_connecting, "connecting over the network");
    m_connecting = std::jthread([this, attempt, target, client = m_adb](const std::stop_token& stop) {
        adb::AdbResult<std::string> serial = client.connect(target.toStdString(), stop);
        if (stop.stop_requested()) {
            return;
        }
        post([this, attempt, serial = std::move(serial)] { finished(attempt, serial); });
    });
}

void WirelessController::cancel()
{
    if (m_pending.isEmpty()) {
        return;
    }
    ++m_attempt;
    m_connecting.request_stop();
    m_pending.clear();
    emit stateChanged();
}

void WirelessController::disconnectDevice(const QString& serial)
{
    base::Reaper::shared().retireThread(m_disconnecting, "disconnecting a phone");
    m_disconnecting = std::jthread([serial = serial.toStdString(), client = m_adb](const std::stop_token& stop) {
        (void)client.disconnect(serial, stop);
    });
}

void WirelessController::pair(const QString& address, const QString& code)
{
    startPairing(address, code, false);
}

void WirelessController::startPairing(const QString& address, const QString& code, bool byQrCode)
{
    const QString target = address.trimmed();
    if (target.isEmpty() || code.isEmpty()) {
        return;
    }
    const std::uint64_t attempt = ++m_pairAttempt;
    m_pairing = target;
    m_pairError.reset();
    m_pairProblem.clear();
    m_pairAction.clear();
    m_pairDetail.clear();
    m_paired.clear();
    emit pairingChanged();
    clearProblem();
    base::Reaper::shared().retireThread(m_pairingTask, "pairing with a phone");
    m_pairingTask = std::jthread([this, attempt, target, code, byQrCode, client = m_adb](const std::stop_token& stop) {
        adb::AdbResult<std::string> result = client.pair(target.toStdString(), code.toStdString(), stop);
        if (stop.stop_requested()) {
            return;
        }
        post([this, attempt, target, byQrCode, result = std::move(result)] { paired(attempt, target, byQrCode, result); });
    });
}

void WirelessController::cancelPairing()
{
    if (m_pairing.isEmpty()) {
        return;
    }
    ++m_pairAttempt;
    m_pairingTask.request_stop();
    m_pairing.clear();
    emit pairingChanged();
}

bool WirelessController::looksLikeAddress(const QString& address) const
{
    const QString text = address.trimmed();
    if (text.isEmpty()) {
        return false;
    }
    const qsizetype colon = text.lastIndexOf(u':');
    if (colon <= 0 || colon >= text.size() - 1) {
        return false;
    }
    const QString host = text.left(colon);
    const QString port = text.mid(colon + 1);
    if (port.isEmpty() || port.size() > 5) {
        return false;
    }
    for (const QChar digit : port) {
        if (!digit.isDigit()) {
            return false;
        }
    }
    bool number = false;
    const int value = port.toInt(&number);
    if (!number || value < 1 || value > 65535) {
        return false;
    }
    if (host.startsWith(u'[') || host.endsWith(u']')) {
        return host.startsWith(u'[') && host.endsWith(u']') && host.size() > 2;
    }
    return !host.contains(u':') && !host.contains(u' ') && !host.contains(u'\t');
}

void WirelessController::clearProblem()
{
    if (m_problem.isEmpty() && m_action.isEmpty() && m_detail.isEmpty() && !m_connectError.has_value()) {
        return;
    }
    m_connectError.reset();
    m_problem.clear();
    m_action.clear();
    m_detail.clear();
    emit stateChanged();
}

void WirelessController::clearPairProblem()
{
    if (m_pairProblem.isEmpty() && m_pairAction.isEmpty() && m_pairDetail.isEmpty() && !m_pairError.has_value()) {
        return;
    }
    m_pairError.reset();
    m_pairProblem.clear();
    m_pairAction.clear();
    m_pairDetail.clear();
    emit pairingChanged();
}

void WirelessController::showQrCode()
{
    const auto randomText = [](int length) {
        static constexpr std::string_view kAlphabet = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        QString text;
        for (int i = 0; i < length; ++i) {
            text += QChar::fromLatin1(kAlphabet[QRandomGenerator::system()->bounded(int(kAlphabet.size()))]);
        }
        return text;
    };
    m_qrName = QStringLiteral("gamescrcpy-") + randomText(8);
    m_qrPassword = randomText(12);
    m_qrText = QStringLiteral("WIFI:T:ADB;S:%1;P:%2;;").arg(m_qrName, m_qrPassword);
    const QrPicture picture = qrPicture(m_qrText.toStdString());
    m_qrSize = picture.size;
    m_qrPath = QString::fromStdString(picture.path);
    m_qrProblem = QString::fromStdString(picture.problem);
    m_qrPairingStarted = false;
    if (!m_qrProblem.isEmpty()) {
        qWarning().noquote() << "the pairing QR code cannot be made:" << m_qrProblem;
    }
    qInfo().noquote() << "pairing by QR code as" << m_qrName;
    clearPairingOutcome();
    clearProblem();
    emit qrChanged();
}

void WirelessController::hideQrCode()
{
    if (m_qrText.isEmpty()) {
        return;
    }
    m_qrName.clear();
    m_qrPassword.clear();
    m_qrText.clear();
    m_qrSize = 0;
    m_qrPath.clear();
    m_qrProblem.clear();
    clearPairingOutcome();
    emit qrChanged();
}

void WirelessController::retranslate()
{
    if (!m_problem.isEmpty() && m_connectError) {
        const Advice advice = FailureAdvice::forWirelessConnect(*m_connectError);
        m_problem = advice.problem;
        m_action = advice.action;
    }
    if (!m_pairProblem.isEmpty() && m_pairError) {
        const Advice advice = FailureAdvice::forPairing(*m_pairError, m_pairErrorByQr);
        m_pairProblem = advice.problem;
        m_pairAction = advice.action;
    }
    emit stateChanged();
    emit pairingChanged();
}

void WirelessController::clearPairingOutcome()
{
    if (m_pairProblem.isEmpty() && m_paired.isEmpty()) {
        return;
    }
    m_pairProblem.clear();
    m_pairAction.clear();
    m_pairDetail.clear();
    m_paired.clear();
    emit pairingChanged();
}

void WirelessController::setDiscovering(bool discovering)
{
    if (discovering == m_discovering) {
        return;
    }
    m_discovering = discovering;
    if (discovering) {
        poll();
        m_discovery.start();
    } else {
        m_discovery.stop();
        if (!m_nearby.isEmpty()) {
            m_nearby.clear();
            emit nearbyChanged();
        }
    }
    emit discoveringChanged();
}

void WirelessController::poll()
{
    if (m_querying) {
        return;
    }
    m_querying = true;
    const std::uint64_t attempt = ++m_lookupAttempt;
    base::Reaper::shared().retireThread(m_lookup, "looking for wireless adb services");
    m_lookup = std::jthread([this, attempt, client = m_adb](const std::stop_token& stop) {
        adb::AdbResult<std::vector<adb::WirelessService>> services = client.wirelessServices(stop);
        if (stop.stop_requested()) {
            return;
        }
        auto found = std::make_shared<adb::AdbResult<std::vector<adb::WirelessService>>>(std::move(services));
        post([this, attempt, found] { discovered(attempt, *found); });
    });
}

void WirelessController::discovered(std::uint64_t attempt,
                                    const adb::AdbResult<std::vector<adb::WirelessService>>& services)
{
    if (attempt != m_lookupAttempt) {
        return;
    }
    m_querying = false;
    if (!m_discovering) {
        return;
    }
    QVariantList nearby;
    if (services) {
        for (const adb::WirelessService& service : *services) {
            if (service.kind != adb::WirelessService::Kind::Pairing) {
                continue;
            }
            const QString name = QString::fromStdString(service.name);
            nearby.append(QVariantMap{{QStringLiteral("name"), name},
                                      {QStringLiteral("label"), DevicePresentation::serviceLabel(name)},
                                      {QStringLiteral("address"), QString::fromStdString(service.address)}});
        }
    }
    if (nearby != m_nearby) {
        m_nearby = std::move(nearby);
        emit nearbyChanged();
    }

    if (m_qrName.isEmpty()) {
        return;
    }
    const auto scanned = std::ranges::find_if(m_nearby, [this](const QVariant& phone) {
        return phone.toMap().value(QStringLiteral("name")).toString() == m_qrName;
    });
    if (scanned == m_nearby.end()) {
        m_qrPairingStarted = false;
    } else if (!m_qrPairingStarted && m_pairing.isEmpty()) {
        m_qrPairingStarted = true;
        startPairing(scanned->toMap().value(QStringLiteral("address")).toString(), m_qrPassword, true);
    }
}

void WirelessController::finished(std::uint64_t attempt, const adb::AdbResult<std::string>& serial)
{
    if (attempt != m_attempt) {
        return;
    }
    m_pending.clear();
    if (serial) {
        m_connected = QString::fromStdString(*serial);
        m_settings.rememberConnection(m_connected);
    } else {
        m_connectError = serial.error();
        const Advice advice = FailureAdvice::forWirelessConnect(serial.error());
        m_problem = advice.problem;
        m_action = advice.action;
        m_detail = QString::fromStdString(serial.error().message);
    }
    emit stateChanged();
}

void WirelessController::paired(std::uint64_t attempt, const QString& address, bool byQrCode,
                                const adb::AdbResult<std::string>& result)
{
    if (attempt != m_pairAttempt) {
        return;
    }
    m_pairing.clear();
    if (result) {
        m_paired = address;
    } else {
        m_pairError = result.error();
        m_pairErrorByQr = byQrCode;
        const Advice advice = FailureAdvice::forPairing(result.error(), byQrCode);
        m_pairProblem = advice.problem;
        m_pairAction = advice.action;
        m_pairDetail = QString::fromStdString(result.error().message);
    }
    emit pairingChanged();
}

void WirelessController::connectOverNetwork(const QString& serial, const QString& name)
{
    if (serial.isEmpty()) {
        return;
    }
    stopNetworkSearch();
    const std::uint64_t attempt = m_networkAttempt;
    m_networkPhone = name.isEmpty() ? serial : name;
    m_networkAddress.clear();
    m_networkId.clear();
    setNetwork(QStringLiteral("enabling"));
    base::Reaper::shared().retireThread(m_networkTask, "turning on network debugging");
    m_networkTask = std::jthread([this, attempt, serial = serial.toStdString(), client = m_adb](
                                    const std::stop_token& stop) {
        std::string id;
        std::optional<adb::AdbError> problem;
        if (const adb::AdbResult<adb::DeviceInfo> info = adb::readDeviceInfo(client, serial, stop); info) {
            id = info->id;
            if (const adb::AdbResult<std::string> switched = client.tcpip(serial, kNetworkPort, stop); !switched) {
                problem = switched.error();
            }
        } else {
            problem = info.error();
        }
        if (stop.stop_requested()) {
            return;
        }
        post([this, attempt, id = std::move(id), problem = std::move(problem)] {
            networkEnabled(attempt, id, problem);
        });
    });
}

void WirelessController::stopNetworkSearch()
{
    ++m_networkAttempt;
    m_networkRounds.stop();
    dropProbes();
    base::Reaper::shared().retireThread(m_identifyTask, "finding the phone on the network");
    m_identifying = false;
    m_rejected.clear();
    if (!m_networkState.isEmpty()) {
        setNetwork({});
    }
}

void WirelessController::networkEnabled(std::uint64_t attempt, const std::string& id,
                                        const std::optional<adb::AdbError>& problem)
{
    if (attempt != m_networkAttempt) {
        return;
    }
    if (problem || id.empty()) {
        qWarning().noquote() << "network debugging could not be turned on for" << m_networkPhone << ":"
                             << (problem ? QString::fromStdString(problem->message) : QString());
        setNetwork(QStringLiteral("unavailable"), problem ? QString::fromStdString(problem->message) : QString());
        return;
    }
    qInfo().noquote() << m_networkPhone << "listens for adb on port" << kNetworkPort << "until it restarts";
    m_networkId = id;
    m_networkDeadline = std::chrono::steady_clock::now() + kNetworkSearch;
    setNetwork(QStringLiteral("searching"));
    probe();
    m_networkRounds.start();
}

void WirelessController::networkTick()
{
    if (m_networkState != u"searching") {
        m_networkRounds.stop();
        dropProbes();
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now >= m_networkDeadline) {
        m_networkRounds.stop();
        base::Reaper::shared().retireThread(m_identifyTask, "finding the phone on the network");
        dropProbes();
        setNetwork(QStringLiteral("notFound"));
        return;
    }
    expireProbes(now);
    const std::vector<std::uint32_t> open = takeConnectedProbes();
    if (!open.empty() && !m_identifying) {
        identify(open);
    }
}

void WirelessController::probe()
{
    m_probeQueue.clear();
    for (const std::uint32_t host : lanHosts(ownAddresses(), kMostLanHosts)) {
        const bool seen = std::ranges::find(m_rejected, host) != m_rejected.end() ||
                          std::ranges::find(m_probeQueue, host) != m_probeQueue.end();
        if (!seen) {
            m_probeQueue.push_back(host);
        }
    }
    startProbes();
}

void WirelessController::startProbes()
{
    while (!m_probeQueue.empty() && m_probeCount < kMostProbes) {
        const std::uint32_t host = m_probeQueue.front();
        m_probeQueue.erase(m_probeQueue.begin());
        QTcpSocket* socket = new QTcpSocket(this);
        m_probes.push_back({socket, std::chrono::steady_clock::now()});
        ++m_probeCount;
        connect(socket, &QTcpSocket::connected, this, [this, socket, host] {
            m_answered.push_back(host);
            finishProbe(socket);
        });
        connect(socket, &QTcpSocket::errorOccurred, this, [this, socket] { finishProbe(socket); });
        socket->connectToHost(QHostAddress(host), kNetworkPort);
    }
}

void WirelessController::expireProbes(std::chrono::steady_clock::time_point now)
{
    std::vector<QTcpSocket*> silent;
    for (const Probe& probe : m_probes) {
        if (now - probe.startedAt >= kProbeBudget) {
            silent.push_back(probe.socket);
        }
    }
    if (silent.empty()) {
        return;
    }
    qInfo().noquote() << silent.size() << "address(es) did not answer within"
                      << std::chrono::milliseconds(kProbeBudget).count() << "ms while looking for" << m_networkPhone;
    for (QTcpSocket* socket : silent) {
        socket->abort();
    }
}

void WirelessController::finishProbe(QTcpSocket* socket)
{
    const auto found = std::ranges::find(m_probes, socket, &Probe::socket);
    if (found == m_probes.end()) {
        return;
    }
    m_probes.erase(found);
    if (m_probeCount > 0) {
        --m_probeCount;
    }
    socket->deleteLater();
    startProbes();
}

std::vector<std::uint32_t> WirelessController::takeConnectedProbes()
{
    return std::exchange(m_answered, {});
}

void WirelessController::dropProbes()
{
    m_probeQueue.clear();
    m_probeCount = 0;
    m_answered.clear();
    for (const Probe& probe : std::exchange(m_probes, {})) {
        probe.socket->abort();
        probe.socket->deleteLater();
    }
}

void WirelessController::identify(std::vector<std::uint32_t> open)
{
    m_identifying = true;
    const std::uint64_t attempt = m_networkAttempt;
    base::Reaper::shared().retireThread(m_identifyTask, "finding the phone on the network");
    m_identifyTask = std::jthread([this, attempt, open = std::move(open), id = m_networkId,
                                   client = m_adb](const std::stop_token& stop) {
        const adb::AdbResult<std::vector<adb::DeviceEntry>> devices = client.devices(stop);
        if (stop.stop_requested()) {
            return;
        }
        if (!devices) {
            post([this, attempt, message = QString::fromStdString(devices.error().message)] {
                if (attempt != m_networkAttempt) {
                    return;
                }
                m_identifying = false;
                qWarning().noquote() << "the network search cannot tell which phones are already connected:" << message;
                setNetwork(QStringLiteral("searching"), message);
            });
            return;
        }
        std::vector<std::string> known;
        known.reserve(devices->size());
        for (const adb::DeviceEntry& device : *devices) {
            known.push_back(device.serial);
        }
        QString found;
        std::vector<std::uint32_t> rejected;
        std::vector<std::string> connected;
        for (const std::uint32_t host : open) {
            if (stop.stop_requested()) {
                break;
            }
            const std::string address =
                std::format("{}:{}", QHostAddress(host).toString().toStdString(), kNetworkPort);
            const adb::AdbResult<std::string> serial = client.connect(address, stop);
            if (!serial) {
                continue;
            }
            if (std::ranges::find(known, *serial) == known.end()) {
                connected.push_back(*serial);
            }
            bool mine = false;
            if (client.waitForDevice(*serial, stop)) {
                const adb::AdbResult<adb::DeviceInfo> info = adb::readDeviceInfo(client, *serial, stop);
                mine = info && info->id == id;
            }
            if (mine) {
                found = QString::fromStdString(*serial);
                break;
            }
            rejected.push_back(host);
        }
        for (const std::string& serial : connected) {
            if (found != QString::fromStdString(serial)) {
                (void)client.disconnect(serial);
            }
        }
        post([this, attempt, found, rejected = std::move(rejected)] { identified(attempt, found, rejected); });
    });
}

void WirelessController::identified(std::uint64_t attempt, const QString& found,
                                    const std::vector<std::uint32_t>& rejected)
{
    if (attempt != m_networkAttempt) {
        return;
    }
    m_identifying = false;
    m_rejected.insert(m_rejected.end(), rejected.begin(), rejected.end());
    if (found.isEmpty() || m_networkState != u"searching") {
        return;
    }
    m_networkRounds.stop();
    dropProbes();
    m_networkAddress = found;
    m_settings.rememberConnection(found);
    qInfo().noquote() << "found" << m_networkPhone << "on the network at" << found;
    setNetwork(QStringLiteral("connected"));
}

void WirelessController::setNetwork(const QString& state, const QString& detail)
{
    m_networkState = state;
    m_networkDetail = detail;
    emit networkChanged();
}

}
