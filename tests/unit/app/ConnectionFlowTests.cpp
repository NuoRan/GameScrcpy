#include "ConnectionFlow.h"

#include <gs/session/AdbServerHost.h>

#include <doctest/doctest.h>

#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using gs::adb::DeviceState;
using gs::app::ConnectionStage;
using gs::app::DeviceReach;
using gs::app::FixAction;
using gs::app::Fixes;
using gs::app::FixKind;
using gs::app::LastConnection;
using gs::session::FailureKind;
using gs::session::SessionFailure;
using gs::session::SessionPhase;
using gs::session::TransportKind;

namespace {

SessionFailure failed(FailureKind kind)
{
    SessionFailure failure;
    failure.kind = kind;
    return failure;
}

}

TEST_CASE("R12: the four connection steps name what the card shows and follow the session's own phases")
{
    const QStringList steps = ConnectionStage::stepNames();
    REQUIRE(steps.size() == 4);
    CHECK(steps[0] == QStringLiteral("Connected"));
    CHECK(steps[1] == QStringLiteral("Start the service"));
    CHECK(steps[2] == QStringLiteral("Handshake"));
    CHECK(steps[3] == QStringLiteral("Picture"));

    const std::pair<SessionPhase, int> stages[] = {
        {SessionPhase::Deploying, 1},
        {SessionPhase::Launching, 1},
        {SessionPhase::Connecting, 2},
        {SessionPhase::Handshaking, 2},
    };
    for (const auto& [phase, step] : stages) {
        CAPTURE(step);
        const ConnectionStage shown =
            ConnectionStage::of(phase, std::nullopt, DeviceReach::Online, false);
        REQUIRE_FALSE(shown.empty());
        CHECK(shown.step == step);
        CHECK_FALSE(shown.done);
        CHECK_FALSE(shown.failed);
        CHECK(shown.text == steps.value(step));
    }
}

TEST_CASE("R12: the picture step is only done once a frame has arrived, and mirroring says which step it sits in")
{
    const auto connected =
        ConnectionStage::of(SessionPhase::Streaming, std::nullopt, DeviceReach::Online, false);
    CHECK(connected.step == 3);
    CHECK_FALSE(connected.done);
    CHECK(connected.text == ConnectionStage::stepNames().value(3));

    const auto pictured =
        ConnectionStage::of(SessionPhase::Streaming, std::nullopt, DeviceReach::Online, true);
    CHECK(pictured.step == 3);
    CHECK(pictured.done);
    CHECK_FALSE(pictured.failed);
}

TEST_CASE("R12: a failure points at the step it stopped in, and an unlisted failure points at the picture")
{
    SessionFailure refused = failed(FailureKind::TunnelFailed);
    refused.phase = SessionPhase::Connecting;
    const ConnectionStage atConnect =
        ConnectionStage::of(SessionPhase::Failed, refused, DeviceReach::Online, false);
    CHECK(atConnect.failed);
    CHECK(atConnect.step == 2);

    const ConnectionStage lost = ConnectionStage::of(SessionPhase::Failed, failed(FailureKind::ConnectionLost),
                                                     DeviceReach::Online, false);
    CHECK(lost.failed);
    CHECK(lost.step == 3);

    const ConnectionStage gone = ConnectionStage::of(SessionPhase::Failed, failed(FailureKind::DeviceNotFound),
                                                     DeviceReach::Offline, false);
    CHECK(gone.failed);
    CHECK(gone.step == 0);

    const ConnectionStage deploy = ConnectionStage::of(SessionPhase::Failed, failed(FailureKind::DeployFailed),
                                                       DeviceReach::Online, false);
    CHECK(deploy.step == 1);
}

TEST_CASE("R12: a phone waiting for the USB debugging tap is the first step and waits there")
{
    const ConnectionStage waiting =
        ConnectionStage::of(SessionPhase::Idle, std::nullopt, gs::app::deviceReachOf(DeviceState::Unauthorized), false);
    REQUIRE_FALSE(waiting.empty());
    CHECK(waiting.step == 0);
    CHECK(waiting.waiting);
    CHECK_FALSE(waiting.done);
    CHECK(waiting.text.contains(QStringLiteral("authorization")));

    CHECK(ConnectionStage::of(SessionPhase::Idle, std::nullopt, DeviceReach::Offline, false).empty());
    CHECK(ConnectionStage::of(SessionPhase::Idle, std::nullopt, DeviceReach::Online, false).empty());
}

