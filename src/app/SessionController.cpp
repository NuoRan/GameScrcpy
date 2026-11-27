#include "SessionController.h"

#include "AppDisplay.h"
#include "UhidMouse.h"

#include <gs/base/BuildInfo.h>
#include <gs/base/Reaper.h>
#include <gs/media/AudioPlayer.h>
#include <gs/media/LumaSampler.h>
#include <gs/media/Thumbnailer.h>
#include <gs/media/VideoDecoder.h>
#include <gs/record/MediaFile.h>
#include <gs/record/Recorder.h>
#include <gs/render/GraphicsDevice.h>

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMetaObject>
#include <QScreen>
#include <QtLogging>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <utility>
#include <variant>
#include <vector>

namespace gs::app {

namespace {

constexpr std::uint32_t kKeyWake = 224;

std::int64_t steadyMicros() noexcept
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool sameRecorder(const std::weak_ptr<record::Recorder>& primed, const std::shared_ptr<record::Recorder>& recorder)
{
    return !primed.owner_before(recorder) && !recorder.owner_before(primed);
}

TouchBackend backendOf(settings::TouchMethod method) noexcept
{
    switch (method) {
    case settings::TouchMethod::Uhid:
        return TouchBackend::Uhid;
    case settings::TouchMethod::Aoa:
        return TouchBackend::Aoa;
    case settings::TouchMethod::None:
        return TouchBackend::None;
    case settings::TouchMethod::Inject:
        break;
    }
    return TouchBackend::Injection;
}

protocol::VideoPriority priorityOf(settings::PicturePriority priority) noexcept
{
    switch (priority) {
    case settings::PicturePriority::Quality:
        return protocol::VideoPriority::Quality;
    case settings::PicturePriority::Latency:
        return protocol::VideoPriority::Latency;
    case settings::PicturePriority::Balanced:
        break;
    }
    return protocol::VideoPriority::Balanced;
}

QSize primaryScreenPixels()
{
    const QScreen* screen = QGuiApplication::primaryScreen();
    if (screen == nullptr) {
        return {0, 0};
    }
    const QSize size = screen->size();
    const qreal ratio = screen->devicePixelRatio();
    return QSize(static_cast<int>(std::lround(size.width() * ratio)),
                 static_cast<int>(std::lround(size.height() * ratio)));
}

}

class SessionController::Bridge final : public session::SessionListener, private media::FrameSink
{
public:
    explicit Bridge(SessionController& controller) : m_controller(controller) {}

    void detach()
    {
        const std::lock_guard gate(m_gate);
        m_attached = false;
    }

    void nextGeneration() noexcept
    {
        m_generation.fetch_add(1, std::memory_order_acq_rel);
    }

    [[nodiscard]] std::uint64_t generation() const noexcept
    {
        return m_generation.load(std::memory_order_acquire);
    }

    void setAudioMuted(bool muted) noexcept { m_audio.setMuted(muted); }
    void setAudioVolume(float volume) noexcept { m_audio.setVolume(volume); }
    void setAudioDelay(std::chrono::milliseconds delay) noexcept { m_audio.setDelay(delay); }
    void setAudioTap(media::AudioTap tap) { m_audio.setTap(std::move(tap)); }

    void onVideoOpened() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        const render::GraphicsDevice* graphics = m_controller.m_graphics;
        m_decoder = std::make_unique<media::VideoDecoder>(graphics != nullptr ? graphics->device() : nullptr);
        m_thumbnailer = std::make_unique<media::Thumbnailer>(graphics != nullptr ? graphics->device() : nullptr);
        m_awaitingKeyFrame = false;
    }

