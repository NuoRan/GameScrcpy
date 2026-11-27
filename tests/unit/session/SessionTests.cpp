#include "fakes/FakeDeviceServer.h"
#include "fakes/FakeServerHost.h"
#include "fakes/RecordingListener.h"

#include "gs/session/Session.h"

#include <doctest/doctest.h>

#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <variant>
#include <vector>

using namespace gs;
using namespace gs::session;
using namespace gs::session::test;
using namespace std::chrono_literals;

namespace {

SessionOptions fastOptions()
{
    SessionOptions options;
    options.clientVersion = "test";
    options.linger = 5s;
    options.handshakeTimeout = 2s;
    options.pingInterval = 50ms;
    options.pongTimeout = 2s;
    options.stopGrace = 1s;
    return options;
}

protocol::ConfigureVideo h264()
{
    protocol::ConfigureVideo configure;
    configure.codec = protocol::VideoCodec::H264;
    configure.maxSize = 1080;
    configure.bitrate = 8'000'000;
    return configure;
}

std::vector<protocol::Bytes> videoStream()
{
    protocol::VideoSessionInfo info;
    info.frameWidth = 1080;
    info.frameHeight = 2400;
    info.displayWidth = 1080;
    info.displayHeight = 2400;
    const std::array<std::uint8_t, 8> config{0, 0, 0, 1, 0x67, 0x42, 0x00, 0x1F};
    const std::array<std::uint8_t, 6> frame{0, 0, 0, 1, 0x65, 0x88};
    std::vector<protocol::Bytes> packets;
    packets.push_back(*protocol::encodeVideoSession(1, info));
    packets.push_back(*protocol::encodeMediaConfig(protocol::MediaChannel::Video, 1, config));
    packets.push_back(*protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {true, false}, 1000, 8000, frame));
    packets.push_back(*protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 17000, 9000, frame));
    return packets;
}

protocol::TouchFrame touchDown()
{
    protocol::TouchFrame touch;
    touch.videoSession = 1;
    protocol::TouchPoint point;
    point.action = protocol::TouchAction::Down;
    point.x = 100;
    point.y = 200;
    point.pressure = 0xFFFF;
    touch.points.push_back(point);
    return touch;
}

FakeServerOptions streamingServer()
{
    FakeServerOptions options;
    options.videoPackets = videoStream();
    return options;
}

SessionOptions withVideo(SessionOptions options = fastOptions())
{
    options.video = h264();
    return options;
}

std::vector<protocol::Bytes> audioStream()
{
    protocol::AudioSessionInfo info;
    info.sampleRate = 48000;
    info.channels = 2;
    const std::array<std::uint8_t, 8> head{'O', 'p', 'u', 's', 'H', 'e', 'a', 'd'};
    const std::array<std::uint8_t, 3> frame{0xFC, 0xFF, 0xFE};
    std::vector<protocol::Bytes> packets;
    packets.push_back(*protocol::encodeAudioSession(1, info));
    packets.push_back(*protocol::encodeMediaConfig(protocol::MediaChannel::Audio, 1, head));
    packets.push_back(*protocol::encodeMediaFrame(protocol::MediaChannel::Audio, 1, {}, 20000, 2500, frame));
    return packets;
}

FakeServerOptions audioServer()
{
    FakeServerOptions options = streamingServer();
    options.audioPackets = audioStream();
    return options;
}

SessionOptions withAudio()
{
    SessionOptions options = withVideo();
    protocol::ConfigureAudio audio;
    audio.enabled = true;
    audio.bitrate = 128'000;
    options.audio = audio;
    return options;
}

struct Rig {
    explicit Rig(FakeServerOptions serverOptions = {}, SessionOptions options = fastOptions())
        : server(std::move(serverOptions))
    {
        auto owned = std::make_unique<FakeServerHost>(server);
        host = owned.get();
        session = std::make_unique<Session>(std::move(owned), std::move(options), listener);
    }

    FakeDeviceServer server;
    RecordingListener listener;
    FakeServerHost* host = nullptr;
    std::unique_ptr<Session> session;
};

SessionFailure failureOf(FailureKind kind, std::string detail)
{
    SessionFailure failure;
    failure.kind = kind;
    failure.detail = std::move(detail);
    return failure;
}

int sessionThreads()
{
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    int count = 0;
    for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID != GetCurrentProcessId()) {
            continue;
        }
        const HANDLE thread = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ThreadID);
        if (thread == nullptr) {
            continue;
        }
        PWSTR description = nullptr;
        if (SUCCEEDED(GetThreadDescription(thread, &description)) && description != nullptr) {
            if (std::wstring_view(description).starts_with(L"gs-")) {
                ++count;
            }
            LocalFree(description);
        }
        CloseHandle(thread);
    }
    CloseHandle(snapshot);
    return count;
}

bool waitForSessionThreads(int expected)
{
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (sessionThreads() != expected) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(10ms);
    }
    return true;
}

class LossyVideo final : public MediaChannel
{
public:
    LossyVideo(std::unique_ptr<MediaChannel> inner, std::size_t lossyPacket, std::uint32_t lost)
        : m_inner(std::move(inner)), m_lossyPacket(lossyPacket), m_lost(lost)
    {
    }

    Expected<Packet, ChannelFailure> receive() override
    {
        auto received = m_inner->receive();
        if (received) {
            if (m_received == m_lossyPacket) {
                received->lostBefore = m_lost;
            }
            ++m_received;
        }
        return received;
    }

    void interrupt() noexcept override { m_inner->interrupt(); }

private:
    std::unique_ptr<MediaChannel> m_inner;
    std::size_t m_lossyPacket;
    std::uint32_t m_lost;
    std::size_t m_received = 0;
};

class LossyLink final : public Link
{
public:
    LossyLink(std::unique_ptr<Link> inner, std::size_t lossyPacket, std::uint32_t lost)
        : m_inner(std::move(inner)), m_lossyPacket(lossyPacket), m_lost(lost)
    {
    }

    TransportKind kind() const noexcept override { return m_inner->kind(); }
    const protocol::Welcome& welcome() const override { return m_inner->welcome(); }
    FrameChannel& control() override { return m_inner->control(); }

    Expected<std::unique_ptr<MediaChannel>, SessionFailure> openMedia(protocol::MediaChannel channel,
                                                                      std::stop_token stop) override
    {
        auto opened = m_inner->openMedia(channel, std::move(stop));
        if (!opened || channel != protocol::MediaChannel::Video) {
            return opened;
        }
        return std::unique_ptr<MediaChannel>(std::make_unique<LossyVideo>(std::move(*opened), m_lossyPacket, m_lost));
    }

    Expected<std::unique_ptr<FrameChannel>, SessionFailure> openBulk(std::stop_token stop) override
    {
        return m_inner->openBulk(std::move(stop));
    }

private:
    std::unique_ptr<Link> m_inner;
    std::size_t m_lossyPacket;
    std::uint32_t m_lost;
};

class LossyTransport final : public Transport
{
public:
    LossyTransport(std::unique_ptr<Transport> inner, std::size_t lossyPacket, std::uint32_t lost)
        : m_inner(std::move(inner)), m_lossyPacket(lossyPacket), m_lost(lost)
    {
    }

    Expected<std::unique_ptr<Link>, SessionFailure> establish(const Token& token, const std::string& clientVersion,
                                                              std::stop_token stop) override
    {
        auto link = m_inner->establish(token, clientVersion, std::move(stop));
        if (!link) {
            return link;
        }
        return std::unique_ptr<Link>(std::make_unique<LossyLink>(std::move(*link), m_lossyPacket, m_lost));
    }

private:
    std::unique_ptr<Transport> m_inner;
    std::size_t m_lossyPacket;
    std::uint32_t m_lost;
};

class LossyHost final : public ServerHost
{
public:
    LossyHost(FakeDeviceServer& server, std::size_t lossyPacket, std::uint32_t lost)
        : m_host(server), m_lossyPacket(lossyPacket), m_lost(lost)
    {
    }

    Expected<void, SessionFailure> start(const LaunchParams& params, Events& events, std::stop_token stop) override
    {
        return m_host.start(params, events, std::move(stop));
    }

    Expected<platform::TcpStream, SessionFailure> connect() override { return m_host.connect(); }

    std::unique_ptr<Transport> transport(std::chrono::milliseconds handshakeTimeout) override
    {
        return std::make_unique<LossyTransport>(ServerHost::transport(handshakeTimeout), m_lossyPacket, m_lost);
    }

    Expected<void, SessionFailure> restore(RestoreCause cause, std::chrono::steady_clock::time_point deadline,
                                           std::stop_token stop) override
    {
        return m_host.restore(cause, deadline, std::move(stop));
    }

    void stop(std::chrono::milliseconds grace) override { m_host.stop(grace); }

private:
    FakeServerHost m_host;
    std::size_t m_lossyPacket;
    std::uint32_t m_lost;
};

class Gate
{
public:
    void open()
    {
        {
            const std::lock_guard lock(m_mutex);
            m_open = true;
        }
        m_changed.notify_all();
    }

    void close()
    {
        const std::lock_guard lock(m_mutex);
        m_open = false;
    }

    void holdUntilOpened()
    {
        std::unique_lock lock(m_mutex);
        ++m_entered;
        m_enteredChanged.notify_all();
        m_changed.wait(lock, [this] { return m_open; });
    }

    bool waitForEntered(int count, std::chrono::milliseconds timeout = std::chrono::seconds(5))
    {
        std::unique_lock lock(m_mutex);
        return m_enteredChanged.wait_for(lock, timeout, [this, count] { return m_entered >= count; });
    }