TEST_CASE("R12: an encoder that will not encode offers the lower resolution and H.264, and nothing else")
{
    SessionFailure failure = failed(FailureKind::ServerEnded);
    failure.code = gs::protocol::ErrorCode::EncoderFailure;
    std::vector<FixAction> actions = Fixes::forFailure(failure);
    REQUIRE(actions.size() == 2);
    CHECK(actions[0].id == QString::fromLatin1(gs::app::kFixLowerResolution));
    CHECK(actions[0].kind == FixKind::Setting);
    REQUIRE(actions[0].changes.size() == 1);
    CHECK(actions[0].changes.front().path == QStringLiteral("video.maxSize"));
    CHECK(actions[0].changes.front().value == gs::app::settings::Value{std::int64_t{1920}});
    CHECK(actions[0].title.contains(QStringLiteral("1080p")));
    CHECK(actions[1].id == QString::fromLatin1(gs::app::kFixH264));
    CHECK(actions[1].changes.front().path == QStringLiteral("video.codec"));
    CHECK(actions[1].changes.front().value == gs::app::settings::Value{std::string("h264")});

    failure.code = gs::protocol::ErrorCode::None;
    for (const FixAction& other : Fixes::forFailure(failure)) {
        CHECK(other.kind != FixKind::Setting);
        CHECK(other.changes.empty());
    }

    const std::vector<FixAction> stuck = Fixes::forFailure(failed(FailureKind::VideoStuck));
    CHECK(stuck.size() == 2);
    CHECK(stuck.front().id == QString::fromLatin1(gs::app::kFixLowerResolution));
}

TEST_CASE("R12: a phone that cannot be reached over WiFi direct offers the adb tunnel")
{
    const std::vector<FixAction> tunnel = Fixes::forFailure(failed(FailureKind::DirectUnreachable));
    REQUIRE(tunnel.size() == 1);
    CHECK(tunnel.front().id == QString::fromLatin1(gs::app::kFixAdbTunnel));
    CHECK(tunnel.front().kind == FixKind::Transport);
    CHECK(tunnel.front().transport == static_cast<int>(gs::session::TransportChoice::AdbTunnel));
    CHECK(tunnel.front().title.contains(QStringLiteral("adb tunnel")));

    CHECK(Fixes::forFailure(failed(FailureKind::DirectNoAddress)).size() == 1);
}

TEST_CASE("R12: a failure another attempt may cure offers trying again, which is the card's own Mirror command")
{
    for (const FailureKind kind : {FailureKind::LaunchFailed, FailureKind::TunnelFailed, FailureKind::ConnectFailed,
                                   FailureKind::ProtocolError, FailureKind::Timeout, FailureKind::ConnectionLost,
                                   FailureKind::DisplaySizeUnknown}) {
        CAPTURE(static_cast<int>(kind));
        const std::vector<FixAction> actions = Fixes::forFailure(failed(kind));
        REQUIRE(actions.size() == 1);
        CHECK(actions.front().kind == FixKind::Retry);
        CHECK(actions.front().id == QString::fromLatin1(gs::app::kFixRetry));
        CHECK(actions.front().title.contains(QStringLiteral("Try again")));
        CHECK(actions.front().changes.empty());
        CHECK(actions.front().url.isEmpty());
    }

    SessionFailure ended = failed(FailureKind::ServerEnded);
    CHECK(Fixes::forFailure(ended).size() == 1);
    CHECK(Fixes::forFailure(ended).front().kind == FixKind::Retry);
    ended.code = gs::protocol::ErrorCode::EncoderFailure;
    CHECK(Fixes::forFailure(ended).front().kind == FixKind::Setting);

    SessionFailure mismatched = failed(FailureKind::HandshakeRejected);
    CHECK(Fixes::forFailure(mismatched).front().kind == FixKind::Retry);
    mismatched.code = gs::protocol::ErrorCode::VersionMismatch;
    const std::vector<FixAction> reinstall = Fixes::forFailure(mismatched);
    REQUIRE(reinstall.size() == 1);
    CHECK(reinstall.front().kind == FixKind::Download);
    CHECK(reinstall.front().id == QString::fromLatin1(gs::app::kFixReinstall));
}

