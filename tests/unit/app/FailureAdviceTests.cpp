#include "FailureAdvice.h"
#include "PhoneVendors.h"

#include <doctest/doctest.h>

#include <QStringList>

#include <cstdint>
#include <string>
#include <utility>

using namespace gs;
using gs::app::FailureAdvice;

TEST_CASE("every failure says what happened and what to do (SES-001)")
{
    for (auto kind = static_cast<std::uint8_t>(session::FailureKind::AdbUnavailable);
         kind <= static_cast<std::uint8_t>(session::FailureKind::ShellUnreadable); ++kind) {
        session::SessionFailure failure;
        failure.kind = static_cast<session::FailureKind>(kind);
        const auto advice = FailureAdvice::forFailure(failure);
        CAPTURE(kind);
        CHECK_FALSE(advice.problem.isEmpty());
        CHECK_FALSE(advice.action.isEmpty());
        const auto overWifi = FailureAdvice::forFailure(failure, true);
        CHECK_FALSE(overWifi.action.isEmpty());
    }
}

TEST_CASE("R12: the advice carries the phone's own words for the details the card shows")
{
    session::SessionFailure failure;
    failure.kind = session::FailureKind::DeployFailed;
    failure.detail = "unreadable adb shell answer while deploying";
    CHECK(FailureAdvice::forFailure(failure).detail == QStringLiteral("unreadable adb shell answer while deploying"));
    CHECK(FailureAdvice::forReconnecting(failure).detail ==
          QStringLiteral("unreadable adb shell answer while deploying"));

    failure.detail.clear();
    failure.code = protocol::ErrorCode::VersionMismatch;
    CHECK(FailureAdvice::forFailure(failure).detail == QStringLiteral("versionMismatch"));

    failure.detail = "the server on the phone is 2.0.0 and this build is 2.1.0";
    CHECK(FailureAdvice::forFailure(failure).detail ==
          QStringLiteral("the server on the phone is 2.0.0 and this build is 2.1.0 (versionMismatch)"));

    session::SessionFailure plain;
    plain.kind = session::FailureKind::ConnectionLost;
    CHECK(FailureAdvice::forFailure(plain).detail.isEmpty());
}

TEST_CASE("R12: a shell answer that cannot be read is told as it is, not as an offline device")
{
    session::SessionFailure failure;
    failure.kind = session::FailureKind::ShellUnreadable;
    const auto wired = FailureAdvice::forFailure(failure);
    CHECK(wired.problem.contains(QStringLiteral("adb shell answers in a form")));
    CHECK(wired.action.contains(QStringLiteral("Export the diagnostics")));
    CHECK_FALSE(wired.action.contains(QStringLiteral("cable")));
    const auto wireless = FailureAdvice::forFailure(failure, true);
    CHECK(wireless.problem == wired.problem);
    CHECK(wireless.action == wired.action);
}

TEST_CASE("a phone over wireless adb is never asked to replug a cable (RC1 D-014)")
{
    for (const session::FailureKind kind : {session::FailureKind::DeviceOffline, session::FailureKind::DeviceNotFound}) {
        session::SessionFailure failure;
        failure.kind = kind;
        CAPTURE(static_cast<int>(kind));
        const auto wired = FailureAdvice::forFailure(failure);
        const auto wireless = FailureAdvice::forFailure(failure, true);
        CHECK(wired.action.contains(QStringLiteral("cable")));
        CHECK_FALSE(wireless.action.contains(QStringLiteral("cable")));
        CHECK(wireless.action.contains(QStringLiteral("same network")));
        CHECK(wireless.problem == wired.problem);
    }
}

TEST_CASE("while resuming, the advice keeps the problem but does not ask to connect again")
{
    session::SessionFailure failure;
    failure.kind = session::FailureKind::ConnectionLost;
    const auto resuming = FailureAdvice::forReconnecting(failure);
    CHECK(resuming.problem == FailureAdvice::forFailure(failure).problem);
    CHECK(resuming.action.contains(QStringLiteral("by itself")));
    CHECK_FALSE(resuming.action.contains(QStringLiteral("connect again")));
}

