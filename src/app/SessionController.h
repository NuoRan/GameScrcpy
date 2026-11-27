#pragma once

#include "AoaTouchSink.h"
#include "ControlChannel.h"
#include "LatencyMeter.h"
#include "SessionMetrics.h"
#include "Settings.h"
#include "TouchMethods.h"
#include "UhidTouchSink.h"

#include <gs/adb/AdbClient.h>
#include <gs/media/AudioPlayer.h>
#include <gs/media/FrameSnapshot.h>
#include <gs/platform/Usb.h>
#include <gs/protocol/Enums.h>
#include <gs/render/FrameSlot.h>
#include <gs/session/AdbServerHost.h>
#include <gs/session/Session.h>

#include <QByteArray>
#include <QImage>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace gs::render {
class GraphicsDevice;
}

namespace gs::record {
class Recorder;
}

namespace gs::app {

class SessionController : public QObject
{
    Q_OBJECT

public:
    using HostFactory = std::function<std::unique_ptr<session::ServerHost>()>;

    SessionController(adb::AdbClient adb, QString serial, std::shared_ptr<const session::ServerPackage> package,
                      const render::GraphicsDevice* graphics, QObject* parent = nullptr);
    ~SessionController() override;

    void setHostFactory(HostFactory factory) { m_hostFactory = std::move(factory); }
    void start(session::TransportChoice transport, const settings::Settings& settings);
    void stop();
    void showAppDisplay(const QString& package);
    void showDesktopDisplay();
    void setAppDisplayPhoneSize(const QSize& size) { m_appDisplayPhone = size; }
    void setAppDisplayWindowSize(const QSize& size) { m_appDisplayWindow = size; }
    [[nodiscard]] bool showsAppDisplay() const noexcept { return m_appDisplay; }
    [[nodiscard]] bool showsDesktop() const noexcept { return m_appDisplay && m_appPackage.isEmpty(); }
    void forceTouchBackend(std::optional<TouchBackend> backend) noexcept { m_forcedTouch = backend; }
    void setPictureSource(settings::PictureSource source) noexcept { m_pictureSource = source; }
    [[nodiscard]] settings::PictureSource pictureSource() const noexcept { return m_pictureSource; }
    void setHeadless(bool headless) noexcept { m_headless = headless; }
    [[nodiscard]] bool headless() const noexcept { return m_headless; }
    void setTouchMethods(TouchMethodSource* methods) noexcept { m_touchMethods = methods; }
    [[nodiscard]] const QString& extensionTouchProblem() const noexcept { return m_extensionTouchProblem; }
    void setUsbPhone(std::optional<platform::UsbPhone> phone) { m_usbPhone = std::move(phone); }
    [[nodiscard]] TouchBackend touchBackend() const noexcept { return m_touchBackend; }
    [[nodiscard]] bool touchesOverAoa() const noexcept { return m_aoaSink != nullptr && !m_aoaLost; }
    [[nodiscard]] platform::UsbFailure aoaFailure() const noexcept { return m_aoaFailure; }
    [[nodiscard]] bool bulkReady() const noexcept { return m_bulkReady; }
    bool requestAppList(std::uint32_t requestId);
    bool requestAppIcon(std::uint32_t requestId, const QString& package, int sizePx);
    bool requestScreenshot(std::uint32_t requestId, std::uint32_t displayId = 0);
    bool requestStorage(std::uint32_t requestId);
    bool startApp(const QString& package, bool forceStop = false);
    bool startHome();
    bool resizeAppDisplay(const QSize& size);
    bool readPhoneClipboard();
    bool writePhoneClipboard(const QString& text);
    void pressKey(std::uint32_t keycode);
    void moveMouse(int dx, int dy);
    void setMouseButtons(int buttons);
    void setAudioMuted(bool muted);
    void setAudioVolume(float volume);
    void setAudioDelay(std::chrono::milliseconds delay);
    void setAudioTap(media::AudioTap tap);
    void setScreenOff(bool off);
    void wakeScreen();
    void setVideoPriority(protocol::VideoPriority priority);
    void setVideoPriority(settings::PicturePriority priority);
    [[nodiscard]] bool screenOff() const noexcept;
    [[nodiscard]] bool phoneAwake() const noexcept { return m_phoneAwake; }
    [[nodiscard]] bool phoneDisplayOff() const noexcept { return m_phoneDisplayOff; }
    void setOrientation(protocol::OrientationMode mode);
    void setStatusReports(bool on);
    bool showSystemPanel(protocol::SystemPanelAction action);
    [[nodiscard]] std::uint32_t capabilities() const noexcept { return m_capabilities; }
    [[nodiscard]] bool watchOnly() const noexcept
    {
        return m_phase == session::SessionPhase::Streaming && (m_capabilities & protocol::Welcome::kInput) == 0;
    }
    [[nodiscard]] bool canSwitchToUhid() const noexcept
    {
        return (m_capabilities & protocol::Welcome::kUhid) != 0 && m_touchBackend != TouchBackend::Uhid &&
               !showsAppDisplay() && !m_forcedTouch.has_value();
    }

