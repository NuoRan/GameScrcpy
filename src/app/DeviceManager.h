#pragma once

#include "AutoMirror.h"
#include "CaptureMatch.h"
#include "CompanionInput.h"
#include "CompanionLan.h"
#include "CompanionLink.h"
#include "CompanionSync.h"
#include "ConnectionFlow.h"
#include "ControlChannel.h"
#include "DeviceBatch.h"
#include "DeviceCommands.h"
#include "DeviceIdentity.h"
#include "DeviceLinkFacts.h"
#include "DeviceMemory.h"
#include "DeviceReach.h"
#include "FailureAdvice.h"
#include "FileTransfers.h"
#include "FilterBudget.h"
#include "IdSpaces.h"
#include "InputHost.h"
#include "LatencyMeter.h"
#include "NoticeGate.h"
#include "PictureTouch.h"
#include "ProblemText.h"
#include "ProfileApply.h"
#include "ProfileEditSession.h"
#include "ProvidedDevice.h"
#include "ScriptWorkbenchConsole.h"
#include "ScreenshotWaits.h"
#include "SettingsPerDevice.h"
#include "StatusProblem.h"
#include "SyncGroups.h"
#include "TransportPhones.h"
#include "TrayMenu.h"
#include "TrayNotices.h"
#include "WorkerLifetime.h"

#include <gs/adb/AdbClient.h>
#include <gs/adb/DeviceIdentity.h>
#include <gs/adb/DeviceList.h>
#include <gs/adb/DeviceTracker.h>
#include <gs/input/DeviceEvents.h>
#include <gs/platform/StreamingPower.h>
#include <gs/platform/TrayNotice.h>
#include <gs/platform/Usb.h>
#include <gs/script/Services.h>
#include <gs/session/AdbServerHost.h>
#include <gs/session/SessionState.h>

#include <QAbstractListModel>
#include <QDateTime>
#include <QSortFilterProxyModel>
#include <QImage>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

class QJSEngine;
class QKeyEvent;
class QQmlEngine;
class QWindow;

namespace gs::render {
class FrameSlot;
class FrameTaps;
class GraphicsDevice;
}

namespace gs::media {
class FrameSnapshots;
}

namespace gs::input {
struct Profile;
}

namespace gs::platform {
class ForegroundWatcher;
}

namespace gs::app {

class AppActions;
enum class PackageAction : std::uint8_t;
class AdbConsole;
class AppCatalog;
class AppSettings;
class AoaSession;
class ControlChannel;
struct AppAvailability;
class DemoFeed;
class DeviceIdentifier;
class ExtensionHost;
class ExtensionLogic;
class ExtensionTouch;
class GridWindow;
class InputController;
class MirrorWindow;
class NativeJobs;
class PhoneFiles;
class ProfileEditor;
class ProfileLibrary;
class RecordingTap;
class Recordings;
class ScriptRuntime;
class ScriptWorkbench;
struct ScriptJob;
struct TaskEntry;
class TaskLibrary;
class TaskRecords;
class TaskStepsModel;
class ComponentLibrary;
class SessionController;
class SystemPanelService;
enum class PanelReach : std::uint8_t;
class UsbPhoneWatcher;
class VisionWorkbench;
struct VisionSetup;
class CaptureCardWatcher;
class CaptureFeed;
class CaptureMatcher;
struct PhoneSource;
struct CaptureRow;
enum class CaptureEvent : std::uint8_t;
enum class AoaState : std::uint8_t;
class TouchBoxSession;
class KeymapBackgrounds;
class GameStills;
class RecordingListModel;
struct StoredBackground;
struct DevicePresentation;
struct MediaSourceDevice;

class DeviceManager : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_MOC_INCLUDE("ProfileEditSession.h")
    Q_MOC_INCLUDE("RecordingList.h")
    Q_PROPERTY(bool startsInTray READ startsInTray CONSTANT FINAL)
    Q_PROPERTY(QString setupProblem READ setupProblem NOTIFY setupChanged FINAL)
    Q_PROPERTY(QString setupAction READ setupAction NOTIFY setupChanged FINAL)
    Q_PROPERTY(QString setupDetail READ setupDetail NOTIFY setupChanged FINAL)
    Q_PROPERTY(bool adbReady READ adbReady NOTIFY setupChanged FINAL)
    Q_PROPERTY(bool canRetryAdb READ canRetryAdb NOTIFY setupChanged FINAL)
    Q_PROPERTY(bool adbStarting READ adbStarting NOTIFY setupChanged FINAL)
    Q_PROPERTY(QString renderNotice READ renderNotice NOTIFY setupChanged FINAL)
    Q_PROPERTY(QString renderDetail READ renderDetail NOTIFY setupChanged FINAL)
    Q_PROPERTY(int usbCandidates READ usbCandidates NOTIFY setupChanged FINAL)
    Q_PROPERTY(QAbstractItemModel* sorted READ sorted CONSTANT FINAL)
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int mirroringCount READ mirroringCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(QStringList onlineSerials READ onlineSerials NOTIFY countsChanged FINAL)
    Q_PROPERTY(QVariantMap leadDevice READ leadDevice NOTIFY leadDeviceChanged FINAL)
    Q_PROPERTY(QVariantList mirrors READ mirrors NOTIFY mirrorsChanged FINAL)
    Q_PROPERTY(QVariantList taskRuns READ taskRuns NOTIFY taskRunsChanged FINAL)
    Q_PROPERTY(QVariantList taskHistory READ taskHistory NOTIFY taskRunsChanged FINAL)
    Q_PROPERTY(gs::app::DeviceBatch* batch READ batch CONSTANT FINAL)
    Q_PROPERTY(QVariantList otherVideoDevices READ otherVideoDevices NOTIFY capturesChanged FINAL)
    Q_PROPERTY(QString captureDevicesProblem READ captureDevicesProblem NOTIFY capturesChanged FINAL)
    Q_PROPERTY(QVariantList hiddenCaptureCards READ hiddenCaptureCards NOTIFY capturesChanged FINAL)
    Q_PROPERTY(bool quitting READ quitting NOTIFY quittingChanged FINAL)
    Q_PROPERTY(QVariantMap rememberedProfiles READ rememberedProfiles NOTIFY rememberedProfilesChanged FINAL)
    Q_PROPERTY(QVariantMap deviceOverrides READ deviceOverrides NOTIFY deviceOverridesChanged FINAL)

public:
    enum Role {
        SerialRole = Qt::UserRole + 1,
        NameRole,
        DeviceStateRole,
        StatusRole,
        ProblemRole,
        ActionRole,
        ProblemDetailRole,
        CanConnectRole,
        ConnectedRole,
        BusyRole,
        AudioRole,
        MutedRole,
        VolumeRole,
        DiagnosticsRole,
        ScreenControlRole,
        ScreenOffRole,
        RotationControlRole,
        OrientationRole,
        TransportRole,
        PillRole,
        ToneRole,
        StageRole,
        FailedRole,
        MetaRole,
        RankRole,
        StatsRole,
        WirelessRole,
        TunnelOfferRole,
        CardRole,
        LinksRole,
        ThumbnailRole,
        DeviceIdRole,
        GuideRole,
        HostRole,
        FactsRole,
        HelpRole,
        CaptureRole,
        PictureRole,
        ProvidedRole,
        TransportedRole,
        WatchRole,
        UnavailableRole,
        SourceRole,
        InstanceRole,
        SourceExtensionRole,
        ProfileIdRole,
        ProfileNameRole,
        ConnectionStageRole,
        FixesRole,
        LastConnectionRole,
    };
    Q_ENUM(Role)