    [[nodiscard]] int entered()
    {
        const std::lock_guard lock(m_mutex);
        return m_entered;
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    std::condition_variable m_enteredChanged;
    bool m_open = false;
    int m_entered = 0;
};

class GatedChannel final : public FrameChannel
{
public:
    GatedChannel(FrameChannel& inner, Gate& gate)
        : m_inner(inner), m_gate(gate)
    {
    }

    Expected<std::span<const std::uint8_t>, ChannelFailure> receive() override { return m_inner.receive(); }

    bool send(std::span<const std::uint8_t> frames) override
    {
        m_gate.holdUntilOpened();
        return m_inner.send(frames);
    }

    void setSendTimeout(std::chrono::milliseconds timeout) override { m_inner.setSendTimeout(timeout); }

    void drain(std::chrono::steady_clock::time_point deadline) override { m_inner.drain(deadline); }

    void interrupt() noexcept override
    {
        m_gate.open();
        m_inner.interrupt();
    }

    [[nodiscard]] std::string closedReason() override { return m_inner.closedReason(); }

    [[nodiscard]] bool interrupted() const noexcept override { return m_inner.interrupted(); }

private:
    FrameChannel& m_inner;
    Gate& m_gate;
};

class GatedLink final : public Link
{
public:
    GatedLink(std::unique_ptr<Link> inner, Gate& gate)
        : m_inner(std::move(inner)), m_control(m_inner->control(), gate)
    {
    }

    [[nodiscard]] TransportKind kind() const noexcept override { return m_inner->kind(); }
    [[nodiscard]] const protocol::Welcome& welcome() const override { return m_inner->welcome(); }
    FrameChannel& control() override { return m_control; }

    Expected<std::unique_ptr<MediaChannel>, SessionFailure> openMedia(protocol::MediaChannel channel,
                                                                      std::stop_token stop) override
    {
        return m_inner->openMedia(channel, std::move(stop));
    }

    Expected<std::unique_ptr<FrameChannel>, SessionFailure> openBulk(std::stop_token stop) override
    {
        return m_inner->openBulk(std::move(stop));
    }

private:
    std::unique_ptr<Link> m_inner;
    GatedChannel m_control;
};

class GatedTransport final : public Transport
{
public:
    GatedTransport(std::unique_ptr<Transport> inner, Gate& gate)
        : m_inner(std::move(inner)), m_gate(gate)
    {
    }

    Expected<std::unique_ptr<Link>, SessionFailure> establish(const Token& token, const std::string& clientVersion,
                                                              std::stop_token stop) override
    {
        auto link = m_inner->establish(token, clientVersion, std::move(stop));
        if (!link) {
            return link;
        }
        return std::unique_ptr<Link>(std::make_unique<GatedLink>(std::move(*link), m_gate));
    }

private:
    std::unique_ptr<Transport> m_inner;
    Gate& m_gate;
};

class GatedHost final : public ServerHost
{
public:
    GatedHost(FakeDeviceServer& server, Gate& gate)
        : m_host(server), m_gate(gate)
    {
    }

    Expected<void, SessionFailure> start(const LaunchParams& params, Events& events, std::stop_token stop) override
    {
        return m_host.start(params, events, std::move(stop));
    }

    Expected<platform::TcpStream, SessionFailure> connect() override { return m_host.connect(); }

    std::unique_ptr<Transport> transport(std::chrono::milliseconds handshakeTimeout) override
    {
        return std::make_unique<GatedTransport>(ServerHost::transport(handshakeTimeout), m_gate);
    }

    Expected<void, SessionFailure> restore(RestoreCause cause, std::chrono::steady_clock::time_point deadline,
                                           std::stop_token stop) override
    {
        return m_host.restore(cause, deadline, std::move(stop));
    }

    void stop(std::chrono::milliseconds grace) override { m_host.stop(grace); }

private:
    FakeServerHost m_host;
    Gate& m_gate;
};

protocol::TouchFrame touchFrame(protocol::TouchAction action, std::uint16_t x, std::uint16_t y)
{
    const bool lifting = action == protocol::TouchAction::Up || action == protocol::TouchAction::Cancel;
    protocol::TouchFrame touch;
    touch.videoSession = 1;
    protocol::TouchPoint point;
    point.action = action;
    point.pointerId = 4;
    point.x = x;
    point.y = y;
    point.pressure = lifting ? std::uint16_t{0} : std::uint16_t{0xFFFF};
    touch.points.push_back(point);
    return touch;
}

}

TEST_CASE("a session handshakes, streams video and delivers control messages in order")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));

    const auto welcomes = rig.listener.welcomes();
    REQUIRE(welcomes.size() == 1);
    CHECK(welcomes[0].serialNo == "FAKE0001");
    CHECK_FALSE(welcomes[0].resumed);
    CHECK(rig.listener.transports() == std::vector{TransportKind::AdbTunnel});
    const LaunchParams params = rig.host->params();
    CHECK(params.socketName.size() == std::string_view("gamescrcpy_").size() + 16);
    CHECK(params.socketName.starts_with("gamescrcpy_"));
    CHECK(std::ranges::any_of(params.token, [](std::uint8_t b) { return b != 0; }));

    REQUIRE(rig.listener.waitForVideo(4));
    const auto video = rig.listener.video();
    CHECK(video[0].kind == protocol::MediaKind::Session);
    CHECK(video[1].kind == protocol::MediaKind::Config);
    CHECK(video[2].kind == protocol::MediaKind::Frame);
    CHECK(video[3].session == 1);

    protocol::Key key;
    key.keycode = 66;
    protocol::Text text;
    text.text = "你好";
    CHECK(rig.session->send(touchDown()));
    CHECK(rig.session->send(key));
    CHECK(rig.session->send(text));
    REQUIRE(rig.server.waitForReceived<protocol::Text>(1));
    std::vector<protocol::ToServerMessage> sent = rig.server.receivedAll();
    std::erase_if(sent, [](const auto& message) {
        return std::holds_alternative<protocol::Ping>(message) || std::holds_alternative<protocol::ReceiverReport>(message);
    });
    REQUIRE(sent.size() == 4);
    CHECK(std::holds_alternative<protocol::ConfigureVideo>(sent[0]));
    CHECK(std::holds_alternative<protocol::TouchFrame>(sent[1]));
    CHECK(std::holds_alternative<protocol::Key>(sent[2]));
    CHECK(std::get<protocol::Text>(sent[3]).text == "你好");

    rig.session->stop();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Stopped));
    REQUIRE(rig.server.waitForReceived<protocol::Goodbye>(1));
    CHECK(rig.server.received<protocol::Goodbye>()[0].reason == protocol::ErrorCode::None);
    CHECK(rig.listener.phases() == std::vector<SessionPhase>{SessionPhase::Deploying, SessionPhase::Launching,
                                                             SessionPhase::Connecting, SessionPhase::Handshaking,
                                                             SessionPhase::Streaming, SessionPhase::Stopping,
                                                             SessionPhase::Stopped});
    CHECK(rig.host->stops() == 1);
    CHECK_FALSE(rig.session->send(key));
}