    [[nodiscard]] session::SessionPhase phase() const noexcept { return m_phase; }
    [[nodiscard]] bool active() const noexcept;
    [[nodiscard]] bool picturePresent() const noexcept { return m_pictureArrived.load(std::memory_order_relaxed); }
    [[nodiscard]] std::size_t controlBacklog() const noexcept;
    [[nodiscard]] std::size_t mergedInputs() const noexcept;
    [[nodiscard]] bool restartQueued() const noexcept { return m_restartTransport.has_value(); }
    [[nodiscard]] std::uint64_t sessionGeneration() const;
    [[nodiscard]] const std::shared_ptr<render::FrameSlot>& frames() const noexcept { return m_frames; }
    [[nodiscard]] const std::shared_ptr<render::FrameSlot>& benchFrames() const noexcept { return m_benchFrames; }
    void setBenchFed(bool fed) noexcept { m_benchFed.store(fed, std::memory_order_relaxed); }
    [[nodiscard]] const std::shared_ptr<media::FrameSnapshots>& snapshots() const noexcept { return m_snapshots; }
    [[nodiscard]] const std::shared_ptr<ControlChannel>& channel() const noexcept { return m_channel; }
    [[nodiscard]] SessionMetrics& metrics() noexcept { return m_metrics; }
    [[nodiscard]] media::AudioStats audioStats() const;

    [[nodiscard]] bool canMeasureLatency() const noexcept;
    bool startLatencyTest();
    void stopLatencyTest();
    [[nodiscard]] const std::optional<LatencyProgress>& latencyTest() const noexcept { return m_latency; }
    void setRecorder(std::shared_ptr<record::Recorder> recorder);
    [[nodiscard]] std::weak_ptr<record::Recorder> recording() const;
    void setShowTouches(bool on);

signals:
    void stateChanged(const gs::session::SessionState& state);
    void transportUsed(gs::session::TransportKind kind);
    void welcomed(const QString& manufacturer, const QString& model, int androidSdk,
                  gs::protocol::AudioStatus audio);
    void screenDescribed(const QSize& size, double refreshHz, int rotation);
    void displaysDescribed(const QVariantList& displays);
    void codecsDescribed(const QStringList& codecs);
    void encodersDescribed(const QVariantList& encoders);
    void refused(gs::protocol::NoticeTopic topic, gs::protocol::ErrorCode code, const QString& message);
    void audioUnavailable(gs::protocol::AudioStatus status);
    void audioChannelUnavailable(const QString& reason);
    void audioChannelOpened();
    void bulkChannelUnavailable(const QString& reason);
    void thumbnailed(const QImage& image);
    void foregroundAppChanged(const QString& package, const QString& activity, bool game);
    void latencyTestChanged();
    void bulkChanged(bool ready);
    void appsListed(std::uint32_t requestId, const std::vector<gs::protocol::AppEntry>& apps);
    void appIconArrived(std::uint32_t requestId, const QString& package, const QByteArray& png);
    void screenshotArrived(std::uint32_t requestId, const QImage& image);
    void storageArrived(std::uint32_t requestId, const std::vector<gs::protocol::StorageVolume>& volumes);
    void bulkRequestFailed(std::uint32_t requestId, gs::protocol::ErrorCode code, const QString& message);
    void touchUnavailable();
    void inputRefused(const QString& problem);
    void phoneClipboardRead(bool ok, const QString& text);
    void clipboardCutShort(qsizetype kept, qsizetype whole);
    void deviceStatusArrived(const gs::protocol::DeviceStatus& status);
    void screenStateChanged();
    void screenAsleepRefused();
    void padLinkChanged();
    void uhidOutput(quint16 id, const QByteArray& data);
    void uhidStatus(quint16 id, int state, int vibration);
    void systemPanelFailed(bool unsupported);
    void restarted();
    void pictureArrived();
    void videoRestarting();
    void videoDownsized(quint16 fromLongSide, quint16 toLongSide, bool encoderFailed);

private:
    class Bridge;

    static constexpr qsizetype kClipboardLimit = 262'000;
    static constexpr std::chrono::seconds kLatencyTestLimit{60};
    static constexpr std::chrono::milliseconds kLatencyPollInterval{100};
    static constexpr std::uint16_t kStatusPeriodMs = 2000;
    static constexpr std::uint16_t kControlOnlyMaxSize = 320;
    static constexpr std::uint16_t kControlOnlyMaxFps = 1;
    static constexpr std::uint32_t kControlOnlyBitrate = 200'000;

