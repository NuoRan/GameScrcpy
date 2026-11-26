#include "fakes/FakeDeviceServer.h"
#include "stability/FakePhone.h"

#include "SessionController.h"
#include "UhidMouse.h"
#include "Settings.h"

#include <gs/adb/AdbClient.h>
#include <gs/base/Reaper.h>
#include <gs/protocol/Codec.h>
#include <gs/protocol/Messages.h>
#include <gs/session/AdbServerHost.h>
#include <gs/session/SessionState.h>

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QObject>
#include <QString>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace protocol = gs::protocol;
namespace session = gs::session;
namespace platform = gs::platform;
using gs::Expected;
using gs::makeUnexpected;
using gs::app::SessionController;
using gs::app::settings::PictureSource;
using gs::app::settings::Settings;
using namespace std::chrono_literals;

namespace {

constexpr std::string_view kSerial = "fake-phone-1";
constexpr std::size_t kServerBytes = 4096;
constexpr std::uint8_t kServerFill = 0x47;

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

bool settle(const std::function<bool()>& done, std::chrono::milliseconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!done() && std::chrono::steady_clock::now() < deadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    QCoreApplication::processEvents();
    return done();
}

std::shared_ptr<const session::ServerPackage> fakePackage()
{
    return std::make_shared<const session::ServerPackage>(std::vector<std::uint8_t>(kServerBytes, kServerFill));
}

Settings wantedSettings()
{
    Settings settings;
    settings.video.maxSize = 1920;
    settings.video.maxFps = 120;
    settings.video.bitrateKbps = 20'000;
    settings.audio.enabled = true;
    settings.display.wakeOnConnect = false;
    return settings;
}

std::vector<protocol::Bytes> recordedVideo()
{
    std::ifstream file(std::filesystem::path(GS_VIDEO_TEST_DATA_DIR) / "emulator_h264.media", std::ios::binary);
    const std::vector<std::uint8_t> recording{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    std::vector<protocol::Bytes> packets;
    constexpr std::size_t kMostPackets = 60;
    for (std::size_t offset = 0; offset < recording.size() && packets.size() < kMostPackets;) {
        const auto packet =
            protocol::decodeMediaPacket(protocol::MediaChannel::Video, std::span(recording).subspan(offset));
        if (!packet) {
            break;
        }
        const std::size_t size = protocol::kMediaHeaderSize + packet->header.size;
        packets.emplace_back(recording.begin() + static_cast<std::ptrdiff_t>(offset),
                             recording.begin() + static_cast<std::ptrdiff_t>(offset + size));
        offset += size;
    }
    return packets;
}

class Rig
{
public:
    explicit Rig(session::test::FakeServerOptions options = {})
        : m_device(std::move(options))
        , m_phone(m_device, std::string(kSerial))
        , m_controller(gs::adb::AdbClient(m_phone.port()),
                       QString::fromLatin1(kSerial.data(), static_cast<qsizetype>(kSerial.size())), fakePackage(),
                       nullptr)
    {
        QObject::connect(&m_controller, &SessionController::stateChanged,
                         [this](const session::SessionState& changed) { m_state = changed; });
    }

    [[nodiscard]] session::test::FakeDeviceServer& device() noexcept { return m_device; }
    [[nodiscard]] SessionController& controller() noexcept { return m_controller; }
    [[nodiscard]] bool streaming() const noexcept
    {
        return m_state && m_state->phase == session::SessionPhase::Streaming;
    }

    [[nodiscard]] bool stop()
    {
        m_controller.stop();
        return settle(
            [this] {
                return m_state && (m_state->phase == session::SessionPhase::Stopped ||
                                   m_state->phase == session::SessionPhase::Failed);
            },
            15s);
    }

private:
    session::test::FakeDeviceServer m_device;
    gs::stability::FakePhone m_phone;
    std::optional<session::SessionState> m_state;
    SessionController m_controller;
};

template <typename M>
std::ptrdiff_t firstOf(const std::vector<protocol::ToServerMessage>& messages)
{
    const auto found = std::ranges::find_if(
        messages, [](const protocol::ToServerMessage& message) { return std::holds_alternative<M>(message); });
    return found - messages.begin();
}

}

TEST_CASE("R11: a notice is placed by its topic, whatever its English words are")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kShowTouches;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    bool systemPanelFailed = false;
    bool toldUnsupported = false;
    bool touchesRefused = false;
    QObject::connect(&rig.controller(), &SessionController::systemPanelFailed, &rig.controller(),
                     [&systemPanelFailed, &toldUnsupported](bool unsupported) {
                         systemPanelFailed = true;
                         toldUnsupported = unsupported;
                     });
    QObject::connect(&rig.controller(), &SessionController::latencyTestChanged, &rig.controller(), [&rig, &touchesRefused] {
        const std::optional<gs::app::LatencyProgress>& progress = rig.controller().latencyTest();
        touchesRefused = touchesRefused || (progress.has_value() && progress->touchesRefused);
    });
    REQUIRE(rig.controller().startLatencyTest());
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(1, 20s));

    protocol::Notice wrongWords;
    wrongWords.level = protocol::NoticeLevel::Error;
    wrongWords.code = protocol::ErrorCode::PermissionDenied;
    wrongWords.topic = protocol::NoticeTopic::SystemPanel;
    wrongWords.message = "the phone refused to show touches";
    REQUIRE(rig.device().sendControl(wrongWords));
    REQUIRE(settle([&systemPanelFailed] { return systemPanelFailed; }, 10s));
    CHECK_FALSE(toldUnsupported);
    CHECK_FALSE(touchesRefused);

    protocol::Notice rightTopic;
    rightTopic.level = protocol::NoticeLevel::Error;
    rightTopic.code = protocol::ErrorCode::PermissionDenied;
    rightTopic.topic = protocol::NoticeTopic::ShowTouches;
    rightTopic.message = "the dots are not allowed here";
    REQUIRE(rig.device().sendControl(rightTopic));
    REQUIRE(settle([&touchesRefused] { return touchesRefused; }, 10s));

    CHECK(rig.stop());
}