    DeviceManager(adb::AdbClient adb, std::filesystem::path adbExecutable, std::filesystem::path serverPackage,
                  const render::GraphicsDevice* graphics, AppSettings& settings, QObject* parent = nullptr);
    ~DeviceManager() override;

    static DeviceManager* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString setupProblem() const;
    [[nodiscard]] QString setupAction() const;
    [[nodiscard]] QString setupDetail() const;
    [[nodiscard]] bool adbReady() const { return m_adbReady; }
    [[nodiscard]] bool canRetryAdb() const;
    [[nodiscard]] bool adbStarting() const { return m_adbStarting; }
    [[nodiscard]] QString renderNotice() const { return m_renderNotice; }
    [[nodiscard]] QString renderDetail() const { return m_renderDetail; }
    [[nodiscard]] int usbCandidates() const;
    [[nodiscard]] QAbstractItemModel* sorted() { return &m_sorted; }
    [[nodiscard]] int deviceCount() const;
    [[nodiscard]] int mirroringCount() const;
    [[nodiscard]] QStringList onlineSerials() const;
    void openNoticeTarget(NoticeTarget target);
    bool showTrayNotice(const QString& title, const QString& text, NoticeTarget target);
    void requestMainWindow() { emit mainWindowWanted(); }
    [[nodiscard]] QString streamingSerial() const;
    [[nodiscard]] bool isStreaming(const QString& serial) const;
    [[nodiscard]] QImage thumbnailOfSerial(const QString& serial) const;
    [[nodiscard]] QVariantMap leadDevice() const;
    [[nodiscard]] QVariantList mirrors() const;
    [[nodiscard]] std::vector<DeviceFacts> facts() const;
    [[nodiscard]] std::optional<DeviceFacts> facts(const QString& serial) const;
    void retranslate();
    void setExtensions(ExtensionHost* extensions);
    void setExtensionLogic(ExtensionLogic* logic);
    void setNativeJobs(NativeJobs* jobs);
    void setProfileLibrary(ProfileLibrary* library);
    void setQmlEngine(QQmlEngine* engine);
    void setCompanionPackage(const std::filesystem::path& apk, const std::filesystem::path& metadata);
    void closeWindows();
    [[nodiscard]] static EditorFacts editorFactsOf(const ProfileEditor& editor, const QString& key);
    static void applyEditorAction(ProfileEditor& editor, const QString& action, const std::function<void()>& save);
    bool addDemoDevice(const QString& recording, const QString& game = {});
    void setFullScreen(const QString& serial, bool on);
    void setMini(const QString& serial, bool on);
    void showAtActualSize(const QString& serial);
    void setEditing(const QString& serial, bool on);
    void editorAction(const QString& key, const QString& action);
    [[nodiscard]] std::vector<EditorFacts> editors() const;
    [[nodiscard]] std::optional<EditorFacts> editorFacts(const QString& key) const;
    void setMeasuringLatency(const QString& serial, bool on);
    void setRecording(const QString& serial, bool on);
    void showSystemPanel(const QString& serial, protocol::SystemPanelAction action);
    void toggleToolbar(const QString& serial);
    void focusToolbar(const QString& serial);
    void setKeymap(const QString& serial, bool on);
    void setCameraLocked(const QString& serial, bool locked);
    void setKeyHints(bool shown);
    void stepProfile(const QString& serial, int step);
    [[nodiscard]] bool cameraLockedFor(const QString& serial) const;
    [[nodiscard]] bool keymapBinds(const QString& serial, const QKeyEvent& key) const;
    [[nodiscard]] bool keymapBindsButton(const QString& serial, Qt::MouseButton button) const;
    void setInputProfile(std::shared_ptr<const input::Profile> profile, std::filesystem::path folder = {});
    void setScriptStore(std::filesystem::path folder);
    void forceTouchBackend(TouchBackend backend);
    void setAppCatalog(AppCatalog* catalog);
    [[nodiscard]] AppAvailability appAvailability(const QString& serial) const;
    bool requestApps(const QString& serial, std::uint32_t requestId);
    bool requestAppIcon(const QString& serial, std::uint32_t requestId, const QString& package, int sizePx);
    bool requestStorage(const QString& serial, std::uint32_t requestId);
    [[nodiscard]] std::uint32_t nextBulkRequest();
    void launchApp(const QString& serial, const QString& package, const QString& label, bool independent,
                   const QString& target = {});
    Q_INVOKABLE void openDesktop(const QString& serial);
    [[nodiscard]] Q_INVOKABLE QString hostOf(const QString& serial) const;
    Q_INVOKABLE void pushFiles(const QStringList& serials, const QStringList& localPaths,
                               const QString& remoteDir = QStringLiteral("/sdcard/Download"));
    Q_INVOKABLE void dropOnMirror(const QString& serial, const QList<QUrl>& urls);
    Q_INVOKABLE void installApk(const QStringList& serials, const QString& apkPath);

    Q_INVOKABLE void retryAdb();
    Q_INVOKABLE void connectDevice(const QString& serial);
    Q_INVOKABLE void reconnectDevice(const QString& serial);
    Q_INVOKABLE void connectWithoutWindow(const QString& serial);
    Q_INVOKABLE void disconnectDevice(const QString& serial);
    Q_INVOKABLE void pressKey(const QString& serial, int keycode);
    Q_INVOKABLE void setMuted(const QString& serial, bool muted);
    Q_INVOKABLE void setVolume(const QString& serial, double volume);
    Q_INVOKABLE void setDiagnostics(const QString& serial, bool shown);
    Q_INVOKABLE void setScreenOff(const QString& serial, bool off);
    Q_INVOKABLE void wakeScreen(const QString& serial);
    Q_INVOKABLE void saveScreenshot(const QString& serial);
    Q_INVOKABLE void copyScreenshot(const QString& serial);
    Q_INVOKABLE void reboot(const QString& serial, int mode);
    void requestReboot(const QString& serial, int mode);
    Q_INVOKABLE void setOrientation(const QString& serial, int orientation);
    Q_INVOKABLE void setTransport(const QString& serial, int transport);
    Q_INVOKABLE void switchTransport(const QString& serial, int transport);
    Q_INVOKABLE bool applyFix(const QString& serial, const QString& fix);
    Q_INVOKABLE void showWindow(const QString& serial);
    Q_INVOKABLE void notifyMain(const QString& title, const QString& text);
    Q_INVOKABLE void showGrid();
    Q_INVOKABLE void tileMirrors();
    Q_INVOKABLE void fitGrid();
    [[nodiscard]] bool gridOpen() const noexcept { return m_grid != nullptr; }
    [[nodiscard]] QString pushFolder() const;
    Q_INVOKABLE void dismissLatencyTest(const QString& serial);
    Q_INVOKABLE bool saveEditing(const QString& serial);
    Q_INVOKABLE void finishEditing(const QString& serial, bool save);
    Q_INVOKABLE bool editProfile(const QString& serial, const QString& id);
    Q_INVOKABLE bool openProfileEditor(const QString& id);
    bool editProfileIn(const QString& serial, const QString& id, QString* problem);
    Q_INVOKABLE bool openDraftPreview(const QString& target);
    Q_INVOKABLE void applyDraftPreview(const QString& serial);
    Q_INVOKABLE void discardDraftPreview(const QString& serial);
    Q_INVOKABLE void closeDraftPreview(const QString& serial);
    bool openDraftPreviewAt(const QString& target, const QString& serial, QString& problem);
    void showDraftProblem(const QString& problem);
    Q_INVOKABLE void showAssistant(const QString& serial);
    Q_INVOKABLE void showAdbConsole(const QString& serial);
    Q_INVOKABLE bool saveEditingAs(const QString& serial, const QString& name);
    Q_INVOKABLE bool restoreEditing(const QString& serial);
    Q_INVOKABLE bool restoreProfile(const QString& id);
    Q_INVOKABLE void setPictureFrozen(const QString& serial, bool frozen);
    Q_INVOKABLE void zoomPicture(const QString& serial, double zoom, double anchorX, double anchorY);
    Q_INVOKABLE void scrollPicture(const QString& serial, double dx, double dy);
    Q_INVOKABLE void focusPicture(const QString& serial);
    Q_INVOKABLE void useProfile(const QString& serial, const QString& id);
    ProfileApplyResult applyProfileById(const QString& serial, const QString& id);
    Q_INVOKABLE void closeStart(const QString& serial, const QString& package);
    Q_INVOKABLE void answerPrompt(const QString& serial, quint64 request, const QString& json);
    Q_INVOKABLE void setPrompting(const QString& serial, bool on);
    Q_INVOKABLE void toastAction(const QString& serial, int which = 0);
    Q_INVOKABLE void chooseLink(const QString& serial);
    Q_INVOKABLE void setControlOrientation(const QString& serial, int orientation);
    Q_INVOKABLE void setPhoneStatus(const QString& serial, bool on);
    Q_INVOKABLE QStringList noPictureLimits(const QString& serial = {}) const;
    Q_INVOKABLE bool watchOnly(const QString& serial = {}) const;
    Q_INVOKABLE QString watchOnlyReason(const QString& serial = {}) const;
    Q_INVOKABLE QString screenshotWhy(const QString& serial = {}) const;
    Q_INVOKABLE QVariantMap phoneDetails(const QString& deviceId) const;
    Q_INVOKABLE QString videoProblem(const QString& deviceId) const;
    Q_INVOKABLE QString openVisionWorkbench(const QString& serial, const QString& profileId);
    QString requestMaterials(const QString& client, const QString& serial, const QString& profileId,
                             const QString& profileName, const QString& folder, const QVariantList& items,
                             std::function<void(const QVariantList&)> done);
    void endMaterials(const QString& client);
    QString pickOnPicture(const QString& serial, const QString& folder, const QString& kind, const QString& prompt,
                          std::function<void(const QString&)> done);