    [[nodiscard]] std::shared_ptr<LatencyMeter> meter() const;
    void pollLatency();
    void endLatencyTest();
    void refuseLatencyTest();
    void sendShowTouches(bool on);

    void computerClipboardChanged();
    void deviceClipboardChanged(const QString& text);
    [[nodiscard]] bool clipboardOpen() const noexcept;
    bool shareClipboard(const QString& text);
    void clipboardCut(qsizetype kept, qsizetype whole);
    void endClipboardReads();
    void applyScreen();
    void applyWake();
    void applyOrientation();
    void applyLaunch();
    void applyMouse();
    void applyShowTouches();
    void sendScreen();
    void sendOrientation();
    void applyStatus();
    void sendStatus();
    void screenStateReported(bool awake, bool displayOff);
    void autoScreenOff();

    const adb::AdbClient m_adb;
    const QString m_serial;
    const std::shared_ptr<const session::ServerPackage> m_package;
    const render::GraphicsDevice* const m_graphics;
    const std::shared_ptr<render::FrameSlot> m_frames = std::make_shared<render::FrameSlot>();
    const std::shared_ptr<render::FrameSlot> m_benchFrames = std::make_shared<render::FrameSlot>();
    std::atomic<bool> m_benchFed{false};
    std::atomic<bool> m_pictureArrived{false};
    const std::shared_ptr<media::FrameSnapshots> m_snapshots;
    SessionMetrics m_metrics;
    session::SessionPhase m_phase = session::SessionPhase::Idle;
    std::uint32_t m_capabilities = 0;
    bool m_clipboardShared = false;
    QString m_sharedClipboard;
    std::uint32_t m_clipboardSequence = 0;
    bool m_clipboardAsked = false;
    int m_clipboardReads = 0;
    bool m_screenOff = false;
    bool m_phoneAwake = true;
    bool m_phoneDisplayOff = false;
    bool m_wakePending = false;
    std::atomic<bool> m_autoScreenOff{false};
    std::atomic<bool> m_autoScreenOffPending{false};
    bool m_mouseReady = false;
    std::uint8_t m_mouseButtons = 0;
    protocol::OrientationMode m_orientation = protocol::OrientationMode::Follow;
    protocol::VideoPriority m_videoPriority = protocol::VideoPriority::Balanced;
    bool m_statusReports = false;
    QString m_appPackage;
    bool m_appDisplay = false;
    QSize m_appDisplayPhone;
    QSize m_appDisplayWindow;
    bool m_launchPending = false;
    bool m_desktopPending = false;
    bool m_bulkReady = false;
    void releaseSession();
    void startQueued();

    const std::shared_ptr<ControlChannel> m_channel = std::make_shared<ControlChannel>();
    mutable std::mutex m_meterMutex;
    std::shared_ptr<LatencyMeter> m_meter;
    bool m_showTouches = false;
    mutable std::mutex m_recorderMutex;
    std::shared_ptr<record::Recorder> m_recorder;
    std::optional<LatencyProgress> m_latency;
    QTimer m_latencyPoll;
    std::chrono::steady_clock::time_point m_latencyDeadline;
    std::unique_ptr<Bridge> m_bridge;
    std::unique_ptr<session::Session> m_session;
    std::optional<session::TransportChoice> m_restartTransport;
    std::optional<settings::Settings> m_restartSettings;
    std::unique_ptr<SessionControlSink> m_controlSink;
    ControlSink& touchSink();
    ControlSink& aoaSink();
    ControlSink* extensionSink(const std::string& key);
    void extensionTouchFailed();
    void noteTouch(std::uint32_t phone);
    void aoaChanged(AoaState state);
    void updatePadLink();
    std::uint32_t m_padEpoch = 0;

    std::optional<TouchBackend> m_forcedTouch;
    TouchBackend m_touchBackend = TouchBackend::Injection;
    settings::PictureSource m_pictureSource = settings::PictureSource::Phone;
    bool m_headless = false;
    std::unique_ptr<NoTouchSink> m_noTouch;
    bool m_touchNoted = false;
    bool m_touchMissing = false;
    std::unique_ptr<SessionUhidWire> m_uhidWire;
    std::unique_ptr<UhidTouchSink> m_uhidSink;
    std::optional<platform::UsbPhone> m_usbPhone;
    platform::UsbFailure m_aoaFailure = platform::UsbFailure::None;
    bool m_aoaLost = false;
    std::unique_ptr<AoaPort> m_aoaPort;
    std::unique_ptr<AoaTouchSink> m_aoaSink;
    TouchMethodSource* m_touchMethods = nullptr;
    std::unique_ptr<ExtensionTouch> m_extensionTouch;
    QString m_extensionTouchTitle;
    QString m_extensionTouchProblem;
    HostFactory m_hostFactory;
};

}