TEST_CASE("R12: the setting to show touches turns the dots on with the session and the latency test puts the setting "
          "back when it ends")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kShowTouches;
    Rig rig(std::move(options));
    rig.controller().setShowTouches(true);
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(1, 20s));
    CHECK(rig.device().received<protocol::SetShowTouches>().back().on);

    REQUIRE(rig.controller().startLatencyTest());
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(2, 20s));
    CHECK(rig.device().received<protocol::SetShowTouches>().back().on);

    rig.controller().stopLatencyTest();
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(3, 20s));
    CHECK(rig.device().received<protocol::SetShowTouches>().back().on);
    CHECK(rig.stop());
}

TEST_CASE("R12: with the setting off the latency test turns the dots on and off again")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kShowTouches;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    CHECK(rig.device().received<protocol::SetShowTouches>().empty());

    REQUIRE(rig.controller().startLatencyTest());
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(1, 20s));
    CHECK(rig.device().received<protocol::SetShowTouches>().back().on);

    rig.controller().stopLatencyTest();
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(2, 20s));
    CHECK_FALSE(rig.device().received<protocol::SetShowTouches>().back().on);
    CHECK(rig.stop());
}

TEST_CASE("R12: a phone whose server cannot show touches is never asked to")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities &= ~protocol::Welcome::kShowTouches;
    Rig rig(std::move(options));
    rig.controller().setShowTouches(true);
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    CHECK(rig.device().received<protocol::SetShowTouches>().empty());
    CHECK(rig.stop());
}

TEST_CASE("R12: turning the setting off during a session sends the dots away at once")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kShowTouches;
    Rig rig(std::move(options));
    rig.controller().setShowTouches(true);
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(1, 20s));

    rig.controller().setShowTouches(false);
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(2, 20s));
    CHECK_FALSE(rig.device().received<protocol::SetShowTouches>().back().on);
    CHECK(rig.stop());
}

TEST_CASE("R11: the words in a notice no longer decide which operation failed, only its topic does")
{
    const Application application;
    Rig rig;
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    std::vector<protocol::NoticeTopic> topics;
    QObject::connect(&rig.controller(), &SessionController::refused, &rig.controller(),
                     [&topics](protocol::NoticeTopic topic, protocol::ErrorCode, const QString&) {
                         topics.push_back(topic);
                     });

    protocol::Notice desktop;
    desktop.level = protocol::NoticeLevel::Error;
    desktop.code = protocol::ErrorCode::ChannelUnavailable;
    desktop.topic = protocol::NoticeTopic::Desktop;
    desktop.message = "cannot create the independent display";
    REQUIRE(rig.device().sendControl(desktop));

    protocol::Notice launched;
    launched.level = protocol::NoticeLevel::Error;
    launched.code = protocol::ErrorCode::NotFound;
    launched.topic = protocol::NoticeTopic::Application;
    launched.message = "desktop: these words say desktop, the topic says otherwise";
    REQUIRE(rig.device().sendControl(launched));

    REQUIRE(settle([&topics] { return topics.size() >= 2; }, 10s));
    CHECK(topics[0] == protocol::NoticeTopic::Desktop);
    CHECK(topics[1] == protocol::NoticeTopic::Application);

    CHECK(rig.stop());
}