    void feedInput(const QString& serial, const input::DeviceEvent& event);
    [[nodiscard]] QString focusedPhone() const;
    [[nodiscard]] std::vector<LogicPhone> logicPhones() const;
    [[nodiscard]] QImage thumbnailOf(const QString& serial) const;
    [[nodiscard]] LogicConsole& logicConsole() noexcept { return m_logicConsole; }
    bool restartLogic(const QString& serial);
    bool debugLogic(const QString& serial, bool on);
    void setLogicBreakpoints(const QString& serial, const QStringList& places);
    void resumeLogic(const QString& serial, quint64 pause, int mode);
    [[nodiscard]] QVariantMap logicSnapshot(const QString& serial) const;
    Q_INVOKABLE QString openLogic(const QString& id);
    Q_INVOKABLE QString openLogicFor(const QString& serial);
    Q_INVOKABLE QString testOnRecording(const QString& serial, const QString& profileId, const QString& recording);
    Q_INVOKABLE int listRecordings(const QString& serial);
    [[nodiscard]] bool recordingOf(const QString& serial) const;
    [[nodiscard]] QString recordWhyOf(const QString& serial) const;
    [[nodiscard]] QVariantMap beginRecording(const QString& serial);
    [[nodiscard]] QVariantMap stopRecordingOf(const QString& serial);
    [[nodiscard]] QVariantMap setRecordingOf(const QString& serial, bool on);
    [[nodiscard]] qint64 recordingStartOf(const QString& serial) const;
    [[nodiscard]] QUrl stillOf(const QString& serial) const;
    [[nodiscard]] Q_INVOKABLE gs::app::RecordingListModel* recordingsOf(const QString& serial);
    [[nodiscard]] Q_INVOKABLE QUrl pictureOfGame(const QString& package) const;
    [[nodiscard]] Q_INVOKABLE QString gamePictureNote(const QString& package) const;

    void setTaskLibrary(TaskLibrary* tasks);
    void setTaskRecords(TaskRecords* records);
    void setComponentLibrary(ComponentLibrary* components);
    [[nodiscard]] QVariantList taskRuns() const;
    [[nodiscard]] QVariantList taskHistory() const { return m_taskHistory; }
    [[nodiscard]] bool taskRunning(const QString& id, const QString& serial) const;
    Q_INVOKABLE QString startTask(const QString& id, const QString& serial);
    Q_INVOKABLE void stopTask(const QString& id, const QString& serial);
    Q_INVOKABLE void clearTaskHistory();
    Q_INVOKABLE QString openTaskLogic(const QString& id);
    Q_INVOKABLE QString openTaskStep(const QString& runId);
    [[nodiscard]] QVariantMap taskStepPlace(const QString& runId);
    Q_INVOKABLE QString openComponent(const QString& ref);

    [[nodiscard]] QVariantMap deviceOverrides() const { return m_deviceOverrides; }
    Q_INVOKABLE QString mainWindowCloseAction();
    Q_INVOKABLE bool keepRunningInTray();
    Q_INVOKABLE void quitFromMainWindow();
    [[nodiscard]] bool startHiddenInTray();
    [[nodiscard]] bool startsInTray() const noexcept { return m_startsInTray; }
    Q_INVOKABLE bool rememberCloseChoice(const QString& choice);
    Q_INVOKABLE QVariantList trayEntries();
    Q_INVOKABLE void chooseTrayEntry(const QVariantMap& entry);
    Q_INVOKABLE QVariantMap placeTrayMenu(QWindow* window, const QSize& card, int lane) const;
    Q_INVOKABLE void presentTrayMenu(QWindow* window);
    [[nodiscard]] bool quitting() const noexcept { return m_quitting; }
    void lastWindowGone();
    Q_INVOKABLE void cancelPendingQuit();

    [[nodiscard]] DeviceBatch* batch() const noexcept { return m_batch; }
    Q_INVOKABLE QVariantList syncCandidates(const QString& master) const;
    Q_INVOKABLE QString setSyncFollowers(const QString& master, const QStringList& followers);
    Q_INVOKABLE QVariantMap syncOptions(const QString& master) const;
    Q_INVOKABLE QString setSyncActions(const QString& master, bool touches, bool keys);
    Q_INVOKABLE void stopSync(const QString& master);

    Q_INVOKABLE QVariantList applyProfile(const QStringList& serials, const QString& profileId);
    Q_INVOKABLE QVariantMap rememberedProfiles() const;
    Q_INVOKABLE QString forgetPhone(const QString& serial);
    Q_INVOKABLE QVariantMap restoreForgottenPhone(const QString& undo);

    bool addDemoCapture(const QString& recording);
    [[nodiscard]] QVariantList otherVideoDevices() const { return m_otherVideoDevices; }
    [[nodiscard]] QString captureDevicesProblem() const;
    [[nodiscard]] QVariantList hiddenCaptureCards() const;
    Q_INVOKABLE QString setCaptureOption(const QString& serial, const QString& key, const QVariant& value);
    Q_INVOKABLE void hideCaptureCard(const QString& serial);
    Q_INVOKABLE void showCaptureCard(const QString& serial);
    Q_INVOKABLE void hideCaptureDevice(const QString& serial);
    Q_INVOKABLE void unhideCaptureDevice(const QString& serial);
    Q_INVOKABLE void beginCaptureCrop(const QString& serial);
    Q_INVOKABLE void finishCaptureCrop(const QString& serial, bool apply, double x, double y, double width,
                                       double height);
    Q_INVOKABLE void autoCaptureCrop(const QString& serial);