TEST_CASE("R12: a server component that cannot be installed is retried, or a missing one sends the user to the download")
{
    const std::vector<FixAction> retry = Fixes::forFailure(failed(FailureKind::DeployFailed), true);
    REQUIRE(retry.size() == 1);
    CHECK(retry.front().kind == FixKind::Retry);
    CHECK(retry.front().id == QString::fromLatin1(gs::app::kFixRetry));

    const std::vector<FixAction> download = Fixes::forFailure(failed(FailureKind::DeployFailed), false);
    REQUIRE(download.size() == 1);
    CHECK(download.front().kind == FixKind::Download);
    CHECK(download.front().id == QString::fromLatin1(gs::app::kFixReinstall));
    CHECK(download.front().title.contains(QStringLiteral("Download")));
    CHECK(download.front().url == QString::fromLatin1(gs::app::kReinstallPage));
    CHECK(download.front().changes.empty());

    const QVariantMap shown = download.front().toMap();
    CHECK(shown.value(QStringLiteral("kind")).toInt() == static_cast<int>(FixKind::Download));
    CHECK(shown.value(QStringLiteral("url")).toString() == QString::fromLatin1(gs::app::kReinstallPage));
}

TEST_CASE("R12: every failure offers at least one action, and the phone's own state is retried once it is back")
{
    for (auto kind = static_cast<std::uint8_t>(FailureKind::AdbUnavailable);
         kind <= static_cast<std::uint8_t>(FailureKind::ShellUnreadable); ++kind) {
        const FailureKind each = static_cast<FailureKind>(kind);
        CAPTURE(static_cast<int>(each));
        const std::vector<FixAction> actions = Fixes::forFailure(failed(each));
        REQUIRE_FALSE(actions.empty());
        for (const FixAction& action : actions) {
            CHECK_FALSE(action.id.isEmpty());
            CHECK_FALSE(action.title.isEmpty());
        }
    }
    for (const FailureKind kind : {FailureKind::AdbUnavailable, FailureKind::DeviceNotFound,
                                   FailureKind::DeviceUnauthorized, FailureKind::DeviceOffline,
                                   FailureKind::UnsupportedAndroid, FailureKind::ShellUnreadable}) {
        CAPTURE(static_cast<int>(kind));
        const std::vector<FixAction> actions = Fixes::forFailure(failed(kind));
        REQUIRE(actions.size() == 1);
        CHECK(actions.front().kind == FixKind::Retry);
        CHECK(actions.front().id == QString::fromLatin1(gs::app::kFixRetry));
    }
}

TEST_CASE("R12: a phone ready to connect when the server component is missing says so and points at the download")
{
    const std::vector<FixAction> page = Fixes::releasePage();
    REQUIRE(page.size() == 1);
    CHECK(page.front().kind == FixKind::Download);
    CHECK(page.front().id == QString::fromLatin1(gs::app::kFixReinstall));
    CHECK(page.front().url == QString::fromLatin1(gs::app::kReinstallPage));
    CHECK(page.front().title.contains(QStringLiteral("Download")));
    CHECK(page.front().changes.empty());
}

TEST_CASE("R12: only the video codes that name a setting get a fix, and the fix changes that setting alone")
{
    using gs::protocol::ErrorCode;

    const std::vector<FixAction> encoder = Fixes::forVideoRefusal(ErrorCode::NotFound, false);
    REQUIRE(encoder.size() == 1);
    CHECK(encoder.front().id == QString::fromLatin1(gs::app::kFixAutomaticEncoder));
    CHECK(encoder.front().changes.front().path == QStringLiteral("video.encoder"));
    CHECK(encoder.front().changes.front().value == gs::app::settings::Value{std::string{}});

    const std::vector<FixAction> display = Fixes::forVideoRefusal(ErrorCode::NotFound, true);
    REQUIRE(display.size() == 1);
    CHECK(display.front().id == QString::fromLatin1(gs::app::kFixMainDisplay));
    CHECK(display.front().changes.front().path == QStringLiteral("video.displayId"));
    CHECK(display.front().changes.front().value == gs::app::settings::Value{std::int64_t{0}});

    const std::vector<FixAction> crop = Fixes::forVideoRefusal(ErrorCode::InvalidParameter, false);
    REQUIRE(crop.size() == 1);
    CHECK(crop.front().id == QString::fromLatin1(gs::app::kFixResetCrop));
    REQUIRE(crop.front().changes.size() == 4);
    CHECK(crop.front().changes.front().path == QStringLiteral("video.cropX"));

    CHECK(Fixes::forVideoRefusal(ErrorCode::EncoderFailure, false).empty());
    CHECK(Fixes::forVideoRefusal(ErrorCode::VideoReduced, false).empty());
    CHECK(Fixes::forVideoRefusal(ErrorCode::PermissionDenied, false).empty());
    CHECK(Fixes::forVideoRefusal(ErrorCode::None, false).empty());
}