TEST_CASE("video without a GPU says why and what it costs (R12)")
{
    const auto advice = FailureAdvice::forSoftwareRendering(QStringLiteral("no hardware Direct3D 11 device"));
    CHECK(advice.problem.contains(QStringLiteral("graphics card")));
    CHECK(advice.action.contains(QStringLiteral("no hardware Direct3D 11 device")));
    CHECK(advice.action.contains(QStringLiteral("stutter")));
}

TEST_CASE("a missing server package asks for a reinstall, not for anything on the phone")
{
    const auto advice = FailureAdvice::forMissingPackage();
    CHECK(advice.problem.contains(QStringLiteral("installed")));
    CHECK(advice.action.contains(QStringLiteral("gs-server.apk")));
    CHECK(advice.action.contains(QStringLiteral("Reinstall")));
}

TEST_CASE("R12: an encoder the phone does not have has advice of its own, and no other video code has any")
{
    const auto missing = FailureAdvice::forVideoRefusal(protocol::ErrorCode::NotFound);
    REQUIRE(missing);
    CHECK(missing->problem.contains(QStringLiteral("encoder")));
    CHECK(missing->problem.contains(QStringLiteral("not on it")));
    CHECK(missing->action.contains(QStringLiteral("Automatic")));
    CHECK(missing->action.contains(QStringLiteral("encoder setting")));

    CHECK_FALSE(FailureAdvice::forVideoRefusal(protocol::ErrorCode::EncoderFailure));
    CHECK_FALSE(FailureAdvice::forVideoRefusal(protocol::ErrorCode::VideoReduced));
    CHECK_FALSE(FailureAdvice::forVideoRefusal(protocol::ErrorCode::None));
}

TEST_CASE("R12: a display that is gone and a crop that does not fit are told apart from a missing encoder")
{
    const auto gone = FailureAdvice::forVideoRefusal(protocol::ErrorCode::NotFound, true);
    REQUIRE(gone);
    CHECK(gone->problem.contains(QStringLiteral("display")));
    CHECK(gone->action.contains(QStringLiteral("main display")));

    const auto crop = FailureAdvice::forVideoRefusal(protocol::ErrorCode::InvalidParameter);
    REQUIRE(crop);
    CHECK(crop->problem.contains(QStringLiteral("crop")));
    CHECK(crop->action.contains(QStringLiteral("width")));

    const auto oldPhone = FailureAdvice::forVideoRefusal(protocol::ErrorCode::UnsupportedAndroid);
    REQUIRE(oldPhone);
    CHECK(oldPhone->action.contains(QStringLiteral("Android 10")));
    CHECK(oldPhone->action.contains(QStringLiteral("main display")));

    CHECK_FALSE(FailureAdvice::forVideoRefusal(protocol::ErrorCode::EncoderFailure, true));
}

TEST_CASE("a failed wireless connection is told by the reason adb gave, not by the words in its answer (UI-005)")
{
    const auto rejected = [](gs::adb::AdbFailureReason reason, std::string message = {}) {
        return FailureAdvice::forWirelessConnect(
            adb::AdbError{.kind = adb::AdbErrorKind::Rejected, .message = std::move(message), .reason = reason});
    };
    CHECK(rejected(gs::adb::AdbFailureReason::ConnectionRefused).problem.contains(QStringLiteral("refused")));
    CHECK(rejected(gs::adb::AdbFailureReason::ConnectionTimedOut).problem.contains(QStringLiteral("No answer")));
    CHECK(rejected(gs::adb::AdbFailureReason::NameNotResolved).problem.contains(QStringLiteral("found")));
    CHECK(rejected(gs::adb::AdbFailureReason::AuthenticationRequired).action.contains(QStringLiteral("Pair")));
    const auto other = rejected(gs::adb::AdbFailureReason::Unknown, "something unforeseen");
    CHECK(other.problem.contains(QStringLiteral("Could not connect")));
    CHECK_FALSE(other.action.isEmpty());
    CHECK(FailureAdvice::forWirelessConnect(adb::AdbError{adb::AdbErrorKind::ServerUnavailable, "no adb server"})
              .problem.contains(QStringLiteral("adb")));
}