TEST_CASE("R12: a notice about a part this phone cannot use reaches the computer with its own topic and is not "
          "taken for an operation that failed")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kShowTouches;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    std::vector<protocol::NoticeTopic> topics;
    QObject::connect(&rig.controller(), &SessionController::refused, &rig.controller(),
                     [&topics](protocol::NoticeTopic topic, protocol::ErrorCode, const QString&) {
                         topics.push_back(topic);
                     });
    bool systemPanelFailed = false;
    QObject::connect(&rig.controller(), &SessionController::systemPanelFailed, &rig.controller(),
                     [&systemPanelFailed](bool) { systemPanelFailed = true; });

    REQUIRE(rig.controller().startLatencyTest());
    REQUIRE(rig.device().waitForReceived<protocol::SetShowTouches>(1, 20s));

    protocol::Notice apps;
    apps.level = protocol::NoticeLevel::Warning;
    apps.code = protocol::ErrorCode::ChannelUnavailable;
    apps.topic = protocol::NoticeTopic::PartApps;
    apps.message = "apps cannot be listed or started: no package manager";
    REQUIRE(rig.device().sendControl(apps));

    protocol::Notice battery;
    battery.level = protocol::NoticeLevel::Warning;
    battery.code = protocol::ErrorCode::ChannelUnavailable;
    battery.topic = protocol::NoticeTopic::PartBattery;
    battery.message = "the battery level and temperature cannot be read";
    REQUIRE(rig.device().sendControl(battery));

    REQUIRE(settle([&topics] { return topics.size() >= 2; }, 10s));
    CHECK(topics[0] == protocol::NoticeTopic::PartApps);
    CHECK(topics[1] == protocol::NoticeTopic::PartBattery);
    CHECK_FALSE(systemPanelFailed);
    const std::optional<gs::app::LatencyProgress>& progress = rig.controller().latencyTest();
    REQUIRE(progress);
    CHECK_FALSE(progress->touchesRefused);

    CHECK(rig.stop());
}

TEST_CASE("ADR-0108: a phone whose picture comes from a capture card asks for a small paused video from the first "
          "handshake on, keeps it paused after a resumption and turns its sound off")
{
    const Application application;
    Rig rig;
    rig.controller().setPictureSource(PictureSource::Capture);
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());

    REQUIRE(rig.device().waitForReceived<protocol::SetVideoPaused>(1, 20s));
    const std::vector<protocol::ConfigureVideo> videos = rig.device().received<protocol::ConfigureVideo>();
    REQUIRE(videos.size() == 1);
    CHECK(videos.front().maxSize == 320);
    CHECK(videos.front().maxFps == 1);
    CHECK(videos.front().bitrate > 0);
    CHECK(videos.front().bitrate < 500'000);
    CHECK(rig.device().received<protocol::SetVideoPaused>().front().paused);
    const std::vector<protocol::ToServerMessage> first = rig.device().receivedAll();
    CHECK(firstOf<protocol::ConfigureVideo>(first) < firstOf<protocol::SetVideoPaused>(first));
    const std::vector<protocol::ConfigureAudio> sounds = rig.device().received<protocol::ConfigureAudio>();
    REQUIRE(sounds.size() == 1);
    CHECK_FALSE(sounds.front().enabled);

    rig.device().dropControl();
    REQUIRE(rig.device().waitForHandshakes(2, 20s));
    REQUIRE(rig.device().waitForReceived<protocol::SetVideoPaused>(2, 20s));
    CHECK(rig.device().resumedFlags() == std::vector<bool>{false, true});
    const std::vector<protocol::SetVideoPaused> pauses = rig.device().received<protocol::SetVideoPaused>();
    CHECK(std::ranges::all_of(pauses, [](const protocol::SetVideoPaused& pause) { return pause.paused; }));
    const std::vector<protocol::ConfigureVideo> again = rig.device().received<protocol::ConfigureVideo>();
    REQUIRE(again.size() == 2);
    CHECK(again.back().maxSize == 320);
    CHECK(again.back().maxFps == 1);
    CHECK(std::ranges::none_of(rig.device().received<protocol::ConfigureAudio>(),
                               [](const protocol::ConfigureAudio& sound) { return sound.enabled; }));

    CHECK(rig.stop());
}

TEST_CASE("ADR-0108: a phone shown without a picture also pauses its video but keeps its sound as set")
{
    const Application application;
    Rig rig;
    rig.controller().setPictureSource(PictureSource::None);
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());

    REQUIRE(rig.device().waitForReceived<protocol::SetVideoPaused>(1, 20s));
    const std::vector<protocol::ConfigureVideo> videos = rig.device().received<protocol::ConfigureVideo>();
    REQUIRE(videos.size() == 1);
    CHECK(videos.front().maxSize == 320);
    CHECK(rig.device().received<protocol::SetVideoPaused>().front().paused);
    const std::vector<protocol::ConfigureAudio> sounds = rig.device().received<protocol::ConfigureAudio>();
    REQUIRE(sounds.size() == 1);
    CHECK(sounds.front().enabled);

    CHECK(rig.stop());
}

TEST_CASE("ADR-0108: a phone that sends its own picture asks for the video and sound as set and never pauses it")
{
    const Application application;
    Rig rig;
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());

    REQUIRE(rig.device().waitForReceived<protocol::Ping>(1, 20s));
    const std::vector<protocol::ConfigureVideo> videos = rig.device().received<protocol::ConfigureVideo>();
    REQUIRE(videos.size() == 1);
    CHECK(videos.front().maxSize == 1920);
    CHECK(videos.front().maxFps == 120);
    CHECK(videos.front().bitrate == 20'000'000U);
    const std::vector<protocol::ConfigureAudio> sounds = rig.device().received<protocol::ConfigureAudio>();
    REQUIRE(sounds.size() == 1);
    CHECK(sounds.front().enabled);
    CHECK(rig.device().received<protocol::SetVideoPaused>().empty());

    CHECK(rig.stop());
}