    void onVideoClosed() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        m_controller.m_snapshots->forget();
        m_previous = media::VideoFrame();
        m_sampler.reset();
        m_thumbnailer.reset();
        m_decoder.reset();
        m_videoHead.clear();
        m_awaitingKeyFrame = false;
    }

    void onVideoPacket(const protocol::MediaPacket& packet) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        if (packet.header.repeated) {
            m_controller.m_metrics.videoRepeated();
            if (!m_awaitingKeyFrame) {
                m_controller.m_snapshots->offerUnchanged(packet.header.ptsUs, packet.header.session);
                m_controller.m_snapshots->poll();
            }
            return;
        }
        keep(packet, protocol::MediaChannel::Video, m_videoHead, m_videoPrimed);
        if (const auto* info = std::get_if<protocol::VideoSessionInfo>(&packet.session)) {
            const TouchCrop crop{.displayWidth = info->displayWidth,
                                 .displayHeight = info->displayHeight,
                                 .x = info->cropX,
                                 .y = info->cropY,
                                 .width = info->cropWidth,
                                 .height = info->cropHeight};
            if (UhidTouchSink* uhid = m_controller.m_uhidSink.get()) {
                uhid->setVideo(packet.header.session, info->rotation, crop);
            }
            if (AoaTouchSink* aoa = m_controller.m_aoaSink.get()) {
                aoa->setVideo(packet.header.session, info->rotation, crop);
            }
            if (ExtensionTouch* extension = m_controller.m_extensionTouch.get()) {
                extension->setVideo(packet.header.session, info->rotation, crop);
            }
            m_controller.m_channel->setVideo(packet.header.session, info->frameWidth, info->frameHeight);
            const int displayLong = std::max(info->displayWidth, info->displayHeight);
            m_frameScale = displayLong > 0
                               ? static_cast<double>(std::max(info->frameWidth, info->frameHeight)) / displayLong
                               : 1.0;
            if (m_controller.showsAppDisplay()) {
                qInfo("independent display of %s: video session %u sends %ux%u of a %ux%u display at rotation %u",
                      qUtf8Printable(m_controller.m_serial), static_cast<unsigned>(packet.header.session),
                      static_cast<unsigned>(info->frameWidth), static_cast<unsigned>(info->frameHeight),
                      static_cast<unsigned>(info->displayWidth), static_cast<unsigned>(info->displayHeight),
                      static_cast<unsigned>(info->rotation));
            }
        }
        if (m_awaitingKeyFrame && packet.header.kind == protocol::MediaKind::Frame && !packet.header.keyFrame) {
            return;
        }
        const std::int64_t receivedUs = steadyMicros();
        const auto pushed = m_decoder->push(packet, *this);
        if (packet.header.kind == protocol::MediaKind::Frame) {
            m_controller.m_metrics.videoFrame(packet.header.size, packet.header.ptsUs, packet.header.encodeDelayUs,
                                              receivedUs, steadyMicros() - receivedUs);
            m_controller.m_metrics.decoderHolds(m_decoder->heldFrames());
        }
        if (pushed) {
            if (m_awaitingKeyFrame && packet.header.keyFrame) {
                m_awaitingKeyFrame = false;
            }
        } else {
            if (!m_awaitingKeyFrame) {
                m_awaitingKeyFrame = true;
                qWarning("video of %s: %s", qUtf8Printable(m_controller.m_serial), pushed.error().message.c_str());
            }
            m_controller.m_session->needKeyFrame();
        }
    }

    void onVideoStall(const session::VideoStall& stall) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        m_controller.m_metrics.videoStall(stall);
    }

    void onHeartbeat(const session::Heartbeat& heartbeat) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        m_controller.m_metrics.heartbeat(heartbeat);
    }

    [[nodiscard]] media::AudioStats audioStats() const { return m_audio.stats(); }

    void onAudioPacket(const protocol::MediaPacket& packet) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        keep(packet, protocol::MediaChannel::Audio, m_audioHead, m_audioPrimed);
        if (const auto pushed = m_audio.push(packet); !pushed && m_audioWorking) {
            m_audioWorking = false;
            qWarning("audio of %s: %s", qUtf8Printable(m_controller.m_serial), pushed.error().c_str());
        }
    }

    void onAudioLost(std::uint32_t packets) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        m_controller.m_metrics.audioLost(packets);
    }

    void onAudioOpened() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        QMetaObject::invokeMethod(
            &m_controller, [controller = &m_controller] { emit controller->audioChannelOpened(); },
            Qt::QueuedConnection);
    }

    void onAudioUnavailable(std::string_view reason) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        const QString detail = QString::fromUtf8(reason.data(), static_cast<qsizetype>(reason.size()));
        QMetaObject::invokeMethod(
            &m_controller,
            [controller = &m_controller, detail] { emit controller->audioChannelUnavailable(detail); },
            Qt::QueuedConnection);
    }

    void onBulkUnavailable(std::string_view reason) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        const QString detail = QString::fromUtf8(reason.data(), static_cast<qsizetype>(reason.size()));
        QMetaObject::invokeMethod(
            &m_controller,
            [controller = &m_controller, detail] { emit controller->bulkChannelUnavailable(detail); },
            Qt::QueuedConnection);
    }

    void onAudioClosed() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        m_audio.close();
        m_audioWorking = true;
        m_audioHead.clear();
    }

    void onBulkOpened() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        bulkChanged(true);
    }

    void onBulkClosed() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        bulkChanged(false);
    }

    void onStateChanged(const session::SessionState& state) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        if (state.phase == session::SessionPhase::Streaming) {
            m_controller.m_autoScreenOffPending.store(m_controller.m_autoScreenOff.load(std::memory_order_relaxed),
                                                     std::memory_order_release);
        }
        if (UhidTouchSink* uhid = m_controller.m_uhidSink.get()) {
            uhid->phaseChanged(state.phase);
            if (uhid->createRefused()) {
                m_controller.m_touchMissing = true;
            }
        }
        if (AoaTouchSink* aoa = m_controller.m_aoaSink.get()) {
            aoa->phaseChanged(state.phase);
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, state, generation = generation()] {
            if (controller->m_bridge->generation() != generation) {
                return;
            }
            if (state.phase == session::SessionPhase::Streaming &&
                controller->m_phase != session::SessionPhase::Streaming) {
                ++controller->m_padEpoch;
            }
            controller->m_phase = state.phase;
            controller->updatePadLink();
            if (state.phase == session::SessionPhase::Streaming) {
                controller->applyWake();
                controller->applyScreen();
                controller->applyOrientation();
                controller->applyStatus();
                controller->applyLaunch();
                controller->applyMouse();
                controller->applyShowTouches();
            } else {
                controller->m_mouseReady = false;
                controller->stopLatencyTest();
                controller->endClipboardReads();
            }
            emit controller->stateChanged(state);
            if (state.phase == session::SessionPhase::Streaming && std::exchange(controller->m_touchMissing, false)) {
                emit controller->touchUnavailable();
            }
            if (!controller->active() && controller->m_restartTransport.has_value()) {
                controller->startQueued();
            }
        }, Qt::QueuedConnection);
    }

    void onTransport(session::TransportKind kind) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, kind, generation = generation()] {
            if (controller->m_bridge->generation() != generation) {
                return;
            }
            emit controller->transportUsed(kind);
        }, Qt::QueuedConnection);
    }

    void onWelcome(const protocol::Welcome& welcome) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        if (UhidTouchSink* uhid = m_controller.m_uhidSink.get()) {
            uhid->welcomed(welcome.capabilities);
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, phone = welcome.capabilities] {
                controller->noteTouch(phone);
            }, Qt::QueuedConnection);
        }
        if (!welcome.displays.empty()) {
            m_controller.m_channel->setRefreshHz(welcome.displays.front().refreshMilliHz / 1000.0);
            m_densityDpi.store(welcome.displays.front().densityDpi, std::memory_order_relaxed);
            describe(welcome.displays.front());
        }
        QVariantList displays;
        for (const protocol::Display& display : welcome.displays) {
            displays.append(QVariantMap{{QStringLiteral("id"), display.displayId},
                                        {QStringLiteral("width"), display.width},
                                        {QStringLiteral("height"), display.height},
                                        {QStringLiteral("rotation"), display.rotation},
                                        {QStringLiteral("densityDpi"), display.densityDpi},
                                        {QStringLiteral("refreshHz"), display.refreshMilliHz / 1000.0}});
        }
        QStringList codecs;
        QVariantList encoders;
        for (const protocol::VideoCodec codec : {protocol::VideoCodec::H264, protocol::VideoCodec::H265,
                                                 protocol::VideoCodec::Av1}) {
            if (std::ranges::any_of(welcome.encoders, [codec](const protocol::Encoder& encoder) {
                    return encoder.codec == codec;
                })) {
                codecs.append(codecName(codec));
            }
        }
        for (const protocol::Encoder& encoder : welcome.encoders) {
            encoders.append(QVariantMap{{QStringLiteral("name"), QString::fromStdString(encoder.name)},
                                        {QStringLiteral("codec"), codecName(encoder.codec)},
                                        {QStringLiteral("hardware"), encoder.hardware}});
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller,
                                                  manufacturer = QString::fromStdString(welcome.manufacturer),
                                                  model = QString::fromStdString(welcome.model),
                                                  sdkInt = welcome.sdkInt,
                                                  audio = welcome.audioStatus, capabilities = welcome.capabilities,
                                                  resumed = welcome.resumed, codecs, encoders, displays,
                                                  generation = generation()] {
            if (controller->m_bridge->generation() != generation) {
                return;
            }
            controller->m_capabilities = capabilities;
            controller->m_channel->setInputAllowed((capabilities & protocol::Welcome::kInput) != 0);
            controller->updatePadLink();
            controller->m_clipboardShared =
                (capabilities & protocol::Welcome::kClipboard) != 0 && !controller->showsAppDisplay();
            controller->m_clipboardAsked = false;
            controller->m_launchPending = controller->m_launchPending || (controller->showsAppDisplay() && !resumed);
            controller->m_desktopPending =
                controller->m_desktopPending || (controller->showsDesktop() && !resumed);
            emit controller->welcomed(manufacturer, model, sdkInt, audio);
            emit controller->codecsDescribed(codecs);
            emit controller->encodersDescribed(encoders);
            emit controller->displaysDescribed(displays);
            if (audio != protocol::AudioStatus::Available) {
                emit controller->audioUnavailable(audio);
            }
        }, Qt::QueuedConnection);
    }

    void onMessage(const protocol::ToClientMessage& message) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        if (const auto* display = std::get_if<protocol::DisplayChanged>(&message)) {
            if (display->display.displayId != 0 || m_controller.showsAppDisplay()) {
                return;
            }
            m_controller.m_channel->setRefreshHz(display->display.refreshMilliHz / 1000.0);
            m_densityDpi.store(display->display.densityDpi, std::memory_order_relaxed);
            describe(display->display);
            return;
        }
        if (const auto* clip = std::get_if<protocol::ClipboardChanged>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller,
                                                      text = QString::fromStdString(clip->text)] {
                controller->deviceClipboardChanged(text);
            }, Qt::QueuedConnection);
            return;
        }
        if (const auto* app = std::get_if<protocol::ForegroundAppChanged>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller,
                                                      package = QString::fromStdString(app->package),
                                                      activity = QString::fromStdString(app->activity),
                                                      game = app->game] {
                emit controller->foregroundAppChanged(package, activity, game);
            }, Qt::QueuedConnection);
            return;
        }
        if (const auto* status = std::get_if<protocol::DeviceStatus>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, reported = *status] {
                if (controller->m_statusReports) {
                    emit controller->deviceStatusArrived(reported);
                }
            }, Qt::QueuedConnection);
            return;
        }
        if (const auto* screen = std::get_if<protocol::ScreenState>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, awake = screen->awake,
                                                      displayOff = screen->displayOff] {
                controller->screenStateReported(awake, displayOff);
            }, Qt::QueuedConnection);
            return;
        }
        if (const auto* output = std::get_if<protocol::UhidOutput>(&message)) {
            QMetaObject::invokeMethod(
                &m_controller,
                [controller = &m_controller, id = output->id,
                 data = QByteArray(reinterpret_cast<const char*>(output->data.data()),
                                   static_cast<qsizetype>(output->data.size()))] { emit controller->uhidOutput(id, data); },
                Qt::QueuedConnection);
            return;
        }
        if (const auto* status = std::get_if<protocol::UhidStatus>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, id = status->id,
                                                      state = status->state, vibration = status->vibration] {
                emit controller->uhidStatus(id, state, vibration);
            }, Qt::QueuedConnection);
            return;
        }
        if (bulkReply(message)) {
            return;
        }
        const auto* notice = std::get_if<protocol::Notice>(&message);
        if (notice == nullptr) {
            return;
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, level = notice->level, code = notice->code,
                                                  topic = notice->topic,
                                                  text = QString::fromStdString(notice->message)] {
            const std::string_view name = protocol::enumName(code);
            const std::string_view about = protocol::enumName(topic);
            if (level == protocol::NoticeLevel::Info) {
                qInfo("the phone %s says: %s (%.*s, %.*s)", qUtf8Printable(controller->m_serial), qUtf8Printable(text),
                      static_cast<int>(name.size()), name.data(), static_cast<int>(about.size()), about.data());
            } else {
                qWarning("the phone %s says: %s (%.*s, %.*s)", qUtf8Printable(controller->m_serial),
                         qUtf8Printable(text), static_cast<int>(name.size()), name.data(),
                         static_cast<int>(about.size()), about.data());
            }
            emit controller->refused(topic, code, text);
        }, Qt::QueuedConnection);
    }