TEST_CASE("the client reports what the video channel received, every interval and when the session changes")
{
    FakeServerOptions serverOptions = streamingServer();
    std::size_t firstBytes = 0;
    for (const protocol::Bytes& packet : serverOptions.videoPackets) {
        firstBytes += packet.size();
    }
    protocol::VideoSessionInfo rotated;
    rotated.frameWidth = 2400;
    rotated.frameHeight = 1080;
    rotated.displayWidth = 2400;
    rotated.displayHeight = 1080;
    rotated.rotation = 1;
    const std::array<std::uint8_t, 8> config{0, 0, 0, 1, 0x67, 0x42, 0x00, 0x1F};
    const std::array<std::uint8_t, 6> frame{0, 0, 0, 1, 0x65, 0x88};
    serverOptions.videoPackets.push_back(*protocol::encodeVideoSession(2, rotated));
    serverOptions.videoPackets.push_back(*protocol::encodeMediaConfig(protocol::MediaChannel::Video, 2, config));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 2, {true, false}, 40'000, 7'000, frame));
    SessionOptions options = withVideo();
    options.reportInterval = 20ms;
    Rig rig(std::move(serverOptions), std::move(options));
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForReceived<protocol::ReceiverReport>(10));
    const auto reports = rig.server.received<protocol::ReceiverReport>();

    const auto second = std::ranges::find_if(reports, [](const auto& report) { return report.videoSession == 2; });
    REQUIRE(second != reports.end());
    std::uint32_t frames = 0;
    std::uint64_t bytes = 0;
    for (auto report = reports.begin(); report != second; ++report) {
        CHECK(report->videoSession == 1);
        frames += report->frames;
        bytes += report->bytes;
    }
    CHECK(frames == 2);
    CHECK(bytes == firstBytes);
    frames = 0;
    for (auto report = second; report != reports.end(); ++report) {
        CHECK(report->videoSession == 2);
        frames += report->frames;
    }
    CHECK(frames == 1);

    const auto both = std::ranges::find_if(reports, [](const auto& report) { return report.frames == 2; });
    if (both != reports.end()) {
        CHECK(both->delayMaxUs - both->delayMinUs <= 17'000);
        CHECK(both->delayMaxUs - both->delayMinUs > 10'000);
        CHECK(both->delayMeanUs == (both->delayMinUs + both->delayMaxUs) / 2);
    }
    CHECK(reports.back().frames == 0);
    CHECK(reports.back().delayMeanUs == 0);
    CHECK(reports.back().roundTripUs > 0);
}

TEST_CASE("heartbeats measure the round trip, the clock offset and the send delay")
{
    FakeServerOptions server;
    server.clockOffsetUs = 5'000'000;
    Rig rig(server);
    rig.session->start();
    REQUIRE(rig.listener.waitForHeartbeats(3));
    REQUIRE(rig.server.waitForReceived<protocol::Ping>(3));
    const Heartbeat last = rig.listener.heartbeats().back();
    CHECK(last.roundTrip < 500ms);
    CHECK(std::chrono::abs(last.clockOffset - 5s) < 100ms);
    CHECK(last.sendDelay < 500ms);
    CHECK(last.sendDelayMean <= last.sendDelay);
    CHECK(rig.server.received<protocol::Ping>().size() >= 3);
}

TEST_CASE("an input is followed by a Ping that times its injection, at most one every 100 ms")
{
    FakeServerOptions server = streamingServer();
    server.clockOffsetUs = 5'000'000;
    SessionOptions options = withVideo();
    options.pingInterval = 60s;
    Rig rig(server, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForHeartbeats(1));
    REQUIRE(rig.server.waitForReceived<protocol::Ping>(1));

    const auto micros = [] {
        return std::chrono::duration_cast<std::chrono::microseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    };
    struct Window {
        std::int64_t fromUs = 0;
        std::int64_t toUs = 0;
    };
    std::vector<Window> windows;
    const auto sendTimed = [&](const auto& message) {
        Window window;
        window.fromUs = micros();
        CHECK(rig.session->send(message));
        window.toUs = micros();
        windows.push_back(window);
    };

    protocol::Key key;
    key.keycode = 66;
    sendTimed(touchDown());
    sendTimed(touchDown());
    sendTimed(key);
    REQUIRE(rig.server.waitForReceived<protocol::TouchFrame>(2));
    REQUIRE(rig.server.waitForReceived<protocol::Key>(1));

    const std::size_t ticks = static_cast<std::size_t>(100ms / options.reportInterval) + 2;
    const std::size_t reportsBefore = rig.server.received<protocol::ReceiverReport>().size();
    REQUIRE(rig.server.waitForReceived<protocol::ReceiverReport>(reportsBefore + ticks));
    const std::size_t pingsBefore = rig.server.received<protocol::Ping>().size();
    sendTimed(touchDown());
    REQUIRE(rig.server.waitForReceived<protocol::TouchFrame>(3));
    REQUIRE(rig.server.waitForReceived<protocol::Ping>(pingsBefore + 1));

    const std::vector<protocol::ToServerMessage> recorded = rig.server.receivedAll();
    std::size_t inputs = 0;
    std::size_t probes = 0;
    std::size_t otherPings = 0;
    std::int64_t lastProbeUs = 0;
    bool lastInputProbed = false;
    for (std::size_t index = 0; index < recorded.size(); ++index) {
        const bool input = std::holds_alternative<protocol::TouchFrame>(recorded[index]) ||
                           std::holds_alternative<protocol::Key>(recorded[index]);
        if (!input) {
            if (std::holds_alternative<protocol::Ping>(recorded[index])) {
                ++otherPings;
            }
            continue;
        }
        REQUIRE(inputs < windows.size());
        const Window window = windows[inputs++];
        const auto* probe = index + 1 < recorded.size() ? std::get_if<protocol::Ping>(&recorded[index + 1]) : nullptr;
        lastInputProbed = probe != nullptr;
        if (probe == nullptr) {
            INFO("input " << inputs << " was sent " << window.fromUs - lastProbeUs << " us after the last probe");
            CHECK(window.fromUs - lastProbeUs < 100'000);
            continue;
        }
        const auto probeUs = static_cast<std::int64_t>(probe->clientTimeUs);
        INFO("input " << inputs << " was probed " << probeUs - lastProbeUs << " us after the last probe");
        CHECK(probeUs >= window.fromUs);
        CHECK(probeUs <= window.toUs);
        CHECK(probeUs - lastProbeUs >= 100'000);
        lastProbeUs = probeUs;
        ++probes;
        ++index;
    }
    CHECK(inputs == windows.size());
    CHECK(probes >= 2);
    CHECK(probes < inputs);
    CHECK(lastInputProbed);
    CHECK(otherPings == 1);

    const std::vector<Heartbeat> heartbeats = rig.listener.heartbeats();
    REQUIRE_FALSE(heartbeats.empty());
    for (const Heartbeat& heartbeat : heartbeats) {
        CHECK(heartbeat.sentUs > 0);
        const std::int64_t apart = heartbeat.serverTimeUs - heartbeat.sentUs;
        CHECK(apart >= 5'000'000);
        CHECK(apart <= 5'000'000 + heartbeat.roundTrip.count());
    }
}

TEST_CASE("a protocol version mismatch fails the handshake with a readable reason")
{
    FakeServerOptions server;
    server.protocolVersion = protocol::kProtocolVersion + 1;
    Rig rig(server);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    const SessionFailure failure = *rig.listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::HandshakeRejected);
    CHECK(failure.code == protocol::ErrorCode::VersionMismatch);
    CHECK(failure.phase == SessionPhase::Handshaking);
    const std::string theirs = "protocol " + std::to_string(protocol::kProtocolVersion + 1);
    const std::string ours = "protocol " + std::to_string(protocol::kProtocolVersion);
    CHECK(failure.detail.find(theirs) != std::string::npos);
    CHECK(failure.detail.find(ours) != std::string::npos);
    CHECK(rig.host->stops() == 1);
}

TEST_CASE("a wrong token is refused by the server")
{
    Rig rig;
    rig.host->useServerToken(Token{0x42});
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    const SessionFailure failure = *rig.listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::HandshakeRejected);
    CHECK(failure.code == protocol::ErrorCode::AuthenticationFailed);
}

TEST_CASE("a lost control connection resumes with the same token and the current video state")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForVideoOpens(1));
    protocol::SetVideoBitrate bitrate;
    bitrate.bitrate = 4'000'000;
    protocol::SetVideoPaused pause;
    pause.paused = true;
    CHECK(rig.session->send(bitrate));
    CHECK(rig.session->send(pause));
    REQUIRE(rig.server.waitForReceived<protocol::SetVideoPaused>(1));

    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    const SessionState reconnecting = *rig.listener.first(SessionPhase::Reconnecting);
    REQUIRE(reconnecting.failure);
    CHECK(reconnecting.failure->kind == FailureKind::ConnectionLost);
    CHECK(reconnecting.failure->phase == SessionPhase::Streaming);
    CHECK(rig.server.resumedFlags() == std::vector<bool>{false, true});
    CHECK(rig.listener.welcomes().back().resumed);
    CHECK(rig.listener.transports() == std::vector{TransportKind::AdbTunnel, TransportKind::AdbTunnel});
    REQUIRE(rig.server.waitForVideoOpens(2));
    REQUIRE(rig.server.waitForReceived<protocol::ConfigureVideo>(2));
    REQUIRE(rig.server.waitForReceived<protocol::SetVideoPaused>(2));
    CHECK(rig.server.received<protocol::ConfigureVideo>().back().bitrate == 4'000'000);
    CHECK(rig.server.received<protocol::SetVideoPaused>().back().paused);

    CHECK(rig.session->send(touchDown()));
    CHECK(rig.server.waitForReceived<protocol::TouchFrame>(1));

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.listener.videoOpenings() == 2);
    CHECK(rig.listener.videoClosings() == 2);
    CHECK(rig.listener.videoThreadCorrect());
}

TEST_CASE("R10: the picture priority is remembered and sent again after a resumption")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForVideoOpens(1));
    protocol::SetVideoPriority priority;
    priority.priority = protocol::VideoPriority::Quality;
    CHECK(rig.session->send(priority));
    REQUIRE(rig.server.waitForReceived<protocol::SetVideoPriority>(1));

    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    REQUIRE(rig.server.waitForVideoOpens(2));
    REQUIRE(rig.server.waitForReceived<protocol::SetVideoPriority>(2));
    CHECK(rig.server.received<protocol::SetVideoPriority>().back().priority == protocol::VideoPriority::Quality);

    protocol::SetVideoPriority changed;
    changed.priority = protocol::VideoPriority::Latency;
    CHECK(rig.session->send(changed));
    REQUIRE(rig.server.waitForReceived<protocol::SetVideoPriority>(3));
    CHECK(rig.server.received<protocol::SetVideoPriority>().back().priority == protocol::VideoPriority::Latency);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("audio streams on a channel of its own, reopened and reconfigured after a loss")
{
    Rig rig(audioServer(), withAudio());
    rig.session->start();
    REQUIRE(rig.listener.waitForAudio(3));
    const auto audio = rig.listener.audio();
    CHECK(audio[0].kind == protocol::MediaKind::Session);
    CHECK(audio[1].kind == protocol::MediaKind::Config);
    CHECK(audio[2].kind == protocol::MediaKind::Frame);
    REQUIRE(rig.listener.waitForVideo(4));
    REQUIRE(rig.server.waitForReceived<protocol::ConfigureAudio>(1));
    CHECK(rig.server.received<protocol::ConfigureAudio>()[0].bitrate == 128'000);

    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    REQUIRE(rig.server.waitForAudioOpens(2));
    REQUIRE(rig.server.waitForReceived<protocol::ConfigureAudio>(2));
    REQUIRE(rig.listener.waitForAudio(6));

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.listener.audioOpenings() == 2);
    CHECK(rig.listener.audioClosings() == 2);
    CHECK(rig.listener.audioThreadCorrect());
}

TEST_CASE("a device without audio streams video alone")
{
    FakeServerOptions server = audioServer();
    SUBCASE("the Welcome says so")
    {
        server.welcome.audioStatus = protocol::AudioStatus::UnsupportedAndroid;
    }
    SUBCASE("the audio channel is refused")
    {
        server.refuseAudio = true;
    }
    Rig rig(std::move(server), withAudio());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    REQUIRE(rig.server.waitForReceived<protocol::Goodbye>(1));
    CHECK(rig.server.audioOpens() == 0);
    CHECK(rig.listener.audioOpenings() == 0);
    CHECK(rig.server.received<protocol::ConfigureAudio>().empty());
}