TEST_CASE("R12: the chosen display and the crop go out in the video message")
{
    const Application application;
    Rig rig;
    Settings settings = wantedSettings();
    settings.video.displayId = 1;
    settings.video.cropX = 120;
    settings.video.cropY = 240;
    settings.video.cropWidth = 1080;
    settings.video.cropHeight = 1440;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);

    REQUIRE(rig.device().waitForReceived<protocol::ConfigureVideo>(1, 20s));
    const std::vector<protocol::ConfigureVideo> videos = rig.device().received<protocol::ConfigureVideo>();
    REQUIRE(videos.size() == 1);
    CHECK(videos.front().displayId == 1);
    CHECK(videos.front().cropX == 120);
    CHECK(videos.front().cropY == 240);
    CHECK(videos.front().cropWidth == 1080);
    CHECK(videos.front().cropHeight == 1440);
    CHECK(videos.front().source == protocol::VideoSource::Display);

    CHECK(rig.stop());
}

TEST_CASE("R12: the sound source and the phone's own speaker go out in the sound message")
{
    const Application application;
    Rig rig;
    Settings settings = wantedSettings();
    settings.audio.source = gs::app::settings::SoundSource::Microphone;
    settings.audio.phoneSound = true;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);

    REQUIRE(rig.device().waitForReceived<protocol::ConfigureAudio>(1, 20s));
    const std::vector<protocol::ConfigureAudio> sounds = rig.device().received<protocol::ConfigureAudio>();
    REQUIRE(sounds.size() == 1);
    CHECK(sounds.front().enabled);
    CHECK(sounds.front().source == protocol::AudioSource::Microphone);
    CHECK_FALSE(sounds.front().dup);

    CHECK(rig.stop());
}

TEST_CASE("R12: keeping the phone's sound goes out only for the phone's own sound")
{
    const Application application;
    Rig rig;
    Settings settings = wantedSettings();
    settings.audio.phoneSound = true;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);

    REQUIRE(rig.device().waitForReceived<protocol::ConfigureAudio>(1, 20s));
    const std::vector<protocol::ConfigureAudio> sounds = rig.device().received<protocol::ConfigureAudio>();
    REQUIRE(sounds.size() == 1);
    CHECK(sounds.front().source == protocol::AudioSource::System);
    CHECK(sounds.front().dup);

    CHECK(rig.stop());
}

TEST_CASE("R10: the picture priority goes out at the start of a session and again when the setting changes")
{
    const Application application;
    Rig rig;
    Settings settings = wantedSettings();
    settings.video.priority = gs::app::settings::PicturePriority::Quality;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);

    REQUIRE(rig.device().waitForReceived<protocol::SetVideoPriority>(1, 20s));
    CHECK(rig.device().received<protocol::SetVideoPriority>().front().priority == protocol::VideoPriority::Quality);
    const std::vector<protocol::ToServerMessage> first = rig.device().receivedAll();
    CHECK(firstOf<protocol::ConfigureVideo>(first) < firstOf<protocol::SetVideoPriority>(first));

    rig.controller().setVideoPriority(gs::app::settings::PicturePriority::Latency);
    REQUIRE(rig.device().waitForReceived<protocol::SetVideoPriority>(2, 20s));
    CHECK(rig.device().received<protocol::SetVideoPriority>().back().priority ==
          protocol::VideoPriority::Latency);

    rig.controller().setVideoPriority(gs::app::settings::PicturePriority::Balanced);
    REQUIRE(rig.device().waitForReceived<protocol::SetVideoPriority>(3, 20s));
    CHECK(rig.device().received<protocol::SetVideoPriority>().back().priority ==
          protocol::VideoPriority::Balanced);

    CHECK(rig.stop());
}

TEST_CASE("ADR-0108: a phone shown without a picture gets a virtual mouse that follows the computer's mouse")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kUhid;
    Rig rig(std::move(options));
    rig.controller().setPictureSource(PictureSource::None);
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());

    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    REQUIRE(rig.device().waitForReceived<protocol::UhidCreate>(1, 20s));
    const std::vector<protocol::UhidCreate> created = rig.device().received<protocol::UhidCreate>();
    CHECK(created.front().id == gs::app::kUhidMouseId);

    rig.controller().moveMouse(5, -3);
    rig.controller().setMouseButtons(0x01);
    rig.controller().setMouseButtons(0x01);
    REQUIRE(rig.device().waitForReceived<protocol::UhidInput>(2, 20s));
    const std::vector<protocol::UhidInput> reports = rig.device().received<protocol::UhidInput>();
    REQUIRE(reports.size() == 2);
    CHECK(reports[0].report == std::vector<std::uint8_t>{0x00, 0x05, 0x00, 0xFD, 0xFF, 0x00, 0x00});
    CHECK(reports[1].report == std::vector<std::uint8_t>{0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});

    CHECK(rig.stop());
}