    [[nodiscard]] Q_INVOKABLE gs::app::DeviceLinkFacts* linkFactsOf(const QString& deviceId);
    [[nodiscard]] Q_INVOKABLE gs::app::DeviceSettingRows* settingsOf(const QString& deviceId);
    [[nodiscard]] Q_INVOKABLE gs::app::DeviceSettingFacts* settingFactsOf(const QString& deviceId);
    Q_INVOKABLE QVariantList phonesForCapture(const QString& captureSerial) const;
    Q_INVOKABLE QString assignCapture(const QString& captureSerial, const QString& phoneDeviceId);
    Q_INVOKABLE int suggestPhoneForCapture(const QString& captureSerial);

    [[nodiscard]] Q_INVOKABLE gs::app::DeviceBackdrop* backdropOf(const QString& serial);
    [[nodiscard]] Q_INVOKABLE gs::app::DevicePicture* pictureOf(const QString& serial);
    Q_INVOKABLE bool importBackground(const QString& serial, const QUrl& file);
    Q_INVOKABLE bool shootBackground(const QString& serial);
    Q_INVOKABLE void clearBackground(const QString& serial);
    Q_INVOKABLE void runDeviceAction(const QString& serial, const QString& action);

    [[nodiscard]] std::optional<script::DeviceInfo> deviceInfo(const QString& serial) const;
    [[nodiscard]] std::shared_ptr<media::FrameSnapshots> snapshotsOf(const QString& serial) const;
    bool setAudioTap(const QString& serial,
                     std::function<void(std::span<const float>, int, int, std::int64_t)> tap);
    bool requestScreenshot(const QString& serial, const std::function<void(const QImage&, const QString&)>& done);
    bool captureScreenshot(const QString& serial, bool copy, std::function<void(bool, const QString&)> done);
    [[nodiscard]] QString startScriptJob(const QString& serial, ScriptJob job, quint64& number);
    void stopScriptJob(quint64 number);
    [[nodiscard]] ProfileEditor* editorOf(const QString& serial) const;
    QVariantMap endRecording(const QString& serial);

signals:
    void detailsChanged();
    void setupChanged();
    void countsChanged();
    void leadDeviceChanged();
    void devicePanelWanted(const QString& extension, const QString& panel, const QString& device, const QString& name);
    void mirrorsChanged();
    void filterBudgetExceeded(const QString& serial, const QString& filter, double frameMs);
    void appCommandRequested(const QString& command, const QString& serial);
    void installUpdated(const QVariantMap& job);
    void logicReported(const QString& serial, const gs::app::LogicReport& report);
    void machineStateChanged(const QString& serial, const QString& folder, const QVariantMap& state);
    void logicProgress(const QString& serial, const QString& folder, const QVariantMap& progress);
    void logicDebugHits(const QString& serial, const QString& folder, const QVariantList& hits);
    void logicPaused(const QString& serial, const QString& folder, const QVariantMap& pause);
    void logicResumed(const QString& serial, const QString& folder, quint64 pause);
    void logicDebugUnavailable(const QString& serial, const QString& folder, const QString& problem);
    void logicChanged(const QString& serial);
    void taskRunsChanged();
    void mainWindowWanted();
    void trayMenuWanted();
    void tasksPageWanted(const QString& task);
    void assistantWanted(const QString& serial);
    void usbDriverReady(const QString& name);
    void recordingFinished(const QVariantMap& info);
    void recordingNotice(const QString& text, const QString& tone);
    void transferUpdated(const QVariantMap& job);
    void capturesChanged();
    void backgroundsChanged();
    void extensionStopped(const QString& name);
    void quittingChanged();
    void rememberedProfilesChanged();
    void rebootRequested(const QString& serial, const QString& name, int mode);
    void phoneSuggested(int ticket, const QString& captureSerial, const QString& deviceId, double score);
    void captureProbeUnstable(int ticket, const QString& captureSerial);
    void captureProbeFailed(int ticket, const QString& captureSerial, const QString& reason);
    void fixApplied(const QString& serial, const QString& fix, bool ok);
    void deviceOverridesChanged();

private:
    struct TaskRun {
        quint64 number = 0;
        QString task;
        QString serial;
        QString name;
        QString phone;
        std::unique_ptr<ScriptRuntime> runtime;
        QString progress;
        QDateTime started;
        int attempt = 0;
        std::function<void(const LogicReport&)> reported;
        std::function<void(const QString&, const QString&)> ended;
        bool scheduled = false;
        bool woke = false;
        QString record;
        QString stepKey;
        qint64 stepStarted = 0;
        QString stepName;
        QString stepNode;
        QString stepFile;
        int stepLine = 0;
        QString errorFile;
        int errorLine = 0;
        QString errorNode;
        QString errorCode;
        QString errorMessage;
        QString savedProfile;
        bool profileSwapped = false;
        QString stepFunction;
        QImage pendingFrame;
    };

    struct ScheduledStart {
        QString task;
        QString serial;
        std::chrono::steady_clock::time_point deadline;
        std::chrono::steady_clock::time_point wakeDeadline{};
        bool wakes = false;
        bool woke = false;
        bool connecting = false;
    };

    QString launchTask(const QString& id, const QString& serial, int attempt, bool scheduled = false,
                       bool woke = false);
    void wireTask(TaskRun& run);
    [[nodiscard]] TaskRun* taskRun(quint64 number);
    void endTask(quint64 number, const QString& result, const QString& message);
    void stopTasksOn(const QString& serial, const QString& result);
    void checkSchedules();
    void armScheduleClock();
    void scheduleClockFired();
    void queueScheduledStart(const TaskEntry& entry, const QString& serial);
    void advanceScheduledStarts();
    void startScheduled(const ScheduledStart& start);
    void scheduledUnreachable(const ScheduledStart& start);
    void connectWireless(const QString& address, bool afterRestart = false);
    void recordTaskStep(quint64 number, const QString& node, const QString& name, qint64 at);
    void recordCodeStep(quint64 number, const QString& file, int line, const QString& function, qint64 at);
    void closeTaskStep(TaskRun& run, const QString& result, const QString& code, const QString& message,
                       const QStringList& args);
    void takeTaskStepPicture(TaskRun& run);
    void restoreTaskProfile(TaskRun& run);
    void finishTaskRecord(TaskRun& run, const QString& result, const QString& shown,
                          const ProblemText::Message& problem);
    void recordTaskRun(QVariantMap entry);
    void noticeTaskEnd(const QString& task, const QString& name, const QString& phone, const QString& result,
                       const QString& message);
    void showTaskNotice(const QString& task, const QString& title, const QString& text);
    void showNotice(const QString& title, const QString& text, NoticeTarget target);
    void openNotice();
    [[nodiscard]] int runsOn(const QString& serial) const;
    platform::TrayNotice& tray();
    void refreshTrayTip();
    void prepareTray();

    struct PushedSync {
        std::shared_ptr<ControlChannel> channel;
        std::vector<SyncFollower> followers;

        [[nodiscard]] bool sameAs(const PushedSync& other) const;
    };

    void refreshSync();
    void pushFollowers();
    void refreshBatchPhones();
    void forwardScroll(const QString& serial, input::Vec2 position, int horizontal, int vertical);