private:
    void keep(const protocol::MediaPacket& packet, protocol::MediaChannel channel, record::MediaHead& head,
              std::weak_ptr<record::Recorder>& primed)
    {
        const std::weak_ptr<record::Recorder> watching = m_controller.recording();
        std::shared_ptr<record::Recorder> recorder = watching.lock();
        if (recorder != nullptr && !sameRecorder(primed, recorder)) {
            primed = recorder;
            if (packet.header.kind != protocol::MediaKind::Session) {
                for (const protocol::MediaPacket& earlier : head.packets(channel)) {
                    if (channel == protocol::MediaChannel::Video) {
                        recorder->video(earlier);
                    } else {
                        recorder->audio(earlier);
                    }
                }
            }
        }
        head.see(packet);
        if (recorder == nullptr) {
            return;
        }
        if (channel == protocol::MediaChannel::Video) {
            recorder->video(packet);
            if (recorder->takeKeyFrameRequest()) {
                m_controller.m_session->send(protocol::RequestKeyFrame{});
            }
        } else {
            recorder->audio(packet);
        }
    }

    bool bulkReply(const protocol::ToClientMessage& message)
    {
        if (const auto* list = std::get_if<protocol::AppList>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, requestId = list->requestId,
                                                      apps = list->apps] {
                emit controller->appsListed(requestId, apps);
            }, Qt::QueuedConnection);
            return true;
        }
        if (const auto* icon = std::get_if<protocol::AppIcon>(&message)) {
            QMetaObject::invokeMethod(
                &m_controller,
                [controller = &m_controller, requestId = icon->requestId, package = QString::fromStdString(icon->package),
                 png = QByteArray(reinterpret_cast<const char*>(icon->png.data()),
                                  static_cast<qsizetype>(icon->png.size()))] {
                    emit controller->appIconArrived(requestId, package, png);
                },
                Qt::QueuedConnection);
            return true;
        }
        if (const auto* screenshot = std::get_if<protocol::Screenshot>(&message)) {
            decodeScreenshot(*screenshot);
            return true;
        }
        if (const auto* storage = std::get_if<protocol::Storage>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, requestId = storage->requestId,
                                                      volumes = storage->volumes] {
                emit controller->storageArrived(requestId, volumes);
            }, Qt::QueuedConnection);
            return true;
        }
        if (const auto* failed = std::get_if<protocol::RequestFailed>(&message)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, requestId = failed->requestId,
                                                      code = failed->code,
                                                      text = QString::fromStdString(failed->message)] {
                emit controller->bulkRequestFailed(requestId, code, text);
            }, Qt::QueuedConnection);
            return true;
        }
        return false;
    }

    void decodeScreenshot(const protocol::Screenshot& screenshot)
    {
        QImage image = QImage::fromData(
            QByteArrayView(screenshot.data.data(), static_cast<qsizetype>(screenshot.data.size())), "PNG");
        if (image.isNull()) {
            qWarning("screenshot %u of %s: %lld bytes that do not decode as PNG", screenshot.requestId,
                     qUtf8Printable(m_controller.m_serial), static_cast<long long>(screenshot.data.size()));
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, requestId = screenshot.requestId] {
                emit controller->bulkRequestFailed(requestId, protocol::ErrorCode::InternalError,
                                                   QStringLiteral("the screenshot does not decode as PNG"));
            }, Qt::QueuedConnection);
            return;
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, requestId = screenshot.requestId,
                                                  image = std::move(image)] {
            emit controller->screenshotArrived(requestId, image);
        }, Qt::QueuedConnection);
    }

    void bulkChanged(bool ready)
    {
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, ready] {
            controller->m_bulkReady = ready;
            emit controller->bulkChanged(ready);
        }, Qt::QueuedConnection);
    }

    void onRestarted() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller] { emit controller->restarted(); },
                                  Qt::QueuedConnection);
    }

    void onVideoRestarting() override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller] { emit controller->videoRestarting(); },
                                  Qt::QueuedConnection);
    }

    void onVideoDownsized(const session::VideoDownsize& downsize) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        QMetaObject::invokeMethod(
            &m_controller,
            [controller = &m_controller, from = downsize.fromLongSide, to = downsize.toLongSide,
             encoderFailed = downsize.cause == session::VideoDownsizeCause::EncoderFailure] {
                emit controller->videoDownsized(from, to, encoderFailed);
            },
            Qt::QueuedConnection);
    }

    void onFrame(media::VideoFrame frame) override
    {
        const std::lock_guard gate(m_gate);
        if (!m_attached) {
            return;
        }
        m_controller.m_snapshots->offer(frame);
        m_controller.m_snapshots->poll();
        if (auto thumbnail = m_thumbnailer->collect()) {
            QImage image(thumbnail->width, thumbnail->height, QImage::Format_RGB32);
            for (int y = 0; y < thumbnail->height; ++y) {
                std::memcpy(image.scanLine(y), thumbnail->pixels.data() + std::ptrdiff_t(y) * thumbnail->width,
                            std::size_t(thumbnail->width) * sizeof(std::uint32_t));
            }
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller, image = std::move(image)] {
                emit controller->thumbnailed(image);
            }, Qt::QueuedConnection);
        }
        const auto now = std::chrono::steady_clock::now();
        if (now >= m_nextThumbnail) {
            m_nextThumbnail = now + kThumbnailInterval;
            m_thumbnailer->request(frame, kThumbnailLongSide);
        }
        if (const std::shared_ptr<LatencyMeter> meter = m_controller.meter()) {
            measure(*meter, frame);
        } else if (m_previous) {
            m_previous = media::VideoFrame();
            m_sampler.reset();
        }
        if (m_controller.m_benchFed.load(std::memory_order_relaxed)) {
            m_controller.m_benchFrames->put(frame.share());
        }
        if (!m_controller.m_pictureArrived.exchange(true, std::memory_order_relaxed)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller] { emit controller->pictureArrived(); },
                                      Qt::QueuedConnection);
        }
        m_controller.m_frames->put(std::move(frame));
        if (m_controller.m_autoScreenOffPending.exchange(false, std::memory_order_acq_rel)) {
            QMetaObject::invokeMethod(&m_controller, [controller = &m_controller] { controller->autoScreenOff(); },
                                      Qt::QueuedConnection);
        }
    }

    void measure(LatencyMeter& meter, const media::VideoFrame& frame)
    {
        const std::int64_t nowUs = steadyMicros();
        const int density = m_densityDpi.load(std::memory_order_relaxed);
        const double pixelsPerDp = (density > 0 ? density : kAssumedDensityDpi) / 160.0 * m_frameScale;
        const LatencyMeter::Plan plan = meter.plan(frame.width(), frame.height(), pixelsPerDp, nowUs);
        if (!plan.empty()) {
            if (!m_sampler) {
                const render::GraphicsDevice* graphics = m_controller.m_graphics;
                m_sampler = std::make_unique<media::LumaSampler>(graphics != nullptr ? graphics->device() : nullptr);
            }
            std::vector<media::LumaReading> fresh;
            if (!plan.freshSpots.empty() && m_previous) {
                if (auto read = m_sampler->read(m_previous, plan.freshSpots)) {
                    fresh = std::move(*read);
                }
            }
            std::vector<media::LumaReading> watched;
            if (!plan.watchedSpots.empty()) {
                if (auto read = m_sampler->read(frame, plan.watchedSpots)) {
                    watched = std::move(*read);
                }
            }
            meter.observe(plan, fresh, watched, frame.ptsUs(), nowUs);
        }
        m_previous = frame.share();
    }

    void describe(const protocol::Display& display)
    {
        QMetaObject::invokeMethod(&m_controller, [controller = &m_controller,
                                                  size = QSize(display.width, display.height),
                                                  refreshHz = display.refreshMilliHz / 1000.0,
                                                  rotation = static_cast<int>(display.rotation)] {
            emit controller->screenDescribed(size, refreshHz, rotation);
        }, Qt::QueuedConnection);
    }

    static QString codecName(protocol::VideoCodec codec)
    {
        switch (codec) {
        case protocol::VideoCodec::H264:
            return QStringLiteral("H.264");
        case protocol::VideoCodec::H265:
            return QStringLiteral("H.265");
        case protocol::VideoCodec::Av1:
            return QStringLiteral("AV1");
        }
        return {};
    }

    static constexpr int kThumbnailLongSide = 160;
    static constexpr std::chrono::milliseconds kThumbnailInterval{500};
    static constexpr int kAssumedDensityDpi = 420;

    SessionController& m_controller;
    std::recursive_mutex m_gate;
    std::atomic<std::uint64_t> m_generation{0};
    bool m_attached = true;
    std::unique_ptr<media::VideoDecoder> m_decoder;
    std::unique_ptr<media::Thumbnailer> m_thumbnailer;
    std::unique_ptr<media::LumaSampler> m_sampler;
    media::VideoFrame m_previous;
    double m_frameScale = 1.0;
    std::atomic<int> m_densityDpi{0};
    std::chrono::steady_clock::time_point m_nextThumbnail;
    bool m_awaitingKeyFrame = false;
    media::AudioPlayer m_audio;
    bool m_audioWorking = true;
    record::MediaHead m_videoHead;
    record::MediaHead m_audioHead;
    std::weak_ptr<record::Recorder> m_videoPrimed;
    std::weak_ptr<record::Recorder> m_audioPrimed;
};

