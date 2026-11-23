#include "fakes/FakeDeviceServer.h"
#include "stability/FakePhone.h"

#include "SessionController.h"
#include "UhidMouse.h"
#include "Settings.h"

#include <gs/adb/AdbClient.h>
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
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace protocol = gs::protocol;
namespace session = gs::session;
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