TEST_CASE("R11: an audio channel the phone refuses is reported instead of leaving the sound switch on (S-067)")
{
    FakeServerOptions server = audioServer();
    server.refuseAudio = true;
    server.welcome.audioStatus = protocol::AudioStatus::Available;
    Rig rig(std::move(server), withAudio());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));
    CHECK(rig.listener.waitForAudioUnavailable());
    CHECK(rig.listener.audioUnavailable() == 1);
    CHECK(rig.listener.audioUnavailableReason().find("no audio") != std::string::npos);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R11: a bulk channel the phone refuses says why screenshots and the app list are unavailable (S-067)")
{
    SessionOptions options = withVideo();
    options.bulk = true;
    FakeServerOptions server = streamingServer();
    server.refuseBulk = true;
    Rig rig(std::move(server), options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));
    CHECK(rig.listener.waitForBulkUnavailable());
    CHECK(rig.listener.bulkUnavailable() == 1);
    CHECK(rig.listener.bulkUnavailableReason().find("no bulk channel") != std::string::npos);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("bulk replies arrive on a channel of their own, opened again after a loss")
{
    SessionOptions options = withVideo();
    options.bulk = true;
    Rig rig(streamingServer(), options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForBulkOpens(1));

    protocol::RequestAppList request;
    request.requestId = 3;
    request.includeSystem = true;
    REQUIRE(rig.session->send(request));
    REQUIRE(rig.server.waitForReceived<protocol::RequestAppList>(1));
    CHECK(rig.server.received<protocol::RequestAppList>()[0].requestId == 3);

    protocol::AppList list;
    list.requestId = 3;
    list.apps.push_back({.package = "com.example.game", .label = "Example", .versionCode = 41, .game = true});
    REQUIRE(rig.server.sendBulk(list));
    REQUIRE(rig.listener.waitForMessages(1));
    const auto messages = rig.listener.messages();
    const auto* listed = std::get_if<protocol::AppList>(&messages[0]);
    REQUIRE(listed != nullptr);
    CHECK(*listed == list);

    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    REQUIRE(rig.server.waitForBulkOpens(2));

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.listener.bulkOpenings() == 2);
    CHECK(rig.listener.bulkClosings() == 2);
}

TEST_CASE("a screenshot request is answered on the bulk channel with the whole picture or with why it failed")
{
    SessionOptions options = withVideo();
    options.bulk = true;
    Rig rig(streamingServer(), options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForBulkOpens(1));

    protocol::RequestScreenshot request;
    request.requestId = 21;
    request.displayId = 0;
    REQUIRE(rig.session->send(request));
    REQUIRE(rig.server.waitForReceived<protocol::RequestScreenshot>(1));
    CHECK(rig.server.received<protocol::RequestScreenshot>()[0] == request);

    protocol::Screenshot screenshot;
    screenshot.requestId = 21;
    screenshot.width = 1080;
    screenshot.height = 2400;
    screenshot.data.resize(std::size_t{9} << 20);
    for (std::size_t i = 0; i < screenshot.data.size(); ++i) {
        screenshot.data[i] = static_cast<std::uint8_t>((i * 31) ^ (i >> 13));
    }
    REQUIRE(rig.server.sendBulk(screenshot));
    REQUIRE(rig.listener.waitForMessages(1));
    {
        const auto messages = rig.listener.messages();
        const auto* arrived = std::get_if<protocol::Screenshot>(&messages[0]);
        REQUIRE(arrived != nullptr);
        CHECK(*arrived == screenshot);
    }

    request.requestId = 22;
    request.displayId = 7;
    REQUIRE(rig.session->send(request));
    REQUIRE(rig.server.waitForReceived<protocol::RequestScreenshot>(2));
    CHECK(rig.server.received<protocol::RequestScreenshot>()[1] == request);
    protocol::RequestFailed failed;
    failed.requestId = 22;
    failed.code = protocol::ErrorCode::NotFound;
    failed.message = "display 7 does not exist";
    REQUIRE(rig.server.sendBulk(failed));
    REQUIRE(rig.listener.waitForMessages(2));
    const auto messages = rig.listener.messages();
    const auto* refused = std::get_if<protocol::RequestFailed>(&messages[1]);
    REQUIRE(refused != nullptr);
    CHECK(*refused == failed);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("without asking for it a session opens no bulk channel")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));
    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.server.bulkOpens() == 0);
    CHECK(rig.listener.bulkOpenings() == 0);
}

TEST_CASE("R12: a session with no video opens no video channel and asks for no encoder, and still sends input")
{
    FakeServerOptions server = streamingServer();
    SessionOptions options = fastOptions();
    options.bulk = true;
    Rig rig(server, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForBulkOpens(1));
    CHECK(rig.server.videoOpens() == 0);
    CHECK(rig.listener.videoOpenings() == 0);
    CHECK(rig.server.received<protocol::ConfigureVideo>().empty());

    protocol::Key key;
    key.keycode = 4;
    CHECK(rig.session->send(key));
    REQUIRE(rig.server.waitForReceived<protocol::Key>(1));
    CHECK(rig.server.received<protocol::Key>()[0].keycode == 4);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.server.videoOpens() == 0);
    CHECK(rig.listener.welcomes().size() == 1);
}

TEST_CASE("R12: a session with audio but no video opens the audio channel alone")
{
    FakeServerOptions server = audioServer();
    SessionOptions options = fastOptions();
    protocol::ConfigureAudio audio;
    audio.enabled = true;
    audio.bitrate = 128'000;
    options.audio = audio;
    Rig rig(server, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForAudio(3));
    CHECK(rig.server.videoOpens() == 0);
    CHECK(rig.listener.videoOpenings() == 0);
    CHECK(rig.server.received<protocol::ConfigureVideo>().empty());

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("resumption waits for the device instead of retrying, and resumes when it is back")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    const int connectionsBefore = rig.server.connections();

    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(2));
    std::this_thread::sleep_for(200ms);
    CHECK(rig.server.connections() == connectionsBefore + 1);
    CHECK(rig.host->restores() == 2);

    rig.server.setMode(FakeDeviceServer::Mode::Normal);
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    CHECK(rig.server.resumedFlags() == std::vector<bool>{false, true});
}

TEST_CASE("resumption gives up once the server's linger time has passed")
{
    SessionOptions options = fastOptions();
    options.linger = 300ms;
    Rig rig({}, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    const SessionFailure failure = *rig.listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::ConnectionLost);
    CHECK(failure.phase == SessionPhase::Reconnecting);
    CHECK(failure.detail.find("not resumed") != std::string::npos);
}

TEST_CASE("missing pongs count as a lost connection, which then resumes")
{
    SessionOptions options = fastOptions();
    options.pingInterval = 30ms;
    options.pongTimeout = 200ms;
    Rig rig({}, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.server.setAnswerPings(false);
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    const SessionState reconnecting = *rig.listener.first(SessionPhase::Reconnecting);
    CHECK(reconnecting.failure->detail.find("no Pong") != std::string::npos);
    rig.server.setAnswerPings(true);
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    CHECK(rig.server.waitForHandshakes(2));
}

TEST_CASE("the server's goodbye ends the session with its reason")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    protocol::ServerGoodbye goodbye;
    goodbye.reason = protocol::ErrorCode::EncoderFailure;
    goodbye.message = "encoder died";
    REQUIRE(rig.server.sendControl(goodbye));
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    const SessionFailure failure = *rig.listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::ServerEnded);
    CHECK(failure.code == protocol::ErrorCode::EncoderFailure);
    CHECK(failure.detail.find("encoder died") != std::string::npos);
}

TEST_CASE("R11: the first try after the link drops goes at once, and a try that failed waits for something new")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(2));
    CHECK_FALSE(rig.host->waitForRestores(3, 300ms));
    const auto causes = rig.host->causes();
    REQUIRE(causes.size() == 2);
    CHECK(causes[0] == RestoreCause::LinkLost);
    CHECK(causes[1] != RestoreCause::LinkLost);
    rig.server.setMode(FakeDeviceServer::Mode::Normal);
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R11: a channel that will not open waits for the server to say something new, not for the device")
{
    SessionOptions options = fastOptions();
    options.linger = 30s;
    Rig rig({}, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.host->failRestores(1, failureOf(FailureKind::ConnectFailed, "the server did not open the video channel"));
    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(2));
    CHECK_FALSE(rig.host->waitForRestores(3, 300ms));
    const auto causes = rig.host->causes();
    REQUIRE(causes.size() == 2);
    CHECK(causes[0] == RestoreCause::LinkLost);
    CHECK(causes[1] == RestoreCause::ChannelOrHandshake);
    rig.host->serverSpoke();
    REQUIRE(rig.host->waitForRestores(3));
    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd(30s));
}

TEST_CASE("R11: a try that lost the transport waits for the device to come back")
{
    SessionOptions options = fastOptions();
    options.linger = 30s;
    Rig rig({}, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.host->failRestores(1, failureOf(FailureKind::ConnectionLost, "adb lost the device"));
    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(2));
    rig.host->serverSpoke();
    CHECK_FALSE(rig.host->waitForRestores(3, 300ms));
    const auto causes = rig.host->causes();
    REQUIRE(causes.size() == 2);
    CHECK(causes[0] == RestoreCause::LinkLost);
    CHECK(causes[1] == RestoreCause::TransportLost);
    rig.server.setMode(FakeDeviceServer::Mode::Normal);
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd(30s));
}

TEST_CASE("a server that exits while reconnecting fails the session at once")
{
    SessionOptions options = fastOptions();
    options.linger = 30s;
    Rig rig({}, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.host->waitForRestores(2));
    const auto ended = std::chrono::steady_clock::now();
    rig.host->endServer(failureOf(FailureKind::ServerEnded, "the server exited with 1"));
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed, 1, 2s));
    CHECK(std::chrono::steady_clock::now() - ended < 1s);
    CHECK(rig.listener.first(SessionPhase::Failed)->failure->kind == FailureKind::ServerEnded);
}