    struct Row {
        quint64 rowId = 0;
        QString serial;
        RowSource source = RowSource::Adb;
        QString usbSerial;
        int instance = 0;
        QString model;
        adb::DeviceState state = adb::DeviceState::Unknown;
        DeviceReach reach = DeviceReach::Missing;
        bool listed = true;
        [[nodiscard]] const session::SessionState& session() const noexcept { return m_session; }
        QString manufacturer;
        Refusals refusals;
        SessionSound sound;
        bool muted = false;
        double volume = 1.0;
        bool screenOff = false;
        bool phoneAwake = true;
        bool phoneDisplayOff = false;
        int orientation = 0;
        session::TransportChoice transport = session::TransportChoice::AdbTunnel;
        QString deviceId;
        QString androidRelease;
        int androidSdk = 0;
        QString marketName;
        bool identifying = false;
        QString identifyProblem;
        QString reconnectProblem;
        bool transportChosen = false;
        std::chrono::steady_clock::time_point graceUntil{};
        std::optional<session::TransportKind> link;
        bool diagnostics = false;
        QVariantMap stats;
        QImage thumbnail;
        std::chrono::steady_clock::time_point sampledAt;
        std::uint64_t framesTaken = 0;
        std::uint64_t framesReplaced = 0;
        std::uint64_t framesDiscarded = 0;
        std::uint64_t framesLate = 0;
        ProblemFilter problems;
        SessionController* controller = nullptr;
        MirrorWindow* mirror = nullptr;
        std::unique_ptr<DemoFeed> demo;
        std::shared_ptr<ControlChannel> demoChannel;
        std::shared_ptr<ControlSink> demoSink;
        int demoNumber = 0;
        std::unique_ptr<CompanionLink> companion;
        quint64 companionTicket = 0;
        bool companionChosen = false;
        bool companionHeld = false;
        bool companionRetried = false;
        QString companionProblem;
        bool companionOverlay = true;
        std::string companionOverlayProblem;
        std::optional<protocol::CursorState> loggedCursor;
        bool unsavedPhoneStatus = false;
        QString phoneStatusText;
        PhoneInputBox inputBox;
        bool headless = false;
        bool syncOpened = false;
        bool enterToCompanion = false;
        bool companionCursor = false;
        std::uint32_t companionApplied = 0;
        std::string lanToken;
        LanKey lanKey{};
        std::optional<LanPairing> lanPairing;
        FilterBudget budget;
        std::vector<render::VideoFilter> filters;
        QString profileId;
        std::shared_ptr<const input::Profile> profile;
        QString foregroundApp;
        bool foregroundGame = false;
        QStringList closedStarts;
        QSize screen;
        double refreshHz = 0;
        int rotation = 0;
        QStringList codecs;
        QVariantList encoders;
        QVariantList displays;
        bool latencyCard = false;
        std::optional<LatencyResult> latencyResult;
        QString editingId;
        QString host;
        QString appPackage;
        QString appLabel;
        std::unique_ptr<ScriptRuntime> logic;
        std::vector<std::pair<QPointer<ScriptRuntime>, quint64>> clipboardReads;
        struct PendingSave {
            quint64 request = 0;
            std::shared_ptr<const input::Profile> profile;
        };
        std::optional<PendingSave> pendingSave;
        quint64 pendingShown = 0;
        bool prompting = false;
        bool focused = false;
        std::function<void()> toastAction;
        std::function<void()> toastSecondAction;
        QStringList inputDropped;
        bool inputMergedTold = false;
        bool aoaOnly = false;
        std::optional<platform::UsbPhone> usb;
        AoaSession* aoa = nullptr;
        std::shared_ptr<RecordingTap> recordingTap;
        std::unique_ptr<CaptureRow> capture;
        std::optional<settings::PictureSource> picture;
        QString pictureCard;
        std::shared_ptr<render::FrameSlot> pictureFrames;
        std::shared_ptr<ControlChannel> pictureChannel;
        QString pictureNotice;
        std::set<QString> skippedCards;
        TouchBoxSession* touchBox = nullptr;
        std::optional<ProvidedDevice> provided;
        QVariantMap providedJob;
        std::optional<TransportPhone> transported;
        std::uint32_t shotPending = 0;
        quint64 shotTicket = 0;
        quint64 shotAskedTicket = 0;
        bool switchingTransport = false;

        [[nodiscard]] QString name() const;

    private:
        session::SessionState m_session;

        friend class DeviceManager;
    };

