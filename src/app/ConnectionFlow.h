#pragma once

#include "DeviceReach.h"
#include "Settings.h"

#include <gs/adb/DeviceList.h>
#include <gs/protocol/Enums.h>
#include <gs/session/AdbServerHost.h>
#include <gs/session/SessionState.h>
#include <gs/session/Transport.h>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace gs::app {

inline constexpr std::string_view kFixLowerResolution = "video.1080p";
inline constexpr std::string_view kFixH264 = "video.h264";
inline constexpr std::string_view kFixAutomaticEncoder = "video.encoder.automatic";
inline constexpr std::string_view kFixMainDisplay = "video.mainDisplay";
inline constexpr std::string_view kFixResetCrop = "video.resetCrop";
inline constexpr std::string_view kFixAdbTunnel = "link.adbTunnel";
inline constexpr std::string_view kFixDriverGuide = "driver.guide";
inline constexpr std::string_view kFixRetry = "link.retry";
inline constexpr std::string_view kFixReinstall = "app.reinstall";
inline constexpr std::string_view kReinstallPage = "https://github.com/NuoRan/GameScrcpy/releases/latest";

enum class FixKind : std::uint8_t { Setting, Transport, Help, Retry, Download };

struct FixChange {
    QString path;
    settings::Value value;
};

struct FixAction {
    FixKind kind = FixKind::Setting;
    std::vector<FixChange> changes;
    int transport = 0;
    QString helpTopic;
    QString id;
    QString title;
    QString url;

    [[nodiscard]] QVariantMap toMap() const;
};

class Fixes
{
    Q_DECLARE_TR_FUNCTIONS(Fixes)

public:
    [[nodiscard]] static std::vector<FixAction> forFailure(const session::SessionFailure& failure,
                                                           bool serverPackage = true);
    [[nodiscard]] static std::vector<FixAction> forVideoRefusal(protocol::ErrorCode code, bool displayChosen);
    [[nodiscard]] static std::vector<FixAction> driverGuide();
    [[nodiscard]] static std::vector<FixAction> releasePage();
    [[nodiscard]] static std::vector<FixAction> videoEncoderFailed();
};

struct ConnectionStage {
    int step = -1;
    bool done = false;
    bool failed = false;
    bool waiting = false;
    QString text;
    QStringList steps;

    [[nodiscard]] static QStringList stepNames();
    [[nodiscard]] static ConnectionStage of(session::SessionPhase phase,
                                            const std::optional<session::SessionFailure>& failure, DeviceReach reach,
                                            adb::DeviceState deviceState, bool pictureArrived);
    [[nodiscard]] bool empty() const noexcept { return step < 0; }

    Q_DECLARE_TR_FUNCTIONS(ConnectionStage)
};

struct LastConnection {
    settings::LinkWay way = settings::LinkWay::None;
    std::int64_t at = 0;
    QString address;

    [[nodiscard]] static QString wayName(settings::LinkWay way);
    [[nodiscard]] static QString sentence(const LastConnection& last);
    [[nodiscard]] static LastConnection of(const settings::DeviceSettings& device);

    Q_DECLARE_TR_FUNCTIONS(LastConnection)
};

[[nodiscard]] settings::LinkWay linkWayOf(std::optional<session::TransportKind> kind, bool wirelessSerial);
[[nodiscard]] session::TransportChoice connectionMethodFor(settings::ConnectionMethod method, bool wireless) noexcept;

struct RowTransport {
    bool chosenBeforeIdentity = false;
    settings::Transport own = settings::Transport::Default;
    settings::ConnectionMethod method = settings::ConnectionMethod::Auto;
    bool wireless = false;
    bool special = false;
    bool running = false;
    session::TransportChoice current = session::TransportChoice::AdbTunnel;
};

[[nodiscard]] session::TransportChoice rowTransportFor(const RowTransport& row) noexcept;

[[nodiscard]] bool rememberConnected(settings::DeviceSettings& device, settings::LinkWay way, const QString& address,
                                     std::int64_t at);

}