TEST_CASE("R11: an answer that merely holds the word parse is not taken for an address that is not valid")
{
    const auto advice = FailureAdvice::forPairing(
        adb::AdbError{.kind = adb::AdbErrorKind::Rejected,
                      .message = "failed to parse the pairing code the phone showed",
                      .reason = gs::adb::AdbFailureReason::Unknown});
    CHECK(advice.problem.contains(QStringLiteral("Could not pair")));
    CHECK_FALSE(advice.problem.contains(QStringLiteral("address")));
}

TEST_CASE("a failed pairing says whether the dialog, the code or the address is to blame (UI-005)")
{
    const auto rejected = [](gs::adb::AdbFailureReason reason) {
        return FailureAdvice::forPairing(adb::AdbError{.kind = adb::AdbErrorKind::Rejected,
                                                       .message = "Failed: see the reason",
                                                       .reason = reason});
    };
    CHECK(rejected(gs::adb::AdbFailureReason::PairingServiceUnreachable)
              .problem.contains(QStringLiteral("pairing dialog")));
    CHECK(rejected(gs::adb::AdbFailureReason::PairingCodeRejected).problem.contains(QStringLiteral("code")));
    CHECK(rejected(gs::adb::AdbFailureReason::AddressNotUnderstood).problem.contains(QStringLiteral("address")));
    const auto other = rejected(gs::adb::AdbFailureReason::Unknown);
    CHECK(other.problem.contains(QStringLiteral("Could not pair")));
    CHECK_FALSE(other.action.isEmpty());
    CHECK(FailureAdvice::forPairing(adb::AdbError{adb::AdbErrorKind::Io, "connection closed"})
              .problem.contains(QStringLiteral("adb")));

    const auto byQr = FailureAdvice::forPairing(
        adb::AdbError{.kind = adb::AdbErrorKind::Rejected,
                      .message = "Failed: Wrong password or connection was dropped.",
                      .reason = gs::adb::AdbFailureReason::PairingCodeRejected},
        true);
    CHECK(byQr.problem.contains(QStringLiteral("QR code")));
    CHECK(byQr.action.contains(QStringLiteral("Scan")));
    CHECK_FALSE(byQr.action.contains(QStringLiteral("digits")));
}

TEST_CASE("the server's error code refines the advice")
{
    session::SessionFailure failure;
    failure.kind = session::FailureKind::HandshakeRejected;
    failure.code = protocol::ErrorCode::VersionMismatch;
    CHECK(FailureAdvice::forFailure(failure).problem.contains(QStringLiteral("version")));
    failure.kind = session::FailureKind::ServerEnded;
    failure.code = protocol::ErrorCode::EncoderFailure;
    CHECK(FailureAdvice::forFailure(failure).problem.contains(QStringLiteral("encoder")));
}

TEST_CASE("WiFi direct failures say what to check and offer the adb tunnel instead (ADR-0055)")
{
    session::SessionFailure failure;
    failure.kind = session::FailureKind::DirectNoAddress;
    const auto noAddress = FailureAdvice::forFailure(failure);
    CHECK(noAddress.problem.contains(QStringLiteral("address")));
    CHECK(noAddress.action.contains(QStringLiteral("wireless debugging")));
    CHECK(noAddress.action.contains(QStringLiteral("adb tunnel")));
    failure.kind = session::FailureKind::DirectUnreachable;
    const auto unreachable = FailureAdvice::forFailure(failure);
    CHECK(unreachable.problem.contains(QStringLiteral("WiFi direct")));
    CHECK(unreachable.action.contains(QStringLiteral("AP isolation")));
    CHECK(unreachable.action.contains(QStringLiteral("security software")));
    CHECK(unreachable.action.contains(QStringLiteral("adb tunnel")));
}

TEST_CASE("every phase has a text")
{
    for (auto phase = static_cast<std::uint8_t>(session::SessionPhase::Idle);
         phase <= static_cast<std::uint8_t>(session::SessionPhase::Failed); ++phase) {
        CAPTURE(phase);
        CHECK_FALSE(FailureAdvice::phase(static_cast<session::SessionPhase>(phase)).isEmpty());
    }
}