SessionController::SessionController(adb::AdbClient adb, QString serial,
                                     std::shared_ptr<const session::ServerPackage> package,
                                     const render::GraphicsDevice* graphics, QObject* parent)
    : QObject(parent), m_adb(adb), m_serial(std::move(serial)), m_package(std::move(package)), m_graphics(graphics),
      m_snapshots(std::make_shared<media::FrameSnapshots>(graphics != nullptr ? graphics->device() : nullptr)),
      m_bridge(std::make_unique<Bridge>(*this))
{
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &SessionController::computerClipboardChanged);
    m_latencyPoll.setInterval(kLatencyPollInterval); // source-rule-allow R9: the latency test pings at a fixed rate to show a live average
    connect(&m_latencyPoll, &QTimer::timeout, this, &SessionController::pollLatency);
    connect(this, &SessionController::refused, this,
            [this](protocol::NoticeTopic topic, protocol::ErrorCode code, const QString&) {
        if (topic == protocol::NoticeTopic::ShowTouches) {
            refuseLatencyTest();
            return;
        }
        if (topic == protocol::NoticeTopic::SystemPanel) {
            emit systemPanelFailed(code == protocol::ErrorCode::UnsupportedAndroid);
        }
    });
}

void SessionController::computerClipboardChanged()
{
    if (!clipboardOpen()) {
        return;
    }
    const QString text = QGuiApplication::clipboard()->text();
    if (text.isEmpty() || text == m_sharedClipboard) {
        return;
    }
    shareClipboard(text);
}

void SessionController::deviceClipboardChanged(const QString& text)
{
    if (showsAppDisplay()) {
        return;
    }
    const bool known = text == m_sharedClipboard;
    m_sharedClipboard = text;
    if (std::exchange(m_clipboardAsked, false)) {
        if (std::exchange(m_clipboardReads, 0) > 0) {
            emit phoneClipboardRead(true, text);
        }
        return;
    }
    if (!known) {
        QGuiApplication::clipboard()->setText(text);
    }
}

bool SessionController::clipboardOpen() const noexcept
{
    return m_session && m_clipboardShared && m_phase == session::SessionPhase::Streaming;
}

void SessionController::clipboardCut(qsizetype kept, qsizetype whole)
{
    emit clipboardCutShort(kept, whole);
}

bool SessionController::shareClipboard(const QString& text)
{
    QByteArray utf8 = text.toUtf8();
    if (utf8.size() > kClipboardLimit) {
        qsizetype end = kClipboardLimit;
        while (end > 0 && (static_cast<unsigned char>(utf8[end]) & 0xC0) == 0x80) {
            --end;
        }
        qWarning("the clipboard of %lld bytes is cut to %lld for %s", static_cast<long long>(utf8.size()),
                 static_cast<long long>(end), qUtf8Printable(m_serial));
        clipboardCut(end, utf8.size());
        utf8.truncate(end);
    }
    m_sharedClipboard = text;
    protocol::SetClipboard set;
    set.sequence = ++m_clipboardSequence;
    set.text = utf8.toStdString();
    return m_session->send(set);
}

bool SessionController::readPhoneClipboard()
{
    if (!clipboardOpen()) {
        return false;
    }
    if (!m_clipboardAsked) {
        protocol::GetClipboard get;
        get.copyKey = protocol::CopyKey::None;
        if (!m_session->send(get)) {
            return false;
        }
        m_clipboardAsked = true;
    }
    ++m_clipboardReads;
    return true;
}

bool SessionController::writePhoneClipboard(const QString& text)
{
    return clipboardOpen() && shareClipboard(text);
}

void SessionController::endClipboardReads()
{
    if (std::exchange(m_clipboardReads, 0) > 0) {
        emit phoneClipboardRead(false, {});
    }
}

SessionController::~SessionController()
{
    m_channel->setTouchObserver({});
    m_frames->setShownListener({});
    if (m_bridge != nullptr) {
        m_bridge->detach();
    }
    releaseSession();
    if (m_bridge != nullptr) {
        base::Reaper::shared().retire(std::move(m_bridge), "the session bridge of the controller");
    }
    setRecorder(nullptr);
}

void SessionController::releaseSession()
{
    m_mouseReady = false;
    endClipboardReads();
    m_clipboardAsked = false;
    m_channel->detach();
    m_bridge->nextGeneration();
    if (m_uhidSink && m_uhidSink->ignoredContacts() > 0) {
        qInfo("%d touches on %s were ignored: the UHID touch screen takes %d fingers at most",
              m_uhidSink->ignoredContacts(), qUtf8Printable(m_serial), kUhidMaxContacts);
    }
    if (m_session != nullptr) {
        m_session->stop();
    }
    m_uhidSink.reset();
    m_uhidWire.reset();
    m_aoaSink.reset();
    m_aoaPort.reset();
    m_extensionTouch.reset();
    m_noTouch.reset();
    m_controlSink.reset();
    if (m_session != nullptr) {
        base::Reaper::shared().retire(std::move(m_session), "the session of the controller");
    }
}

