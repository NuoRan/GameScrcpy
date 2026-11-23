#include "ProblemText.h"

#include <QCoreApplication>

#include <algorithm>

namespace gs::app {

namespace {

using Template = ProblemText::Template;

constexpr Template kTemplates[] = {
    {"files.not-connected", QT_TRANSLATE_NOOP("Problem", "Connect this phone with USB debugging or wireless debugging to see its files"), 0},
    {"files.folder-unreadable", QT_TRANSLATE_NOOP("Problem", "This folder could not be read"), 0},
    {"files.make-folder-failed", QT_TRANSLATE_NOOP("Problem", "The folder %1 could not be made"), 1},
    {"files.rename-failed", QT_TRANSLATE_NOOP("Problem", "%1 could not be renamed"), 1},
    {"files.delete-failed", QT_TRANSLATE_NOOP("Problem", "The selected items could not be deleted"), 0},
    {"files.upload-failed", QT_TRANSLATE_NOOP("Problem", "%1 could not be uploaded"), 1},
    {"files.download-failed", QT_TRANSLATE_NOOP("Problem", "%1 could not be downloaded"), 1},
    {"files.upload-failed-why", QT_TRANSLATE_NOOP("Problem", "%1 could not be uploaded: %2"), 2},
    {"files.download-failed-why", QT_TRANSLATE_NOOP("Problem", "%1 could not be downloaded: %2"), 2},
    {"files.drag-failed", QT_TRANSLATE_NOOP("Problem", "%1 could not be prepared for dragging"), 1},
    {"files.no-free-name", QT_TRANSLATE_NOOP("Problem", "There is no free name left for %1"), 1},
    {"files.local-unreadable", QT_TRANSLATE_NOOP("Problem", "The folder could not be read on this computer"), 0},
    {"files.local-unwritable", QT_TRANSLATE_NOOP("Problem", "The folder on this computer cannot be written"), 0},
    {"files.local-gone", QT_TRANSLATE_NOOP("Problem", "The file is no longer on this computer"), 0},
    {"files.remote-gone", QT_TRANSLATE_NOOP("Problem", "The file is no longer on the phone"), 0},
    {"files.upload-local-only", QT_TRANSLATE_NOOP("Problem", "Only files and folders on this computer can be uploaded"), 0},
    {"files.phone-offline", QT_TRANSLATE_NOOP("Problem", "This phone is not connected"), 0},
    {"adb.not-running", QT_TRANSLATE_NOOP("Problem", "adb is not running"), 0},
    {"adb.refused", QT_TRANSLATE_NOOP("Problem", "The phone refused the transfer"), 0},
    {"adb.unexpected", QT_TRANSLATE_NOOP("Problem", "The phone answered something unexpected"), 0},
    {"adb.local-file", QT_TRANSLATE_NOOP("Problem", "The file on this computer could not be read or written"), 0},
    {"adb.connection-lost", QT_TRANSLATE_NOOP("Problem", "The connection to the phone was lost"), 0},
    {"capture.card-not-opened", QT_TRANSLATE_NOOP("Problem", "The capture card could not be opened"), 0},
    {"capture.close-others", QT_TRANSLATE_NOOP("Problem", "Close other programs that use it, such as OBS or a camera app, then try again"), 0},
    {"capture.not-started", QT_TRANSLATE_NOOP("Problem", "The capture device could not be started"), 0},
    {"capture.mf-missing", QT_TRANSLATE_NOOP("Problem", "Media Foundation is not available"), 0},
    {"capture.mjpeg-missing", QT_TRANSLATE_NOOP("Problem", "No MJPEG decoder is installed"), 0},
    {"capture.mjpeg-start", QT_TRANSLATE_NOOP("Problem", "The MJPEG decoder cannot be started"), 0},
    {"capture.mjpeg-size", QT_TRANSLATE_NOOP("Problem", "The MJPEG decoder does not take this picture size"), 0},
    {"capture.mjpeg-format", QT_TRANSLATE_NOOP("Problem", "The MJPEG decoder gives neither NV12 nor YUY2"), 0},
    {"capture.mjpeg-refused", QT_TRANSLATE_NOOP("Problem", "The MJPEG decoder refused a picture"), 0},
    {"capture.mjpeg-handover", QT_TRANSLATE_NOOP("Problem", "The picture cannot be handed to the MJPEG decoder"), 0},
    {"capture.device-open", QT_TRANSLATE_NOOP("Problem", "The capture device cannot be opened; another program may be using it"), 0},
    {"capture.device-stopped", QT_TRANSLATE_NOOP("Problem", "The capture device stopped"), 0},
    {"capture.device-stopped-pictures", QT_TRANSLATE_NOOP("Problem", "The capture device stopped giving pictures"), 0},
    {"capture.device-no-picture", QT_TRANSLATE_NOOP("Problem", "The capture device gives no picture"), 0},
    {"capture.device-read", QT_TRANSLATE_NOOP("Problem", "The picture of the capture device cannot be read"), 0},
    {"capture.sound-stopped", QT_TRANSLATE_NOOP("Problem", "The sound of the capture device stopped"), 0},
    {"companion.missing", QT_TRANSLATE_NOOP("Problem", "GameScrcpy Companion is missing from this installation; reinstall GameScrcpy"), 0},
    {"companion.install-failed", QT_TRANSLATE_NOOP("Problem", "GameScrcpy Companion could not be installed on the phone"), 0},
    {"blueprint.not-object", QT_TRANSLATE_NOOP("Problem", "The blueprint file is not a JSON object"), 0},
    {"blueprint.not-blueprint", QT_TRANSLATE_NOOP("Problem", "The file is not a GameScrcpy blueprint"), 0},
    {"blueprint.version-newer", QT_TRANSLATE_NOOP("Problem", "The blueprint was written by a newer GameScrcpy"), 0},
    {"blueprint.version-invalid", QT_TRANSLATE_NOOP("Problem", "The blueprint's version is not one this GameScrcpy reads"), 0},
    {"blueprint.kind-unknown", QT_TRANSLATE_NOOP("Problem", "The blueprint has an unknown kind"), 0},
    {"blueprint.member", QT_TRANSLATE_NOOP("Problem", "A member of the blueprint has a value of the wrong shape"), 0},
    {"blueprint.invalid", QT_TRANSLATE_NOOP("Problem", "The blueprint file cannot be read"), 0},
    {"record.already-running", QT_TRANSLATE_NOOP("Problem", "This phone is being recorded already"), 0},
    {"record.folder-exists", QT_TRANSLATE_NOOP("Problem", "A folder with the recording's name is in the way"), 0},
    {"record.folder-unwritable", QT_TRANSLATE_NOOP("Problem", "The recording folder cannot be made"), 0},
    {"record.disk-slow", QT_TRANSLATE_NOOP("Problem", "The disk does not keep up with the recording"), 0},
    {"record.write-failed", QT_TRANSLATE_NOOP("Problem", "The recording could not be written to the disk"), 0},
    {"record.session-write-failed", QT_TRANSLATE_NOOP("Problem", "The recording's session file cannot be written"), 0},
    {"record.start-folder-failed", QT_TRANSLATE_NOOP("Problem", "The recording folder %1 cannot be made"), 1},
    {"record.start-failed", QT_TRANSLATE_NOOP("Problem", "The recording could not start"), 0},
    {"record.failed", QT_TRANSLATE_NOOP("Problem", "The recording failed"), 0},
    {"record.read-failed", QT_TRANSLATE_NOOP("Problem", "This recording cannot be read"), 0},
    {"demo.decode", QT_TRANSLATE_NOOP("Problem", "The recording cannot be decoded"), 0},
    {"GS-CHECK-005", QT_TRANSLATE_NOOP("Problem", "The profile has a problem at %1: %2"), 2},
    {"GS-CHECK-007", QT_TRANSLATE_NOOP("Problem", "The resources file has a problem at %1: %2"), 2},
    {"problem.unknown", QT_TRANSLATE_NOOP("Problem", "The operation did not finish"), 0},
};

const Template* find(std::string_view code)
{
    const auto found = std::ranges::find(kTemplates, code, &Template::code);
    return found == std::end(kTemplates) ? nullptr : &*found;
}

std::string_view recordingCode(const QString& english)
{
    struct Known {
        const char* english;
        const char* code;
        bool prefix;
    };
    static constexpr Known kKnown[] = {
        {"the recording folder exists already", "record.folder-exists", false},
        {"the recording folder cannot be made", "record.folder-unwritable", true},
        {"the recording's session cannot be written", "record.session-write-failed", true},
        {"the disk does not keep up with the recording", "record.disk-slow", false},
        {"the recording could not be written to the disk", "record.write-failed", false},
    };
    for (const Known& known : kKnown) {
        const bool match = known.prefix ? english.startsWith(QLatin1StringView(known.english))
                                        : english == QLatin1StringView(known.english);
        if (match) {
            return known.code;
        }
    }
    return {};
}

}

ProblemText::Message ProblemText::of(std::string_view code, const QStringList& arguments, const QString& english)
{
    Message message;
    if (!code.empty()) {
        message.code = QString::fromUtf8(code.data(), static_cast<qsizetype>(code.size()));
    }
    const Template* known = find(code);
    if (known == nullptr) {
        message.summary = unknownSummary();
        if (!english.isEmpty()) {
            message.detail = message.code.isEmpty() ? english : english + u'\n' + message.code;
        }
        return message;
    }
    QString text = QCoreApplication::translate("Problem", known->english.data());
    switch (arguments.size()) {
    case 0:
        break;
    case 1:
        text = text.arg(arguments[0]);
        break;
    case 2:
        text = text.arg(arguments[0], arguments[1]);
        break;
    default:
        text = text.arg(arguments[0], arguments[1], arguments[2]);
        break;
    }
    message.summary = text;
    if (!english.isEmpty()) {
        message.detail = message.code.isEmpty() ? english : english + u'\n' + message.code;
    }
    return message;
}

ProblemText::Message ProblemText::forRecordingStart(const QString& english)
{
    const std::string_view code = recordingCode(english);
    return of(code.empty() ? std::string_view("record.start-failed") : code, {}, english);
}

ProblemText::Message ProblemText::forRecordingRun(const QString& english)
{
    const std::string_view code = recordingCode(english);
    return of(code.empty() ? std::string_view("record.failed") : code, {}, english);
}

ProblemText::Message ProblemText::forRecordingRead(const QString& english)
{
    return of("record.read-failed", {}, english);
}

ProblemText::Message ProblemText::forCapture(const QString& english)
{
    struct Known {
        const char* english;
        const char* code;
    };
    static constexpr Known kKnown[] = {
        {"Media Foundation is not available", "capture.mf-missing"},
        {"the MJPEG decoder refused a picture", "capture.mjpeg-refused"},
        {"no MJPEG decoder is installed", "capture.mjpeg-missing"},
        {"the MJPEG decoder cannot be started", "capture.mjpeg-start"},
        {"the MJPEG decoder does not take this picture size", "capture.mjpeg-size"},
        {"the MJPEG decoder gives neither NV12 nor YUY2", "capture.mjpeg-format"},
        {"the picture cannot be handed to the MJPEG decoder", "capture.mjpeg-handover"},
        {"the capture device cannot be opened", "capture.device-open"},
        {"the capture device stopped giving pictures", "capture.device-stopped-pictures"},
        {"the capture device stopped", "capture.device-stopped"},
        {"the picture of the capture device cannot be read", "capture.device-read"},
        {"the capture device gives no picture", "capture.device-no-picture"},
        {"the sound of the capture device stopped", "capture.sound-stopped"},
    };
    for (const Known& known : kKnown) {
        if (english.startsWith(QLatin1StringView(known.english))) {
            return of(known.code, {}, english);
        }
    }
    return of("capture.not-started", {}, english);
}

std::span<const ProblemText::Template> ProblemText::templates() noexcept
{
    return kTemplates;
}

QString ProblemText::unknownSummary()
{
    return QCoreApplication::translate("Problem", "The operation did not finish");
}

}