TEST_CASE("refused injection gets the manufacturer's developer option (R6, SRV-012)")
{
    const auto action = [](std::string_view manufacturer) {
        const auto advice = FailureAdvice::forRefusal(protocol::ErrorCode::InjectionDenied, manufacturer);
        REQUIRE(advice);
        CHECK_FALSE(advice->problem.isEmpty());
        return advice->action;
    };
    CHECK(action("Xiaomi").contains(QStringLiteral("USB debugging (Security settings)")));
    CHECK(action("XIAOMI").contains(QStringLiteral("Mi account")));
    CHECK(action("Redmi").contains(QStringLiteral("USB debugging (Security settings)")));
    CHECK(action("OnePlus").contains(QStringLiteral("Disable permission monitoring")));
    CHECK(action("realme").contains(QStringLiteral("Disable system optimization")));
    CHECK(action("vivo").contains(QStringLiteral("USB simulate click")));
    CHECK(action("HONOR").contains(QStringLiteral("extra developer option")));
    CHECK(action("HUAWEI").contains(QStringLiteral("extra developer option")));
    CHECK(action("Google").contains(QStringLiteral("extra developer option")));
    CHECK(action("").contains(QStringLiteral("extra developer option")));
}

TEST_CASE("the setup guide and the advice read one vendor table, matched by the phone's manufacturer")
{
    using gs::app::PhoneVendors;
    CHECK(PhoneVendors::forManufacturer("Xiaomi").id == "xiaomi");
    CHECK(PhoneVendors::forManufacturer("POCO").id == "xiaomi");
    CHECK(PhoneVendors::forManufacturer("OnePlus").id == "oppo");
    CHECK(PhoneVendors::forManufacturer("HONOR").id == "honor");
    CHECK(PhoneVendors::forManufacturer("samsung").id == "samsung");
    CHECK(PhoneVendors::forManufacturer("Google").id == "other");
    CHECK(PhoneVendors::forManufacturer("").id == "other");
    CHECK(PhoneVendors::all().back().id == "other");
    for (const gs::app::PhoneVendor& vendor : PhoneVendors::all()) {
        const std::string id(vendor.id);
        CAPTURE(id);
        CHECK_FALSE(PhoneVendors::text(vendor.name).isEmpty());
        CHECK(PhoneVendors::text(vendor.aboutPath).startsWith(QStringLiteral("Settings > ")));
        CHECK_FALSE(PhoneVendors::text(vendor.versionLabel).isEmpty());
        CHECK(PhoneVendors::text(vendor.developerPath).endsWith(QStringLiteral("Developer options")));
        CHECK((vendor.inputNote.source == nullptr || vendor.inputSwitch.source != nullptr));
    }
}

TEST_CASE("refused clipboard access and failed audio capture are explained, other codes are not refusals")
{
    const auto clipboard = FailureAdvice::forRefusal(protocol::ErrorCode::ClipboardDenied, "Xiaomi");
    REQUIRE(clipboard);
    CHECK(clipboard->problem.contains(QStringLiteral("clipboard")));
    const auto audio = FailureAdvice::forRefusal(protocol::ErrorCode::AudioCaptureFailed, "Google");
    REQUIRE(audio);
    CHECK(audio->problem.contains(QStringLiteral("sound")));
    CHECK(audio->action.contains(QStringLiteral("Unlock")));
    CHECK_FALSE(FailureAdvice::forAudioStatus(protocol::AudioStatus::Available));
    const auto old = FailureAdvice::forAudioStatus(protocol::AudioStatus::UnsupportedAndroid);
    REQUIRE(old);
    CHECK(old->action.contains(QStringLiteral("Android 11")));
    const auto failed = FailureAdvice::forAudioStatus(protocol::AudioStatus::CaptureFailed);
    REQUIRE(failed);
    CHECK(failed->problem == audio->problem);
    CHECK_FALSE(FailureAdvice::forRefusal(protocol::ErrorCode::PermissionDenied, "Xiaomi"));
    CHECK_FALSE(FailureAdvice::forRefusal(protocol::ErrorCode::EncoderFailure, "Xiaomi"));
}