TEST_CASE("R11: a channel we interrupted is not a failure, and a channel the phone dropped is")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.listener.phases().back() == SessionPhase::Stopped);
    CHECK_FALSE(rig.listener.failure().has_value());

    Rig dropped;
    dropped.session->start();
    REQUIRE(dropped.listener.waitForPhase(SessionPhase::Streaming));
    dropped.server.dropControl();
    REQUIRE(dropped.listener.waitForPhase(SessionPhase::Reconnecting));
    dropped.server.setMode(FakeDeviceServer::Mode::Silent);
    dropped.session->stop();
    REQUIRE(dropped.listener.waitForEnd());
    CHECK(dropped.listener.phases().back() == SessionPhase::Stopped);
}

TEST_CASE("malformed data from the server ends the session as a protocol error")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    const std::array<std::uint8_t, 6> unknown{0x89, 0x99, 0, 0, 0, 0};
    REQUIRE(rig.server.sendControlBytes(unknown));
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    CHECK(rig.listener.first(SessionPhase::Failed)->failure->kind == FailureKind::ProtocolError);
    REQUIRE(rig.server.waitForReceived<protocol::Goodbye>(1));
    CHECK(rig.server.received<protocol::Goodbye>()[0].reason == protocol::ErrorCode::MalformedFrame);
}

TEST_CASE("server messages reach the listener in order")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    protocol::Notice notice;
    notice.level = protocol::NoticeLevel::Warning;
    notice.code = protocol::ErrorCode::PermissionDenied;
    notice.message = "injection denied";
    protocol::DisplayChanged changed;
    changed.display.width = 2400;
    changed.display.height = 1080;
    REQUIRE(rig.server.sendControl(notice));
    REQUIRE(rig.server.sendControl(changed));
    REQUIRE(rig.listener.waitForMessages(2));
    const auto messages = rig.listener.messages();
    CHECK(std::get<protocol::Notice>(messages[0]).message == "injection denied");
    CHECK(std::get<protocol::DisplayChanged>(messages[1]).display.width == 2400);
}

TEST_CASE("stopping interrupts a handshake the server never answers")
{
    SessionOptions options = fastOptions();
    options.handshakeTimeout = 30s;
    Rig rig({}, options);
    rig.server.setMode(FakeDeviceServer::Mode::Silent);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Handshaking));
    REQUIRE(rig.server.waitForConnections(1));
    const auto stopped = std::chrono::steady_clock::now();
    rig.session->stop();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Stopped, 1, 5s));
    CHECK(std::chrono::steady_clock::now() - stopped < 1s);
    CHECK(rig.host->stops() == 1);
}

TEST_CASE("a session stopped before it starts never starts the server")
{
    Rig rig;
    rig.session->stop();
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Stopped));
    CHECK(rig.listener.phases() == std::vector<SessionPhase>{SessionPhase::Stopping, SessionPhase::Stopped});
    CHECK(rig.host->params().socketName.empty());
    CHECK(rig.host->stops() == 1);
}

TEST_CASE("a failed start keeps its kind and the phase it happened in")
{
    Rig rig;
    rig.host->failStart(SessionPhase::Deploying, failureOf(FailureKind::DeviceUnauthorized, "device unauthorized"));
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    const SessionFailure failure = *rig.listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::DeviceUnauthorized);
    CHECK(failure.phase == SessionPhase::Deploying);
    CHECK(rig.host->stops() == 1);
    CHECK(rig.server.connections() == 0);
}

TEST_CASE("sessions leave no thread behind")
{
    for (int i = 0; i < 20; ++i) {
        Rig rig(streamingServer(), withVideo());
        rig.session->start();
        REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
        REQUIRE(rig.listener.waitForVideo(1));
        if (i == 0) {
            CHECK(waitForSessionThreads(4));
        }
        CHECK(rig.session->send(touchDown()));
        rig.session->stop();
        REQUIRE(rig.listener.waitForPhase(SessionPhase::Stopped));
    }
    CHECK(sessionThreads() == 0);
}

TEST_CASE("ADR-0114: a lost video packet holds the frames back until a key frame, and the pause is reported once")
{
    FakeServerOptions serverOptions = streamingServer();
    const std::array<std::uint8_t, 7> held{0, 0, 0, 1, 0x41, 0x9A, 0x02};
    const std::array<std::uint8_t, 8> recovery{0, 0, 0, 1, 0x65, 0x88, 0x84, 0x01};
    const std::array<std::uint8_t, 9> next{0, 0, 0, 1, 0x41, 0x9A, 0x04, 0x00, 0x01};
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, held));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 50'000, 9'000, held));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {true, false}, 67'000, 9'000, recovery));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 83'000, 9'000, next));
    constexpr std::size_t kLossyPacket = 3;
    constexpr std::uint32_t kLost = 3;
    FakeDeviceServer server(std::move(serverOptions));
    RecordingListener listener;
    Session session(std::make_unique<LossyHost>(server, kLossyPacket, kLost), withVideo(), listener);
    session.start();
    REQUIRE(listener.waitForStalls(1));
    REQUIRE(listener.waitForVideo(5));

    const auto stalls = listener.stalls();
    REQUIRE(stalls.size() == 1);
    CHECK(stalls[0].lostPackets == 3);
    CHECK(stalls[0].keyFrameRequests >= 1);
    const auto video = listener.video();
    REQUIRE(video.size() == 5);
    CHECK(video[0].kind == protocol::MediaKind::Session);
    CHECK(video[1].kind == protocol::MediaKind::Config);
    CHECK(video[2].size == 6);
    CHECK(video[3].size == recovery.size());
    CHECK(video[4].size == next.size());
    CHECK(listener.videoThreadCorrect());
    REQUIRE(server.waitForReceived<protocol::RequestKeyFrame>(1));

    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R10: the video reader reports the start of the wait for a key frame and the key frame that ends it")
{
    FakeServerOptions serverOptions = streamingServer();
    const std::array<std::uint8_t, 7> held{0, 0, 0, 1, 0x41, 0x9A, 0x02};
    const std::array<std::uint8_t, 8> recovery{0, 0, 0, 1, 0x65, 0x88, 0x84, 0x01};
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, held));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {true, false}, 50'000, 9'000, recovery));
    constexpr std::size_t kLossyPacket = 3;
    FakeDeviceServer server(std::move(serverOptions));
    RecordingListener listener;
    Session session(std::make_unique<LossyHost>(server, kLossyPacket, 3), withVideo(), listener);
    session.start();
    REQUIRE(listener.waitForKeyFrameWaits(2));

    CHECK(listener.keyFrameWaits() == std::vector<bool>{true, false});
    CHECK(listener.videoThreadCorrect());

    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R11: a session says when it has stopped, and a stop that has not finished says so")
{
    Rig rig;
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.session->stop();
    CHECK(rig.session->waitStopped(5s));
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.session->waitStopped(0ms));
}

TEST_CASE("R11: a session that is still streaming does not claim to have stopped")
{
    SessionOptions options = fastOptions();
    options.linger = 30s;
    Rig rig({}, options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    CHECK_FALSE(rig.session->waitStopped(20ms));
    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.session->waitStopped(5s));
}