TEST_CASE("R10: turning the screen on uses the wake key while the phone sleeps and lifts a screen the client turned "
          "off")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = false, .displayOff = false}));
    REQUIRE(settle([&rig] { return !rig.controller().phoneAwake(); }, 10s));

    rig.controller().setScreenOff(false);
    REQUIRE(rig.device().waitForReceived<protocol::Key>(2, 10s));
    const std::vector<protocol::Key> keys = rig.device().received<protocol::Key>();
    REQUIRE(keys.size() == 2);
    CHECK(keys[0].keycode == 224);
    CHECK(keys[0].action == protocol::KeyAction::Down);
    CHECK(keys[1].keycode == 224);
    CHECK(keys[1].action == protocol::KeyAction::Up);
    CHECK(rig.device().received<protocol::SetDisplayPower>().empty());

    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = true, .displayOff = true}));
    REQUIRE(settle([&rig] { return rig.controller().phoneDisplayOff(); }, 10s));
    rig.controller().setScreenOff(false);
    REQUIRE(rig.device().waitForReceived<protocol::SetDisplayPower>(1, 10s));
    CHECK(rig.device().received<protocol::SetDisplayPower>().back().on);
    CHECK(rig.device().received<protocol::Key>().size() == 2);

    CHECK(rig.stop());
}

TEST_CASE("R10: a phone whose screen is already on is not woken again")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    rig.controller().wakeScreen();
    CHECK_FALSE(rig.device().waitForReceived<protocol::Key>(1, 500ms));
    CHECK_FALSE(rig.device().waitForReceived<protocol::SetDisplayPower>(1, 100ms));

    CHECK(rig.stop());
}

TEST_CASE("R10: the screen is turned off once the first picture arrives when the setting is on, and again after a "
          "resumption")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    options.videoPackets = recordedVideo();
    Rig rig(std::move(options));
    Settings settings = wantedSettings();
    settings.display.screenOffWhileMirroring = true;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);

    const auto powers = [&rig] { return rig.device().received<protocol::SetDisplayPower>().size(); };
    REQUIRE(settle([&powers] { return powers() >= 1; }, 20s));
    const std::vector<protocol::SetDisplayPower> first = rig.device().received<protocol::SetDisplayPower>();
    REQUIRE(first.size() == 1);
    CHECK_FALSE(first.front().on);

    rig.device().dropControl();
    REQUIRE(rig.device().waitForHandshakes(2, 20s));
    REQUIRE(settle([&powers] { return powers() >= 2; }, 20s));
    const std::vector<protocol::SetDisplayPower> after = rig.device().received<protocol::SetDisplayPower>();
    CHECK(std::ranges::all_of(after, [](const protocol::SetDisplayPower& power) { return !power.on; }));

    CHECK(rig.stop());
}

TEST_CASE("R10: the screen stays on while mirroring unless the setting is on")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    options.videoPackets = recordedVideo();
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());

    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    REQUIRE(rig.device().waitForVideoOpens(1, 20s));
    CHECK_FALSE(settle([&rig] { return !rig.device().received<protocol::SetDisplayPower>().empty(); }, 1s));

    CHECK(rig.stop());
}

TEST_CASE("R12: a sleeping phone is woken once when it connects, and not again after a resumption")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    Rig rig(std::move(options));
    Settings settings = wantedSettings();
    settings.display.wakeOnConnect = true;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = false, .displayOff = false}));
    REQUIRE(settle([&rig] { return !rig.controller().phoneAwake(); }, 10s));
    REQUIRE(rig.device().waitForReceived<protocol::Key>(2, 10s));
    const std::vector<protocol::Key> keys = rig.device().received<protocol::Key>();
    REQUIRE(keys.size() == 2);
    CHECK(keys[0].keycode == 224);
    CHECK(keys[0].action == protocol::KeyAction::Down);
    CHECK(keys[1].action == protocol::KeyAction::Up);

    rig.device().dropControl();
    REQUIRE(rig.device().waitForHandshakes(2, 20s));
    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = true, .displayOff = false}));
    REQUIRE(settle([&rig] { return rig.controller().phoneAwake(); }, 10s));
    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = false, .displayOff = false}));
    REQUIRE(settle([&rig] { return !rig.controller().phoneAwake(); }, 10s));
    CHECK_FALSE(rig.device().waitForReceived<protocol::Key>(3, 500ms));

    CHECK(rig.stop());
}

TEST_CASE("R12: a lit phone is not woken when it connects")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    Rig rig(std::move(options));
    Settings settings = wantedSettings();
    settings.display.wakeOnConnect = true;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = true, .displayOff = false}));
    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = false, .displayOff = false}));
    REQUIRE(settle([&rig] { return !rig.controller().phoneAwake(); }, 10s));
    CHECK_FALSE(rig.device().waitForReceived<protocol::Key>(1, 500ms));

    CHECK(rig.stop());
}

