#include "ConnectionFlow.h"

#include <gs/session/AdbServerHost.h>

#include <QDateTime>
#include <QVariantMap>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace gs::app {

namespace {

int stepOfPhase(session::SessionPhase phase) noexcept
{
    switch (phase) {
    case session::SessionPhase::Deploying:
    case session::SessionPhase::Launching:
        return 1;
    case session::SessionPhase::Connecting:
    case session::SessionPhase::Handshaking:
        return 2;
    case session::SessionPhase::Streaming:
        return 3;
    case session::SessionPhase::Idle:
    case session::SessionPhase::Reconnecting:
    case session::SessionPhase::Stopping:
    case session::SessionPhase::Stopped:
    case session::SessionPhase::Failed:
        break;
    }
    return -1;
}

int stepOfFailure(const session::SessionFailure& failure) noexcept
{
    const int step = stepOfPhase(failure.phase);
    if (step >= 0) {
        return step;
    }
    switch (failure.kind) {
    case session::FailureKind::AdbUnavailable:
    case session::FailureKind::DeviceNotFound:
    case session::FailureKind::DeviceUnauthorized:
    case session::FailureKind::DeviceOffline:
    case session::FailureKind::UnsupportedAndroid:
        return 0;
    case session::FailureKind::DeployFailed:
    case session::FailureKind::LaunchFailed:
    case session::FailureKind::DisplaySizeUnknown:
        return 1;
    case session::FailureKind::TunnelFailed:
    case session::FailureKind::ConnectFailed:
    case session::FailureKind::HandshakeRejected:
    case session::FailureKind::ProtocolError:
        return 2;
    case session::FailureKind::Timeout:
    case session::FailureKind::ConnectionLost:
    case session::FailureKind::ServerEnded:
    case session::FailureKind::DirectNoAddress:
    case session::FailureKind::DirectUnreachable:
    case session::FailureKind::VideoStuck:
    case session::FailureKind::ShellUnreadable:
        break;
    }
    return 3;
}

FixAction settingFix(std::string_view id, const QString& title, std::vector<FixChange> changes)
{
    FixAction fix;
    fix.kind = FixKind::Setting;
    fix.id = QString::fromLatin1(id.data(), static_cast<qsizetype>(id.size()));
    fix.title = title;
    fix.changes = std::move(changes);
    return fix;
}

FixAction cropFix()
{
    std::vector<FixChange> changes;
    for (const char* path : {"video.cropX", "video.cropY", "video.cropWidth", "video.cropHeight"}) {
        changes.push_back(FixChange{.path = QString::fromLatin1(path), .value = settings::Value{std::int64_t{0}}});
    }
    return settingFix(kFixResetCrop, Fixes::tr("Reset the crop"), std::move(changes));
}

FixAction mainDisplayFix()
{
    return settingFix(kFixMainDisplay, Fixes::tr("Use the main display"),
                      {FixChange{.path = QStringLiteral("video.displayId"), .value = settings::Value{std::int64_t{0}}}});
}

FixAction transportFix()
{
    FixAction fix;
    fix.kind = FixKind::Transport;
    fix.id = QString::fromLatin1(kFixAdbTunnel.data(), static_cast<qsizetype>(kFixAdbTunnel.size()));
    fix.title = Fixes::tr("Switch to the adb tunnel");
    fix.transport = static_cast<int>(session::TransportChoice::AdbTunnel);
    return fix;
}

FixAction helpFix()
{
    FixAction fix;
    fix.kind = FixKind::Help;
    fix.id = QString::fromLatin1(kFixDriverGuide.data(), static_cast<qsizetype>(kFixDriverGuide.size()));
    fix.title = Fixes::tr("How to install the driver");
    fix.helpTopic = QStringLiteral("aoa-driver");
    return fix;
}

FixAction retryFix()
{
    FixAction fix;
    fix.kind = FixKind::Retry;
    fix.id = QString::fromLatin1(kFixRetry.data(), static_cast<qsizetype>(kFixRetry.size()));
    fix.title = Fixes::tr("Try again");
    return fix;
}

FixAction reinstallFix()
{
    FixAction fix;
    fix.kind = FixKind::Download;
    fix.id = QString::fromLatin1(kFixReinstall.data(), static_cast<qsizetype>(kFixReinstall.size()));
    fix.title = Fixes::tr("Download GameScrcpy again");
    fix.url = QString::fromLatin1(kReinstallPage.data(), static_cast<qsizetype>(kReinstallPage.size()));
    return fix;
}

}