ControlSink* SessionController::extensionSink(const std::string& key)
{
    m_touchNoted = true;
    const QString title = m_touchMethods != nullptr ? m_touchMethods->touchTitle(key) : QString::fromStdString(key);
    m_extensionTouch = m_touchMethods != nullptr
                           ? m_touchMethods->openTouch(key, m_serial.toStdString(), *m_controlSink,
                                                       [this] {
                                                           QMetaObject::invokeMethod(
                                                               this, [this] { extensionTouchFailed(); },
                                                               Qt::QueuedConnection);
                                                       })
                           : nullptr;
    m_extensionTouchTitle = title;
    if (m_extensionTouch == nullptr) {
        qInfo("touch on %s goes through injection: the touch method %s of an extension is not available",
              qUtf8Printable(m_serial), qUtf8Printable(title));
        m_extensionTouchProblem = title;
        m_touchMissing = true;
        return nullptr;
    }
    qInfo("touch on %s goes through the touch method %s of an extension", qUtf8Printable(m_serial),
          qUtf8Printable(title));
    return m_extensionTouch.get();
}

void SessionController::extensionTouchFailed()
{
    if (m_extensionTouch == nullptr || !m_extensionTouch->fellBack() || !m_extensionTouchProblem.isEmpty()) {
        return;
    }
    qInfo("touch on %s goes through injection again: the touch method %s of an extension stopped working",
          qUtf8Printable(m_serial), qUtf8Printable(m_extensionTouchTitle));
    m_extensionTouchProblem = m_extensionTouchTitle;
    updatePadLink();
    emit touchUnavailable();
}

ControlSink& SessionController::touchSink()
{
    if (m_touchBackend == TouchBackend::None) {
        m_noTouch = std::make_unique<NoTouchSink>(*m_controlSink);
        qInfo("touch on %s is off: only keys and text reach the phone", qUtf8Printable(m_serial));
        return *m_noTouch;
    }
    if (m_touchBackend == TouchBackend::Injection) {
        return *m_controlSink;
    }
    if (showsAppDisplay()) {
        if (!std::exchange(m_touchNoted, true)) {
            qInfo("touch on the independent display of %s goes through injection: a UHID or AOA touch screen only "
                  "drives the main display",
                  qUtf8Printable(m_serial));
        }
        return *m_controlSink;
    }
    if (m_touchBackend == TouchBackend::Aoa) {
        return aoaSink();
    }
    m_uhidWire = std::make_unique<SessionUhidWire>(*m_session);
    m_uhidSink = std::make_unique<UhidTouchSink>(*m_controlSink, *m_uhidWire);
    return *m_uhidSink;
}

ControlSink& SessionController::aoaSink()
{
    m_touchNoted = true;
    m_aoaFailure = platform::UsbFailure::NotFound;
    std::unique_ptr<AoaLink> link = m_usbPhone ? openAoaLink(*m_usbPhone, m_aoaFailure) : nullptr;
    if (link == nullptr) {
        qInfo("touch on %s goes through injection: %s", qUtf8Printable(m_serial),
              m_aoaFailure == platform::UsbFailure::NoDriver ? "AOA needs the WinUSB driver for the phone"
              : m_aoaFailure == platform::UsbFailure::Busy   ? "another program holds the phone's USB"
                                                             : "the phone is not on USB for AOA");
        m_touchMissing = true;
        return *m_controlSink;
    }
    m_aoaPort = std::make_unique<AoaPort>(std::move(link), [this](AoaState state) {
        QMetaObject::invokeMethod(this, [this, state] { aoaChanged(state); }, Qt::QueuedConnection);
    });
    m_aoaPort->setFailures([this](std::string_view problem) {
        const QString text = QString::fromStdString(std::string(problem));
        QMetaObject::invokeMethod(this, [this, text] { emit inputRefused(text); }, Qt::QueuedConnection);
    });
    m_aoaSink = std::make_unique<AoaTouchSink>(m_controlSink.get(), *m_aoaPort, AoaDevices{});
    qInfo("touch on %s goes through an AOA touch screen on the USB cable", qUtf8Printable(m_serial));
    return *m_aoaSink;
}

void SessionController::aoaChanged(AoaState state)
{
    if (m_aoaSink == nullptr || m_aoaLost || state == AoaState::Ready || state == AoaState::Starting) {
        return;
    }
    m_aoaLost = true;
    m_aoaFailure = state == AoaState::Gone ? platform::UsbFailure::Gone : platform::UsbFailure::Refused;
    qInfo("touch on %s goes through injection again: %s", qUtf8Printable(m_serial),
          state == AoaState::Gone ? "the USB cable for AOA was unplugged" : "the phone refused the AOA touch screen");
    m_channel->attach(*m_controlSink);
    updatePadLink();
    emit touchUnavailable();
}

void SessionController::updatePadLink()
{
    PadLink link{.route = PadRoute::None, .epoch = m_padEpoch, .reports = true};
    if (m_phase == session::SessionPhase::Streaming && !watchOnly()) {
        if (touchesOverAoa()) {
            link.route = PadRoute::Aoa;
        } else if (m_extensionTouch != nullptr && !m_extensionTouch->fellBack() &&
                   m_extensionTouch->capabilities().gamepad) {
            link.route = PadRoute::External;
        } else if ((m_capabilities & protocol::Welcome::kUhid) != 0 &&
                   (m_capabilities & protocol::Welcome::kUhidGamepad) != 0) {
            link.route = PadRoute::Uhid;
        } else {
            link.route = PadRoute::Missing;
        }
    }
    if (m_channel->setPadLink(link)) {
        emit padLinkChanged();
    }
}

void SessionController::noteTouch(std::uint32_t phone)
{
    if (std::exchange(m_touchNoted, true)) {
        return;
    }
    if ((phone & protocol::Welcome::kUhid) != 0) {
        qInfo("touch on %s goes through a UHID touch screen", qUtf8Printable(m_serial));
    } else {
        qInfo("touch on %s goes through injection: the phone cannot make UHID devices", qUtf8Printable(m_serial));
        m_touchMissing = true;
    }
}

bool SessionController::canMeasureLatency() const noexcept
{
    return m_session && m_phase == session::SessionPhase::Streaming &&
           m_pictureSource == settings::PictureSource::Phone && (m_capabilities & protocol::Welcome::kShowTouches) != 0;
}

std::shared_ptr<LatencyMeter> SessionController::meter() const
{
    const std::scoped_lock lock(m_meterMutex);
    return m_meter;
}

void SessionController::setRecorder(std::shared_ptr<record::Recorder> recorder)
{
    const bool asked = recorder != nullptr;
    std::shared_ptr<record::Recorder> previous;
    {
        const std::scoped_lock lock(m_recorderMutex);
        previous = std::move(m_recorder);
        m_recorder = std::move(recorder);
    }
    if (previous != nullptr && previous != m_recorder) {
        static_cast<void>(previous->stop());
        base::Reaper::shared().retire(
            [held = std::move(previous)]() mutable { held.reset(); }, "the recorder of a session");
    }
    if (asked && m_session && m_phase == session::SessionPhase::Streaming) {
        m_session->send(protocol::RequestKeyFrame{});
    }
}

std::weak_ptr<record::Recorder> SessionController::recording() const
{
    const std::scoped_lock lock(m_recorderMutex);
    return m_recorder;
}

void SessionController::setShowTouches(bool on)
{
    if (on == m_showTouches) {
        return;
    }
    m_showTouches = on;
    if (meter()) {
        return;
    }
    sendShowTouches(on);
}

