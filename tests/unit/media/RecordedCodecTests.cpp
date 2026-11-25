#include <gs/protocol/Codec.h>
#include <gs/protocol/Constants.h>
#include <gs/record/MediaFile.h>
#include <gs/record/Mp4Export.h>
#include <gs/record/RecordedAudio.h>
#include <gs/record/Recording.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using gs::protocol::AudioCodec;
using gs::protocol::AudioSessionInfo;
using gs::protocol::MediaChannel;
namespace fs = std::filesystem;
namespace record = gs::record;

namespace {

class Folder
{
public:
    Folder()
        : m_root(fs::temp_directory_path()
                 / ("gs_codecs_" + std::to_string(std::random_device{}()) + std::to_string(std::random_device{}())))
    {
        fs::create_directories(m_root);
    }

    ~Folder()
    {
        std::error_code ignored;
        fs::remove_all(m_root, ignored);
    }

    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    [[nodiscard]] const fs::path& path() const noexcept { return m_root; }

private:
    fs::path m_root;
};

std::vector<std::uint8_t> readBytes(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void writeBytes(const fs::path& path, std::span<const std::uint8_t> bytes)
{
    fs::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

void writeText(const fs::path& path, std::string_view text)
{
    writeBytes(path, std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

std::string_view textOf(const std::vector<std::uint8_t>& bytes)
{
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

constexpr std::array<std::uint8_t, 19> kOpusHead{'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, 2, 0x38, 0x01,
                                                 0x80, 0xBB, 0x00, 0x00, 0x00, 0x00, 0};
constexpr std::array<std::uint8_t, 8> kOpusPacket{0xFC, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
constexpr std::array<std::uint8_t, 2> kAacConfig{0x11, 0x90};
constexpr std::array<std::uint8_t, 6> kAacClip{0x21, 0x10, 0x04, 0x60, 0x8C, 0x1C};
constexpr std::array<std::uint8_t, 42> kFlacConfig{
    'f', 'L', 'a', 'C', 0x80, 0x00, 0x00, 0x22, 0x00, 0x10, 0x10, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x0B, 0xB8, 0x02, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
constexpr std::array<std::uint8_t, 15> kFlacFirst{0xFF, 0xF8, 0x6A, 0x18, 0x00, 0x0F, 0xA8, 0x00,
                                                  0x00, 0x00, 0x00, 0x00, 0x00, 0xAA, 0x66};
constexpr std::array<std::uint8_t, 15> kFlacSecond{0xFF, 0xF8, 0x6A, 0x18, 0x01, 0x0F, 0xBD, 0x00,
                                                   0x00, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x56};

std::vector<std::uint8_t> pcmFrames(int frames, int channels, std::int16_t value)
{
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(frames * channels * 2), 0);
    for (int index = 0; index < frames * channels; ++index) {
        const auto raw = static_cast<std::uint16_t>(value);
        bytes[static_cast<std::size_t>(2 * index)] = static_cast<std::uint8_t>(raw & 0xFFU);
        bytes[static_cast<std::size_t>(2 * index + 1)] = static_cast<std::uint8_t>(raw >> 8U);
    }
    return bytes;
}

AudioSessionInfo session(AudioCodec codec)
{
    AudioSessionInfo info;
    info.codec = codec;
    info.sampleRate = 48'000;
    info.channels = 2;
    return info;
}

class SoundFile
{
public:
    explicit SoundFile(std::uint16_t sessionId = 1) : m_session(sessionId) {}

    void describe(AudioCodec codec)
    {
        append(gs::protocol::encodeAudioSession(m_session, session(codec)));
    }

    void configure(std::span<const std::uint8_t> configuration)
    {
        append(gs::protocol::encodeMediaConfig(MediaChannel::Audio, m_session, configuration));
    }

    void frame(std::int64_t ptsUs, std::span<const std::uint8_t> payload)
    {
        append(gs::protocol::encodeMediaFrame(MediaChannel::Audio, m_session, {}, ptsUs, 0, payload));
    }

    [[nodiscard]] const std::vector<std::uint8_t>& bytes() const noexcept { return m_bytes; }

private:
    void append(const gs::Expected<gs::protocol::Bytes, gs::protocol::EncodeError>& packet)
    {
        REQUIRE(packet);
        m_bytes.insert(m_bytes.end(), packet->begin(), packet->end());
    }

    std::uint16_t m_session = 1;
    std::vector<std::uint8_t> m_bytes;
};

fs::path soundRecording(const fs::path& root, std::string_view name, const SoundFile& sound,
                        std::int64_t durationMs = 2000)
{
    const fs::path recording = root / std::string(name);
    writeBytes(recording / record::kAudioFile, sound.bytes());
    writeText(recording / "session.json",
              std::format(R"({{"format": "gamescrcpy.session", "version": 2,
        "device": {{"model": "Emulator", "android": 15}},
        "startedAt": "2026-11-04T12:00:00Z", "frameRate": 30, "audio": "{}", "durationMs": {}}})",
                          record::kAudioFile, durationMs));
    return recording;
}

std::uint32_t big32(std::span<const std::uint8_t> bytes, std::size_t at)
{
    return (std::uint32_t{bytes[at]} << 24U) | (std::uint32_t{bytes[at + 1]} << 16U)
           | (std::uint32_t{bytes[at + 2]} << 8U) | std::uint32_t{bytes[at + 3]};
}

struct Box {
    std::string type;
    std::span<const std::uint8_t> body;
};

std::vector<Box> boxesIn(std::span<const std::uint8_t> data)
{
    std::vector<Box> boxes;
    for (std::size_t at = 0; at + 8 <= data.size();) {
        std::uint64_t size = big32(data, at);
        std::size_t header = 8;
        if (size == 1 && at + 16 <= data.size()) {
            size = (std::uint64_t{big32(data, at + 8)} << 32U) | big32(data, at + 12);
            header = 16;
        } else if (size == 0) {
            size = data.size() - at;
        }
        if (size < header || at + size > data.size()) {
            break;
        }
        boxes.push_back(Box{.type = std::string(reinterpret_cast<const char*>(data.data() + at + 4), 4),
                           .body = data.subspan(at + header, static_cast<std::size_t>(size) - header)});
        at += static_cast<std::size_t>(size);
    }
    return boxes;
}

std::optional<std::span<const std::uint8_t>> child(std::span<const std::uint8_t> data, std::string_view type)
{
    for (const Box& box : boxesIn(data)) {
        if (box.type == type) {
            return box.body;
        }
    }
    return std::nullopt;
}

struct SoundTrack {
    std::uint32_t samples = 0;
    double seconds = 0.0;
    std::string tag;
};

std::optional<SoundTrack> soundTrackOf(const fs::path& file)
{
    const std::vector<std::uint8_t> bytes = readBytes(file);
    const auto moov = child(bytes, "moov");
    if (!moov) {
        return std::nullopt;
    }
    for (const Box& trak : boxesIn(*moov)) {
        if (trak.type != "trak") {
            continue;
        }
        const auto mdia = child(trak.body, "mdia");
        if (!mdia) {
            continue;
        }
        const auto hdlr = child(*mdia, "hdlr");
        if (!hdlr || std::string_view(reinterpret_cast<const char*>(hdlr->data() + 8), 4) != "soun") {
            continue;
        }
        const auto mdhd = child(*mdia, "mdhd");
        const auto minf = child(*mdia, "minf");
        if (!mdhd || !minf) {
            continue;
        }
        const auto stbl = child(*minf, "stbl");
        if (!stbl) {
            continue;
        }
        const auto stsd = child(*stbl, "stsd");
        const auto stsz = child(*stbl, "stsz");
        if (!stsd || !stsz) {
            continue;
        }
        SoundTrack track;
        track.samples = big32(*stsz, 8);
        const std::uint32_t scale = (*mdhd)[0] == 1 ? big32(*mdhd, 20) : big32(*mdhd, 12);
        const std::uint64_t duration = (*mdhd)[0] == 1
                                           ? (std::uint64_t{big32(*mdhd, 24)} << 32U) | big32(*mdhd, 28)
                                           : big32(*mdhd, 16);
        track.seconds = scale == 0 ? 0.0 : static_cast<double>(duration) / scale;
        if (const std::vector<Box> entries = boxesIn(stsd->subspan(8)); !entries.empty()) {
            track.tag = entries.front().type;
        }
        return track;
    }
    return std::nullopt;
}

}

TEST_CASE("R12: the four kinds of recorded sound each keep their own codec in an MKV")
{
    const Folder root;
    const std::array<std::pair<AudioCodec, std::string>, 4> kinds{{
        {AudioCodec::Opus, "A_OPUS"},
        {AudioCodec::Aac, "A_AAC"},
        {AudioCodec::Flac, "A_FLAC"},
        {AudioCodec::Raw, "A_PCM/INT/LIT"},
    }};
    for (const auto& [codec, marker] : kinds) {
        CAPTURE(marker);
        SoundFile sound;
        sound.describe(codec);
        switch (codec) {
        case AudioCodec::Opus:
            sound.configure(kOpusHead);
            for (std::int64_t at = 0; at < 200'000; at += 20'000) {
                sound.frame(at, kOpusPacket);
            }
            break;
        case AudioCodec::Aac:
            sound.configure(kAacConfig);
            for (std::int64_t at = 0; at < 200'000; at += 21'333) {
                sound.frame(at, kAacClip);
            }
            break;
        case AudioCodec::Flac:
            sound.configure(kFlacConfig);
            sound.frame(0, kFlacFirst);
            sound.frame(333, kFlacSecond);
            break;
        case AudioCodec::Raw:
            sound.configure({});
            for (std::int64_t at = 0; at < 200'000; at += 20'000) {
                const std::vector<std::uint8_t> clip = pcmFrames(960, 2, 4'000);
                sound.frame(at, clip);
            }
            break;
        }
        const fs::path recording = soundRecording(root.path(), "sound-" + marker, sound);
        const auto exported = record::exportMedia(
            recording, record::ExportOptions{.container = record::Container::Mkv, .audioOnly = true});
        REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
        REQUIRE(exported->size() == 1);
        CHECK(exported->front().file.extension() == ".mka");
        const std::vector<std::uint8_t> bytes = readBytes(exported->front().file);
        CHECK(textOf(bytes).find(marker) != std::string_view::npos);
        CHECK(exported->front().audio);
    }
}

TEST_CASE("R12: MP4 keeps an AAC, FLAC and raw PCM sound, and writes the tag a reader looks for")
{
    const Folder root;
    const std::array<std::pair<AudioCodec, std::string>, 3> kinds{{
        {AudioCodec::Aac, "mp4a"},
        {AudioCodec::Flac, "fLaC"},
        {AudioCodec::Raw, "ipcm"},
    }};
    for (const auto& [codec, tag] : kinds) {
        CAPTURE(tag);
        SoundFile sound;
        sound.describe(codec);
        switch (codec) {
        case AudioCodec::Aac:
            sound.configure(kAacConfig);
            for (std::int64_t at = 0; at < 200'000; at += 21'333) {
                sound.frame(at, kAacClip);
            }
            break;
        case AudioCodec::Flac:
            sound.configure(kFlacConfig);
            sound.frame(0, kFlacFirst);
            sound.frame(333, kFlacSecond);
            break;
        case AudioCodec::Raw:
            sound.configure({});
            for (std::int64_t at = 0; at < 200'000; at += 20'000) {
                const std::vector<std::uint8_t> clip = pcmFrames(960, 2, 4'000);
                sound.frame(at, clip);
            }
            break;
        case AudioCodec::Opus:
            break;
        }
        const fs::path recording = soundRecording(root.path(), "mp4-" + tag, sound);
        const auto exported = record::exportMedia(
            recording, record::ExportOptions{.container = record::Container::Mp4, .audioOnly = true});
        REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
        REQUIRE(exported->size() == 1);
        CHECK(exported->front().file.extension() == ".m4a");
        CHECK(textOf(readBytes(exported->front().file)).find(tag) != std::string_view::npos);
        const std::optional<SoundTrack> track = soundTrackOf(exported->front().file);
        REQUIRE(track);
        CHECK(track->samples > 0);
        CHECK(track->tag == tag);
        if (codec != AudioCodec::Flac) {
            CHECK(track->seconds > 0.19);
        }
    }
}

TEST_CASE("R12: a sound MP4 cannot hold is refused with a code instead of being dropped or swapped for MKV")
{
    const Folder root;
    SoundFile sound;
    sound.describe(AudioCodec::Opus);
    const std::array<std::uint8_t, 10> stub{'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, 2};
    sound.configure(stub);
    sound.frame(0, kOpusPacket);
    sound.frame(20'000, kOpusPacket);
    const fs::path recording = soundRecording(root.path(), "short-head", sound);

    const auto refused = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mp4, .audioOnly = true});
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == "record.mp4-cannot-hold-sound");
    CHECK_FALSE(refused.error().english.empty());
    CHECK_FALSE(fs::exists(root.path() / "short-head.m4a"));

    const auto asMkv = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mkv, .audioOnly = true});
    REQUIRE_MESSAGE(asMkv, (asMkv ? std::string() : asMkv.error()));
    CHECK(textOf(readBytes(asMkv->front().file)).find("A_OPUS") != std::string_view::npos);
}

TEST_CASE("R12: FLAC in MP4 keeps the STREAMINFO and leaves out the blocks a FLAC header may carry besides it")
{
    const Folder root;
    SoundFile sound;
    sound.describe(AudioCodec::Flac);
    std::vector<std::uint8_t> configuration(kFlacConfig.begin(), kFlacConfig.end());
    configuration[4] = 0x00;
    const std::array<std::uint8_t, 8> padding{0x81, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00};
    configuration.insert(configuration.end(), padding.begin(), padding.end());
    sound.configure(configuration);
    sound.frame(0, kFlacFirst);
    sound.frame(333, kFlacSecond);
    const fs::path recording = soundRecording(root.path(), "extra-blocks", sound);

    const auto exported = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mp4, .audioOnly = true});
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    CHECK(exported->front().file.extension() == ".m4a");
    const std::vector<std::uint8_t> bytes = readBytes(exported->front().file);
    CHECK(textOf(bytes).find("fLaC") != std::string_view::npos);
    const std::optional<SoundTrack> track = soundTrackOf(exported->front().file);
    REQUIRE(track);
    CHECK(track->tag == "fLaC");
    CHECK(track->samples == 2U);
}