    [[nodiscard]] bool canConnect(const Row& row) const;
    [[nodiscard]] bool canServe(const Row& row) const;
    [[nodiscard]] SyncReach syncReach(const Row& row) const;
    [[nodiscard]] static bool streaming(const Row& row);
    [[nodiscard]] static bool serving(const Row& row);
    [[nodiscard]] static bool connecting(const Row& row);
    [[nodiscard]] static QString vendorOf(const Row& row);
    [[nodiscard]] static QString guideOf(const Row& row);
    [[nodiscard]] static std::optional<Advice> adviceOf(const Row& row);
    [[nodiscard]] std::optional<Advice> shippedAdviceOf(const Row& row) const;
    [[nodiscard]] static bool hasCapability(const Row& row, std::uint32_t capability);
    [[nodiscard]] static ScreenshotChannel screenshotChannelOf(const Row& row) noexcept;
    [[nodiscard]] DeviceFacts factsOf(const Row& row) const;
    [[nodiscard]] static bool screenOffOf(const Row& row);
    [[nodiscard]] static PanelReach panelReachOf(const Row& row);
    void syncPanelReach();
    [[nodiscard]] std::shared_ptr<const input::Profile> effectiveProfile(const Row& row) const;
    [[nodiscard]] bool keymapOf(const Row& row) const;
    [[nodiscard]] QString rememberedProfile(const Row& row) const;
    [[nodiscard]] QString shownProfileOf(const Row& row) const;
    [[nodiscard]] QString profileName(const QString& id) const;
    void libraryProblem(const QString& title, const QString& text);
    [[nodiscard]] bool rowUsesExtension(const Row& row, const QString& extension) const;
    void restoreProfile(Row& row);
    void restoreProfiles();
    void applyProfile(Row& row);
    [[nodiscard]] std::pair<QString, QString> profileInfoOf(const Row& row) const;
    void tellTasksProfile(const Row& row);
    void selectProfile(Row& row, const QString& id, bool chosenByUser);
    void syncInputProfile();
    void syncSessionScripts(Row& row);
    void forSessionScripts(const QString& serial, const std::function<void(ScriptRuntime& runtime)>& apply) const;
    void syncLogic(Row& row);
    [[nodiscard]] static script::DeviceInfo deviceInfoOf(const Row& row);
    [[nodiscard]] static QString logicKeyOf(const Row& row);
    void logicFailed(const QString& serial, const QString& text, const QString& identity);
    void logicTooFast(const QString& serial);
    void logicRequest(const QString& serial, const QString& source, const QString& request, const QString& json);
    void showActionWheel(const QString& control, bool open, int cell);
    void showNotification(const QString& serial, const QString& title, const QString& text);
    void readClipboardFor(const QString& serial, ScriptRuntime& runtime, quint64 request);
    void askToSave(const QString& serial, ScriptRuntime& runtime, quint64 request, const QVariantList& changes,
                   std::shared_ptr<const input::Profile> profile);
    void finishSave(Row& row, bool confirmed);
    void askToRead(const QString& serial, ScriptRuntime& runtime);
    [[nodiscard]] bool answerRead(quint64 shown, const QString& json);
    void dropReadAsk(const ScriptRuntime* runtime);
    [[nodiscard]] quint64 showShown(ShownKind kind, quint64 owner, const QString& serial, quint64 request);
    void withdrawShown(quint64 shown);
    void dropShown(ShownKind kind, quint64 owner);
    void writeClipboardFor(const QString& serial, ScriptRuntime& runtime, quint64 request, const QString& text);
    void phoneClipboardRead(SessionController* controller, bool ok, const QString& text);
    [[nodiscard]] QString logicFolderOf(const Row& row) const;
    [[nodiscard]] ProfileEditSession* makeEditSession(const QString& id);
    void raiseEditWindow(QObject& window);
    QObject* createEditWindow(gs::app::ProfileEditSession& session);
    ScriptWorkbench* openWorkbench(const QString& folder, const QString& name,
                                   const std::function<void(ScriptWorkbench&)>& prepare = {});
    bool showLogicIn(const QString& serial, const QString& id, QString* problem = nullptr);
    void attachLogic(const QString& serial, ProfileEditor& editor, const QString& folder, const QString& name);
    void attachVision(const QString& serial, ProfileEditor& editor, const QString& profileId, const QString& name,
                      const QString& folder);
    struct LogicBusy {
        QString text;
        bool warning = false;
    };
    LogicBusy releaseLogicFolder(const ProfileEditor* asking, const QString& folder, const QString& name);
    LogicBusy releaseVisionFolder(const ProfileEditor* asking, const QString& folder, const QString& name);
    [[nodiscard]] VisionSetup visionSetup(const QString& serial, const QString& profileId, const QString& name,
                                          const QString& folder, bool draft);
    [[nodiscard]] VisionWorkbench* newVisionWorkbench(const QString& serial, const QString& profileId,
                                                      const QString& name, const QString& folder, bool draft);
    [[nodiscard]] VisionWorkbench* visionBenchOf(const QString& folder) const;
    void ensureVisionImages();
    [[nodiscard]] QString busyText() const;
    void refreshRows(const QStringList& changed, bool everything);
    void forgetProfile(const QString& id);
    void foregroundApp(const QString& serial, const QString& package, bool game);
    void followApp(Row& row);
    void offerStart(Row& row);
    void ensureAdb();
    void serverReady(bool ready, const QString& detail);
    void setAdbFailure(std::optional<session::SessionFailure> failure);
    void describeRendering();
    void devicesChanged(const adb::TrackerUpdate& update);
    void offlineGraceExpired();
    void autoMirrorArrivals();
    void autoConnectArrivals();
    void autoConnectDecide();
    void sessionChanged(const QString& serial, const session::SessionState& state);
    void setSession(const QString& serial, const session::SessionState& state);
    void identify(Row& row);
    void identified(const QString& serial, const std::optional<adb::DeviceInfo>& info, const QString& problem);
    void adoptDeviceIdMapping(const QString& serial, const QString& deviceId);
    [[nodiscard]] DeviceRef refOf(const Row& row) const;
    [[nodiscard]] QString deviceIdOf(const DeviceRef& ref) const;
    void openMirror(Row& row);
    void showLatencyTest(Row& row);
    void stepAside(MirrorWindow& window) const;
    [[nodiscard]] static bool gridEligible(const Row& row);
    bool placeInGrid(Row& row);
    void syncGrid();
    void refreshGrid();
    void closeGrid();
    void setGridSeparate(const QString& serial, bool separate, bool activate);
    bool showFromGrid(const QString& serial, bool activate);
    [[nodiscard]] QString gridFront() const;
    bool aimAtGrid(const QString& serial);
    void sendScroll(const QString& serial, input::Vec2 position, int horizontal, int vertical);
    void sendKey(const QString& serial, int keycode, int metaState, bool down, int repeat);
    void sendText(const QString& serial, const QString& text);
    void mirrorClosed(const QString& serial);
    void foregroundChanged();
    void followFocus(Row& row, bool focused);
    [[nodiscard]] bool keysMayReach(const Row& row, bool gridWindow) const;
    void applyKeymap();
    void followTrial(const QString& serial, bool switched);
    [[nodiscard]] MirrorWindow* mirrorOf(const QString& serial) const;
    void releaseInput(const QString& serial);
    void resetInputAfterRestart(const QString& serial);
    void syncCompanion(Row& row);
    void stopCompanion(Row& row);
    void retireEndedCompanions();
    void companionNotice(const QString& serial, quint64 ticket, const CompanionNotice& notice);
    void phoneCursorChanged(Row& row, const protocol::CursorState& cursor);
    [[nodiscard]] bool phoneStatusOn(const Row& row) const;
    void syncPhoneStatus(Row& row);
    void phoneStatusArrived(const QString& serial, const protocol::DeviceStatus& status);
    [[nodiscard]] CompanionLink::Listener companionListener(const QString& serial, quint64 ticket);
    void startCompanionLink(Row& row, quint64 ticket, std::unique_ptr<CompanionLink> link);
    void syncCompanionLan(Row& row);
    void syncLanService();
    void lanArrived(LanArrival arrival);
    void companionInputBox(Row& row, const protocol::InputBoxChanged& box);
    void followCompanionTurn(Row& row, const CompanionNotice& notice);
    void companionOverlayFailed(Row& row, const CompanionNotice& notice);
    void dropInputBox(Row& row);
    void pushPhoneHints(Row& row);
    void pushCompanionSettings(Row& row);
    void companionSettingChanged(const QString& serial, const protocol::CompanionSettingChange& change);
    [[nodiscard]] const CompanionComputer& thisComputer();
    [[nodiscard]] QVariantMap companionQrOf(const Row& row) const;
    void aimAt(const QString& serial);
    [[nodiscard]] static std::shared_ptr<ControlChannel> channelOf(const Row& row);
    void syncTouchRate(const Row& row);
    void updateStatsTimer();
    [[nodiscard]] static QString linkName(const Row& row);
    [[nodiscard]] static std::shared_ptr<render::FrameSlot> framesOf(const Row& row);
    void nameConnections();
    void applyLiveSettings();
    void applyLiveSettingsNow();
    void applyFilters(Row& row);
    void applyAllFilters();
    void applyModules();
    void showModuleNotices();
    void showModuleNotice(Row& row);
    [[nodiscard]] QString moduleNotice(const Row& row) const;
    void noteModuleTrouble(const QString& module, const QString& control, int kind);
    void checkBudget(const QString& serial);
    [[nodiscard]] int indexOf(const QString& serial) const;
    [[nodiscard]] int indexOfRow(quint64 rowId) const;
    void rowChanged(int index);
    void publishCounts();
    [[nodiscard]] QString identityOf(const Row& row) const;
    [[nodiscard]] std::optional<ForgottenPhone> forgottenRecordOf(const Row& row) const;
    [[nodiscard]] bool carded(const Row& row) const;
    [[nodiscard]] ConnectionStage connectionStageOf(const Row& row) const;
    [[nodiscard]] std::vector<FixAction> fixActionsOf(const Row& row) const;
    [[nodiscard]] QVariantList fixesOf(const Row& row) const;
    [[nodiscard]] LastConnection lastConnectionOf(const Row& row) const;
    void rememberLastConnection(Row& row, std::optional<session::TransportKind> kind);
    [[nodiscard]] QVariantList linksOf(const Row& row) const;
    void removeRow(int index);
    void refreshStats();
    void connectApps(const QString& serial, SessionController* controller);
    void connectPhone(const QString& serial, bool connectHeadless);
    [[nodiscard]] AppActions& appActions();
    [[nodiscard]] QString adbRefusal(const QString& serial) const;
    quint64 installOn(const QString& serial, const QString& apkPath);
    quint64 startAppAction(const QString& serial, PackageAction action, const QString& package);
    quint64 openAppInfo(const QString& serial, const QString& package);
    void finishScreenshot(std::uint32_t requestId, const QImage& image);
    void dropScreenshots(SessionController* controller, const QString& problem);
    void openAppDisplay(const Row& phone, const QString& package, const QString& label, bool desktop = false);
    void appDisplayChanged(const QString& key, const session::SessionState& state);
    void appDisplayRefused(const QString& key, protocol::NoticeTopic topic, protocol::ErrorCode code,
                           const QString& message);
    void endAppDisplay(const QString& key, const QString& reason = {});
    struct Measures;
    [[nodiscard]] Measures measure(Row& row);
    [[nodiscard]] static QStringList describe(const Measures& measures);
    static void restartMeasures(Row& row);
    void closeVisionWorkbench(bool now);
    [[nodiscard]] QString showVisionWorkbench(const QString& serial, const QString& profileId, const QString& name,
                                              const QString& folder, bool draft);
    [[nodiscard]] QString showVisionInEditor(const QString& serial, const QString& profileId);
    [[nodiscard]] QString visionPictureProblem(const QString& serial) const;
    void releaseMemoryAfter(QWindow& window);
    void releaseWindowMemory();
    void warnInputRefused(Row& row);
    void warnInputDropped(const QString& serial, const QString& text);
    [[nodiscard]] QString inputProblemText(InputOrigin origin) const;
    void useUhidTouch(const QString& serial);
    void usbChanged();
    void connectAoa(Row& row);
    void warnTouchUnavailable(const QString& serial);
    [[nodiscard]] bool wantsAoa(const QString& deviceId) const;
    [[nodiscard]] std::optional<Advice> aoaAdviceOf(const Row& row) const;
    [[nodiscard]] QString driverHelpOf(const Row& row) const;
    [[nodiscard]] int controlTurnOf(const Row& row) const;
    [[nodiscard]] QSize controlCanvasOf(const Row& row, int turn) const;
    void rememberScreen(const Row& row);
    [[nodiscard]] static std::shared_ptr<RecordingTap> tapOf(Row& row);
    [[nodiscard]] ProblemText::Message startRecording(Row& row);
    QVariantMap stopRecording(Row& row, bool inMirror);
    [[nodiscard]] QImage recordingThumbnail(const QString& serial) const;
    void refreshEditorStill(int index, const QString& package);
    [[nodiscard]] QString gameOfProfile(const QString& id) const;
    [[nodiscard]] QImage stillPictureOf(const Row& row) const;
    void keepStill(Row& row, bool force);
    void recordingExported(const QString& serial, bool ok, const QString& text, const QString& shown);
    [[nodiscard]] bool filesOnline(const Row& row) const;
    void showDropNotice(const QString& serial, const DropNotice& notice);
    void dropTransferUpdated(const QVariantMap& job);
    void dropInstallUpdated(const QVariantMap& job);
    void captureDevicesChanged();
    void addCaptureRow(const QString& serial, const QString& name, const std::wstring& link,
                       const std::wstring& container);
    void startCapture(Row& row);
    void stopCapture(Row& row);
    void captureEvent(const QString& serial, CaptureEvent event);
    void captureTouchChanged(const QString& serial, std::uint32_t generation, AoaState state);
    void attachCaptureTouch(Row& row);
    void detachCaptureTouch(Row& row);
    void applyCaptureGeometry(Row& row);
    void cropGridCell(const Row& row);
    void restartCaptureFeed(Row& row);
    [[nodiscard]] std::shared_ptr<ExtensionTouch> extensionTouchSink(const QString& method, Row& row);
    void captureTouchFell(const QString& serial, std::uint32_t generation);
    [[nodiscard]] QString captureTouchName(const QString& method) const;
    [[nodiscard]] std::string touchDeviceOptions(std::string_view key, std::string_view device) const;
    [[nodiscard]] QVariantMap captureState(const Row& row) const;
    [[nodiscard]] std::optional<Advice> captureAdviceOf(const Row& row) const;
    [[nodiscard]] QString captureRecovery(const Row& row) const;
    [[nodiscard]] int phoneIndexOf(const QString& deviceId) const;
    [[nodiscard]] int cardIndexOf(const QString& deviceId) const;
    [[nodiscard]] PhoneLinks phoneLinksOf(const QString& deviceId, const settings::Touch& touch) const;
    [[nodiscard]] std::vector<ExtensionTouchOffer> extensionTouchOffers(const QString& chosen) const;
    [[nodiscard]] CaptureListing captureListingOf(const Row& card) const;
    [[nodiscard]] CaptureFeed* pictureFeedOf(const Row& row) const;
    [[nodiscard]] std::shared_ptr<media::FrameSnapshots> shotsOf(const Row& row) const;
    [[nodiscard]] std::shared_ptr<render::FrameTaps> benchTapsOf(const Row& row) const;
    [[nodiscard]] QVariantMap pictureStateOf(const Row& row) const;
    [[nodiscard]] Row* lentCardOf(const Row& phone);
    [[nodiscard]] std::pair<QString, std::string> captureTouchWanted(const Row& card) const;
    settings::PictureSource usePicture(Row& phone);
    bool borrowCapture(Row& phone, Row& card);
    void returnCapture(Row& phone);
    void lentCaptureEvent(Row& card, CaptureEvent event);
    void lentCaptureLeft(Row& card);
    void lentCaptureBack(Row& card);
    void applyPictureGeometry(Row& phone);
    void showNoPicture(Row& row);
    void openDemoMirror(Row& row);
    void bumpLinks();
    void refreshCaptureRows();
    [[nodiscard]] std::vector<PhoneSource> phoneSources() const;
    int compareCapture(int ticket, const Row& card);
    void probeEvent(const QString& captureSerial, CaptureEvent event);
    void finishProbe(const QString& captureSerial, bool compare);
    void matcherSuggested(int matcherTicket, const QString& captureSerial, const QString& deviceId, double score);
    [[nodiscard]] static bool isBoxRow(const Row& row) noexcept;
    [[nodiscard]] static bool ownsTransport(const Row& row) noexcept;
    [[nodiscard]] session::TransportChoice transportOf(const Row& row, settings::ConnectionMethod method) const;
    [[nodiscard]] static bool settingsRow(const Row& row) noexcept;
    [[nodiscard]] static bool noPictureOf(const Row& row) noexcept;
    void syncProvided();
    void syncSources();
    void addSourceRow(const QString& serial, const MediaSourceDevice& source);
    void connectProvided(Row& row);
    void startProvidedJob(Row& row, const QString& job, const QString& title);
    void showProvidedJob(const QString& serial, QVariantMap shown);
    [[nodiscard]] QVariantMap providedState(const Row& row) const;
    [[nodiscard]] std::optional<Advice> providedAdviceOf(const Row& row) const;
    [[nodiscard]] DevicePresentation providedPresentation(const Row& row) const;
    void syncTransportPhones();
    [[nodiscard]] std::function<std::unique_ptr<session::ServerHost>()> transportHost(const TransportPhone& phone) const;
    [[nodiscard]] static QVariantMap transportedState(const Row& row);
    [[nodiscard]] static std::optional<Advice> transportedAdviceOf(const Row& row);
    [[nodiscard]] QString backgroundKeyOf(const Row& row) const;
    [[nodiscard]] QVariantMap pictureAndTouch(const QString& deviceId) const;
    void bumpBackgrounds();
    void refreshBackdrops();
    void refreshPictures();
    void noteBackgroundChanged(const QString& key);
    void refreshLinkFacts();
    void refreshSettingFacts();
    void publishDeviceOverrides();
    [[nodiscard]] DeviceSettingFacts::Values settingFactsValues(const QString& deviceId) const;
    void backgroundStored(Row& row, const StoredBackground& stored, bool fromPhone);
    void shotArrived(Row& row, const CompanionNotice& notice);
    void forgetShots(Row& row);