TEST_CASE("R11: the control queue says how many bytes are waiting for the link")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));
    CHECK(session.controlBacklog() == 0);

    protocol::Key key;
    key.keycode = 66;
    CHECK(session.send(key));
    CHECK(session.controlBacklog() > 0);

    gate.open();
    REQUIRE(server.waitForReceived<protocol::Key>(1));
    CHECK(session.controlBacklog() < 1024);
    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("ADR-0115: a stalled control queue refuses touch frames that waited too long and keeps keys and text")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = std::numeric_limits<std::size_t>::max();
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.setTouchWaitLimit(5ms);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    CHECK(session.send(touchFrame(protocol::TouchAction::Down, 100, 200)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 101, 200)));

    int acceptedMoves = 0;
    std::vector<std::uint16_t> acceptedAt;
    bool refusedAtLeastOnce = false;
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    for (int i = 0; i < 20000 && std::chrono::steady_clock::now() < deadline; ++i) {
        const auto x = static_cast<std::uint16_t>(110 + i % 1000);
        if (session.send(touchFrame(protocol::TouchAction::Move, x, 200))) {
            REQUIRE_MESSAGE(!refusedAtLeastOnce,
                            "a move was taken after one had been refused while the writer was stalled");
            ++acceptedMoves;
            acceptedAt.push_back(x);
            continue;
        }
        refusedAtLeastOnce = true;
    }
    CHECK(refusedAtLeastOnce);

    protocol::Key key;
    key.keycode = 66;
    protocol::Text text;
    text.text = "hello";
    CHECK(session.send(touchFrame(protocol::TouchAction::Down, 300, 300)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Up, 300, 300)));
    CHECK(session.send(key));
    CHECK(session.send(text));

    gate.open();
    REQUIRE(server.waitForReceived<protocol::Text>(1));

    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 500, 300)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Up, 500, 300)));
    REQUIRE(server.waitForReceived<protocol::TouchFrame>(6 + static_cast<std::size_t>(acceptedMoves)));

    std::vector<protocol::ToServerMessage> sent = server.receivedAll();
    std::erase_if(sent, [](const auto& message) {
        return std::holds_alternative<protocol::Ping>(message) ||
               std::holds_alternative<protocol::ReceiverReport>(message);
    });
    REQUIRE(sent.size() == 8 + static_cast<std::size_t>(acceptedMoves));
    const auto* press = std::get_if<protocol::TouchFrame>(&sent[0]);
    const auto* held = std::get_if<protocol::TouchFrame>(&sent[1]);
    for (std::size_t index = 0; index < static_cast<std::size_t>(acceptedMoves); ++index) {
        const auto* taken = std::get_if<protocol::TouchFrame>(&sent[2 + index]);
        REQUIRE(taken != nullptr);
        CHECK(taken->points[0].action == protocol::TouchAction::Move);
        CHECK(taken->points[0].x == acceptedAt[index]);
    }
    const std::size_t after = 2 + static_cast<std::size_t>(acceptedMoves);
    const auto* tapDown = std::get_if<protocol::TouchFrame>(&sent[after]);
    const auto* tapUp = std::get_if<protocol::TouchFrame>(&sent[after + 1]);
    const auto* latest = std::get_if<protocol::TouchFrame>(&sent[after + 4]);
    const auto* release = std::get_if<protocol::TouchFrame>(&sent[after + 5]);
    REQUIRE(press != nullptr);
    REQUIRE(held != nullptr);
    REQUIRE(tapDown != nullptr);
    REQUIRE(tapUp != nullptr);
    REQUIRE(std::holds_alternative<protocol::Key>(sent[after + 2]));
    REQUIRE(std::holds_alternative<protocol::Text>(sent[after + 3]));
    REQUIRE(latest != nullptr);
    REQUIRE(release != nullptr);
    CHECK(press->points[0].action == protocol::TouchAction::Down);
    CHECK(press->points[0].x == 100);
    CHECK(held->points[0].action == protocol::TouchAction::Move);
    CHECK(held->points[0].x == 101);
    CHECK(tapDown->points[0].action == protocol::TouchAction::Down);
    CHECK(tapDown->points[0].x == 300);
    CHECK(tapUp->points[0].action == protocol::TouchAction::Up);
    CHECK(tapUp->points[0].x == 300);
    CHECK(std::get<protocol::Text>(sent[after + 3]).text == "hello");
    CHECK(latest->points[0].action == protocol::TouchAction::Move);
    CHECK(latest->points[0].x == 500);
    CHECK(release->points[0].action == protocol::TouchAction::Up);
    CHECK(release->points[0].x == 500);

    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R11: a control writer that keeps up never refuses a touch frame, and every frame arrives in order")
{
    Rig rig({}, fastOptions());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));

    constexpr std::size_t kFrames = 2'000;
    int refused = 0;
    for (std::size_t i = 0; i < kFrames; ++i) {
        const auto x = static_cast<std::uint16_t>(i + 1);
        if (!rig.session->send(touchFrame(protocol::TouchAction::Move, x, 200))) {
            ++refused;
            continue;
        }
        REQUIRE(rig.server.waitForReceived<protocol::TouchFrame>(i + 1));
    }
    CHECK(refused == 0);
    const auto frames = rig.server.received<protocol::TouchFrame>();
    REQUIRE(frames.size() == kFrames);
    bool ordered = true;
    for (std::size_t i = 0; i < kFrames; ++i) {
        ordered = ordered && frames[i].points[0].x == static_cast<std::uint16_t>(i + 1);
    }
    CHECK(ordered);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R12: keys keep their last state when the control queue merges, and a press already sent is lifted")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 8;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    protocol::Key down;
    down.keycode = 29;
    down.action = protocol::KeyAction::Down;
    protocol::Key up;
    up.keycode = 29;
    up.action = protocol::KeyAction::Up;
    CHECK(session.send(down));
    gate.open();
    REQUIRE(server.waitForReceived<protocol::Key>(1));
    gate.close();

    CHECK(session.send(up));
    CHECK(session.send(down));
    CHECK(session.send(up));
    CHECK(session.mergedInputs() > 0);

    gate.open();
    session.stop();
    REQUIRE(listener.waitForEnd());

    const std::vector<protocol::Key> keys = server.received<protocol::Key>();
    REQUIRE(keys.size() >= 2);
    CHECK(keys.front().action == protocol::KeyAction::Down);
    CHECK(keys.back().action == protocol::KeyAction::Up);
    CHECK(std::ranges::count(keys, protocol::KeyAction::Down, &protocol::Key::action) == 1);
    CHECK(std::ranges::all_of(keys, [](const protocol::Key& key) { return key.keycode == 29; }));
}

TEST_CASE("R12: a press merged into the queue while the phone already holds that key is not sent a second time")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 8;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    protocol::Key down;
    down.keycode = 29;
    down.action = protocol::KeyAction::Down;
    protocol::Key up;
    up.keycode = 29;
    up.action = protocol::KeyAction::Up;
    CHECK(session.send(down));
    gate.open();
    REQUIRE(server.waitForReceived<protocol::Key>(1));
    gate.close();

    protocol::SetVideoBitrate stall;
    stall.bitrate = 4'000'000;
    const int entered = gate.entered();
    CHECK(session.send(stall));
    REQUIRE(gate.waitForEntered(entered + 1));

    CHECK(session.send(up));
    CHECK(session.send(down));
    CHECK(session.mergedInputs() > 0);

    gate.open();
    protocol::SetVideoBitrate barrier;
    barrier.bitrate = 3'000'000;
    CHECK(session.send(barrier));
    REQUIRE(server.waitForReceived<protocol::SetVideoBitrate>(2));

    CHECK(session.send(up));
    REQUIRE(server.waitForReceived<protocol::Key>(2));
    session.stop();
    REQUIRE(listener.waitForEnd());

    const std::vector<protocol::Key> keys = server.received<protocol::Key>();
    REQUIRE(keys.size() == 2);
    CHECK(keys.front().action == protocol::KeyAction::Down);
    CHECK(keys.back().action == protocol::KeyAction::Up);
}

TEST_CASE("R12: a stalled control queue merges input by kind and keeps every press lifted")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 8;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.setTouchWaitLimit(std::chrono::seconds(60));
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    protocol::Text first;
    first.text = "abc";
    protocol::Text second;
    second.text = "xyz";
    CHECK(session.send(first));
    CHECK(session.send(second));

    protocol::UhidInput older;
    older.id = 3;
    older.report = {1, 2, 3};
    protocol::UhidInput newer;
    newer.id = 3;
    newer.report = {4, 5, 6};
    CHECK(session.send(older));
    CHECK(session.send(newer));

    CHECK(session.send(touchFrame(protocol::TouchAction::Down, 100, 100)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 110, 100)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 120, 100)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Up, 120, 100)));

    protocol::SetVideoBitrate other;
    other.bitrate = 4'000'000;
    CHECK(session.send(other));
    CHECK(session.mergedInputs() > 0);

    gate.open();
    REQUIRE(server.waitForReceived<protocol::SetVideoBitrate>(1));

    const std::vector<protocol::ToServerMessage> sent = server.receivedAll();
    std::vector<protocol::Key> keys;
    std::vector<protocol::Text> texts;
    std::vector<protocol::UhidInput> reports;
    std::vector<protocol::TouchFrame> touches;
    bool sawOther = false;
    for (const protocol::ToServerMessage& message : sent) {
        if (const auto* key = std::get_if<protocol::Key>(&message)) {
            keys.push_back(*key);
        } else if (const auto* text = std::get_if<protocol::Text>(&message)) {
            texts.push_back(*text);
        } else if (const auto* report = std::get_if<protocol::UhidInput>(&message)) {
            reports.push_back(*report);
        } else if (const auto* touch = std::get_if<protocol::TouchFrame>(&message)) {
            touches.push_back(*touch);
        } else if (std::holds_alternative<protocol::SetVideoBitrate>(message)) {
            sawOther = true;
        }
    }
    CHECK(sawOther);
    REQUIRE(texts.size() == 1);
    CHECK(texts[0].text == "xyz");
    REQUIRE(reports.size() == 1);
    CHECK(reports[0].report == protocol::Bytes{4, 5, 6});
    REQUIRE(touches.size() == 3);
    CHECK(touches[0].points[0].action == protocol::TouchAction::Down);
    CHECK(touches[0].points[0].x == 100);
    CHECK(touches[1].points[0].action == protocol::TouchAction::Move);
    CHECK(touches[1].points[0].x == 120);
    CHECK(touches[2].points[0].action == protocol::TouchAction::Up);
    CHECK(touches[2].points[0].x == 120);
    CHECK(keys.empty());

    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R12: a key pressed and released while the link is behind is never left down on the phone")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 16;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    protocol::Key down;
    down.keycode = 62;
    down.action = protocol::KeyAction::Down;
    protocol::Key up;
    up.keycode = 62;
    up.action = protocol::KeyAction::Up;
    CHECK(session.send(down));
    CHECK(session.send(up));

    gate.open();
    session.stop();
    REQUIRE(listener.waitForEnd());

    std::vector<protocol::Key> keys = server.received<protocol::Key>();
    std::erase_if(keys, [](const protocol::Key& key) { return key.keycode != 62; });
    CHECK(keys.empty());
}

TEST_CASE("R12: a touch the phone already holds is lifted after the queue merges the moves in between")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 1;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.setTouchWaitLimit(std::chrono::seconds(60));
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    CHECK(session.send(touchFrame(protocol::TouchAction::Down, 40, 40)));
    gate.open();
    REQUIRE(server.waitForReceived<protocol::TouchFrame>(1));
    gate.close();
    const int entered = gate.entered();
    protocol::Text text;
    text.text = "hold";
    CHECK(session.send(text));
    REQUIRE(gate.waitForEntered(entered + 1));

    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 60, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 80, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 100, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 110, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 120, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Up, 120, 40)));
    CHECK(session.mergedInputs() > 0);

    gate.open();
    REQUIRE(server.waitForReceived<protocol::TouchFrame>(3));
    session.stop();
    REQUIRE(listener.waitForEnd());

    const auto frames = server.received<protocol::TouchFrame>();
    REQUIRE(frames.size() == 3);
    CHECK(frames[0].points[0].action == protocol::TouchAction::Down);
    CHECK(frames[1].points[0].action == protocol::TouchAction::Move);
    CHECK(frames[1].points[0].x == 120);
    CHECK(frames[2].points[0].action == protocol::TouchAction::Up);
    CHECK(frames[2].points[0].x == 120);
}

