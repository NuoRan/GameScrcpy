#include "gs/media/AudioPlayer.h"

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <span>

using namespace gs;

namespace {

constexpr std::array<std::uint8_t, 19> kOpusHead{'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, 2, 0x38, 0x01,
                                                  0x80, 0xBB, 0x00, 0x00, 0x00, 0x00, 0};
constexpr std::array<std::uint8_t, 3> kSilence{0xFC, 0xFF, 0xFE};
constexpr std::array<std::uint8_t, 2> kAacConfig{0x11, 0x90};
constexpr std::array<std::uint8_t, 42> kFlacConfig{
    'f', 'L', 'a', 'C', 0x80, 0x00, 0x00, 0x22, 0x00, 0x10, 0x10, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x0B, 0xB8, 0x02, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

protocol::MediaPacket packet(protocol::MediaKind kind, std::span<const std::uint8_t> payload = {},
                             std::int64_t ptsUs = 0, protocol::AudioCodec codec = protocol::AudioCodec::Opus)
{
    protocol::MediaPacket result;
    result.header.kind = kind;
    result.header.session = 1;
    result.header.ptsUs = ptsUs;
    result.header.size = static_cast<std::uint32_t>(payload.size());
    result.payload = payload;
    if (kind == protocol::MediaKind::Session) {
        protocol::AudioSessionInfo info;
        info.codec = codec;
        info.sampleRate = 48'000;
        info.channels = 2;
        result.session = info;
    }
    return result;
}

}

TEST_CASE("R12: raw PCM goes straight from the frame into the playback buffer")
{
    media::AudioPlayer player;
    REQUIRE(player.push(packet(protocol::MediaKind::Session, {}, 0, protocol::AudioCodec::Raw)));
    REQUIRE(player.push(packet(protocol::MediaKind::Config, {})));

    std::array<std::uint8_t, 2 * 960 * 2> pcm{};
    for (std::size_t frame = 0; frame < 960; ++frame) {
        const auto value = static_cast<std::int16_t>(frame % 2 == 0 ? 8'000 : -8'000);
        const auto bytes = static_cast<std::uint16_t>(value);
        pcm[frame * 4] = static_cast<std::uint8_t>(bytes & 0xFFU);
        pcm[frame * 4 + 1] = static_cast<std::uint8_t>(bytes >> 8U);
        pcm[frame * 4 + 2] = pcm[frame * 4];
        pcm[frame * 4 + 3] = pcm[frame * 4 + 1];
    }
    REQUIRE(player.push(packet(protocol::MediaKind::Frame, pcm, 0)));
    REQUIRE(player.push(packet(protocol::MediaKind::Frame, pcm, 20'000)));

    const media::AudioStats stats = player.stats();
    CHECK(stats.sampleRate == 48'000);
    CHECK(stats.targetFrames == 2'400);
    CHECK(stats.bufferedFrames > 960);
    CHECK(stats.bufferedFrames <= 2 * 960);
    CHECK(stats.underflowFrames == 0);

    player.close();
    CHECK(player.stats().bufferedFrames == 0);
}

TEST_CASE("R12: an AAC session is decoded by the AAC decoder the build already carries")
{
    media::AudioPlayer player;
    REQUIRE(player.push(packet(protocol::MediaKind::Session, {}, 0, protocol::AudioCodec::Aac)));
    REQUIRE(player.push(packet(protocol::MediaKind::Config, kAacConfig)));

    const std::array<std::uint8_t, 6> silence{0x21, 0x10, 0x04, 0x60, 0x8C, 0x1C};
    for (std::int64_t at = 0; at < 5 * 21'333; at += 21'333) {
        REQUIRE(player.push(packet(protocol::MediaKind::Frame, silence, at)));
    }

    const media::AudioStats stats = player.stats();
    CHECK(stats.sampleRate == 48'000);
    CHECK(stats.underflowFrames == 0);
}

TEST_CASE("R12: a FLAC session is decoded by the FLAC decoder this build must carry")
{
    media::AudioPlayer player;
    REQUIRE(player.push(packet(protocol::MediaKind::Session, {}, 0, protocol::AudioCodec::Flac)));
    REQUIRE(player.push(packet(protocol::MediaKind::Config, kFlacConfig)));

    const std::array<std::uint8_t, 15> first{0xFF, 0xF8, 0x6A, 0x18, 0x00, 0x0F, 0xA8, 0x00,
                                            0x00, 0x00, 0x00, 0x00, 0x00, 0xAA, 0x66};
    const std::array<std::uint8_t, 15> second{0xFF, 0xF8, 0x6A, 0x18, 0x01, 0x0F, 0xBD, 0x00,
                                              0x00, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x56};
    REQUIRE(player.push(packet(protocol::MediaKind::Frame, first, 0)));
    REQUIRE(player.push(packet(protocol::MediaKind::Frame, second, 333)));

    const media::AudioStats stats = player.stats();
    CHECK(stats.sampleRate == 48'000);
    CHECK(stats.bufferedFrames > 0);
}

TEST_CASE("R12: a codec the protocol allows but the player cannot decode is refused")
{
    media::AudioPlayer player;
    CHECK_FALSE(player.push(packet(protocol::MediaKind::Session, {}, 0, static_cast<protocol::AudioCodec>(9))));
}

TEST_CASE("audio packets out of order are refused")
{
    media::AudioPlayer player;
    CHECK_FALSE(player.push(packet(protocol::MediaKind::Frame, kSilence)));
    CHECK_FALSE(player.push(packet(protocol::MediaKind::Config, kOpusHead)));
    CHECK(player.stats().targetFrames == 0);
}

TEST_CASE("R12: no delay leaves the playback target exactly as it was")
{
    media::AudioPlayer player;
    CHECK(player.delay().count() == 0);
    REQUIRE(player.push(packet(protocol::MediaKind::Session, {}, 0, protocol::AudioCodec::Raw)));
    REQUIRE(player.push(packet(protocol::MediaKind::Config, {})));
    CHECK(player.stats().targetFrames == 2'400);
    CHECK(player.stats().delayMs == 0);
}

TEST_CASE("R12: a delay moves the playback target forward by its milliseconds, at once and without a restart")
{
    media::AudioPlayer player;
    REQUIRE(player.push(packet(protocol::MediaKind::Session, {}, 0, protocol::AudioCodec::Raw)));
    REQUIRE(player.push(packet(protocol::MediaKind::Config, {})));
    REQUIRE(player.stats().targetFrames == 2'400);

    player.setDelay(std::chrono::milliseconds(60));
    CHECK(player.delay().count() == 60);
    CHECK(player.stats().targetFrames == 2'400 + 2'880);
    CHECK(player.stats().delayMs == 60);

    player.setDelay(std::chrono::milliseconds(120));
    CHECK(player.stats().targetFrames == 2'400 + 5'760);

    player.setDelay(std::chrono::milliseconds(0));
    CHECK(player.stats().targetFrames == 2'400);
    CHECK(player.stats().delayMs == 0);
}

TEST_CASE("R12: a delay outside what the setting allows is held to its range")
{
    media::AudioPlayer player;
    player.setDelay(std::chrono::milliseconds(9'000));
    CHECK(player.delay() == std::chrono::milliseconds(500));
    player.setDelay(std::chrono::milliseconds(-40));
    CHECK(player.delay() == std::chrono::milliseconds(0));
}

TEST_CASE("Opus packets are decoded into the playback buffer, which waits for the target")
{
    media::AudioPlayer player;
    REQUIRE(player.push(packet(protocol::MediaKind::Session)));
    REQUIRE(player.push(packet(protocol::MediaKind::Config, kOpusHead)));
    REQUIRE(player.push(packet(protocol::MediaKind::Frame, kSilence, 0)));
    REQUIRE(player.push(packet(protocol::MediaKind::Frame, kSilence, 20'000)));

    const media::AudioStats stats = player.stats();
    CHECK(stats.sampleRate == 48'000);
    CHECK(stats.targetFrames == 2'400);
    CHECK(stats.bufferedFrames > 960);
    CHECK(stats.bufferedFrames <= 2 * 960);
    CHECK(stats.underflowFrames == 0);

    player.close();
    CHECK(player.stats().bufferedFrames == 0);
    CHECK_FALSE(player.push(packet(protocol::MediaKind::Frame, kSilence, 40'000)));
}