    static inline DeviceManager* s_instance = nullptr;

    const adb::AdbClient m_adb;
    const std::filesystem::path m_adbExecutable;
    const render::GraphicsDevice* const m_graphics;
    AppSettings& m_settings;
    ExtensionHost* m_extensions = nullptr;
    NativeJobs* m_jobs = nullptr;
    QPointer<ExtensionLogic> m_extensionLogic;
    InputController* m_input = nullptr;
    std::shared_ptr<const input::Profile> m_inputProfile;
    ProfileLibrary* m_library = nullptr;
    std::shared_ptr<const input::Profile> m_override;
    std::filesystem::path m_overrideFolder;
    std::filesystem::path m_scriptStore;
    std::optional<TouchBackend> m_touchBackend;
    std::map<QString, NoticeGate> m_logicNotices;
    std::map<QString, QString> m_logicStopped;
    std::map<QString, NoticeGate> m_fastNotices;
    struct ReadAsk {
        ScriptRuntime* runtime = nullptr;
        QString serial;
        quint64 shown = 0;
        QPointer<MirrorWindow> mirror;
    };
    std::vector<ReadAsk> m_readAsks;
    ShownIds m_shown;
    BulkIds m_bulk;
    bool m_keyHints = true;
    std::unique_ptr<platform::ForegroundWatcher> m_foreground;
    std::unique_ptr<platform::TrayNotice> m_tray;
    platform::TrayMenuAnchor m_trayAnchor;
    platform::SystemStreamingPower m_streamSystem;
    platform::StreamingPower m_streamPower{m_streamSystem};
    TrayNotices m_notices;
    QPointer<QQmlEngine> m_engine;
    std::unique_ptr<DeviceIdentifier> m_identifier;
    const std::shared_ptr<const session::ServerPackage> m_package;
    struct EndingCompanion {
        quint64 ticket = 0;
        QString deviceId;
        std::unique_ptr<CompanionLink> link;
    };
    std::shared_ptr<const CompanionApk> m_companionApk;
    std::vector<EndingCompanion> m_endingCompanions;
    quint64 m_lastCompanionTicket = 0;
    std::unique_ptr<CompanionLan> m_companionLan;
    std::optional<CompanionComputer> m_thisComputer;
    std::deque<Row> m_rows;
    quint64 m_lastRowId = 0;
    std::optional<session::SessionFailure> m_adbFailure;
    QString m_adbProblem;
    QString m_adbAction;
    bool m_adbReady = false;
    bool m_adbStarting = false;
    QString m_renderNotice;
    QString m_renderDetail;
    int m_usbCandidates = 0;
    QTimer m_statsTimer;
    QTimer m_offlineGrace;
    adb::TrackerUpdate m_lastDevices;
    AutoMirror m_autoMirror;
    std::map<QString, std::array<QString, 3>> m_knownNames;
    std::map<QString, QString> m_knownDeviceIds;
    QSortFilterProxyModel m_sorted;
    std::map<QString, QString> m_chosenLink;
    std::unique_ptr<adb::DeviceTracker> m_tracker;
    AppCatalog* m_catalog = nullptr;
    int m_appDisplays = 0;
    AppActions* m_appActions = nullptr;
    QPointer<QWindow> m_visionWindow;
    QPointer<VisionWorkbench> m_vision;
    std::map<QString, QPointer<QWindow>> m_consoles;
    QString m_materialsClient;
    QPointer<GridWindow> m_grid;
    LogicConsole m_logicConsole;
    std::map<QString, QPointer<QObject>> m_workbenches;
    QPointer<TaskLibrary> m_tasks;
    QPointer<TaskRecords> m_records;
    QPointer<ComponentLibrary> m_components;
    std::vector<std::unique_ptr<TaskRun>> m_taskRuns;
    QVariantList m_taskHistory;
    quint64 m_lastTaskRun = 0;
    QDateTime m_lastScheduleCheck;
    std::vector<ScheduledStart> m_scheduledStarts;
    QTimer m_scheduleClock;
    bool m_trayNoticeShown = false;
    bool m_startsInTray = false;
    bool m_quitting = false;
    QuitStage m_quitStage = QuitStage::Running;
    std::unique_ptr<UsbPhoneWatcher> m_usb;
    std::map<std::string, platform::UsbDriver> m_usbDrivers;
    Recordings* m_recordings = nullptr;
    ScreenshotWaits m_screenshots;
    std::unique_ptr<SystemPanelService> m_panels;
    DeviceBatch* m_batch = nullptr;
    SyncGroups m_sync;
    std::map<QString, PushedSync> m_pushedSync;
    ForgottenPhones m_forgotten;
    std::optional<QStringList> m_autoConnectWaiting;
    std::unique_ptr<CaptureCardWatcher> m_captureWatcher;
    QVariantList m_otherVideoDevices;
    std::unique_ptr<KeymapBackgrounds> m_backgrounds;
    std::unique_ptr<GameStills> m_stills;
    std::map<QString, RecordingListModel*> m_recordingLists;
    gs::app::ProfileEditBook m_editWindows;
    int m_publishedDevices = -1;
    int m_publishedMirroring = -1;
    QStringList m_publishedOnline;
    std::uint32_t m_lastShot = 0;
    std::shared_ptr<CallbackGate> m_gate = std::make_shared<CallbackGate>(this);
    ThreadSlot m_starter{"starting the adb server"};
    ThreadSlot m_rebootTask{"restarting a phone"};
    std::atomic<bool> m_rebooting{false};
    std::unique_ptr<FileTransfers> m_transfers;
    std::unique_ptr<PhoneFiles> m_files;
    std::map<QString, DropFeedback> m_drops;
    std::map<QString, ThreadSlot> m_wirelessCalls;
    std::map<std::string, QString, std::less<>> m_moduleTroubles;
    std::map<QString, QString> m_libraryProblems;
    bool m_adbRestarted = false;
    QStringList m_wirelessBeforeOutage;
    CaptureMatcher* m_matcher = nullptr;
    std::map<QString, DeviceLinkFacts*> m_linkFacts;
    std::map<QString, DeviceBackdrop*> m_backdrops;
    std::map<QString, DevicePicture*> m_pictures;
    std::map<QString, DeviceSettingRows*> m_settingRows;
    std::map<QString, DeviceSettingFacts*> m_settingFacts;
    std::map<QString, QString> m_deviceNames;
    QVariantMap m_deviceOverrides;
    std::map<QString, int> m_backgroundVersions;
    bool m_linksPending = false;
    bool m_liveSettingsPending = false;
    QStringList m_listedCaptures;
    std::map<QString, quint64> m_assignOrder;
    quint64 m_lastAssign = 0;
    struct CaptureProbe {
        int ticket = 0;
        CaptureProbeState state;
    };
    std::vector<platform::UsbPhone> m_usbAlone;
    std::map<QString, CaptureProbe> m_probes;
    std::map<int, int> m_suggestTickets;
    int m_lastSuggest = 0;
};

}
