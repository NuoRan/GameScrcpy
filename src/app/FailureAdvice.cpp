#include "FailureAdvice.h"

#include "PhoneVendors.h"

#include <algorithm>

namespace gs::app {

QString FailureAdvice::phase(session::SessionPhase phase)
{
    switch (phase) {
    case session::SessionPhase::Idle:
        return tr("Not connected");
    case session::SessionPhase::Deploying:
        return tr("Preparing the device");
    case session::SessionPhase::Launching:
        return tr("Starting the server");
    case session::SessionPhase::Connecting:
        return tr("Connecting");
    case session::SessionPhase::Handshaking:
        return tr("Verifying the connection");
    case session::SessionPhase::Streaming:
        return tr("Connected");
    case session::SessionPhase::Reconnecting:
        return tr("Connection lost, reconnecting");
    case session::SessionPhase::Stopping:
        return tr("Disconnecting");
    case session::SessionPhase::Stopped:
        return tr("Disconnected");
    case session::SessionPhase::Failed:
        return tr("Could not connect");
    }
    return {};
}

Advice FailureAdvice::forFailure(const session::SessionFailure& failure, bool wireless)
{
    Advice advice = adviceForFailure(failure, wireless);
    const QString said = QString::fromStdString(failure.detail);
    const std::string_view name =
        failure.code == protocol::ErrorCode::None ? std::string_view{} : protocol::enumName(failure.code);
    const QString named = QString::fromLatin1(name.data(), static_cast<qsizetype>(name.size()));
    if (said.isEmpty()) {
        advice.detail = named;
    } else {
        advice.detail = named.isEmpty() ? said : QStringLiteral("%1 (%2)").arg(said, named);
    }
    return advice;
}

Advice FailureAdvice::adviceForFailure(const session::SessionFailure& failure, bool wireless)
{
    using session::FailureKind;
    switch (failure.kind) {
    case FailureKind::AdbUnavailable:
        return {tr("adb is not available"),
                tr("Install Android SDK Platform-Tools, or make sure no other program blocks adb, then try again.")};
    case FailureKind::DeviceNotFound:
        if (wireless) {
            return {tr("The device is not connected"),
                    tr("Make sure the phone is on the same network as this computer and wireless debugging is still "
                       "on, then connect it again under Wireless debugging.")};
        }
        return {tr("The device is not connected"),
                tr("Reconnect the USB cable and make sure USB debugging is on.")};
    case FailureKind::DeviceUnauthorized:
        return {tr("USB debugging is not allowed yet"),
                tr("Unlock the phone and tap Allow in the USB debugging prompt; tick “Always allow from this "
                   "computer”.")};
    case FailureKind::DeviceOffline:
        if (wireless) {
            return {tr("The device is offline"),
                    tr("Make sure the phone is on the same network as this computer and its screen is on, then try "
                       "again. If it stays offline, turn wireless debugging off and on again on the phone.")};
        }
        return {tr("The device is offline"),
                tr("Unplug and replug the cable. If it stays offline, turn USB debugging off and on again.")};
    case FailureKind::UnsupportedAndroid:
        return {tr("This Android version is too old"), tr("GameScrcpy needs Android 9 or newer.")};
    case FailureKind::DeployFailed:
        return {tr("Could not install the server component"),
                tr("Make sure the phone has free storage. If the problem remains, reinstall GameScrcpy.")};
    case FailureKind::LaunchFailed:
        return {tr("The server on the phone did not start"), tr("Restart the phone and try again.")};
    case FailureKind::TunnelFailed:
        return {tr("Could not open a connection to the device"),
                tr("Reconnect the device. If that does not help, restart adb.")};
    case FailureKind::ConnectFailed:
        return {tr("Could not reach the server on the phone"),
                tr("Try again. If it keeps failing, restart the phone.")};
    case FailureKind::HandshakeRejected:
        if (failure.code == protocol::ErrorCode::VersionMismatch) {
            return {tr("The server on the phone is a different version"),
                    tr("Update GameScrcpy; the matching server is installed automatically.")};
        }
        return {tr("The phone refused the connection"), tr("Try again.")};
    case FailureKind::ProtocolError:
        return {tr("Communication with the phone failed"), tr("Update GameScrcpy and try again.")};
    case FailureKind::Timeout:
        return {tr("The phone did not respond in time"), tr("Unlock the phone, keep the screen on and try again.")};
    case FailureKind::ConnectionLost:
        return {tr("The connection was lost"), tr("Check the cable or the network, then connect again.")};
    case FailureKind::ServerEnded:
        if (failure.code == protocol::ErrorCode::EncoderFailure) {
            return {tr("The phone's video encoder failed"), tr("Try a lower resolution or another video format.")};
        }
        return {tr("The phone ended the session"), tr("Connect again.")};
    case FailureKind::DirectNoAddress:
        return {tr("WiFi direct needs the phone's network address"),
                tr("Connect the phone over wireless debugging (its IP address and port), or switch the connection "
                   "to adb tunnel.")};
    case FailureKind::DirectUnreachable:
        return {tr("The phone did not answer over WiFi direct"),
                tr("Make sure the computer and the phone are on the same network, that the router does not isolate "
                   "its devices (AP isolation), and that no firewall or security software (such as Huorong or 360) "
                   "blocks GameScrcpy's UDP traffic; allow GameScrcpy there if it asks. Or switch the connection to "
                   "adb tunnel.")};
    case FailureKind::DisplaySizeUnknown:
        return {tr("This phone's screen size is not known yet"),
                tr("Touches and independent displays need it. Mirror the phone's screen once, then try again.")};
    case FailureKind::VideoStuck:
        return {tr("The picture stayed stuck"),
                tr("The phone rebuilt its encoder and the picture still did not come back, so the mirroring stopped. "
                   "Connect again; if it happens again, lower the maximum resolution or choose another video format.")};
    case FailureKind::ShellUnreadable:
        return {tr("This phone's adb shell answers in a form GameScrcpy cannot read"),
                tr("Other adb commands may still work; the phone's shell service behaves differently on this system. "
                   "Export the diagnostics and report it so it can be looked at.")};
    }
    return {};
}

Advice FailureAdvice::forReconnecting(const session::SessionFailure& failure)
{
    Advice advice = forFailure(failure);
    advice.action = tr("Check the cable or the network. GameScrcpy reconnects by itself once the device is back.");
    return advice;
}

std::optional<Advice> FailureAdvice::forRefusal(protocol::ErrorCode code, std::string_view manufacturer)
{
    switch (code) {
    case protocol::ErrorCode::InjectionDenied: {
        const QString problem = tr("The phone does not accept simulated input");
        const PhoneVendor& vendor = PhoneVendors::forManufacturer(manufacturer);
        if (vendor.inputSwitch.source != nullptr) {
            QString action = tr("In Developer options, turn on “%1”, then connect again.")
                                 .arg(PhoneVendors::text(vendor.inputSwitch));
            if (vendor.inputNote.source != nullptr) {
                action += QLatin1Char(' ') + PhoneVendors::text(vendor.inputNote);
            }
            return Advice{problem, action};
        }
        return Advice{problem, tr("Some phones only accept simulated input after an extra developer option is "
                                  "turned on, such as “USB debugging (Security settings)”. Turn it on and connect "
                                  "again.")};
    }
    case protocol::ErrorCode::ClipboardDenied:
        return Advice{tr("The phone does not allow clipboard access"),
                      tr("Characters beyond the keyboard, such as Chinese, cannot be typed. Check whether the "
                         "phone restricts clipboard access.")};
    case protocol::ErrorCode::AudioCaptureFailed:
        return Advice{tr("The phone's sound cannot be captured"),
                      tr("The picture works without sound. Unlock the phone and connect again; Android 11 only "
                         "lets the sound be captured while the phone is unlocked.")};
    case protocol::ErrorCode::VideoReduced:
        return Advice{tr("The network is too slow for the full picture"),
                      tr("To keep the delay low, the resolution or the frame rate was lowered. It comes back by "
                         "itself once the network recovers.")};
    default:
        return std::nullopt;
    }
}

std::optional<Advice> FailureAdvice::forAudioRefusal(protocol::ErrorCode code, bool microphone)
{
    switch (code) {
    case protocol::ErrorCode::AudioCaptureFailed:
        if (microphone) {
            return Advice{tr("The phone's microphone cannot be captured"),
                          tr("The picture works without sound. Choose the phone's sound as the source.")};
        }
        return forRefusal(code, {});
    case protocol::ErrorCode::PermissionDenied:
        if (microphone) {
            return Advice{tr("The phone does not allow its microphone to be captured"),
                          tr("Check the microphone access in the phone's privacy settings, then connect again.")};
        }
        return Advice{tr("The phone does not allow its sound to be captured"),
                      tr("The picture works without sound.")};
    case protocol::ErrorCode::UnsupportedAndroid:
        if (microphone) {
            return Advice{tr("This phone cannot share its microphone"), tr("Choose the phone's sound as the source.")};
        }
        return forAudioStatus(protocol::AudioStatus::UnsupportedAndroid);
    case protocol::ErrorCode::EncoderFailure:
        return Advice{tr("The phone's sound encoder did not start"), tr("The picture works without sound.")};
    default:
        return std::nullopt;
    }
}

std::optional<Advice> FailureAdvice::forVideoRefusal(protocol::ErrorCode code, bool displayChosen)
{
    switch (code) {
    case protocol::ErrorCode::NotFound:
        if (displayChosen) {
            return Advice{tr("That display is no longer on this phone"),
                          tr("Choose the main display or another one in the video settings, then connect again.")};
        }
        return Advice{tr("The video encoder chosen for this phone is not on it"),
                      tr("Choose Automatic in the video encoder setting, or an encoder from its list.")};
    case protocol::ErrorCode::InvalidParameter:
        return Advice{tr("The crop does not fit the display"),
                      tr("The left and top edges plus the width and height are larger than the display. Change the "
                         "crop in the video settings.")};
    case protocol::ErrorCode::UnsupportedAndroid:
        return Advice{tr("This phone cannot send touches to another display"),
                      tr("Touches and keys only reach the main display below Android 10. Choose the main display in "
                         "the video settings, then connect again.")};
    default:
        return std::nullopt;
    }
}

std::optional<Advice> FailureAdvice::forAudioStatus(protocol::AudioStatus status)
{
    switch (status) {
    case protocol::AudioStatus::Available:
        return std::nullopt;
    case protocol::AudioStatus::UnsupportedAndroid:
        return Advice{tr("No sound from this phone"),
                      tr("Sharing the phone's sound needs Android 11 or later. The picture and the controls work "
                         "as usual.")};
    case protocol::AudioStatus::CaptureFailed:
        return forRefusal(protocol::ErrorCode::AudioCaptureFailed, {});
    }
    return std::nullopt;
}

Advice FailureAdvice::forSoftwareRendering(const QString& reason)
{
    return {tr("Video runs without a graphics card"),
            tr("No usable graphics card was found (%1), as happens in virtual machines and remote desktops. "
               "The processor draws and decodes the picture, which may stutter; an up-to-date graphics driver "
               "helps.")
                .arg(reason)};
}

Advice FailureAdvice::forMissingPackage()
{
    return {tr("GameScrcpy is not installed completely"),
            tr("The server component (gs-server.apk) is missing. Reinstall GameScrcpy.")};
}

Advice FailureAdvice::forWirelessConnect(const adb::AdbError& error)
{
    if (error.kind != adb::AdbErrorKind::Rejected) {
        return {tr("adb did not answer"), tr("Try again once adb is running."), {},
                QStringLiteral("wireless.adb-unavailable")};
    }
    switch (error.reason) {
    case adb::AdbFailureReason::AuthenticationRequired:
        return {tr("The phone did not accept this computer"),
                tr("Pair it first: on the phone, Wireless debugging > Pair device with pairing code."), {},
                QStringLiteral("wireless.needs-pairing")};
    case adb::AdbFailureReason::NameNotResolved:
        return {tr("No phone can be found at that address"),
                tr("Enter the IP address and port that the phone's Wireless debugging screen shows, such as "
                   "192.168.1.5:41234."),
                {}, QStringLiteral("wireless.not-found")};
    case adb::AdbFailureReason::ConnectionRefused:
        return {tr("The phone refused the connection"),
                tr("Make sure Wireless debugging is on, and use the IP address and port on its main screen, not "
                   "those for pairing. Phones before Android 11 need “adb tcpip 5555” over USB first."),
                {}, QStringLiteral("wireless.refused")};
    case adb::AdbFailureReason::HostUnreachable:
    case adb::AdbFailureReason::ConnectionTimedOut:
        return {tr("No answer from that address"),
                tr("Check that the phone and this computer are on the same network and that the IP address is "
                   "current. Some routers keep their devices apart."),
                {}, QStringLiteral("wireless.no-answer")};
    case adb::AdbFailureReason::AddressNotUnderstood:
        return {tr("Enter an address"), tr("Such as 192.168.1.5:5555."), {}, QStringLiteral("wireless.bad-address")};
    case adb::AdbFailureReason::PairingCodeRejected:
    case adb::AdbFailureReason::PairingServiceUnreachable:
    case adb::AdbFailureReason::Unknown:
        break;
    }
    return {tr("Could not connect"), tr("Check the address and that Wireless debugging is on, then try again."), {},
            QStringLiteral("wireless.refused")};
}

Advice FailureAdvice::forPairing(const adb::AdbError& error, bool byQrCode)
{
    if (error.kind != adb::AdbErrorKind::Rejected) {
        return {tr("adb did not answer"), tr("Try again once adb is running."), {},
                QStringLiteral("wireless.adb-unavailable")};
    }
    switch (error.reason) {
    case adb::AdbFailureReason::PairingServiceUnreachable:
        return {tr("Could not reach the phone's pairing dialog"),
                tr("Keep the pairing dialog open on the phone, and make sure the phone and this computer are on "
                   "the same network."),
                {}, QStringLiteral("pairing.no-dialog")};
    case adb::AdbFailureReason::PairingCodeRejected:
        if (byQrCode) {
            return {tr("The phone did not accept the QR code"), tr("Scan the code shown here again with the phone."),
                    {}, QStringLiteral("pairing.qr-rejected")};
        }
        return {tr("The pairing code was not accepted"),
                tr("Type the six digits the phone shows now; it shows a new code each time the pairing dialog "
                   "opens."),
                {}, QStringLiteral("pairing.code-rejected")};
    case adb::AdbFailureReason::AddressNotUnderstood:
        return {tr("That address is not valid"),
                tr("Enter the IP address and port that the pairing dialog shows, such as 192.168.1.5:37123."), {},
                QStringLiteral("pairing.bad-address")};
    case adb::AdbFailureReason::NameNotResolved:
    case adb::AdbFailureReason::HostUnreachable:
    case adb::AdbFailureReason::ConnectionTimedOut:
        return {tr("No answer from that address"),
                tr("Check that the phone and this computer are on the same network and that the address is "
                   "current."),
                {}, QStringLiteral("pairing.no-answer")};
    case adb::AdbFailureReason::ConnectionRefused:
        return {tr("The phone refused the connection"),
                tr("Open the pairing dialog on the phone again and use the port it shows, not the one on its main "
                   "screen."),
                {}, QStringLiteral("pairing.refused")};
    case adb::AdbFailureReason::AuthenticationRequired:
    case adb::AdbFailureReason::Unknown:
        break;
    }
    return {tr("Could not pair"), tr("Open the pairing dialog on the phone again, then retry."), {},
            QStringLiteral("pairing.refused")};
}

bool isPartTopic(protocol::NoticeTopic topic) noexcept
{
    return topic >= protocol::NoticeTopic::PartClipboard && topic <= protocol::NoticeTopic::PartSystemPanel;
}

namespace {

QString partFeature(protocol::NoticeTopic topic)
{
    switch (topic) {
    case protocol::NoticeTopic::PartClipboard:
        return FailureAdvice::tr("The clipboard is not shared");
    case protocol::NoticeTopic::PartScreenPower:
        return FailureAdvice::tr("The screen cannot be turned off or on from the computer");
    case protocol::NoticeTopic::PartScreenState:
        return FailureAdvice::tr("Whether the phone's screen is on cannot be followed");
    case protocol::NoticeTopic::PartOrientationLock:
        return FailureAdvice::tr("The screen's orientation cannot be locked from the computer");
    case protocol::NoticeTopic::PartSettings:
        return FailureAdvice::tr("The phone's settings cannot be read or written");
    case protocol::NoticeTopic::PartShowTouches:
        return FailureAdvice::tr("Touches cannot be shown on the phone");
    case protocol::NoticeTopic::PartStayAwake:
        return FailureAdvice::tr("The phone cannot be kept awake while it is plugged in");
    case protocol::NoticeTopic::PartForegroundApp:
        return FailureAdvice::tr("The app on the phone's screen cannot be told");
    case protocol::NoticeTopic::PartApps:
        return FailureAdvice::tr("Apps cannot be listed or started from the computer");
    case protocol::NoticeTopic::PartScreenshots:
        return FailureAdvice::tr("Lossless screenshots cannot be taken");
    case protocol::NoticeTopic::PartBattery:
        return FailureAdvice::tr("The battery level and temperature cannot be read");
    case protocol::NoticeTopic::PartDisplay:
        return FailureAdvice::tr("The picture's size and turn cannot follow the phone's displays");
    case protocol::NoticeTopic::PartSystemPanel:
        return FailureAdvice::tr("The notification shade cannot be opened or closed from the computer");
    default:
        return {};
    }
}

QString partReason(protocol::ErrorCode code)
{
    switch (code) {
    case protocol::ErrorCode::PermissionDenied:
    case protocol::ErrorCode::ClipboardDenied:
        return FailureAdvice::tr("permission denied");
    case protocol::ErrorCode::UnsupportedAndroid:
        return FailureAdvice::tr("this Android version does not support it");
    default:
        return {};
    }
}

}

QString partSentence(protocol::NoticeTopic topic, protocol::ErrorCode code)
{
    const QString feature = partFeature(topic);
    const QString reason = partReason(code);
    if (feature.isEmpty() || reason.isEmpty()) {
        return feature;
    }
    return FailureAdvice::tr("%1 (%2)").arg(feature, reason);
}

bool UnavailableParts::note(protocol::NoticeTopic topic, protocol::ErrorCode code)
{
    if (!isPartTopic(topic)) {
        return false;
    }
    const auto known = std::ranges::find(m_parts, topic, &UnavailablePart::topic);
    if (known != m_parts.end()) {
        return false;
    }
    m_parts.push_back(UnavailablePart{.topic = topic, .code = code});
    return true;
}

QStringList UnavailableParts::sentences() const
{
    QStringList lines;
    lines.reserve(static_cast<qsizetype>(m_parts.size()));
    for (const UnavailablePart& part : m_parts) {
        lines.append(partSentence(part.topic, part.code));
    }
    return lines;
}

QVariantList UnavailableParts::entries() const
{
    QVariantList list;
    list.reserve(static_cast<qsizetype>(m_parts.size()));
    for (const UnavailablePart& part : m_parts) {
        list.append(QVariantMap{{QStringLiteral("feature"), partFeature(part.topic)},
                                {QStringLiteral("reason"), partReason(part.code)},
                                {QStringLiteral("sentence"), partSentence(part.topic, part.code)}});
    }
    return list;
}

std::optional<Advice> unavailablePartsAdvice(const UnavailableParts& parts)
{
    if (parts.empty()) {
        return std::nullopt;
    }
    return Advice{FailureAdvice::tr("%n feature(s) are unavailable on this phone", "", parts.count()),
                  FailureAdvice::tr("Point at this line to see which and why")};
}

NoticeOutcome Refusals::receive(protocol::NoticeTopic topic, protocol::ErrorCode code, const RefusalContext& context)
{
    NoticeOutcome outcome;
    if (isPartTopic(topic)) {
        outcome.changed = m_parts.note(topic, code);
        return outcome;
    }
    if (code == protocol::ErrorCode::VideoRestored) {
        if (m_code == protocol::ErrorCode::VideoReduced) {
            forgetRefusal();
            outcome.changed = true;
        }
        return outcome;
    }
    if (code == protocol::ErrorCode::InternalError) {
        switch (topic) {
        case protocol::NoticeTopic::Injection:
            outcome.toast = FailureAdvice::tr("The phone could not type the text");
            break;
        case protocol::NoticeTopic::ScreenPower:
            outcome.toast = FailureAdvice::tr("The phone could not turn its screen on or off");
            break;
        case protocol::NoticeTopic::Orientation:
            outcome.toast = FailureAdvice::tr("The phone could not change the way its screen turns");
            break;
        case protocol::NoticeTopic::None:
            outcome.toast = FailureAdvice::tr(
                "Some parts of the phone's system cannot be used, so some features will not work");
            break;
        default:
            break;
        }
        return outcome;
    }
    std::optional<Advice> advice;
    if (topic == protocol::NoticeTopic::Video) {
        advice = FailureAdvice::forVideoRefusal(code, context.displayChosen);
        if (!advice) {
            advice = FailureAdvice::forRefusal(code, context.manufacturer.toStdString());
        }
    } else if (topic == protocol::NoticeTopic::Audio) {
        advice = FailureAdvice::forAudioRefusal(code, context.microphone);
    } else {
        advice = FailureAdvice::forRefusal(code, context.manufacturer.toStdString());
    }
    if (!advice) {
        return outcome;
    }
    const bool fresh = m_code != code;
    show(*advice);
    m_code = code;
    m_topic = topic;
    outcome.changed = true;
    outcome.warnInput = fresh && code == protocol::ErrorCode::InjectionDenied;
    return outcome;
}

void Refusals::show(const Advice& advice)
{
    m_problem = advice.problem;
    m_action = advice.action;
    m_code = protocol::ErrorCode::None;
    m_topic = protocol::NoticeTopic::None;
}

void Refusals::retranslate(const RefusalContext& context)
{
    if (m_problem.isEmpty()) {
        return;
    }
    std::optional<Advice> advice;
    if (m_topic == protocol::NoticeTopic::Audio) {
        advice = FailureAdvice::forAudioRefusal(m_code, context.microphone);
    } else if (m_topic == protocol::NoticeTopic::Video) {
        advice = FailureAdvice::forVideoRefusal(m_code, context.displayChosen);
        if (!advice && m_code != protocol::ErrorCode::None) {
            advice = FailureAdvice::forRefusal(m_code, context.manufacturer.toStdString());
        }
    } else if (m_code != protocol::ErrorCode::None) {
        advice = FailureAdvice::forRefusal(m_code, context.manufacturer.toStdString());
    } else if (context.silenceStatus) {
        advice = FailureAdvice::forAudioStatus(*context.silenceStatus);
    }
    if (advice) {
        m_problem = advice->problem;
        m_action = advice->action;
    }
}

void Refusals::forgetRefusal()
{
    m_problem.clear();
    m_action.clear();
    m_code = protocol::ErrorCode::None;
    m_topic = protocol::NoticeTopic::None;
}

void Refusals::clear()
{
    forgetRefusal();
    m_parts.clear();
}

std::optional<Advice> Refusals::refusal() const
{
    if (m_problem.isEmpty()) {
        return std::nullopt;
    }
    return Advice{m_problem, m_action};
}

std::optional<Advice> Refusals::partsAdvice(session::SessionPhase phase) const
{
    if (phase != session::SessionPhase::Streaming) {
        return std::nullopt;
    }
    return unavailablePartsAdvice(m_parts);
}

}