TEST_CASE("R12: a missing driver offers the illustrated guide, which is not a setting and not a reconnect")
{
    const std::vector<FixAction> guide = Fixes::driverGuide();
    REQUIRE(guide.size() == 1);
    CHECK(guide.front().kind == FixKind::Help);
    CHECK(guide.front().helpTopic == QStringLiteral("aoa-driver"));
    CHECK(guide.front().changes.empty());
    CHECK(guide.front().title.contains(QStringLiteral("driver")));
}

TEST_CASE("R12: the fix actions carry an id and a title the line can show, and a map the interface can read")
{
    const std::vector<FixAction> actions = Fixes::videoEncoderFailed();
    REQUIRE_FALSE(actions.empty());
    for (const FixAction& action : actions) {
        const QVariantMap shown = action.toMap();
        CHECK(shown.value(QStringLiteral("id")).toString() == action.id);
        CHECK_FALSE(shown.value(QStringLiteral("title")).toString().isEmpty());
        CHECK_FALSE(shown.value(QStringLiteral("changes")).toList().isEmpty());
    }
    const QVariantMap first = actions.front().toMap();
    CHECK(first.value(QStringLiteral("kind")).toInt() == static_cast<int>(FixKind::Setting));
    const QVariantMap change = first.value(QStringLiteral("changes")).toList().front().toMap();
    CHECK(change.value(QStringLiteral("path")).toString() == QStringLiteral("video.maxSize"));
    CHECK(change.value(QStringLiteral("value")).toLongLong() == 1920);
}

TEST_CASE("R12: the offline line says when the phone was last connected and how, and stays empty without a record")
{
    gs::app::settings::DeviceSettings device;
    CHECK(LastConnection::of(device).way == gs::app::settings::LinkWay::None);
    CHECK(LastConnection::sentence(LastConnection::of(device)).isEmpty());

    device.lastLink = gs::app::settings::LinkWay::Wireless;
    device.lastConnected = 1'764'000'000;
    device.lastAddress = "192.168.1.37:41234";
    const LastConnection last = LastConnection::of(device);
    CHECK(last.way == gs::app::settings::LinkWay::Wireless);
    CHECK(last.address == QStringLiteral("192.168.1.37:41234"));
    const QString sentence = LastConnection::sentence(last);
    CHECK(sentence.contains(QStringLiteral("11-")));
    CHECK(sentence.contains(QStringLiteral("wireless debugging")));

    CHECK(LastConnection::wayName(gs::app::settings::LinkWay::Usb).contains(QStringLiteral("USB")));
    CHECK(LastConnection::wayName(gs::app::settings::LinkWay::Direct).contains(QStringLiteral("WiFi direct")));
    CHECK(LastConnection::wayName(gs::app::settings::LinkWay::None).isEmpty());
}

TEST_CASE("R12: the way a session went is the way the record keeps, and the record only changes when it should")
{
    using gs::app::settings::DeviceSettings;
    using gs::app::settings::LinkWay;

    CHECK(gs::app::linkWayOf(TransportKind::WifiDirect, false) == LinkWay::Direct);
    CHECK(gs::app::linkWayOf(TransportKind::AdbTunnel, true) == LinkWay::Wireless);
    CHECK(gs::app::linkWayOf(TransportKind::AdbTunnel, false) == LinkWay::Usb);
    CHECK(gs::app::linkWayOf(std::nullopt, true) == LinkWay::Wireless);
    CHECK(gs::app::linkWayOf(std::nullopt, false) == LinkWay::Usb);

    DeviceSettings device;
    CHECK(gs::app::rememberConnected(device, LinkWay::Wireless, QStringLiteral("192.168.1.37:5555"), 100));
    CHECK(device.lastLink == LinkWay::Wireless);
    CHECK(device.lastConnected == 100);
    CHECK(device.lastAddress == "192.168.1.37:5555");
    CHECK_FALSE(gs::app::rememberConnected(device, LinkWay::Wireless, QStringLiteral("192.168.1.37:5555"), 100));
    CHECK_FALSE(gs::app::rememberConnected(device, LinkWay::None, QStringLiteral("192.168.1.37:5555"), 200));
    CHECK(device.lastLink == LinkWay::Wireless);
    CHECK(gs::app::rememberConnected(device, LinkWay::Usb, QString(), 200));
    CHECK(device.lastLink == LinkWay::Usb);
    CHECK(device.lastAddress.empty());
}