TEST_CASE("R12: raw PCM with a hole in the middle is filled with silence and keeps its length")
{
    const Folder root;
    SoundFile sound;
    sound.describe(AudioCodec::Raw);
    sound.configure({});
    for (const std::int64_t at : {0, 20'000, 40'000}) {
        const std::vector<std::uint8_t> clip = pcmFrames(960, 2, 8'000);
        sound.frame(at, clip);
    }
    for (const std::int64_t at : {1'000'000, 1'020'000}) {
        const std::vector<std::uint8_t> clip = pcmFrames(960, 2, 8'000);
        sound.frame(at, clip);
    }
    const fs::path recording = soundRecording(root.path(), "hole", sound);
    const auto exported = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mp4, .audioOnly = true});
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    const std::optional<SoundTrack> track = soundTrackOf(exported->front().file);
    REQUIRE(track);
    CHECK(track->samples == 5U * 960U + 47U * 960U);
    CHECK(std::abs(track->seconds - 49'920.0 / 48'000.0) < 0.01);
}

TEST_CASE("R12: a recording whose sound is FLAC replays it")
{
    const Folder root;
    SoundFile sound;
    sound.describe(AudioCodec::Flac);
    sound.configure(kFlacConfig);
    sound.frame(0, kFlacFirst);
    sound.frame(333, kFlacSecond);
    const fs::path file = root.path() / record::kAudioFile;
    writeBytes(file, sound.bytes());
    const auto decoded = record::decodeRecordedSound(file);
    REQUIRE_MESSAGE(decoded, (decoded ? std::string() : decoded.error()));
    CHECK(decoded->codec == record::SoundCodec::Flac);
    CHECK_FALSE(decoded->aac);
    CHECK(decoded->sampleRate == 48'000);
    CHECK(decoded->channels == 2);
    CHECK(decoded->packets == 2);
    CHECK_FALSE(decoded->samples.empty());
    CHECK(decoded->samples.size() % 2 == 0);
}

TEST_CASE("R12: a recording whose sound is raw PCM replays it without a decoder")
{
    const Folder root;
    SoundFile sound;
    sound.describe(AudioCodec::Raw);
    sound.configure({});
    for (const std::int64_t at : {0, 20'000, 40'000}) {
        const std::vector<std::uint8_t> clip = pcmFrames(960, 2, 16'384);
        sound.frame(at, clip);
    }
    const fs::path file = root.path() / record::kAudioFile;
    writeBytes(file, sound.bytes());
    const auto decoded = record::decodeRecordedSound(file);
    REQUIRE_MESSAGE(decoded, (decoded ? std::string() : decoded.error()));
    CHECK(decoded->codec == record::SoundCodec::Raw);
    CHECK(decoded->sampleRate == 48'000);
    CHECK(decoded->channels == 2);
    CHECK(decoded->packets == 3);
    REQUIRE(decoded->samples.size() == 3 * 960 * 2);
    CHECK(decoded->samples.front() > 0.49F);
    CHECK(decoded->samples.front() < 0.51F);
}

TEST_CASE("R12: a recorded session names one of the four sound codecs, the capture card's own marker included")
{
    CHECK(record::soundCodecOf(AudioSessionInfo{.codec = AudioCodec::Opus, .sampleRate = 48'000, .channels = 2})
          == record::SoundCodec::Opus);
    CHECK(record::soundCodecOf(AudioSessionInfo{.codec = AudioCodec::Aac, .sampleRate = 48'000, .channels = 2})
          == record::SoundCodec::Aac);
    CHECK(record::soundCodecOf(AudioSessionInfo{.codec = AudioCodec::Flac, .sampleRate = 48'000, .channels = 2})
          == record::SoundCodec::Flac);
    CHECK(record::soundCodecOf(AudioSessionInfo{.codec = AudioCodec::Raw, .sampleRate = 48'000, .channels = 2})
          == record::SoundCodec::Raw);
    CHECK(record::soundCodecOf(record::aacSessionInfo(48'000, 2)) == record::SoundCodec::Aac);
    CHECK(record::isRecordedAac(record::aacSessionInfo(48'000, 2)));
    CHECK_FALSE(record::isRecordedAac(
        AudioSessionInfo{.codec = AudioCodec::Aac, .sampleRate = 48'000, .channels = 2}));
}

TEST_CASE("R12: AAC has no silence packet, so a hole in it stays a hole in time and takes no samples")
{
    const Folder root;
    SoundFile sound;
    sound.describe(AudioCodec::Aac);
    sound.configure(kAacConfig);
    for (const std::int64_t at : {0, 21'333, 42'666, 1'000'000, 1'021'333}) {
        sound.frame(at, kAacClip);
    }
    const fs::path recording = soundRecording(root.path(), "aac-hole", sound);
    const auto exported = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mp4, .audioOnly = true});
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    const std::optional<SoundTrack> track = soundTrackOf(exported->front().file);
    REQUIRE(track);
    CHECK(track->samples == 5U);
    CHECK(track->seconds > 0.9);
    const auto decoded = record::decodeRecordedSound(recording / record::kAudioFile);
    REQUIRE_MESSAGE(decoded, (decoded ? std::string() : decoded.error()));
    CHECK(decoded->packets == 5);
    CHECK(decoded->codec == record::SoundCodec::Aac);
}