TEST_CASE("R12: a phone that does not report its screen gets the wake key once it streams, and only with the "
          "setting on")
{
    const Application application;
    {
        Rig rig;
        Settings settings = wantedSettings();
        settings.display.wakeOnConnect = true;
        rig.controller().start(session::TransportChoice::AdbTunnel, settings);
        REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
        REQUIRE(rig.device().waitForReceived<protocol::Key>(2, 10s));
        const std::vector<protocol::Key> keys = rig.device().received<protocol::Key>();
        REQUIRE(keys.size() == 2);
        CHECK(keys[0].keycode == 224);
        CHECK(rig.stop());
    }
    {
        Rig rig;
        rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
        REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
        CHECK_FALSE(rig.device().waitForReceived<protocol::Key>(1, 500ms));
        CHECK(rig.stop());
    }
}

TEST_CASE("R10: turning the screen off again still reaches a phone the reported state says is lit")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kDisplayPower | protocol::Welcome::kScreenState;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    REQUIRE(rig.device().sendControl(protocol::ScreenState{.awake = true, .displayOff = false}));
    REQUIRE(settle([&rig] { return rig.controller().phoneAwake(); }, 10s));

    rig.controller().setScreenOff(true);
    REQUIRE(rig.device().waitForReceived<protocol::SetDisplayPower>(1, 10s));
    rig.controller().setScreenOff(true);
    REQUIRE(rig.device().waitForReceived<protocol::SetDisplayPower>(2, 10s));
    const std::vector<protocol::SetDisplayPower> sent = rig.device().received<protocol::SetDisplayPower>();
    CHECK(std::ranges::none_of(sent, [](const protocol::SetDisplayPower& power) { return power.on; }));

    CHECK(rig.stop());
}

TEST_CASE("R10: a picture the decoder cannot use asks the session for a key frame every 500 ms until one decodes")
{
    const Application application;
    session::test::FakeServerOptions options;
    const std::array<std::uint8_t, 6> early{0, 0, 0, 1, 0x41, 0x9A};
    options.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, early));
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());

    const auto requests = [&rig] { return rig.device().received<protocol::RequestKeyFrame>().size(); };
    REQUIRE(settle([&requests] { return requests() >= 4; }, 5s));

    for (const protocol::Bytes& packet : recordedVideo()) {
        REQUIRE(rig.device().sendVideoBytes(packet));
    }
    REQUIRE(settle([&rig] { return rig.controller().snapshots()->offered() > 0; }, 10s));

    const std::size_t asked = requests();
    CHECK_FALSE(settle([&requests, asked] { return requests() > asked; }, 2s));

    CHECK(rig.stop());
}

TEST_CASE("R10: a server that starts its session over instead of resuming asks the app to reset its input")
{
    const Application application;
    Rig rig;
    bool restarted = false;
    QObject::connect(&rig.controller(), &SessionController::restarted, &rig.controller(),
                     [&restarted] { restarted = true; });
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    rig.device().startOver();
    rig.device().dropControl();
    REQUIRE(settle([&restarted] { return restarted; }, 20s));
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    const std::vector<bool> resumed = rig.device().resumedFlags();
    REQUIRE(resumed.size() >= 2);
    CHECK_FALSE(resumed[0]);
    CHECK_FALSE(resumed[1]);

    CHECK(rig.stop());
}


namespace {

class HoldHost final : public session::ServerHost
{
public:
    HoldHost(session::test::FakeDeviceServer& server, std::chrono::milliseconds stopDelay,
             std::shared_ptr<std::atomic<int>> stops)
        : m_server(server), m_stopDelay(stopDelay), m_stops(std::move(stops))
    {
    }

    void goAway() noexcept { m_away.store(true); }

    Expected<void, session::SessionFailure> start(const session::LaunchParams& params, Events& events,
                                                  std::stop_token) override
    {
        m_server.setToken(params.token);
        for (const session::SessionPhase phase : {session::SessionPhase::Deploying, session::SessionPhase::Launching,
                                                  session::SessionPhase::Connecting}) {
            events.hostPhase(phase);
        }
        return {};
    }

    Expected<platform::TcpStream, session::SessionFailure> connect() override
    {
        if (m_away.load()) {
            session::SessionFailure failure;
            failure.kind = session::FailureKind::ConnectFailed;
            failure.detail = "the fake device is away";
            return makeUnexpected(std::move(failure));
        }
        std::optional<platform::TcpStream> stream = platform::TcpStream::connectLoopback(m_server.port());
        if (!stream) {
            session::SessionFailure failure;
            failure.kind = session::FailureKind::ConnectFailed;
            failure.detail = "the fake device does not listen";
            return makeUnexpected(std::move(failure));
        }
        return std::move(*stream);
    }

    Expected<void, session::SessionFailure> restore(session::RestoreCause cause, std::chrono::steady_clock::time_point deadline,
                                                    std::stop_token stop) override
    {
        if (cause == session::RestoreCause::LinkLost) {
            return {};
        }
        std::unique_lock lock(m_mutex);
        m_changed.wait_until(lock, stop, deadline, [] { return false; });
        session::SessionFailure failure;
        failure.kind = session::FailureKind::ConnectionLost;
        failure.detail = "the fake device did not come back";
        return makeUnexpected(std::move(failure));
    }