TEST_CASE("R12: the connection method setting decides the way a phone without one of its own is reached")
{
    using gs::app::settings::ConnectionMethod;
    using gs::session::TransportChoice;

    CHECK(gs::app::connectionMethodFor(ConnectionMethod::AdbTunnel, false) == TransportChoice::AdbTunnel);
    CHECK(gs::app::connectionMethodFor(ConnectionMethod::AdbTunnel, true) == TransportChoice::AdbTunnel);
    CHECK(gs::app::connectionMethodFor(ConnectionMethod::WifiDirect, false) == TransportChoice::WifiDirect);
    CHECK(gs::app::connectionMethodFor(ConnectionMethod::WifiDirect, true) == TransportChoice::WifiDirect);
    CHECK(gs::app::connectionMethodFor(ConnectionMethod::Auto, false) == TransportChoice::AdbTunnel);
    CHECK(gs::app::connectionMethodFor(ConnectionMethod::Auto, true) == TransportChoice::WifiDirect);
}

TEST_CASE("R12: the way one phone is reached comes from its own record, then the setting, and waits while it runs")
{
    using gs::app::RowTransport;
    using gs::app::settings::ConnectionMethod;
    using gs::app::settings::Transport;
    using gs::session::TransportChoice;

    RowTransport row;
    row.wireless = false;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::AdbTunnel);

    row.wireless = true;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::WifiDirect);

    row.method = ConnectionMethod::AdbTunnel;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::AdbTunnel);

    row.own = Transport::WifiDirect;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::WifiDirect);

    row.own = Transport::AdbTunnel;
    row.method = ConnectionMethod::Auto;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::AdbTunnel);

    row.own = Transport::Auto;
    row.wireless = false;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::Auto);

    row.chosenBeforeIdentity = true;
    row.current = TransportChoice::WifiDirect;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::WifiDirect);

    row.chosenBeforeIdentity = false;
    row.running = true;
    row.current = TransportChoice::AdbTunnel;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::AdbTunnel);

    row.running = false;
    row.special = true;
    row.current = TransportChoice::WifiDirect;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::WifiDirect);

    row.current = TransportChoice::AdbTunnel;
    row.special = false;
    row.own = Transport::Default;
    row.wireless = true;
    row.method = ConnectionMethod::Auto;
    CHECK(gs::app::rowTransportFor(row) == TransportChoice::WifiDirect);
}

TEST_CASE("R12: the record of the last connection is written and read again from the device file")
{
    using gs::app::settings::DeviceSettings;
    using gs::app::settings::Devices;
    using gs::app::settings::LinkWay;

    DeviceSettings device;
    device.usbSerial = "R58M123ABC";
    device.lastLink = LinkWay::Direct;
    device.lastConnected = 1'764'000'000;
    device.lastAddress = "192.168.1.37:41234";
    Devices file;
    file.byId["ab3f31256ae3d44c"] = device;
    const std::string json = gs::app::settings::save(file);
    CHECK(json.find("\"lastLink\": \"direct\"") != std::string::npos);
    CHECK(json.find("\"lastConnected\": 1764000000") != std::string::npos);
    CHECK(json.find("\"lastAddress\": \"192.168.1.37:41234\"") != std::string::npos);

    const auto loaded = gs::app::settings::load<Devices>(json);
    REQUIRE(loaded.document.byId.contains("ab3f31256ae3d44c"));
    const DeviceSettings& back = loaded.document.byId.at("ab3f31256ae3d44c");
    CHECK(back.lastLink == LinkWay::Direct);
    CHECK(back.lastConnected == 1'764'000'000);
    CHECK(back.lastAddress == "192.168.1.37:41234");

    CHECK(gs::app::settings::save(Devices{}).find("lastLink") == std::string::npos);
}

TEST_CASE("R12: a device file that names a way that does not exist keeps the default and says why")
{
    using gs::app::settings::DeviceSettings;
    using gs::app::settings::Devices;
    using gs::app::settings::LinkWay;
    using gs::app::settings::Problem;
    using gs::app::settings::Severity;

    const auto loaded = gs::app::settings::load<Devices>(
        R"({"format": "gamescrcpy.devices", "version": 1, "devices": {"X": {"lastLink": "bluetooth"}}})");
    REQUIRE(loaded.document.byId.contains("X"));
    CHECK(loaded.document.byId.at("X").lastLink == LinkWay::None);
    bool reported = false;
    for (const gs::app::settings::Diagnostic& diagnostic : loaded.diagnostics) {
        if (diagnostic.severity == Severity::Error && diagnostic.problem == Problem::UnknownName) {
            reported = true;
        }
    }
    CHECK(reported);
}