void SessionController::sendShowTouches(bool on)
{
    if (m_session == nullptr || m_phase != session::SessionPhase::Streaming ||
        (m_capabilities & protocol::Welcome::kShowTouches) == 0) {
        return;
    }
    protocol::SetShowTouches show;
    show.on = on;
    m_session->send(show);
}

bool SessionController::startLatencyTest()
{
    if (meter()) {
        return true;
    }
    if (!canMeasureLatency()) {
        return false;
    }
    auto meter = std::make_shared<LatencyMeter>();
    m_channel->setTouchObserver(
        [meter](const protocol::TouchFrame& frame, std::int64_t sentUs) { meter->touched(frame, sentUs); });
    m_frames->setShownListener([meter](std::int64_t ptsUs, std::int64_t shownUs) { meter->shown(ptsUs, shownUs); });
    {
        const std::scoped_lock lock(m_meterMutex);
        m_meter = meter;
    }
    protocol::SetShowTouches show;
    show.on = true;
    m_session->send(show);
    m_latency = meter->progress();
    m_latencyDeadline = std::chrono::steady_clock::now() + kLatencyTestLimit;
    m_latencyPoll.start();
    qInfo("measuring the real latency of %s with touch dots", qUtf8Printable(m_serial));
    emit latencyTestChanged();
    return true;
}

void SessionController::stopLatencyTest()
{
    if (const std::shared_ptr<LatencyMeter> running = meter()) {
        running->finish();
        endLatencyTest();
    }
}

void SessionController::pollLatency()
{
    const std::shared_ptr<LatencyMeter> running = meter();
    if (!running) {
        m_latencyPoll.stop();
        return;
    }
    if (std::chrono::steady_clock::now() >= m_latencyDeadline) {
        running->finish();
    }
    const LatencyProgress progress = running->progress();
    if (!progress.running) {
        endLatencyTest();
        return;
    }
    if (!m_latency || progress.measured != m_latency->measured || progress.missed != m_latency->missed ||
        progress.slow != m_latency->slow) {
        m_latency = progress;
        emit latencyTestChanged();
    }
}

void SessionController::endLatencyTest()
{
    std::shared_ptr<LatencyMeter> ended;
    {
        const std::scoped_lock lock(m_meterMutex);
        ended = std::exchange(m_meter, nullptr);
    }
    if (!ended) {
        return;
    }
    m_latencyPoll.stop();
    m_channel->setTouchObserver({});
    m_frames->setShownListener({});
    if (m_session && m_phase == session::SessionPhase::Streaming) {
        sendShowTouches(m_showTouches);
    }
    m_latency = ended->progress();
    if (m_latency->result) {
        const LatencyResult& result = *m_latency->result;
        if (result.overRange) {
            qInfo("real latency of %s: over %.1f s, %d of %d presses were slower", qUtf8Printable(m_serial),
                  result.slowAfterMs / 1000.0, result.slow, result.slow + result.samples);
        } else {
            qInfo("real latency of %s: %.1f ms, the median of %d (%.1f to %.1f ms), %d slower than %.1f s",
                  qUtf8Printable(m_serial), result.medianMs, result.samples, result.lowMs, result.highMs, result.slow,
                  result.slowAfterMs / 1000.0);
        }
    } else {
        qInfo("the real latency of %s was not measured: %d seen, %d not seen", qUtf8Printable(m_serial),
              m_latency->measured, m_latency->missed);
    }
    emit latencyTestChanged();
}

void SessionController::refuseLatencyTest()
{
    const std::shared_ptr<LatencyMeter> running = meter();
    if (!running) {
        return;
    }
    qInfo("the real latency of %s cannot be measured: the phone does not allow touch dots", qUtf8Printable(m_serial));
    running->finish();
    endLatencyTest();
    if (m_latency) {
        m_latency->touchesRefused = true;
        emit latencyTestChanged();
    }
}

bool SessionController::active() const noexcept
{
    return m_phase != session::SessionPhase::Idle && m_phase != session::SessionPhase::Stopped &&
           m_phase != session::SessionPhase::Failed;
}

std::size_t SessionController::controlBacklog() const noexcept
{
    return m_session != nullptr ? m_session->controlBacklog() : 0;
}

std::size_t SessionController::mergedInputs() const noexcept
{
    return m_session != nullptr ? m_session->mergedInputs() : 0;
}

std::uint64_t SessionController::sessionGeneration() const
{
    return m_bridge->generation();
}