TEST_CASE("quality given up for a slow network is explained, and its return needs no words (ADR-0054)")
{
    const auto reduced = FailureAdvice::forRefusal(protocol::ErrorCode::VideoReduced, "Google");
    REQUIRE(reduced);
    CHECK(reduced->problem.contains(QStringLiteral("network")));
    CHECK(reduced->action.contains(QStringLiteral("comes back by itself")));
    CHECK_FALSE(FailureAdvice::forRefusal(protocol::ErrorCode::VideoRestored, "Google"));
}

TEST_CASE("R12: a part of the phone that cannot be used says which feature is lost, and the same part is noted once")
{
    using gs::app::isPartTopic;
    using gs::app::partSentence;
    using gs::app::UnavailableParts;
    using protocol::ErrorCode;
    using protocol::NoticeTopic;

    CHECK_FALSE(isPartTopic(NoticeTopic::None));
    CHECK_FALSE(isPartTopic(NoticeTopic::Video));
    CHECK_FALSE(isPartTopic(NoticeTopic::Injection));
    CHECK(isPartTopic(NoticeTopic::PartClipboard));
    CHECK(isPartTopic(NoticeTopic::PartSystemPanel));

    UnavailableParts parts;
    CHECK(parts.empty());
    CHECK_FALSE(parts.note(NoticeTopic::Video, ErrorCode::EncoderFailure));
    CHECK(parts.empty());
    CHECK(parts.note(NoticeTopic::PartApps, ErrorCode::ChannelUnavailable));
    CHECK(parts.note(NoticeTopic::PartBattery, ErrorCode::ChannelUnavailable));
    CHECK_FALSE(parts.note(NoticeTopic::PartApps, ErrorCode::ChannelUnavailable));
    CHECK(parts.count() == 2);
    CHECK(parts.parts().front().topic == NoticeTopic::PartApps);

    const QStringList sentences = parts.sentences();
    REQUIRE(sentences.size() == 2);
    CHECK(sentences[0].contains(QStringLiteral("Apps")));
    CHECK(sentences[1].contains(QStringLiteral("battery")));
    CHECK(sentences[0] != sentences[1]);

    const QVariantList entries = parts.entries();
    REQUIRE(entries.size() == 2);
    for (qsizetype index = 0; index < entries.size(); ++index) {
        const QVariantMap entry = entries[index].toMap();
        CHECK_FALSE(entry.value(QStringLiteral("feature")).toString().isEmpty());
        CHECK(sentences[index].startsWith(entry.value(QStringLiteral("feature")).toString()));
        CHECK(entry.value(QStringLiteral("sentence")).toString() == sentences[index]);
    }

    parts.clear();
    CHECK(parts.empty());
    CHECK(parts.sentences().isEmpty());
    CHECK(parts.entries().isEmpty());
}

TEST_CASE("R12: a part's sentence carries the reason when the phone denied a permission or is too old, and no "
          "English from the phone")
{
    using gs::app::partSentence;
    using protocol::ErrorCode;
    using protocol::NoticeTopic;

    const QString denied = partSentence(NoticeTopic::PartClipboard, ErrorCode::ClipboardDenied);
    CHECK(denied.contains(QStringLiteral("clipboard")));
    CHECK(denied.contains(QStringLiteral("permission denied")));

    const QString old = partSentence(NoticeTopic::PartScreenshots, ErrorCode::UnsupportedAndroid);
    CHECK(old.contains(QStringLiteral("creenshot")));
    CHECK(old.contains(QStringLiteral("Android version")));

    const QString plain = partSentence(NoticeTopic::PartDisplay, ErrorCode::ChannelUnavailable);
    CHECK(plain.contains(QStringLiteral("displays")));
    CHECK_FALSE(plain.contains(QStringLiteral("permission")));

    const QString removedPermission = partSentence(NoticeTopic::PartSettings, ErrorCode::PermissionDenied);
    CHECK(removedPermission.contains(QStringLiteral("settings")));
    CHECK(removedPermission.contains(QStringLiteral("permission denied")));

    CHECK(partSentence(NoticeTopic::Video, ErrorCode::PermissionDenied).isEmpty());
}