    void stop(std::chrono::milliseconds) override
    {
        if (m_stopDelay.count() > 0) {
            std::this_thread::sleep_for(m_stopDelay);
        }
        if (m_stops != nullptr) {
            ++*m_stops;
        }
    }

private:
    session::test::FakeDeviceServer& m_server;
    const std::chrono::milliseconds m_stopDelay;
    std::shared_ptr<std::atomic<int>> m_stops;
    std::atomic<bool> m_away{false};
    std::mutex m_mutex;
    std::condition_variable_any m_changed;
};

}

TEST_CASE("R12: the picture step closes only once the first frame is in, and a new session starts it over")
{
    const Application application;
    Rig rig;
    bool pictured = false;
    QObject::connect(&rig.controller(), &SessionController::pictureArrived, &rig.controller(),
                     [&pictured] { pictured = true; });
    CHECK_FALSE(rig.controller().picturePresent());
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    CHECK_FALSE(rig.controller().picturePresent());
    CHECK_FALSE(pictured);

    for (const protocol::Bytes& packet : recordedVideo()) {
        REQUIRE(rig.device().sendVideoBytes(packet));
    }
    REQUIRE(settle([&rig] { return rig.controller().picturePresent(); }, 10s));
    CHECK(pictured);

    REQUIRE(rig.stop());
    CHECK(rig.controller().picturePresent());
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    CHECK_FALSE(rig.controller().picturePresent());

    CHECK(rig.stop());
}

TEST_CASE("R12: asking for another connection while mirroring queues it, and the new session starts by itself once "
          "the old one has stopped")
{
    const Application application;
    session::test::FakeDeviceServer device;
    auto stops = std::make_shared<std::atomic<int>>(0);
    std::size_t hosts = 0;
    SessionController controller(gs::adb::AdbClient(1),
                                 QString::fromLatin1(kSerial.data(), static_cast<qsizetype>(kSerial.size())),
                                 fakePackage(), nullptr);
    controller.setHostFactory([&] {
        ++hosts;
        return std::make_unique<HoldHost>(device, 0ms, stops);
    });
    controller.start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Streaming; }, 20s));

    controller.start(session::TransportChoice::WifiDirect, wantedSettings());
    CHECK(controller.restartQueued());
    REQUIRE(settle([&] { return hosts == 2 && controller.phase() == session::SessionPhase::Streaming; }, 20s));
    CHECK_FALSE(controller.restartQueued());
    CHECK(device.waitForHandshakes(2, 20s));

    controller.stop();
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Stopped; }, 20s));
    CHECK_FALSE(gs::base::Reaper::shared().drain(20s).has_value());
    CHECK(stops->load() == 2);
}

TEST_CASE("R10: a connect asked for while a session is reconnecting starts a new session once it has stopped")
{
    const Application application;
    session::test::FakeDeviceServer device;
    auto stops = std::make_shared<std::atomic<int>>(0);
    std::size_t hosts = 0;
    HoldHost* first = nullptr;
    SessionController controller(gs::adb::AdbClient(1),
                                 QString::fromLatin1(kSerial.data(), static_cast<qsizetype>(kSerial.size())),
                                 fakePackage(), nullptr);
    controller.setHostFactory([&] {
        auto host = std::make_unique<HoldHost>(device, 0ms, stops);
        if (hosts == 0) {
            first = host.get();
        }
        ++hosts;
        return host;
    });
    controller.start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Streaming; }, 20s));

    REQUIRE(first != nullptr);
    first->goAway();
    device.dropControl();
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Reconnecting; }, 20s));

    controller.start(session::TransportChoice::AdbTunnel, wantedSettings());
    CHECK(controller.restartQueued());
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Streaming; }, 20s));
    CHECK(hosts == 2);
    CHECK(device.waitForHandshakes(2, 20s));

    controller.stop();
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Stopped; }, 20s));
    CHECK_FALSE(gs::base::Reaper::shared().drain(20s).has_value());
    CHECK(stops->load() == 2);
}

TEST_CASE("R11: each session the controller starts has a generation of its own, so a late callback cannot speak for the next one")
{
    const Application application;
    session::test::FakeDeviceServer device;
    auto stops = std::make_shared<std::atomic<int>>(0);
    std::size_t hosts = 0;
    SessionController controller(gs::adb::AdbClient(1),
                                 QString::fromLatin1(kSerial.data(), static_cast<qsizetype>(kSerial.size())),
                                 fakePackage(), nullptr);
    controller.setHostFactory([&] {
        ++hosts;
        return std::make_unique<HoldHost>(device, 0ms, stops);
    });
    const std::uint64_t none = controller.sessionGeneration();
    controller.start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Streaming; }, 20s));
    const std::uint64_t first = controller.sessionGeneration();
    CHECK(first != none);

    controller.start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&] { return hosts == 2 && controller.phase() == session::SessionPhase::Streaming; }, 20s));
    const std::uint64_t second = controller.sessionGeneration();
    CHECK(second != first);

    controller.stop();
    REQUIRE(settle([&controller] { return controller.phase() == session::SessionPhase::Stopped; }, 20s));
    CHECK_FALSE(gs::base::Reaper::shared().drain(20s).has_value());
}