void SessionController::start(session::TransportChoice transport, const settings::Settings& settings)
{
    if (active()) {
        const bool first = !m_restartTransport.has_value();
        m_restartTransport = transport;
        m_restartSettings = settings;
        if (m_session) {
            m_session->stop();
        }
        if (first) {
            qInfo("%s is asked to connect while %s; it starts again once that session has stopped",
                  qUtf8Printable(m_serial), session::phaseName(m_phase).data());
        }
        return;
    }
    m_restartTransport.reset();
    m_restartSettings.reset();
    releaseSession();
    m_pictureArrived.store(false, std::memory_order_relaxed);
    m_screenOff = false;
    m_phoneAwake = true;
    m_phoneDisplayOff = false;
    m_wakePending = settings.display.wakeOnConnect;
    m_autoScreenOff.store(settings.display.screenOffWhileMirroring, std::memory_order_relaxed);
    m_autoScreenOffPending.store(m_autoScreenOff.load(std::memory_order_relaxed), std::memory_order_release);
    m_orientation = protocol::OrientationMode::Follow;
    session::SessionOptions options;
    options.clientVersion = std::string(buildInfo().version);
    options.stayAwake = settings.display.stayAwake;
    protocol::ConfigureVideo video;
    switch (settings.video.codec) {
    case settings::Codec::H264:
        video.codec = protocol::VideoCodec::H264;
        break;
    case settings::Codec::H265:
        video.codec = protocol::VideoCodec::H265;
        break;
    case settings::Codec::Av1:
        video.codec = protocol::VideoCodec::Av1;
        break;
    }
    const bool controlOnly = m_pictureSource != settings::PictureSource::Phone && !showsAppDisplay();
    video.encoder = settings.video.encoder;
    video.maxSize = controlOnly ? kControlOnlyMaxSize : static_cast<std::uint16_t>(settings.video.maxSize);
    video.maxFps = controlOnly ? kControlOnlyMaxFps : static_cast<std::uint16_t>(settings.video.maxFps);
    video.bitrate = controlOnly ? kControlOnlyBitrate : static_cast<std::uint32_t>(settings.video.bitrateKbps) * 1000U;
    if (!showsAppDisplay()) {
        video.displayId = static_cast<std::uint32_t>(std::max(settings.video.displayId, 0));
        video.cropX = static_cast<std::uint16_t>(std::max(settings.video.cropX, 0));
        video.cropY = static_cast<std::uint16_t>(std::max(settings.video.cropY, 0));
        video.cropWidth = static_cast<std::uint16_t>(std::max(settings.video.cropWidth, 0));
        video.cropHeight = static_cast<std::uint16_t>(std::max(settings.video.cropHeight, 0));
    }
    if (showsAppDisplay()) {
        video.source = protocol::VideoSource::VirtualDisplay;
        const QSize screen = primaryScreenPixels();
        const AppDisplayPlan display =
            independentDisplayPlan(settings.independentDisplay, m_appDisplayPhone.width(), m_appDisplayPhone.height(),
                                   screen.width(), screen.height());
        if (!display.ok()) {
            m_phase = session::SessionPhase::Failed;
            session::SessionFailure failure;
            failure.kind = session::FailureKind::DisplaySizeUnknown;
            failure.phase = session::SessionPhase::Deploying;
            failure.detail = appDisplayProblemText(display.problem).toStdString();
            failure.code = protocol::ErrorCode::None;
            qWarning("%s: an independent display is not opened, %s", qUtf8Printable(m_serial),
                     qUtf8Printable(appDisplayProblemText(display.problem)));
            QMetaObject::invokeMethod(this, [this, failure] {
                session::SessionState state;
                state.phase = session::SessionPhase::Failed;
                state.failure = failure;
                emit stateChanged(state);
            }, Qt::QueuedConnection);
            return;
        }
        video.virtualWidth = static_cast<std::uint16_t>(display.size.width);
        video.virtualHeight = static_cast<std::uint16_t>(display.size.height);
        video.virtualDensity = static_cast<std::uint16_t>(display.size.density);
        if (settings.independentDisplay.size == settings::AppDisplayPreset::Window) {
            const QSize pixels = m_appDisplayWindow;
            if (!pixels.isEmpty()) {
                const AppDisplaySize fromWindow = windowDisplaySize(pixels.width(), pixels.height());
                video.virtualWidth = static_cast<std::uint16_t>(fromWindow.width);
                video.virtualHeight = static_cast<std::uint16_t>(fromWindow.height);
            }
        }
        qInfo("independent display of %s: %ux%u at %u dpi (asked for setting %d, phone %dx%d, screen %dx%d), video "
              "at most %u px and %u fps",
              qUtf8Printable(m_serial), static_cast<unsigned>(video.virtualWidth),
              static_cast<unsigned>(video.virtualHeight), static_cast<unsigned>(video.virtualDensity),
              static_cast<int>(settings.independentDisplay.size), m_appDisplayPhone.width(),
              m_appDisplayPhone.height(), screen.width(), screen.height(), static_cast<unsigned>(video.maxSize),
              static_cast<unsigned>(video.maxFps));
    }
    options.video = video;
    if (m_headless && !showsAppDisplay()) {
        options.video.reset();
    }
    if (!showsAppDisplay()) {
        protocol::ConfigureAudio audio;
        audio.enabled = settings.audio.enabled && m_pictureSource != settings::PictureSource::Capture;
        audio.bitrate = static_cast<std::uint32_t>(settings.audio.bitrateKbps) * 1000U;
        audio.source = settings.audio.source == settings::SoundSource::Microphone ? protocol::AudioSource::Microphone
                                                                                  : protocol::AudioSource::System;
        audio.dup = settings.audio.phoneSound && audio.source == protocol::AudioSource::System;
        options.audio = audio;
    }
    options.bulk = !showsAppDisplay();
    m_launchPending = false;
    m_desktopPending = false;
    m_bulkReady = false;
    std::unique_ptr<session::ServerHost> host = m_hostFactory ? m_hostFactory() : nullptr;
    if (host == nullptr) {
        host = std::make_unique<session::AdbServerHost>(m_adb, m_serial.toStdString(), m_package, transport);
    }
    m_session = std::make_unique<session::Session>(std::move(host), options, *m_bridge);
    m_bridge->setAudioDelay(std::chrono::milliseconds(settings.audio.delayMs));
    m_videoPriority = priorityOf(settings.video.priority);
    protocol::SetVideoPriority priority;
    priority.priority = m_videoPriority;
    m_session->send(priority);
    if (m_headless && !showsAppDisplay()) {
        qInfo("%s is connected without a picture: no video channel is opened, so the phone encodes nothing",
              qUtf8Printable(m_serial));
    }
    if (controlOnly) {
        protocol::SetVideoPaused pause;
        pause.paused = true;
        m_session->send(pause);
        qInfo("%s sends no picture of its own: its video is %u pixels at most, %u frame a second and paused, which "
              "keeps the touch positions and the screen's turn",
              qUtf8Printable(m_serial), static_cast<unsigned>(kControlOnlyMaxSize),
              static_cast<unsigned>(kControlOnlyMaxFps));
    }
    m_controlSink = std::make_unique<SessionControlSink>(*m_session);
    m_channel->setTouchRateHz(settings.touch.rateHz);
    m_channel->setInputAllowed(false);
    m_touchBackend = touchBackendOf(backendOf(settings.touch.method), m_forcedTouch);
    m_touchNoted = false;
    m_touchMissing = false;
    m_aoaLost = false;
    m_aoaFailure = platform::UsbFailure::None;
    m_extensionTouchTitle.clear();
    m_extensionTouchProblem.clear();
    ControlSink* extension = nullptr;
    if (!settings.touch.extension.empty() && !m_forcedTouch.has_value() && !showsAppDisplay()) {
        m_touchBackend = TouchBackend::Injection;
        extension = extensionSink(settings.touch.extension);
    }
    m_channel->attach(extension != nullptr ? *extension : touchSink());
    m_phase = session::SessionPhase::Deploying;
    m_session->start();
}

void SessionController::stop()
{
    m_restartTransport.reset();
    m_restartSettings.reset();
    if (m_session) {
        m_session->stop();
    }
}

void SessionController::startQueued()
{
    const std::optional<session::TransportChoice> transport = std::exchange(m_restartTransport, std::nullopt);
    const std::optional<settings::Settings> settings = std::exchange(m_restartSettings, std::nullopt);
    if (!transport || !settings) {
        return;
    }
    qInfo("%s starts again now that the old session has stopped", qUtf8Printable(m_serial));
    start(*transport, *settings);
}

void SessionController::showAppDisplay(const QString& package)
{
    m_appDisplay = true;
    m_appPackage = package;
}

void SessionController::showDesktopDisplay()
{
    m_appDisplay = true;
    m_appPackage.clear();
}

bool SessionController::requestAppList(std::uint32_t requestId)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || !m_bulkReady ||
        (m_capabilities & protocol::Welcome::kApps) == 0) {
        return false;
    }
    protocol::RequestAppList request;
    request.requestId = requestId;
    request.includeSystem = true;
    return m_session->send(request);
}

bool SessionController::requestAppIcon(std::uint32_t requestId, const QString& package, int sizePx)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || !m_bulkReady ||
        (m_capabilities & protocol::Welcome::kApps) == 0) {
        return false;
    }
    protocol::RequestAppIcon request;
    request.requestId = requestId;
    request.package = package.toStdString();
    request.sizePx = static_cast<std::uint16_t>(std::clamp(sizePx, 16, 512));
    return m_session->send(request);
}

bool SessionController::requestScreenshot(std::uint32_t requestId, std::uint32_t displayId)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || !m_bulkReady ||
        (m_capabilities & protocol::Welcome::kScreenshot) == 0) {
        return false;
    }
    protocol::RequestScreenshot request;
    request.requestId = requestId;
    request.displayId = displayId;
    request.format = protocol::ScreenshotFormat::Png;
    return m_session->send(request);
}

bool SessionController::requestStorage(std::uint32_t requestId)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || !m_bulkReady ||
        (m_capabilities & protocol::Welcome::kStorage) == 0) {
        return false;
    }
    protocol::RequestStorage request;
    request.requestId = requestId;
    return m_session->send(request);
}

bool SessionController::startApp(const QString& package, bool forceStop)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || (m_capabilities & protocol::Welcome::kApps) == 0) {
        return false;
    }
    protocol::StartApp start;
    start.package = package.toStdString();
    start.forceStop = forceStop;
    start.onVideoDisplay = showsAppDisplay();
    return m_session->send(start);
}

bool SessionController::startHome()
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || !showsAppDisplay() ||
        (m_capabilities & protocol::Welcome::kApps) == 0 ||
        (m_capabilities & protocol::Welcome::kIndependentDisplay) == 0) {
        return false;
    }
    return m_session->send(protocol::StartHome{});
}