TEST_CASE("R12: the line for parts says how many are lost and never stands in for a real problem")
{
    using gs::app::unavailablePartsAdvice;
    using gs::app::UnavailableParts;
    using protocol::ErrorCode;
    using protocol::NoticeTopic;

    UnavailableParts none;
    CHECK_FALSE(unavailablePartsAdvice(none));

    UnavailableParts parts;
    CHECK(parts.note(NoticeTopic::PartApps, ErrorCode::ChannelUnavailable));
    CHECK(parts.note(NoticeTopic::PartBattery, ErrorCode::ChannelUnavailable));
    const auto advice = unavailablePartsAdvice(parts);
    REQUIRE(advice);
    CHECK(advice->problem.contains(QStringLiteral("2")));
    CHECK(advice->problem.contains(QStringLiteral("unavailable")));
    CHECK(advice->action.contains(QStringLiteral("which and why")));
}

TEST_CASE("R12: two parts and a refused input leave the refused input on the row, and the parts say what they drop")
{
    using gs::app::RefusalContext;
    using gs::app::Refusals;
    using protocol::ErrorCode;
    using protocol::NoticeTopic;

    Refusals row;
    RefusalContext context;
    context.manufacturer = QStringLiteral("Xiaomi");
    const auto apps = row.receive(NoticeTopic::PartApps, ErrorCode::ChannelUnavailable, context);
    CHECK(apps.changed);
    CHECK_FALSE(apps.warnInput);
    CHECK(apps.toast.isEmpty());
    CHECK(row.refusalEmpty());
    CHECK(row.partSentences().size() == 1);

    const auto battery = row.receive(NoticeTopic::PartBattery, ErrorCode::ChannelUnavailable, context);
    CHECK(battery.changed);
    CHECK(row.partSentences().size() == 2);

    const auto refused = row.receive(NoticeTopic::Injection, ErrorCode::InjectionDenied, context);
    CHECK(refused.changed);
    CHECK(refused.warnInput);
    CHECK_FALSE(row.refusalEmpty());
    CHECK(row.problem().contains(QStringLiteral("simulated input")));
    CHECK(row.partSentences().size() == 2);

    const auto shown = row.refusal();
    REQUIRE(shown);
    CHECK(shown->problem == row.problem());
    CHECK(shown->action.startsWith(QStringLiteral("In Developer options")));
}

TEST_CASE("R12: a part told twice is one part, and the session that ends drops them all")
{
    using gs::app::RefusalContext;
    using gs::app::Refusals;
    using protocol::ErrorCode;
    using protocol::NoticeTopic;

    Refusals row;
    const RefusalContext context;
    CHECK(row.receive(NoticeTopic::PartApps, ErrorCode::ChannelUnavailable, context).changed);
    CHECK_FALSE(row.receive(NoticeTopic::PartApps, ErrorCode::ChannelUnavailable, context).changed);
    CHECK(row.partSentences().size() == 1);

    row.clear();
    CHECK(row.partSentences().isEmpty());
    CHECK(row.refusalEmpty());
    CHECK_FALSE(row.refusal());
}

TEST_CASE("R12: the parts line only shows while the phone mirrors, and a real problem comes first")
{
    using gs::app::RefusalContext;
    using gs::app::Refusals;
    using protocol::ErrorCode;
    using protocol::NoticeTopic;

    Refusals row;
    const RefusalContext context;
    CHECK(row.receive(NoticeTopic::PartDisplay, ErrorCode::ChannelUnavailable, context).changed);
    CHECK_FALSE(row.partsAdvice(session::SessionPhase::Idle));
    CHECK_FALSE(row.partsAdvice(session::SessionPhase::Connecting));
    const auto streaming = row.partsAdvice(session::SessionPhase::Streaming);
    REQUIRE(streaming);
    CHECK(streaming->problem.contains(QStringLiteral("1")));

    CHECK(row.receive(NoticeTopic::ScreenPower, ErrorCode::InternalError, context).toast.contains(
        QStringLiteral("screen on or off")));
    CHECK(row.refusalEmpty());
    CHECK(row.receive(NoticeTopic::Video, ErrorCode::VideoReduced, context).changed);
    CHECK(row.problem().contains(QStringLiteral("network")));
    CHECK(row.receive(NoticeTopic::Video, ErrorCode::VideoRestored, context).changed);
    CHECK(row.refusalEmpty());
}