TEST_CASE("R12: a touch pressed and lifted while the queue is full still reaches the phone as a press and a lift")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 48;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    CHECK(session.send(touchFrame(protocol::TouchAction::Down, 40, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 60, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 80, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Move, 120, 40)));
    CHECK(session.send(touchFrame(protocol::TouchAction::Up, 120, 40)));

    gate.open();
    REQUIRE(server.waitForReceived<protocol::TouchFrame>(1));
    session.stop();
    REQUIRE(listener.waitForEnd());

    const auto frames = server.received<protocol::TouchFrame>();
    REQUIRE(frames.size() == 3);
    CHECK(frames[0].points[0].action == protocol::TouchAction::Down);
    CHECK(frames[0].points[0].x == 40);
    CHECK(frames[1].points[0].action == protocol::TouchAction::Move);
    CHECK(frames[1].points[0].x == 120);
    CHECK(frames[2].points[0].action == protocol::TouchAction::Up);
    CHECK(frames[2].points[0].x == 120);
}

TEST_CASE("R12: what is queued after the merge keeps its order with the kinds that never merge")
{
    FakeDeviceServer server;
    RecordingListener listener;
    Gate gate;
    SessionOptions options = fastOptions();
    options.pingInterval = 60s;
    options.controlQueueLimit = 16;
    Session session(std::make_unique<GatedHost>(server, gate), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(gate.waitForEntered(1));

    protocol::SetClipboard clipboard;
    clipboard.sequence = 1;
    clipboard.text = "before";
    CHECK(session.send(clipboard));
    protocol::Text text;
    text.text = "hello";
    CHECK(session.send(text));
    protocol::SetVideoBitrate bitrate;
    bitrate.bitrate = 2'000'000;
    CHECK(session.send(bitrate));
    protocol::Text again;
    again.text = "world";
    CHECK(session.send(again));
    protocol::SetClipboard late;
    late.sequence = 2;
    late.text = "after";
    CHECK(session.send(late));
    for (int i = 0; i < 40; ++i) {
        CHECK(session.send(touchFrame(protocol::TouchAction::Down, static_cast<std::uint16_t>(200 + i), 300)));
        CHECK(session.send(touchFrame(protocol::TouchAction::Up, static_cast<std::uint16_t>(200 + i), 300)));
    }

    gate.open();
    REQUIRE(server.waitForReceived<protocol::SetClipboard>(2));
    session.stop();
    REQUIRE(listener.waitForEnd());

    std::vector<std::string> order;
    for (const protocol::ToServerMessage& message : server.receivedAll()) {
        if (const auto* clip = std::get_if<protocol::SetClipboard>(&message)) {
            order.push_back("clipboard:" + clip->text);
        } else if (const auto* typed = std::get_if<protocol::Text>(&message)) {
            order.push_back("text:" + typed->text);
        } else if (std::holds_alternative<protocol::SetVideoBitrate>(message)) {
            order.push_back("bitrate");
        }
    }
    REQUIRE(order.size() == 4);
    CHECK(order[0] == "clipboard:before");
    CHECK(order[1] == "bitrate");
    CHECK(order[2] == "text:world");
    CHECK(order[3] == "clipboard:after");
}

TEST_CASE("R10: while it waits for a key frame the session asks again every 500 ms even when no packet arrives")
{
    FakeServerOptions serverOptions;
    protocol::VideoSessionInfo info;
    info.frameWidth = 1080;
    info.frameHeight = 2400;
    info.displayWidth = 1080;
    info.displayHeight = 2400;
    const std::array<std::uint8_t, 8> config{0, 0, 0, 1, 0x67, 0x42, 0x00, 0x1F};
    const std::array<std::uint8_t, 7> held{0, 0, 0, 1, 0x41, 0x9A, 0x02};
    serverOptions.videoPackets.push_back(*protocol::encodeVideoSession(1, info));
    serverOptions.videoPackets.push_back(*protocol::encodeMediaConfig(protocol::MediaChannel::Video, 1, config));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, held));
    FakeDeviceServer server(std::move(serverOptions));
    RecordingListener listener;
    Session session(std::make_unique<LossyHost>(server, 2, 3), withVideo(), listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(listener.waitForKeyFrameWaits(1));
    CHECK(listener.keyFrameWaits() == std::vector<bool>{true});
    REQUIRE(server.waitForReceived<protocol::RequestKeyFrame>(1));

    REQUIRE(server.waitForReceived<protocol::RequestKeyFrame>(4, 2'500ms));

    const std::array<std::uint8_t, 8> keyFrame{0, 0, 0, 1, 0x65, 0x88, 0x84, 0x01};
    REQUIRE(server.sendVideoBytes(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {true, false}, 50'000, 9'000, keyFrame)));
    REQUIRE(listener.waitForKeyFrameWaits(2));
    CHECK(listener.keyFrameWaits() == std::vector<bool>{true, false});

    const std::size_t askedCount = server.received<protocol::RequestKeyFrame>().size();
    std::this_thread::sleep_for(1'200ms);
    CHECK(server.received<protocol::RequestKeyFrame>().size() == askedCount);

    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R10: needKeyFrame makes the session wait for one and ask again, and a key frame ends both")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));
    CHECK(rig.listener.keyFrameWaits().empty());

    CHECK(rig.session->needKeyFrame());
    REQUIRE(rig.server.waitForReceived<protocol::RequestKeyFrame>(1));
    REQUIRE(rig.server.waitForReceived<protocol::RequestKeyFrame>(3, 2'500ms));

    const std::array<std::uint8_t, 8> keyFrame{0, 0, 0, 1, 0x65, 0x88, 0x84, 0x01};
    REQUIRE(rig.server.sendVideoBytes(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {true, false}, 100'000, 9'000, keyFrame)));
    REQUIRE(rig.listener.waitForStalls(1));
    const auto stalls = rig.listener.stalls();
    REQUIRE(stalls.size() == 1);
    CHECK(stalls[0].keyFrameRequests >= 2);

    const std::size_t asked = rig.server.received<protocol::RequestKeyFrame>().size();
    std::this_thread::sleep_for(1'200ms);
    CHECK(rig.server.received<protocol::RequestKeyFrame>().size() == asked);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK_FALSE(rig.session->needKeyFrame());
}

TEST_CASE("R11: a key still held while the session reconnects is pressed again on the phone when it comes back")
{
    Rig rig(streamingServer(), withVideo());
    rig.host->holdRestore();
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForVideoOpens(1));

    protocol::Key down;
    down.keycode = 29;
    down.action = protocol::KeyAction::Down;
    CHECK(rig.session->send(down));
    REQUIRE(rig.server.waitForReceived<protocol::Key>(1));

    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(1));

    protocol::Text text;
    text.text = "hello";
    CHECK(rig.session->send(text));

    protocol::UhidInput report;
    report.id = 7;
    report.report = {1, 2, 3};
    CHECK_FALSE(rig.session->send(report));

    CHECK_FALSE(rig.session->send(touchFrame(protocol::TouchAction::Move, 300, 300)));

    rig.host->letRestore();
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));

    REQUIRE(rig.server.waitForReceived<protocol::Key>(2));
    const auto keys = rig.server.received<protocol::Key>();
    CHECK(keys.back().action == protocol::KeyAction::Down);
    CHECK(keys.back().keycode == 29);
    REQUIRE(rig.server.waitForReceived<protocol::Text>(1));
    CHECK(rig.server.received<protocol::Text>().back().text == "hello");
    CHECK(rig.server.received<protocol::UhidInput>().empty());
    CHECK(rig.server.received<protocol::TouchFrame>().empty());

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R11: a key pressed and released while the session reconnects leaves nothing held on the phone")
{
    Rig rig(streamingServer(), withVideo());
    rig.host->holdRestore();
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(1));

    protocol::Key down;
    down.keycode = 62;
    down.action = protocol::KeyAction::Down;
    CHECK(rig.session->send(down));
    protocol::Key up;
    up.keycode = 62;
    up.action = protocol::KeyAction::Up;
    CHECK(rig.session->send(up));

    rig.host->letRestore();
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    CHECK(rig.server.received<protocol::Key>().empty());
}

TEST_CASE("R11: the last piece of text wins when the session comes back, and UHID messages wait for their devices to be made again")
{
    Rig rig(streamingServer(), withVideo());
    rig.host->holdRestore();
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(1));

    protocol::Text first;
    first.text = "one";
    CHECK(rig.session->send(first));
    protocol::Text second;
    second.text = "two";
    CHECK(rig.session->send(second));

    protocol::UhidCreate create;
    create.id = 9;
    create.reportDescriptor = {0x05, 0x01};
    CHECK_FALSE(rig.session->send(create));
    protocol::UhidInput report;
    report.id = 9;
    report.report = {0xAB};
    CHECK_FALSE(rig.session->send(report));
    protocol::UhidDestroy gone;
    gone.id = 9;
    CHECK_FALSE(rig.session->send(gone));

    rig.host->letRestore();
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    REQUIRE(rig.server.waitForReceived<protocol::Text>(1));

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
    const auto texts = rig.server.received<protocol::Text>();
    REQUIRE(texts.size() == 1);
    CHECK(texts[0].text == "two");
    CHECK(rig.server.received<protocol::UhidCreate>().empty());
    CHECK(rig.server.received<protocol::UhidInput>().empty());
    CHECK(rig.server.received<protocol::UhidDestroy>().empty());
}