QVariantMap FixAction::toMap() const
{
    QVariantList listed;
    listed.reserve(static_cast<qsizetype>(changes.size()));
    for (const FixChange& change : changes) {
        QVariantMap entry{{QStringLiteral("path"), change.path}};
        if (const auto* text = std::get_if<std::string>(&change.value)) {
            entry.insert(QStringLiteral("value"), QString::fromStdString(*text));
        } else if (const auto* number = std::get_if<std::int64_t>(&change.value)) {
            entry.insert(QStringLiteral("value"), static_cast<qint64>(*number));
        } else if (const auto* flag = std::get_if<bool>(&change.value)) {
            entry.insert(QStringLiteral("value"), *flag);
        }
        listed.append(entry);
    }
    return QVariantMap{{QStringLiteral("id"), id},
                       {QStringLiteral("title"), title},
                       {QStringLiteral("kind"), static_cast<int>(kind)},
                       {QStringLiteral("changes"), listed},
                       {QStringLiteral("transport"), transport},
                       {QStringLiteral("helpTopic"), helpTopic},
                       {QStringLiteral("url"), url}};
}

QStringList ConnectionStage::stepNames()
{
    return {tr("Connected"), tr("Start the service"), tr("Handshake"), tr("Picture")};
}

ConnectionStage ConnectionStage::of(session::SessionPhase phase,
                                    const std::optional<session::SessionFailure>& failure, DeviceReach reach,
                                    adb::DeviceState deviceState, bool pictureArrived)
{
    ConnectionStage stage;
    stage.steps = stepNames();
    if (failure && phase == session::SessionPhase::Failed) {
        stage.failed = true;
        stage.step = stepOfFailure(*failure);
        stage.text = stage.steps.value(stage.step);
        return stage;
    }
    if (phase == session::SessionPhase::Reconnecting) {
        stage.step = 2;
        stage.text = stage.steps.value(2);
        return stage;
    }
    const int step = stepOfPhase(phase);
    if (step >= 0 && phase != session::SessionPhase::Streaming) {
        stage.step = step;
        stage.text = stage.steps.value(step);
        return stage;
    }
    if (phase == session::SessionPhase::Streaming) {
        stage.step = 3;
        stage.done = pictureArrived;
        stage.text = stage.steps.value(3);
        return stage;
    }
    if (reach == DeviceReach::Online && deviceState == adb::DeviceState::Unauthorized) {
        stage.step = 0;
        stage.waiting = true;
        stage.text = tr("Waiting for authorization");
    }
    return stage;
}

QString LastConnection::wayName(settings::LinkWay way)
{
    switch (way) {
    case settings::LinkWay::Usb:
        return tr("USB");
    case settings::LinkWay::Wireless:
        return tr("wireless debugging");
    case settings::LinkWay::Direct:
        return tr("WiFi direct");
    case settings::LinkWay::None:
        break;
    }
    return {};
}

QString LastConnection::sentence(const LastConnection& last)
{
    if (last.way == settings::LinkWay::None || last.at <= 0) {
        return {};
    }
    const QString day = QDateTime::fromSecsSinceEpoch(last.at).toString(QStringLiteral("MM-dd"));
    return tr("Last connected %1 over %2").arg(day, wayName(last.way));
}

LastConnection LastConnection::of(const settings::DeviceSettings& device)
{
    return LastConnection{.way = device.lastLink,
                          .at = device.lastConnected,
                          .address = QString::fromStdString(device.lastAddress)};
}