TEST_CASE("R12: a session whose phone takes no input is watched, and nothing reaches it from this side")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities = 0;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    CHECK(rig.controller().watchOnly());
    CHECK_FALSE(rig.controller().channel()->inputAllowed());

    rig.controller().pressKey(4);
    rig.controller().moveMouse(6, 0);
    CHECK(rig.device().received<protocol::Key>().empty());
    CHECK(rig.device().received<protocol::UhidInput>().empty());
    CHECK(rig.device().received<protocol::UhidCreate>().empty());
    CHECK(rig.stop());
}

TEST_CASE("R12: a session whose phone takes input is not watched, and a key reaches it")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities = protocol::Welcome::kInput;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));
    CHECK_FALSE(rig.controller().watchOnly());
    CHECK(rig.controller().channel()->inputAllowed());

    rig.controller().pressKey(4);
    REQUIRE(rig.device().waitForReceived<protocol::Key>(2, 10s));
    const std::vector<protocol::Key> keys = rig.device().received<protocol::Key>();
    REQUIRE(keys.size() == 2);
    CHECK(keys[0].action == protocol::KeyAction::Down);
    CHECK(keys[1].action == protocol::KeyAction::Up);
    CHECK(rig.stop());
}

TEST_CASE("R10: destroying a session controller during a reconnect does not wait for the session thread")
{
    const Application application;
    session::test::FakeDeviceServer device;
    auto stops = std::make_shared<std::atomic<int>>(0);
    auto* controller = new SessionController(
        gs::adb::AdbClient(1), QString::fromLatin1(kSerial.data(), static_cast<qsizetype>(kSerial.size())),
        fakePackage(), nullptr);
    controller->setHostFactory([&device, stops] { return std::make_unique<HoldHost>(device, 2s, stops); });
    controller->start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([controller] { return controller->phase() == session::SessionPhase::Streaming; }, 20s));

    const auto before = std::chrono::steady_clock::now();
    delete controller;
    const auto spent = std::chrono::steady_clock::now() - before;
    CHECK(spent < 1500ms);
    CHECK(stops->load() == 0);
    CHECK_FALSE(gs::base::Reaper::shared().drain(20s).has_value());
    CHECK(stops->load() == 1);
}

TEST_CASE("R12: the window of an independent display sends its new size to the phone")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kIndependentDisplay | protocol::Welcome::kApps;
    Rig rig(std::move(options));
    rig.controller().showAppDisplay(QStringLiteral("com.example.game"));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    CHECK(rig.controller().resizeAppDisplay(QSize(1601, 903)));
    REQUIRE(rig.device().waitForReceived<protocol::ResizeDisplay>(1, 20s));
    const protocol::ResizeDisplay sent = rig.device().received<protocol::ResizeDisplay>().front();
    CHECK(sent.width == 1600);
    CHECK(sent.height == 904);

    CHECK_FALSE(rig.controller().resizeAppDisplay(QSize()));
    CHECK(rig.stop());
}

TEST_CASE("R12: a phone that only mirrors its own screen is never asked to resize a display")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kIndependentDisplay | protocol::Welcome::kApps;
    Rig rig(std::move(options));
    rig.controller().start(session::TransportChoice::AdbTunnel, wantedSettings());
    REQUIRE(settle([&rig] { return rig.streaming(); }, 20s));

    CHECK_FALSE(rig.controller().resizeAppDisplay(QSize(1600, 900)));
    CHECK(rig.device().received<protocol::ResizeDisplay>().empty());
    CHECK(rig.stop());
}

TEST_CASE("R12: an independent display that follows its window starts at the size the window has")
{
    const Application application;
    session::test::FakeServerOptions options;
    options.welcome.capabilities |= protocol::Welcome::kIndependentDisplay | protocol::Welcome::kApps;
    Rig rig(std::move(options));
    rig.controller().showAppDisplay(QStringLiteral("com.example.game"));
    rig.controller().setAppDisplayPhoneSize(QSize(1220, 2712));
    rig.controller().setAppDisplayWindowSize(QSize(1601, 903));
    Settings settings = wantedSettings();
    settings.independentDisplay.size = gs::app::settings::AppDisplayPreset::Window;
    rig.controller().start(session::TransportChoice::AdbTunnel, settings);
    REQUIRE(rig.device().waitForReceived<protocol::ConfigureVideo>(1, 20s));

    const std::vector<protocol::ConfigureVideo> videos = rig.device().received<protocol::ConfigureVideo>();
    REQUIRE(videos.size() == 1);
    CHECK(videos.front().source == protocol::VideoSource::VirtualDisplay);
    CHECK(videos.front().virtualWidth == 1600);
    CHECK(videos.front().virtualHeight == 904);
    CHECK(rig.stop());
}