bool SessionController::resizeAppDisplay(const QSize& size)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming || !showsAppDisplay() ||
        (m_capabilities & protocol::Welcome::kIndependentDisplay) == 0) {
        return false;
    }
    const AppDisplaySize pixels = windowDisplaySize(size.width(), size.height());
    if (pixels.width <= 0 || pixels.height <= 0) {
        return false;
    }
    protocol::ResizeDisplay resize;
    resize.width = static_cast<std::uint16_t>(pixels.width);
    resize.height = static_cast<std::uint16_t>(pixels.height);
    if (!m_session->send(resize)) {
        return false;
    }
    qInfo("the independent display of %s follows its window: %dx%d pixels", qUtf8Printable(m_serial),
          pixels.width, pixels.height);
    return true;
}

void SessionController::applyLaunch()
{
    if (!m_desktopPending && !m_launchPending) {
        return;
    }
    if (std::exchange(m_desktopPending, false)) {
        if (startHome()) {
            qInfo("showing the desktop on the independent display of %s", qUtf8Printable(m_serial));
        }
    }
    if (!std::exchange(m_launchPending, false) || !showsAppDisplay() || m_appPackage.isEmpty()) {
        return;
    }
    if (startApp(m_appPackage)) {
        qInfo("starting %s on an independent display of %s", qUtf8Printable(m_appPackage), qUtf8Printable(m_serial));
    }
}

void SessionController::setScreenOff(bool off)
{
    if (off) {
        if (m_screenOff && (m_capabilities & protocol::Welcome::kScreenState) == 0) {
            return;
        }
        m_screenOff = true;
        sendScreen();
        return;
    }
    wakeScreen();
}

void SessionController::wakeScreen()
{
    const bool reported = (m_capabilities & protocol::Welcome::kScreenState) != 0;
    const bool asleep = reported && !m_phoneAwake;
    const bool hidden = reported ? m_phoneDisplayOff : m_screenOff;
    if (!asleep && !hidden) {
        return;
    }
    m_screenOff = false;
    if (asleep) {
        pressKey(kKeyWake);
    }
    if (hidden) {
        sendScreen();
    }
}

bool SessionController::screenOff() const noexcept
{
    if ((m_capabilities & protocol::Welcome::kScreenState) != 0) {
        return !m_phoneAwake || m_phoneDisplayOff;
    }
    return m_screenOff;
}

void SessionController::applyWake()
{
    if (!m_wakePending || (m_capabilities & protocol::Welcome::kScreenState) != 0) {
        return;
    }
    m_wakePending = false;
    pressKey(kKeyWake);
}

void SessionController::screenStateReported(bool awake, bool displayOff)
{
    if (std::exchange(m_wakePending, false) && !awake) {
        pressKey(kKeyWake);
    }
    if (awake == m_phoneAwake && displayOff == m_phoneDisplayOff) {
        return;
    }
    m_phoneAwake = awake;
    m_phoneDisplayOff = displayOff;
    emit screenStateChanged();
}

void SessionController::autoScreenOff()
{
    if (!m_session || (m_capabilities & protocol::Welcome::kDisplayPower) == 0) {
        return;
    }
    if (m_phase != session::SessionPhase::Streaming) {
        m_autoScreenOffPending.store(true, std::memory_order_release);
        return;
    }
    protocol::SetDisplayPower power;
    power.on = false;
    if (!m_session->send(power)) {
        qWarning("%s: the phone did not take the request to turn its screen off", qUtf8Printable(m_serial));
        m_autoScreenOff.store(false, std::memory_order_relaxed);
        m_autoScreenOffPending.store(false, std::memory_order_release);
        emit screenAsleepRefused();
        return;
    }
    qInfo("%s: the screen is turned off while mirroring", qUtf8Printable(m_serial));
    m_screenOff = true;
    emit screenStateChanged();
}

void SessionController::setOrientation(protocol::OrientationMode mode)
{
    if (mode == m_orientation) {
        return;
    }
    m_orientation = mode;
    sendOrientation();
}

void SessionController::setVideoPriority(protocol::VideoPriority priority)
{
    if (priority == m_videoPriority) {
        return;
    }
    m_videoPriority = priority;
    if (m_session) {
        protocol::SetVideoPriority message;
        message.priority = priority;
        m_session->send(message);
    }
}

void SessionController::setVideoPriority(settings::PicturePriority priority)
{
    setVideoPriority(priorityOf(priority));
}

void SessionController::applyScreen()
{
    if (m_screenOff) {
        sendScreen();
    }
}

void SessionController::applyShowTouches()
{
    if (m_showTouches) {
        sendShowTouches(true);
    }
}

void SessionController::applyOrientation()
{
    if (m_orientation != protocol::OrientationMode::Follow) {
        sendOrientation();
    }
}

void SessionController::sendScreen()
{
    if (m_session && m_phase == session::SessionPhase::Streaming &&
        (m_capabilities & protocol::Welcome::kDisplayPower) != 0) {
        protocol::SetDisplayPower power;
        power.on = !m_screenOff;
        m_session->send(power);
    }
}

void SessionController::sendOrientation()
{
    if (m_session && m_phase == session::SessionPhase::Streaming &&
        (m_capabilities & protocol::Welcome::kRotation) != 0) {
        protocol::SetOrientation orientation;
        orientation.mode = m_orientation;
        m_session->send(orientation);
    }
}

void SessionController::setStatusReports(bool on)
{
    if (on == m_statusReports) {
        return;
    }
    m_statusReports = on;
    sendStatus();
}

void SessionController::applyStatus()
{
    if (m_statusReports) {
        sendStatus();
    }
}

bool SessionController::showSystemPanel(protocol::SystemPanelAction action)
{
    if (!m_session || m_phase != session::SessionPhase::Streaming) {
        return false;
    }
    protocol::SystemPanel panel;
    panel.action = action;
    return m_session->send(panel);
}

void SessionController::sendStatus()
{
    if (m_session && m_phase == session::SessionPhase::Streaming &&
        (m_capabilities & protocol::Welcome::kDeviceStatus) != 0) {
        protocol::SubscribeStatus subscribe;
        subscribe.on = m_statusReports;
        subscribe.periodMs = kStatusPeriodMs;
        m_session->send(subscribe);
    }
}

media::AudioStats SessionController::audioStats() const
{
    return m_bridge->audioStats();
}

void SessionController::setAudioMuted(bool muted)
{
    m_bridge->setAudioMuted(muted);
}

void SessionController::setAudioVolume(float volume)
{
    m_bridge->setAudioVolume(volume);
}

void SessionController::setAudioDelay(std::chrono::milliseconds delay)
{
    m_bridge->setAudioDelay(delay);
}

void SessionController::setAudioTap(media::AudioTap tap)
{
    m_bridge->setAudioTap(std::move(tap));
}

void SessionController::pressKey(std::uint32_t keycode)
{
    if (!m_session || watchOnly()) {
        return;
    }
    protocol::Key key;
    key.keycode = keycode;
    key.action = protocol::KeyAction::Down;
    m_session->send(key);
    key.action = protocol::KeyAction::Up;
    m_session->send(key);
}

void SessionController::applyMouse()
{
    if (!m_session || m_mouseReady || m_pictureSource != settings::PictureSource::None || showsAppDisplay() ||
        (m_capabilities & protocol::Welcome::kUhid) == 0 || watchOnly()) {
        return;
    }
    m_mouseButtons = 0;
    m_session->send(uhidMouseCreate());
    m_mouseReady = true;
    qInfo("%s shows no picture: a virtual mouse on the phone follows this computer's mouse", qUtf8Printable(m_serial));
}

void SessionController::moveMouse(int dx, int dy)
{
    if (!m_session || !m_mouseReady || (dx == 0 && dy == 0)) {
        return;
    }
    m_session->send(uhidMouseReport(m_mouseButtons, dx, dy, 0, 0));
}

void SessionController::setMouseButtons(int buttons)
{
    const auto next = static_cast<std::uint8_t>(buttons & 0x1F);
    if (!m_session || !m_mouseReady || next == m_mouseButtons) {
        return;
    }
    m_mouseButtons = next;
    m_session->send(uhidMouseReport(m_mouseButtons, 0, 0, 0, 0));
}

}
