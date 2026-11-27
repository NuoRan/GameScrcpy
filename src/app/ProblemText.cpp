#include "ProblemText.h"

#include "ProblemTextExtensions.h"

#include <gs/record/Recorder.h>

#include <QCoreApplication>

#include <algorithm>
#include <vector>

namespace gs::app {

namespace {

using Template = ProblemText::Template;

constexpr Template kTemplates[] = {
    {"files.not-connected", QT_TRANSLATE_NOOP("Problem", "Connect this phone with USB debugging or wireless debugging to see its files"), 0},
    {"files.folder-unreadable", QT_TRANSLATE_NOOP("Problem", "This folder could not be read"), 0},
    {"files.make-folder-failed", QT_TRANSLATE_NOOP("Problem", "The folder %1 could not be made"), 1},
    {"files.folder-taken", QT_TRANSLATE_NOOP("Problem", "The folder %1 is already there"), 1},
    {"files.folder-not-permitted", QT_TRANSLATE_NOOP("Problem", "The folder %1 cannot be made here"), 1},
    {"files.rename-failed", QT_TRANSLATE_NOOP("Problem", "%1 could not be renamed"), 1},
    {"files.delete-failed", QT_TRANSLATE_NOOP("Problem", "The selected items could not be deleted"), 0},
    {"files.upload-failed-why", QT_TRANSLATE_NOOP("Problem", "%1 could not be uploaded: %2"), 2},
    {"files.download-failed-why", QT_TRANSLATE_NOOP("Problem", "%1 could not be downloaded: %2"), 2},
    {"files.drag-failed-why", QT_TRANSLATE_NOOP("Problem", "%1 could not be prepared for dragging: %2"), 2},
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
    {"adb.timeout", QT_TRANSLATE_NOOP("Problem", "The phone did not answer in time"), 0},
    {"adb.cancelled", QT_TRANSLATE_NOOP("Problem", "The transfer was cancelled"), 0},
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
    {"profile.too-large", QT_TRANSLATE_NOOP("Problem", "The file is too large for a profile."), 0},
    {"profile.unreadable", QT_TRANSLATE_NOOP("Problem", "The file cannot be read."), 0},
    {"profile.not-json", QT_TRANSLATE_NOOP("Problem", "The file is not valid JSON."), 0},
    {"profile.not-json-line", QT_TRANSLATE_NOOP("Problem", "The file has a mistake in line %1"), 1},
    {"profile.not-a-profile", QT_TRANSLATE_NOOP("Problem", "This is not a GameScrcpy key mapping profile."), 0},
    {"profile.wrong-version", QT_TRANSLATE_NOOP("Problem", "The profile was made for another version of the format."), 0},
    {"profile.invalid", QT_TRANSLATE_NOOP("Problem", "Something at %1 is not valid."), 1},
    {"profile.unusable", QT_TRANSLATE_NOOP("Problem", "The profile cannot be used."), 0},
    {"profile.save-as-failed", QT_TRANSLATE_NOOP("Problem", "The profile could not be saved as a copy."), 0},
    {"profile.save-as-unnamed", QT_TRANSLATE_NOOP("Problem", "Type a name for the copy first."), 0},
    {"profile.save-as-busy",
     QT_TRANSLATE_NOOP("Problem", "Another program is using the profile file, so the copy could not be made."), 0},
    {"blueprint.migrate-failed", QT_TRANSLATE_NOOP("Problem", "This profile's logic was not moved to one file per component"), 0},
    {"blueprint.migrate-offer-problem",
     QT_TRANSLATE_NOOP("Problem", "This profile's logic cannot be moved to one file per component: %1"), 1},
    {"blueprint.undo-migration-failed", QT_TRANSLATE_NOOP("Problem", "The profile's old logic files could not all be put back"), 0},
    {"task.import-unreadable", QT_TRANSLATE_NOOP("Problem", "The task cannot be read from where you chose it"), 0},
    {"task.import-not-a-task", QT_TRANSLATE_NOOP("Problem", "This is not a task: it has no task.json"), 0},
    {"task.import-not-task-json", QT_TRANSLATE_NOOP("Problem", "The task.json in this folder is not a GameScrcpy task file"), 0},
    {"task.import-unreadable-json", QT_TRANSLATE_NOOP("Problem", "The task's task.json cannot be read"), 0},
    {"task.import-json", QT_TRANSLATE_NOOP("Problem", "The task's task.json is not valid JSON"), 0},
    {"task.import-newer", QT_TRANSLATE_NOOP("Problem", "The task was made by a newer GameScrcpy"), 0},
    {"task.import-no-logic", QT_TRANSLATE_NOOP("Problem", "The task has no task.gsbp or task.ts to run"), 0},
    {"task.import-too-large", QT_TRANSLATE_NOOP("Problem", "The task is too large to import"), 0},
    {"task.import-unsupported", QT_TRANSLATE_NOOP("Problem", "Only a folder with a task.json, a zip of it or a GameScrcpy task package can be imported"), 0},
    {"task.import-many-tasks", QT_TRANSLATE_NOOP("Problem", "This folder or package holds more than one task; import the task's own folder, or a package with one task in it"), 0},
    {"task.import-unreadable-files", QT_TRANSLATE_NOOP("Problem", "This task has a file that cannot be copied: %1"), 1},
    {"task.import-failed", QT_TRANSLATE_NOOP("Problem", "The task could not be saved"), 0},
    {"task.import-profile-missing", QT_TRANSLATE_NOOP("Problem", "This task runs with the profile %1, which is not on this computer; import that profile or choose another one, or the task will not run"), 1},
    {"record.already-running", QT_TRANSLATE_NOOP("Problem", "This phone is being recorded already"), 0},
    {"record.folder-exists", QT_TRANSLATE_NOOP("Problem", "A folder with the recording's name is in the way"), 0},
    {"record.folder-unwritable", QT_TRANSLATE_NOOP("Problem", "The recording folder cannot be made"), 0},
    {"record.disk-slow", QT_TRANSLATE_NOOP("Problem", "The disk does not keep up with the recording"), 0},
    {"record.write-failed", QT_TRANSLATE_NOOP("Problem", "The recording could not be written to the disk"), 0},
    {"record.session-full", QT_TRANSLATE_NOOP("Problem", "One session file holds no more events or operations"), 0},
    {"record.time-limit", QT_TRANSLATE_NOOP("Problem", "It reached the length it was set to stop at"), 0},
    {"record.sound-only-needs-sound", QT_TRANSLATE_NOOP("Problem", "Only the sound cannot be recorded: this session has no sound to record"), 0},
    {"record.session-write-failed", QT_TRANSLATE_NOOP("Problem", "The recording's session file cannot be written"), 0},
    {"record.start-folder-failed", QT_TRANSLATE_NOOP("Problem", "The recording folder %1 cannot be made"), 1},
    {"record.start-failed", QT_TRANSLATE_NOOP("Problem", "The recording could not start"), 0},
    {"record.failed", QT_TRANSLATE_NOOP("Problem", "The recording failed"), 0},
    {"record.read-failed", QT_TRANSLATE_NOOP("Problem", "This recording cannot be read: %1"), 1},
    {"record.mp4-cannot-hold-sound", QT_TRANSLATE_NOOP("Problem", "MP4 cannot hold this kind of sound; export it as MKV instead"), 0},
    {"GS-CHECK-005", QT_TRANSLATE_NOOP("Problem", "The profile has a problem at %1: %2"), 2},
    {"GS-CHECK-007", QT_TRANSLATE_NOOP("Problem", "The resources file has a problem at %1: %2"), 2},
    {"GS-CHECK-001", QT_TRANSLATE_NOOP("Problem", "The TypeScript compiler is missing next to gs.exe (typescript/tsc.exe); reinstall GameScrcpy"), 0},
    {"GS-CHECK-002", QT_TRANSLATE_NOOP("Problem", "The project has no tsconfig.json; run gs new in an empty folder to get one"), 0},
    {"GS-CHECK-003", QT_TRANSLATE_NOOP("Problem", "The temporary type-check files cannot be written"), 0},
    {"GS-CHECK-004", QT_TRANSLATE_NOOP("Problem", "%1 cannot be read"), 1},
    {"GS-CHECK-006", QT_TRANSLATE_NOOP("Problem", "The profile folder has no logic.ts, logic.js or logic.gsbp"), 0},
    {"GS-CHECK-008", QT_TRANSLATE_NOOP("Problem", "The folder cannot be read: %1"), 1},
    {"GS-CHECK-009", QT_TRANSLATE_NOOP("Problem", "The API description cannot be read: %1"), 1},
    {"GS-CHECK-010", QT_TRANSLATE_NOOP("Problem", "This task has both task.gsbp and task.ts. Choose one of them as its entry in the task settings."), 0},
    {"GS-CHECK-011", QT_TRANSLATE_NOOP("Problem", "The TypeScript compiler did not start"), 0},
    {"GS-CHECK-012", QT_TRANSLATE_NOOP("Problem", "The TypeScript compiler failed (exit code %1): %2"), 2},
    {"GS-CHECK-013", QT_TRANSLATE_NOOP("Problem", "The TypeScript compiler did not finish within %1 seconds"), 1},
    {"GS-CHECK-014", QT_TRANSLATE_NOOP("Problem", "The project has no src/main.ts or src/main.js"), 0},
    {"GS-CHECK-101", QT_TRANSLATE_NOOP("Problem", "This loop never awaits, so it blocks the script until the watchdog stops it; await sleep() or nextFrame() inside it"), 0},
    {"GS-CHECK-102", QT_TRANSLATE_NOOP("Problem", "A fixed sleep before looking for a picture waits too long or not long enough; wait for the picture with the action's .until(), such as await touch.tap(x, y).until(() => vision.find(\"res/next.png\"))"), 0},
    {"GS0001", QT_TRANSLATE_NOOP("Problem", "enum cannot be used; use a const object or a union of literal types instead"), 0},
    {"GS0002", QT_TRANSLATE_NOOP("Problem", "const enum cannot be used; use a const object or a union of literal types instead"), 0},
    {"GS0003", QT_TRANSLATE_NOOP("Problem", "a namespace with runtime code is not erasable; use a module or a plain object instead"), 0},
    {"GS0004", QT_TRANSLATE_NOOP("Problem", "parameter properties are not erasable; declare the field in the class body and assign it in the constructor"), 0},
    {"GS0005", QT_TRANSLATE_NOOP("Problem", "import = require() is not erasable; use import ... from instead"), 0},
    {"GS0006", QT_TRANSLATE_NOOP("Problem", "an import alias is not erasable; use const instead"), 0},
    {"GS0007", QT_TRANSLATE_NOOP("Problem", "export = is not erasable; use export default instead"), 0},
    {"GS0008", QT_TRANSLATE_NOOP("Problem", "decorators are not supported; call the function on the class or member instead"), 0},
    {"GS0009", QT_TRANSLATE_NOOP("Problem", "JSX is not supported in scripts"), 0},
    {"GS0010", QT_TRANSLATE_NOOP("Problem", "a line break follows this <T> assertion, so erasing it would change the meaning; use 'as T' instead"), 0},
};

const std::span<const Template> allTemplates() noexcept
{
    static const std::vector<Template> merged = [] {
        std::vector<Template> made(std::begin(kTemplates), std::end(kTemplates));
        const std::span<const Template> devices = deviceProblemTemplates();
        made.insert(made.end(), devices.begin(), devices.end());
        const std::span<const Template> extensions = extensionProblemTemplates();
        made.insert(made.end(), extensions.begin(), extensions.end());
        const std::span<const Template> script = ProblemText::scriptTemplates();
        made.insert(made.end(), script.begin(), script.end());
        return made;
    }();
    return merged;
}

const Template* find(std::string_view code)
{
    const std::span<const Template> entries = allTemplates();
    const auto found = std::ranges::find(entries, code, &Template::code);
    return found == entries.end() ? nullptr : &*found;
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
    QString text = QCoreApplication::translate(known->context, known->english.data());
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

ProblemText::Message ProblemText::forRecording(const record::RecordingProblem problem, const QString& english)
{
    switch (problem) {
    case record::RecordingProblem::None:
        return english.isEmpty() ? Message{} : of("record.failed", {}, english);
    case record::RecordingProblem::FolderExists:
        return of("record.folder-exists", {}, english);
    case record::RecordingProblem::FolderUnwritable:
        return of("record.folder-unwritable", {}, english);
    case record::RecordingProblem::SessionUnwritable:
        return of("record.session-write-failed", {}, english);
    case record::RecordingProblem::DiskSlow:
        return of("record.disk-slow", {}, english);
    case record::RecordingProblem::WriteFailed:
        return of("record.write-failed", {}, english);
    case record::RecordingProblem::SessionFull:
        return of("record.session-full", {}, english);
    case record::RecordingProblem::LimitReached:
        return of("record.time-limit", {}, english);
    case record::RecordingProblem::Failed:
        return of("record.failed", {}, english);
    }
    return {};
}

ProblemText::Message ProblemText::forRecordingRead(const QString& english, const QString& file)
{
    return of("record.read-failed", {file}, english);
}

ProblemText::Message ProblemText::forCapture(const capture::CaptureProblem problem, const QString& english)
{
    switch (problem) {
    case capture::CaptureProblem::None:
        return {};
    case capture::CaptureProblem::MediaFoundation:
        return of("capture.mf-missing", {}, english);
    case capture::CaptureProblem::DeviceOpen:
        return of("capture.device-open", {}, english);
    case capture::CaptureProblem::DeviceStopped:
        return of("capture.device-stopped", {}, english);
    case capture::CaptureProblem::DeviceStoppedPictures:
        return of("capture.device-stopped-pictures", {}, english);
    case capture::CaptureProblem::DeviceNoPicture:
        return of("capture.device-no-picture", {}, english);
    case capture::CaptureProblem::DeviceRead:
        return of("capture.device-read", {}, english);
    case capture::CaptureProblem::FormatRefused:
        return of("capture.not-started", {}, english);
    case capture::CaptureProblem::MjpegMissing:
        return of("capture.mjpeg-missing", {}, english);
    case capture::CaptureProblem::MjpegStart:
        return of("capture.mjpeg-start", {}, english);
    case capture::CaptureProblem::MjpegSize:
        return of("capture.mjpeg-size", {}, english);
    case capture::CaptureProblem::MjpegFormat:
        return of("capture.mjpeg-format", {}, english);
    case capture::CaptureProblem::MjpegRefused:
        return of("capture.mjpeg-refused", {}, english);
    case capture::CaptureProblem::MjpegHandover:
        return of("capture.mjpeg-handover", {}, english);
    case capture::CaptureProblem::DecoderFailed:
        return of("capture.decoder-failed", {}, english);
    }
    return {};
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