std::vector<FixAction> Fixes::forFailure(const session::SessionFailure& failure, bool serverPackage)
{
    switch (failure.kind) {
    case session::FailureKind::ServerEnded:
        return failure.code == protocol::ErrorCode::EncoderFailure ? videoEncoderFailed()
                                                                     : std::vector<FixAction>{retryFix()};
    case session::FailureKind::VideoStuck:
        return videoEncoderFailed();
    case session::FailureKind::DirectNoAddress:
    case session::FailureKind::DirectUnreachable:
        return {transportFix()};
    case session::FailureKind::DeployFailed:
        return {serverPackage ? retryFix() : reinstallFix()};
    case session::FailureKind::LaunchFailed:
    case session::FailureKind::TunnelFailed:
    case session::FailureKind::ConnectFailed:
    case session::FailureKind::ProtocolError:
    case session::FailureKind::Timeout:
    case session::FailureKind::ConnectionLost:
    case session::FailureKind::DisplaySizeUnknown:
        return {retryFix()};
    case session::FailureKind::HandshakeRejected:
        return failure.code == protocol::ErrorCode::VersionMismatch ? std::vector<FixAction>{}
                                                                    : std::vector<FixAction>{retryFix()};
    case session::FailureKind::AdbUnavailable:
    case session::FailureKind::DeviceNotFound:
    case session::FailureKind::DeviceUnauthorized:
    case session::FailureKind::DeviceOffline:
    case session::FailureKind::UnsupportedAndroid:
    case session::FailureKind::ShellUnreadable:
        break;
    }
    return {};
}

std::vector<FixAction> Fixes::videoEncoderFailed()
{
    return {settingFix(kFixLowerResolution, tr("Try 1080p instead"),
                       {FixChange{.path = QStringLiteral("video.maxSize"), .value = settings::Value{std::int64_t{1920}}}}),
            settingFix(kFixH264, tr("Use H.264 instead"),
                       {FixChange{.path = QStringLiteral("video.codec"), .value = settings::Value{std::string("h264")}}})};
}

std::vector<FixAction> Fixes::forVideoRefusal(protocol::ErrorCode code, bool displayChosen)
{
    switch (code) {
    case protocol::ErrorCode::NotFound:
        if (displayChosen) {
            return {mainDisplayFix()};
        }
        return {settingFix(kFixAutomaticEncoder, tr("Choose the encoder automatically"),
                           {FixChange{.path = QStringLiteral("video.encoder"), .value = settings::Value{std::string{}}}})};
    case protocol::ErrorCode::UnsupportedAndroid:
        return {mainDisplayFix()};
    case protocol::ErrorCode::InvalidParameter:
        return {cropFix()};
    default:
        return {};
    }
}

std::vector<FixAction> Fixes::driverGuide()
{
    return {helpFix()};
}

std::vector<FixAction> Fixes::releasePage()
{
    return {reinstallFix()};
}

settings::LinkWay linkWayOf(std::optional<session::TransportKind> kind, bool wirelessSerial)
{
    if (kind && *kind == session::TransportKind::WifiDirect) {
        return settings::LinkWay::Direct;
    }
    return wirelessSerial ? settings::LinkWay::Wireless : settings::LinkWay::Usb;
}

session::TransportChoice connectionMethodFor(settings::ConnectionMethod method, bool wireless) noexcept
{
    switch (method) {
    case settings::ConnectionMethod::AdbTunnel:
        return session::TransportChoice::AdbTunnel;
    case settings::ConnectionMethod::WifiDirect:
        return session::TransportChoice::WifiDirect;
    case settings::ConnectionMethod::Auto:
        break;
    }
    return wireless ? session::TransportChoice::WifiDirect : session::TransportChoice::AdbTunnel;
}

session::TransportChoice rowTransportFor(const RowTransport& row) noexcept
{
    if (row.special || row.running || row.chosenBeforeIdentity) {
        return row.current;
    }
    if (row.own != settings::Transport::Default) {
        return static_cast<session::TransportChoice>(row.own);
    }
    return connectionMethodFor(row.method, row.wireless);
}

bool rememberConnected(settings::DeviceSettings& device, settings::LinkWay way, const QString& address,
                       std::int64_t at)
{
    if (way == settings::LinkWay::None || at <= 0) {
        return false;
    }
    const std::string text = address.left(static_cast<qsizetype>(settings::DeviceSettings::kMaxAddressLength))
                                 .toStdString();
    if (device.lastLink == way && device.lastConnected == at && device.lastAddress == text) {
        return false;
    }
    device.lastLink = way;
    device.lastConnected = at;
    device.lastAddress = text;
    return true;
}

}