TEST_CASE("R10: a server that starts over instead of resuming is told to the listener")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    CHECK(rig.listener.restarts() == 0);

    rig.server.setMode(FakeDeviceServer::Mode::Refuse);
    rig.server.dropControl();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Reconnecting));
    REQUIRE(rig.host->waitForRestores(2));
    rig.server.startOver();
    rig.server.setMode(FakeDeviceServer::Mode::Normal);
    rig.host->deviceReconnected();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming, 2));
    REQUIRE(rig.listener.waitForRestarts(1));
    CHECK(rig.listener.restarts() == 1);
    REQUIRE(rig.server.resumedFlags().size() >= 2);
    CHECK_FALSE(rig.server.resumedFlags()[1]);
    CHECK_FALSE(rig.listener.welcomes().back().resumed);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R10: malformed data on the bulk channel is a protocol error like on the other channels")
{
    SessionOptions options = withVideo();
    options.bulk = true;
    Rig rig(streamingServer(), options);
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.server.waitForBulkOpens(1));

    const std::array<std::uint8_t, 6> unknown{0x89, 0x99, 0, 0, 0, 0};
    REQUIRE(rig.server.sendBulkBytes(unknown));
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Failed));
    const SessionFailure failure = *rig.listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::ProtocolError);
    CHECK(failure.detail.find("bulk") != std::string::npos);
    CHECK(rig.listener.bulkClosings() == 1);
}

TEST_CASE("R12: two seconds without a key frame asks the phone to rebuild its encoder, and a key frame from the rebuild ends it")
{
    FakeServerOptions serverOptions;
    protocol::VideoSessionInfo info;
    info.frameWidth = 1080;
    info.frameHeight = 2400;
    info.displayWidth = 1080;
    info.displayHeight = 2400;
    const std::array<std::uint8_t, 8> config{0, 0, 0, 1, 0x67, 0x42, 0x00, 0x1F};
    const std::array<std::uint8_t, 7> held{0, 0, 0, 1, 0x41, 0x9A, 0x02};
    serverOptions.videoPackets.push_back(*protocol::encodeVideoSession(1, info));
    serverOptions.videoPackets.push_back(*protocol::encodeMediaConfig(protocol::MediaChannel::Video, 1, config));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, held));
    FakeDeviceServer server(std::move(serverOptions));
    RecordingListener listener;
    SessionOptions options = withVideo();
    options.stallDeadline = 400ms;
    Session session(std::make_unique<LossyHost>(server, 2, 2), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(server.waitForReceived<protocol::RestartVideo>(1, 5s));
    CHECK(server.received<protocol::RestartVideo>().front().reason == protocol::RestartVideo::kReasonKeyFrameTimeout);
    REQUIRE(listener.waitForRestartAsked(1));
    CHECK(listener.downsizes().empty());

    const std::array<std::uint8_t, 8> keyFrame{0, 0, 0, 1, 0x65, 0x88, 0x84, 0x01};
    REQUIRE(server.sendVideoBytes(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 2, {true, false}, 50'000, 9'000, keyFrame)));
    REQUIRE(listener.waitForVideo(3));
    CHECK(listener.downsizes().empty());
    CHECK_FALSE(session.keyFrameWait().has_value());
    CHECK(server.received<protocol::RestartVideo>().size() == 1);

    session.stop();
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R12: a second stall lowers the resolution once, and a third ends the session with the stuck picture")
{
    FakeServerOptions serverOptions;
    protocol::VideoSessionInfo info;
    info.frameWidth = 1080;
    info.frameHeight = 2400;
    info.displayWidth = 1080;
    info.displayHeight = 2400;
    const std::array<std::uint8_t, 8> config{0, 0, 0, 1, 0x67, 0x42, 0x00, 0x1F};
    const std::array<std::uint8_t, 7> held{0, 0, 0, 1, 0x41, 0x9A, 0x02};
    serverOptions.videoPackets.push_back(*protocol::encodeVideoSession(1, info));
    serverOptions.videoPackets.push_back(*protocol::encodeMediaConfig(protocol::MediaChannel::Video, 1, config));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, held));
    FakeDeviceServer server(std::move(serverOptions));
    RecordingListener listener;
    SessionOptions options = withVideo();
    options.stallDeadline = 300ms;
    Session session(std::make_unique<LossyHost>(server, 2, 2), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(server.waitForReceived<protocol::RestartVideo>(1, 5s));
    REQUIRE(listener.waitForRestartAsked(1));

    REQUIRE(listener.waitForDownsizes(1, 5s));
    const auto downsizes = listener.downsizes();
    REQUIRE(downsizes.size() == 1);
    CHECK(downsizes[0].fromLongSide == 1080);
    CHECK(downsizes[0].toLongSide == 808);
    CHECK(downsizes[0].toLongSide % 8 == 0);

    REQUIRE(server.waitForReceived<protocol::ConfigureVideo>(2, 5s));
    const auto videos = server.received<protocol::ConfigureVideo>();
    REQUIRE(videos.size() >= 2);
    CHECK(videos.back().maxSize == 808);
    CHECK(videos.front().maxSize == 1080);

    REQUIRE(listener.waitForPhase(SessionPhase::Failed, 1, 5s));
    const SessionFailure failure = *listener.first(SessionPhase::Failed)->failure;
    CHECK(failure.kind == FailureKind::VideoStuck);
    CHECK(failure.code == protocol::ErrorCode::EncoderFailure);
    CHECK(listener.downsizes().size() == 1);
    CHECK(server.received<protocol::RestartVideo>().size() == 1);

    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R12: a small picture never falls below a long side of 480 px")
{
    FakeServerOptions serverOptions;
    protocol::VideoSessionInfo info;
    info.frameWidth = 600;
    info.frameHeight = 800;
    info.displayWidth = 600;
    info.displayHeight = 800;
    const std::array<std::uint8_t, 7> held{0, 0, 0, 1, 0x41, 0x9A, 0x02};
    serverOptions.videoPackets.push_back(*protocol::encodeVideoSession(1, info));
    serverOptions.videoPackets.push_back(
        *protocol::encodeMediaFrame(protocol::MediaChannel::Video, 1, {}, 33'000, 9'000, held));
    FakeDeviceServer server(std::move(serverOptions));
    RecordingListener listener;
    SessionOptions options = withVideo();
    options.video->maxSize = 600;
    options.stallDeadline = 300ms;
    Session session(std::make_unique<LossyHost>(server, 1, 2), options, listener);
    session.start();
    REQUIRE(listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(server.waitForReceived<protocol::RestartVideo>(1, 5s));
    REQUIRE(listener.waitForDownsizes(1, 5s));
    const auto downsizes = listener.downsizes();
    REQUIRE(downsizes.size() == 1);
    CHECK(downsizes[0].fromLongSide == 600);
    CHECK(downsizes[0].toLongSide == 480);

    REQUIRE(listener.waitForPhase(SessionPhase::Failed, 1, 5s));
    REQUIRE(listener.waitForEnd());
}

TEST_CASE("R12: a video notice that is not an encoder failure lowers nothing")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));
    REQUIRE(rig.server.waitForReceived<protocol::ConfigureVideo>(1));

    protocol::Notice missing;
    missing.level = protocol::NoticeLevel::Error;
    missing.code = protocol::ErrorCode::NotFound;
    missing.topic = protocol::NoticeTopic::Video;
    missing.message = "the encoder the video settings name is not on this phone";
    REQUIRE(rig.server.sendControl(missing));
    REQUIRE(rig.listener.waitForMessages(1, 5s));
    CHECK(rig.listener.downsizes().empty());
    CHECK(rig.server.received<protocol::ConfigureVideo>().size() == 1);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R12: an encoder failure reported by the phone lowers the size once, and a second one does not")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));

    protocol::Notice failed;
    failed.level = protocol::NoticeLevel::Error;
    failed.code = protocol::ErrorCode::EncoderFailure;
    failed.topic = protocol::NoticeTopic::Video;
    failed.message = "no video encoder works on this device";
    REQUIRE(rig.server.sendControl(failed));

    REQUIRE(rig.listener.waitForDownsizes(1, 5s));
    const auto downsizes = rig.listener.downsizes();
    REQUIRE(downsizes.size() == 1);
    CHECK(downsizes[0].fromLongSide == 1080);
    CHECK(downsizes[0].toLongSide == 808);
    REQUIRE(rig.server.waitForReceived<protocol::ConfigureVideo>(2, 5s));
    CHECK(rig.server.received<protocol::ConfigureVideo>().back().maxSize == 808);

    REQUIRE(rig.server.sendControl(failed));
    REQUIRE(rig.listener.waitForMessages(2, 5s));
    CHECK(rig.listener.downsizes().size() == 1);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}

TEST_CASE("R12: a warning from the encoder ladder does not lower the size; only the final failure does")
{
    Rig rig(streamingServer(), withVideo());
    rig.session->start();
    REQUIRE(rig.listener.waitForPhase(SessionPhase::Streaming));
    REQUIRE(rig.listener.waitForVideo(4));
    REQUIRE(rig.server.waitForReceived<protocol::ConfigureVideo>(1));

    protocol::Notice step;
    step.level = protocol::NoticeLevel::Warning;
    step.code = protocol::ErrorCode::EncoderFailure;
    step.topic = protocol::NoticeTopic::Video;
    step.message = "h264 encoder avc.hw at 1080x2400 failed (busy); trying h264 encoder avc.hw at 864x1920";
    REQUIRE(rig.server.sendControl(step));
    REQUIRE(rig.listener.waitForMessages(1, 5s));
    CHECK(rig.listener.downsizes().empty());
    CHECK(rig.server.received<protocol::ConfigureVideo>().size() == 1);

    rig.session->stop();
    REQUIRE(rig.listener.waitForEnd());
}
