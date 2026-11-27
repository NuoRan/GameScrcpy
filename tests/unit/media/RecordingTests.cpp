#include "stability/ChildProcess.h"

#include <gs/media/AudioPlayer.h>
#include <gs/media/FrameSnapshot.h>
#include <gs/media/VideoDecoder.h>
#include <gs/protocol/Codec.h>
#include <gs/protocol/Constants.h>
#include <gs/record/MediaFile.h>
#include <gs/record/Mp4Export.h>
#include <gs/record/Operations.h>
#include <gs/record/RecordedVision.h>
#include <gs/record/Recorder.h>
#include <gs/record/Recording.h>
#include <gs/script/Replay.h>
#include <gs/script/Session.h>

#include <doctest/doctest.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/mem.h>
}

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

using namespace std::chrono_literals;
using gs::ManualClock;
using gs::Microseconds;
using gs::protocol::MediaChannel;
using gs::protocol::MediaKind;
using gs::protocol::MediaPacket;
namespace record = gs::record;
namespace script = gs::script;

namespace {

namespace fs = std::filesystem;

class Folder
{
public:
    Folder()
        : m_root(fs::temp_directory_path() /
                 ("gs_recording_" + std::to_string(std::random_device{}()) + std::to_string(std::random_device{}())))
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

fs::path media(std::string_view name)
{
    return fs::path(GS_VIDEO_TEST_DATA_DIR) / name;
}

MediaPacket packetOfKind(MediaKind kind, std::span<const std::uint8_t> payload = {}, std::int64_t ptsUs = 0)
{
    MediaPacket packet;
    packet.header.kind = kind;
    packet.header.session = 1;
    packet.header.ptsUs = ptsUs;
    packet.header.size = static_cast<std::uint32_t>(payload.size());
    packet.payload = payload;
    return packet;
}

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

std::vector<MediaPacket> packetsOf(std::span<const std::uint8_t> bytes, MediaChannel channel = MediaChannel::Video)
{
    std::vector<MediaPacket> packets;
    for (std::size_t offset = 0; offset < bytes.size();) {
        const auto packet = gs::protocol::decodeMediaPacket(channel, bytes.subspan(offset));
        REQUIRE(packet);
        offset += gs::protocol::kMediaHeaderSize + packet->header.size;
        packets.push_back(*packet);
    }
    return packets;
}

struct Decoded {
    std::int64_t ptsUs = 0;
    gs::media::VideoFrame frame;
};

struct Collector final : gs::media::FrameSink {
    void onFrame(gs::media::VideoFrame frame) override
    {
        const std::int64_t pts = frame.ptsUs();
        frames.push_back(Decoded{.ptsUs = pts, .frame = std::move(frame)});
    }

    std::vector<Decoded> frames;
};

std::vector<Decoded> decodeAll(const std::vector<MediaPacket>& packets)
{
    gs::media::VideoDecoder decoder;
    Collector collector;
    for (const MediaPacket& packet : packets) {
        REQUIRE(decoder.push(packet, collector));
    }
    return std::move(collector.frames);
}

std::uint32_t big32(std::span<const std::uint8_t> bytes, std::size_t at)
{
    return (std::uint32_t{bytes[at]} << 24U) | (std::uint32_t{bytes[at + 1]} << 16U)
           | (std::uint32_t{bytes[at + 2]} << 8U) | std::uint32_t{bytes[at + 3]};
}

std::uint64_t big64(std::span<const std::uint8_t> bytes, std::size_t at)
{
    return (std::uint64_t{big32(bytes, at)} << 32U) | big32(bytes, at + 4);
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
            size = big64(data, at + 8);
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

struct Track {
    std::string handler;
    double seconds = 0.0;
    double width = 0.0;
    double height = 0.0;
    std::uint32_t samples = 0;
    std::uint32_t edits = 0;
    std::vector<std::uint32_t> durations;
};

struct Movie {
    double seconds = 0.0;
    std::vector<Track> tracks;
};

double durationOf(std::span<const std::uint8_t> header, std::size_t versionOneOffset, std::size_t versionZeroOffset)
{
    if (header[0] == 1) {
        return static_cast<double>(big64(header, versionOneOffset + 4)) / big32(header, versionOneOffset);
    }
    return static_cast<double>(big32(header, versionZeroOffset + 4)) / big32(header, versionZeroOffset);
}

Movie movieOf(const fs::path& file)
{
    const std::vector<std::uint8_t> bytes = readBytes(file);
    const std::vector<Box> top = boxesIn(bytes);
    REQUIRE(std::ranges::any_of(top, [](const Box& box) { return box.type == "ftyp"; }));
    REQUIRE(std::ranges::any_of(top, [](const Box& box) { return box.type == "mdat"; }));
    const auto moov = child(bytes, "moov");
    REQUIRE(moov);
    const auto mvhd = child(*moov, "mvhd");
    REQUIRE(mvhd);
    Movie movie{.seconds = durationOf(*mvhd, 20, 12)};
    for (const Box& box : boxesIn(*moov)) {
        if (box.type != "trak") {
            continue;
        }
        Track track;
        const auto tkhd = child(box.body, "tkhd");
        const auto mdia = child(box.body, "mdia");
        REQUIRE(tkhd);
        REQUIRE(mdia);
        const std::size_t sizeAt = (*tkhd)[0] == 1 ? 88 : 76;
        track.width = big32(*tkhd, sizeAt) / 65536.0;
        track.height = big32(*tkhd, sizeAt + 4) / 65536.0;
        const auto mdhd = child(*mdia, "mdhd");
        const auto hdlr = child(*mdia, "hdlr");
        const auto minf = child(*mdia, "minf");
        REQUIRE(mdhd);
        REQUIRE(hdlr);
        REQUIRE(minf);
        track.seconds = durationOf(*mdhd, 20, 12);
        track.handler = std::string(reinterpret_cast<const char*>(hdlr->data() + 8), 4);
        const auto stbl = child(*minf, "stbl");
        REQUIRE(stbl);
        const auto stsz = child(*stbl, "stsz");
        REQUIRE(stsz);
        track.samples = big32(*stsz, 8);
        const auto stts = child(*stbl, "stts");
        REQUIRE(stts);
        const std::uint32_t runs = big32(*stts, 4);
        for (std::uint32_t run = 0; run < runs; ++run) {
            REQUIRE(16 + 8 * static_cast<std::size_t>(run) <= stts->size());
            const std::uint32_t count = big32(*stts, 8 + 8 * static_cast<std::size_t>(run));
            const std::uint32_t duration = big32(*stts, 12 + 8 * static_cast<std::size_t>(run));
            for (std::uint32_t sample = 0; sample < count; ++sample) {
                track.durations.push_back(duration);
            }
        }
        if (const auto edts = child(box.body, "edts")) {
            if (const auto elst = child(*edts, "elst")) {
                track.edits = big32(*elst, 4);
            }
        }
        movie.tracks.push_back(track);
    }
    return movie;
}

std::string sessionText(std::int64_t startPts, std::int64_t durationMs, std::string_view extra = {})
{
    return std::format(R"({{"format": "gamescrcpy.session", "version": 2,
        "device": {{"model": "Emulator", "android": 15, "width": 288, "height": 640}},
        "startedAt": "2026-11-04T12:00:00Z", "frameRate": 30, "video": "video.media",
        "videoStartPtsUs": {}, "durationMs": {}{}}})",
                       startPts, durationMs, extra);
}

std::vector<std::uint8_t> opusPacket()
{
    return {0xFC, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
}

std::vector<std::uint8_t> opusHead()
{
    return {'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, 2, 0x38, 0x01, 0x80, 0xBB, 0x00, 0x00, 0x00, 0x00, 0x00};
}

void append(std::vector<std::uint8_t>& to, const gs::Expected<gs::protocol::Bytes, gs::protocol::EncodeError>& packet)
{
    REQUIRE(packet);
    to.insert(to.end(), packet->begin(), packet->end());
}

struct Crop {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

Crop busiestCrop(const gs::media::LumaSnapshot& shot, int width, int height)
{
    Crop best{.width = width, .height = height};
    double most = -1.0;
    for (int y = 8; y + height + 8 <= shot.height; y += 8) {
        for (int x = 8; x + width + 8 <= shot.width; x += 8) {
            double sum = 0.0;
            double squares = 0.0;
            for (int row = y; row < y + height; ++row) {
                for (int column = x; column < x + width; ++column) {
                    const double value = shot.luma[static_cast<std::size_t>(row) * shot.width + column];
                    sum += value;
                    squares += value * value;
                }
            }
            const double count = static_cast<double>(width) * height;
            const double spread = squares / count - (sum / count) * (sum / count);
            if (spread > most) {
                most = spread;
                best.x = x;
                best.y = y;
            }
        }
    }
    return best;
}

void writeBitmap(const fs::path& path, const std::vector<std::uint8_t>& rgb, int width, int height)
{
    const int stride = (3 * width + 3) / 4 * 4;
    const std::uint32_t pixels = static_cast<std::uint32_t>(stride * height);
    std::vector<std::uint8_t> file(54 + pixels, 0);
    const auto put16 = [&file](std::size_t at, std::uint32_t value) {
        file[at] = static_cast<std::uint8_t>(value & 0xFFU);
        file[at + 1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    };
    const auto put32 = [&put16](std::size_t at, std::uint32_t value) {
        put16(at, value & 0xFFFFU);
        put16(at + 2, value >> 16U);
    };
    file[0] = 'B';
    file[1] = 'M';
    put32(2, static_cast<std::uint32_t>(file.size()));
    put32(10, 54);
    put32(14, 40);
    put32(18, static_cast<std::uint32_t>(width));
    put32(22, static_cast<std::uint32_t>(height));
    put16(26, 1);
    put16(28, 24);
    put32(34, pixels);
    for (int y = 0; y < height; ++y) {
        std::uint8_t* row = file.data() + 54 + static_cast<std::size_t>(height - 1 - y) * stride;
        for (int x = 0; x < width; ++x) {
            const std::uint8_t* pixel = rgb.data() + 3 * (static_cast<std::size_t>(y) * width + x);
            row[3 * x] = pixel[2];
            row[3 * x + 1] = pixel[1];
            row[3 * x + 2] = pixel[0];
        }
    }
    writeBytes(path, file);
}

}

TEST_CASE("recording: the recorder appends the video packets it gets byte for byte, from the first key frame")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    REQUIRE(packets.size() > 4);
    const Folder root;
    const auto clock = std::make_shared<ManualClock>(Microseconds{5'000'000});
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "whole.gsrec",
                                                                   .device = {"Emulator", 15, 288, 640, 0},
                                                                   .startedAtMs = 1'793'534'400'000,
                                                                   .frameRate = 30.0,
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    CHECK_FALSE(record::Recorder::start(record::RecorderOptions{.folder = root.path() / "whole.gsrec"}));
    CHECK(record::Recorder::start(record::RecorderOptions{.folder = root.path() / "whole.gsrec"}).error().code ==
          record::RecordingProblem::FolderExists);
    const auto firstFrame = std::ranges::find_if(packets, [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Frame;
    });
    REQUIRE(firstFrame != packets.end());
    for (const MediaPacket& packet : packets) {
        recorder->video(packet);
    }
    clock->advance(Microseconds{1'500'000});
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem.empty());
    CHECK(summary.video);
    CHECK_FALSE(summary.audio);
    CHECK(summary.durationMs == 1500);
    CHECK(summary.width == 288);
    CHECK(summary.height == 640);
    CHECK(summary.videoSessions == 2);
    CHECK(readBytes(root.path() / "whole.gsrec" / "video.media") == original);
    CHECK_FALSE(fs::exists(root.path() / "whole.gsrec" / "audio.media"));
    CHECK(summary.bytes > original.size());

    const auto opened = record::openRecording(root.path() / "whole.gsrec");
    REQUIRE(opened);
    CHECK(opened->session.video == "video.media");
    CHECK(opened->session.audio.empty());
    CHECK(opened->session.videoStartPtsUs == firstFrame->header.ptsUs);
    CHECK(opened->session.durationMs == 1500);
    CHECK(opened->session.startedAtMs == 1'793'534'400'000);
    CHECK(opened->session.device == script::DeviceInfo{.model = "Emulator", .android = 15, .width = 288, .height = 640, .rotation = 0});
    CHECK(opened->video == opened->folder / "video.media");

    const auto keyAt = std::ranges::find_if(packets, [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Session;
    });
    const auto secondSession = std::find_if(keyAt + 1, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Session;
    });
    REQUIRE(secondSession != packets.end());
    auto late = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "late.gsrec", .clock = clock});
    REQUIRE(late);
    record::MediaHead head;
    std::size_t index = 0;
    for (; index < 6; ++index) {
        head.see(packets[index]);
    }
    for (const MediaPacket& earlier : head.packets(MediaChannel::Video)) {
        (*late)->video(earlier);
    }
    std::vector<std::uint8_t> expected;
    for (const MediaPacket& earlier : head.packets(MediaChannel::Video)) {
        const std::vector<std::uint8_t> bytes = record::packetBytes(earlier);
        expected.insert(expected.end(), bytes.begin(), bytes.end());
    }
    for (; index < packets.size(); ++index) {
        (*late)->video(packets[index]);
    }
    for (auto at = secondSession; at != packets.end(); ++at) {
        const std::vector<std::uint8_t> bytes = record::packetBytes(*at);
        expected.insert(expected.end(), bytes.begin(), bytes.end());
    }
    static_cast<void>((*late)->stop());
    CHECK(readBytes(root.path() / "late.gsrec" / "video.media") == expected);
}

TEST_CASE("R11: a recording reports a picture only after a frame really reached it, and takes a failed encoder's word")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    const auto described = std::ranges::find_if(
        packets, [](const MediaPacket& packet) { return packet.header.kind == MediaKind::Session; });
    REQUIRE(described != packets.end());
    const auto configured = std::find_if(described, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Config;
    });
    REQUIRE(configured != packets.end());
    const auto framed = std::find_if(configured, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Frame;
    });
    REQUIRE(framed != packets.end());

    const Folder root;
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "head.gsrec"});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    recorder->video(*described);
    recorder->video(*configured);
    CHECK_FALSE(recorder->hasVideo());
    recorder->video(*framed);
    CHECK(recorder->hasVideo());
    recorder->failed("the encoder refused a picture: 0x80004005");
    CHECK(recorder->problem() == "the encoder refused a picture: 0x80004005");
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem == "the encoder refused a picture: 0x80004005");
}

TEST_CASE("R12: a recording skips a repeated frame, so a still picture leaves no whole frame written twice")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    const auto described = std::ranges::find_if(
        packets, [](const MediaPacket& packet) { return packet.header.kind == MediaKind::Session; });
    REQUIRE(described != packets.end());
    const auto configured = std::find_if(described, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Config;
    });
    REQUIRE(configured != packets.end());
    const auto framed = std::find_if(configured, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Frame && packet.header.keyFrame;
    });
    REQUIRE(framed != packets.end());

    const Folder root;
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "still.gsrec"});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    recorder->video(*described);
    recorder->video(*configured);
    recorder->video(*framed);

    MediaPacket repeated = *framed;
    repeated.header.keyFrame = false;
    repeated.header.discardable = true;
    repeated.header.repeated = true;
    repeated.header.size = 0;
    repeated.header.encodeDelayUs = 0;
    repeated.header.ptsUs = framed->header.ptsUs + 100'000;
    repeated.payload = {};
    recorder->video(repeated);
    CHECK_FALSE(recorder->takeKeyFrameRequest());

    MediaPacket later = *framed;
    later.header.ptsUs = framed->header.ptsUs + 200'000;
    recorder->video(later);

    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem.empty());
    const std::vector<std::uint8_t> written = readBytes(root.path() / "still.gsrec" / "video.media");
    const std::vector<MediaPacket> kept = packetsOf(written);
    CHECK(std::ranges::none_of(kept, [](const MediaPacket& packet) { return packet.header.repeated; }));
    CHECK(kept.size() == 4);
    CHECK(record::endsAtPacketBoundary(root.path() / "still.gsrec" / "video.media", MediaChannel::Video));
}

TEST_CASE("ADR-0114: a recording asks for a key frame every ten seconds of video and again while one is late")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    const auto described = std::ranges::find_if(
        packets, [](const MediaPacket& packet) { return packet.header.kind == MediaKind::Session; });
    REQUIRE(described != packets.end());
    const auto configured = std::find_if(described, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Config;
    });
    REQUIRE(configured != packets.end());
    const auto framed = std::find_if(configured, packets.end(), [](const MediaPacket& packet) {
        return packet.header.kind == MediaKind::Frame;
    });
    REQUIRE(framed != packets.end());
    REQUIRE(configured->header.session == described->header.session);
    REQUIRE(framed->header.session == described->header.session);
    const auto frameAt = [&framed](std::int64_t ptsUs, bool key) {
        MediaPacket packet = *framed;
        packet.header.ptsUs = ptsUs;
        packet.header.keyFrame = key;
        return packet;
    };

    const Folder root;
    auto started = record::Recorder::start(record::RecorderOptions{
        .folder = root.path() / "keys.gsrec", .clock = std::make_shared<ManualClock>(Microseconds{0})});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    const auto asks = [&recorder](const MediaPacket& packet) {
        recorder->video(packet);
        return recorder->takeKeyFrameRequest();
    };

    recorder->video(*described);
    recorder->video(*configured);
    CHECK_FALSE(recorder->takeKeyFrameRequest());
    CHECK_FALSE(asks(frameAt(0, false)));
    CHECK_FALSE(asks(frameAt(999'000, false)));
    CHECK(asks(frameAt(1'000'000, false)));
    CHECK_FALSE(recorder->takeKeyFrameRequest());
    CHECK_FALSE(asks(frameAt(1'999'000, false)));
    CHECK(asks(frameAt(2'000'000, false)));
    CHECK_FALSE(asks(frameAt(2'100'000, true)));
    CHECK(recorder->hasVideo());

    CHECK_FALSE(asks(frameAt(12'099'000, false)));
    CHECK(asks(frameAt(12'100'000, false)));
    CHECK_FALSE(recorder->takeKeyFrameRequest());
    CHECK_FALSE(asks(frameAt(13'099'000, false)));
    CHECK(asks(frameAt(13'100'000, false)));
    CHECK_FALSE(asks(frameAt(13'200'000, true)));
    CHECK_FALSE(asks(frameAt(23'199'000, false)));
    CHECK(asks(frameAt(23'200'000, false)));

    recorder->video(*described);
    CHECK_FALSE(recorder->takeKeyFrameRequest());
    recorder->video(*configured);
    CHECK_FALSE(asks(frameAt(30'000'000, false)));
    CHECK(asks(frameAt(31'000'000, false)));
    CHECK_FALSE(asks(frameAt(31'100'000, true)));

    static_cast<void>(recorder->stop());
    CHECK_FALSE(recorder->takeKeyFrameRequest());
}

TEST_CASE("recording: operations keep touches, keys and wheel turns, and only the length of typed text")
{
    gs::protocol::TouchFrame frame;
    frame.videoSession = 3;
    frame.points.push_back(gs::protocol::TouchPoint{.action = gs::protocol::TouchAction::Down, .pointerId = 2,
                                                    .x = 32768, .y = 65535});
    const script::SessionTouch touch = record::touchOf(frame);
    REQUIRE(touch.points.size() == 1);
    CHECK(touch.points[0] == script::SessionTouchPoint{2, script::SessionTouchAction::Down, 0.5, 1.0});
    gs::protocol::Key key;
    key.action = gs::protocol::KeyAction::Up;
    key.keycode = 66;
    key.metaState = 1;
    key.repeat = 2;
    CHECK(record::keyOf(key) == script::SessionKey{false, 66, 1, 2});
    gs::protocol::Scroll scroll;
    scroll.x = 0;
    scroll.y = 16384;
    scroll.vScroll = -1;
    CHECK(record::scrollOf(scroll) == script::SessionScroll{0.0, 0.25, 0, -1});
    CHECK(record::textOf("h\xC3\xA9llo \xE4\xB8\xAD") == script::SessionText{7});

    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "typed.gsrec", .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    clock->advance(Microseconds{100'000});
    recorder->operation(touch);
    clock->advance(Microseconds{50'000});
    recorder->operation(record::keyOf(key));
    recorder->operation(record::scrollOf(scroll));
    clock->advance(Microseconds{250'000});
    recorder->operation(record::textOf("secret words"));
    recorder->event(script::SessionEventKind::Press, "fire");
    recorder->event(script::SessionEventKind::Answer, "\"secret answer\"");
    CHECK(recorder->operationCount() == 4);
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.operations == 4);
    CHECK(summary.events == 2);
    CHECK_FALSE(summary.video);
    recorder->operation(record::textOf("after"));
    CHECK(recorder->operationCount() == 4);

    std::ifstream file(root.path() / "typed.gsrec" / "session.json", std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    CHECK(text.find("secret words") == std::string::npos);
    CHECK(text.find(R"({"at":400,"text":{"length":12}})") != std::string::npos);
    const auto session = script::parseSession(text);
    REQUIRE(session);
    CHECK(session->video.empty());
    REQUIRE(session->operations.size() == 4);
    CHECK(session->operations[0] == script::SessionOperation{Microseconds{100'000}, touch});
    CHECK(session->operations[1].at == Microseconds{150'000});
    CHECK(session->operations[3] == script::SessionOperation{Microseconds{400'000}, script::SessionText{12}});
    REQUIRE(session->events.size() == 2);
    CHECK(session->events[0] == script::SessionEvent{Microseconds{400'000}, script::SessionEventKind::Press, "fire", false});
    CHECK(session->events[1].kind == script::SessionEventKind::Answer);
}

TEST_CASE("R12: a recording with touches and keys turned off keeps neither, and the picture still records")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "bare.gsrec",
                                                                   .operations = false,
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    clock->advance(Microseconds{100'000});
    gs::protocol::TouchFrame frame;
    frame.videoSession = 1;
    frame.points.push_back(gs::protocol::TouchPoint{.action = gs::protocol::TouchAction::Down, .pointerId = 1,
                                                    .x = 100, .y = 200});
    recorder->operation(record::touchOf(frame));
    recorder->operation(record::textOf("typed"));
    CHECK(recorder->operationCount() == 0);
    recorder->event(script::SessionEventKind::Press, "fire");
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem.empty());
    CHECK(summary.operations == 0);
    CHECK(summary.omittedOperations == 0);
    CHECK(summary.events == 1);

    const auto opened = record::openRecording(root.path() / "bare.gsrec");
    REQUIRE(opened);
    CHECK(opened->session.operations.empty());
    CHECK(opened->session.events.size() == 1);
}

TEST_CASE("R12: a recording that reaches the most events one session file holds stops there, says why, and reads back "
          "whole")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "many.gsrec", .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    for (std::size_t index = 0; index <= gs::script::kMostSessionEvents; ++index) {
        recorder->event(script::SessionEventKind::Press, "fire");
    }
    recorder->operation(record::textOf("x"));
    CHECK(recorder->problemCode() == record::RecordingProblem::SessionFull);
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problemCode == record::RecordingProblem::SessionFull);
    CHECK(summary.events == gs::script::kMostSessionEvents);
    CHECK(summary.omittedEvents == 0);
    CHECK(summary.operations == 0);
    CHECK(summary.omittedOperations == 0);

    const auto opened = record::openRecording(root.path() / "many.gsrec");
    REQUIRE(opened);
    CHECK(opened->session.events.size() == gs::script::kMostSessionEvents);
    CHECK(opened->session.omittedEvents == 0);
    CHECK(opened->session.omittedOperations == 0);
}

TEST_CASE("R12: a recording warns once as it nears the most events one session file holds, then stops by itself when it reaches that many")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "nearly.gsrec",
                                                                   .mostEvents = 10,
                                                                   .mostOperations = 10,
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    for (int index = 0; index < 8; ++index) {
        recorder->event(script::SessionEventKind::Press, "fire");
        CHECK(recorder->takeNotice() == record::RecordingNotice::None);
    }
    recorder->event(script::SessionEventKind::Press, "fire");
    CHECK(recorder->takeNotice() == record::RecordingNotice::EventsNearlyFull);
    CHECK(recorder->takeNotice() == record::RecordingNotice::None);
    CHECK(recorder->problem().empty());
    recorder->event(script::SessionEventKind::Press, "fire");
    CHECK(recorder->problemCode() == record::RecordingProblem::SessionFull);
    CHECK_FALSE(recorder->problem().empty());
    CHECK(recorder->takeNotice() == record::RecordingNotice::None);
    recorder->event(script::SessionEventKind::Press, "fire");
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problemCode == record::RecordingProblem::SessionFull);
    CHECK(summary.events == 10);
    CHECK(summary.omittedEvents == 0);
    CHECK_FALSE(summary.problem.empty());
}

TEST_CASE("R12: a recording stops by itself at the length it was set to, and says why")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>(Microseconds{1'000'000});
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "timed.gsrec",
                                                                   .limit = std::chrono::minutes{5},
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    recorder->event(script::SessionEventKind::Press, "fire");
    CHECK(recorder->problem().empty());
    clock->advance(std::chrono::minutes{5} - Microseconds{1});
    recorder->operation(record::textOf("x"));
    CHECK(recorder->problem().empty());
    clock->advance(Microseconds{1});
    recorder->operation(record::textOf("x"));
    CHECK(recorder->problemCode() == record::RecordingProblem::LimitReached);
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problemCode == record::RecordingProblem::LimitReached);
    CHECK(summary.durationMs == std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::minutes{5}).count());
    CHECK(summary.operations == 1);
}

TEST_CASE("R12: a recording set to record the sound only keeps the sound packets and leaves the picture out")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    REQUIRE_FALSE(packets.empty());
    const Folder root;
    auto started = record::Recorder::start(
        record::RecorderOptions{.folder = root.path() / "sound.gsrec", .soundOnly = true});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    for (const MediaPacket& packet : packets) {
        recorder->video(packet);
    }
    const std::array<std::uint8_t, 2> config{0x11, 0x90};
    const std::array<std::uint8_t, 4> clip{0x21, 0x10, 0x04, 0x60};
    const std::vector<std::uint8_t> described = record::aacSessionPayload(48'000, 2);
    MediaPacket session;
    session.header.kind = MediaKind::Session;
    session.header.session = 3;
    session.session = record::aacSessionInfo(48'000, 2);
    session.payload = described;
    recorder->audio(session);
    MediaPacket configured;
    configured.header.kind = MediaKind::Config;
    configured.header.session = 3;
    configured.payload = config;
    recorder->audio(configured);
    MediaPacket frame;
    frame.header.kind = MediaKind::Frame;
    frame.header.keyFrame = true;
    frame.header.session = 3;
    frame.payload = clip;
    recorder->audio(frame);
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem.empty());
    CHECK_FALSE(summary.video);
    CHECK(summary.audio);
    const auto opened = record::openRecording(root.path() / "sound.gsrec");
    REQUIRE(opened);
    CHECK(opened->session.video.empty());
    CHECK(opened->session.audio == std::string(record::kAudioFile));
    CHECK_FALSE(fs::exists(root.path() / "sound.gsrec" / record::kVideoFile));

    record::MediaReader sound(root.path() / "sound.gsrec" / record::kAudioFile, MediaChannel::Audio);
    REQUIRE(sound.opened());
    std::size_t heard = 0;
    while (sound.next()) {
        ++heard;
    }
    CHECK(heard >= 2);
}

TEST_CASE("R12: the sound delay changes playback only, so the recorded sound keeps its own timestamps")
{
    gs::media::AudioPlayer player;
    player.setDelay(std::chrono::milliseconds(250));
    REQUIRE(player.delay() == std::chrono::milliseconds(250));

    const auto described = gs::protocol::encodeAudioSession(
        1, gs::protocol::AudioSessionInfo{.codec = gs::protocol::AudioCodec::Raw, .sampleRate = 48'000, .channels = 2});
    REQUIRE(described);
    const std::vector<MediaPacket> sessions = packetsOf(*described, MediaChannel::Audio);
    REQUIRE(sessions.size() == 1);
    const MediaPacket& session = sessions.front();
    REQUIRE(player.push(session));
    REQUIRE(player.push(packetOfKind(MediaKind::Config)));

    const Folder root;
    auto started =
        record::Recorder::start(record::RecorderOptions{.folder = root.path() / "late.gsrec", .soundOnly = true});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;

    std::vector<std::uint8_t> pcm(960 * 2 * 2, 0);
    for (std::size_t frame = 0; frame < 960; ++frame) {
        const auto value = static_cast<std::uint16_t>(frame % 2 == 0 ? 8'000 : 0xF060);
        pcm[frame * 4] = static_cast<std::uint8_t>(value & 0xFFU);
        pcm[frame * 4 + 1] = static_cast<std::uint8_t>(value >> 8U);
        pcm[frame * 4 + 2] = pcm[frame * 4];
        pcm[frame * 4 + 3] = pcm[frame * 4 + 1];
    }
    recorder->audio(session);
    recorder->audio(packetOfKind(MediaKind::Config));
    std::int64_t pts = 0;
    for (int i = 0; i < 5; ++i, pts += 20'000) {
        const MediaPacket heard = packetOfKind(MediaKind::Frame, pcm, pts);
        REQUIRE(player.push(heard));
        recorder->audio(heard);
    }
    CHECK(player.stats().delayMs == 250);

    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.audio);

    record::MediaReader reader(root.path() / "late.gsrec" / record::kAudioFile, MediaChannel::Audio);
    REQUIRE(reader.opened());
    std::vector<std::int64_t> times;
    while (const auto packet = reader.next()) {
        if (packet->header.kind == MediaKind::Frame) {
            times.push_back(packet->header.ptsUs);
        }
    }
    REQUIRE(times.size() == 5);
    for (std::size_t i = 0; i < times.size(); ++i) {
        CHECK(times[i] == static_cast<std::int64_t>(i) * 20'000);
    }
}

TEST_CASE("R12: a session with no sound cannot be set to record the sound only")
{
    CHECK(record::containerExtension(record::Container::Mkv, true) == "mka");
    const Folder root;
    auto started = record::Recorder::start(
        record::RecorderOptions{.folder = root.path() / "silent.gsrec", .soundOnly = true});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    const record::RecorderSummary summary = recorder->stop();
    CHECK_FALSE(summary.video);
    CHECK_FALSE(summary.audio);
}

TEST_CASE("R12: the export takes the same path for MP4 and MKV, and only the format name and the extension differ")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::int64_t last = 0;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            last = packet.header.ptsUs;
        }
    }
    REQUIRE(first >= 0);
    const Folder root;
    const fs::path recording = root.path() / "formats.gsrec";
    writeBytes(recording / "video.media", original);
    writeText(recording / "session.json", sessionText(first, (last - first) / 1000 + 100));

    CHECK(record::containerName(record::Container::Mp4) == "mp4");
    CHECK(record::containerName(record::Container::Mkv) == "matroska");
    CHECK(record::containerExtension(record::Container::Mp4, false) == "mp4");
    CHECK(record::containerExtension(record::Container::Mkv, false) == "mkv");
    CHECK(record::containerExtension(record::Container::Mp4, true) == "m4a");
    CHECK(record::containerExtension(record::Container::Mkv, true) == "mka");

    const auto asMp4 = record::exportMedia(recording, record::ExportOptions{.container = record::Container::Mp4});
    REQUIRE_MESSAGE(asMp4, (asMp4 ? std::string() : asMp4.error()));
    REQUIRE_FALSE(asMp4->empty());
    CHECK(asMp4->front().file == root.path() / "formats.mp4");
    const std::vector<std::uint8_t> mp4 = readBytes(asMp4->front().file);
    const std::vector<Box> mp4Top = boxesIn(mp4);
    CHECK(std::ranges::any_of(mp4Top, [](const Box& box) { return box.type == "ftyp"; }));

    const auto asMkv = record::exportMedia(recording, record::ExportOptions{.container = record::Container::Mkv});
    REQUIRE_MESSAGE(asMkv, (asMkv ? std::string() : asMkv.error()));
    REQUIRE(asMkv->size() == asMp4->size());
    CHECK(asMkv->front().file == root.path() / "formats.mkv");
    const std::vector<std::uint8_t> mkv = readBytes(asMkv->front().file);
    REQUIRE(mkv.size() > 4);
    constexpr std::array<std::uint8_t, 4> kMatroskaMagic{0x1A, 0x45, 0xDF, 0xA3};
    CHECK(std::ranges::equal(std::span(mkv).first(4), kMatroskaMagic));
    for (std::size_t part = 0; part < asMp4->size(); ++part) {
        CAPTURE(part);
        CHECK((*asMkv)[part].file.extension() == ".mkv");
        CHECK((*asMp4)[part].file.extension() == ".mp4");
        CHECK((*asMkv)[part].width == (*asMp4)[part].width);
        CHECK((*asMkv)[part].height == (*asMp4)[part].height);
        CHECK(std::abs((*asMkv)[part].durationUs - (*asMp4)[part].durationUs) <= 33'333);
    }
}

TEST_CASE("R12: a recording of the sound only exports its sound, without a picture")
{
    const Folder root;
    const fs::path recording = root.path() / "sound.gsrec";
    std::vector<std::uint8_t> audio;
    const auto put = [&audio](const gs::Expected<gs::protocol::Bytes, gs::protocol::EncodeError>& bytes) {
        REQUIRE(bytes);
        audio.insert(audio.end(), bytes->begin(), bytes->end());
    };
    put(gs::protocol::encodeAudioSession(1, gs::protocol::AudioSessionInfo{.sampleRate = 48'000, .channels = 2}));
    put(gs::protocol::encodeMediaConfig(MediaChannel::Audio, 1, opusHead()));
    for (int index = 0; index < 50; ++index) {
        put(gs::protocol::encodeMediaFrame(MediaChannel::Audio, 1, gs::protocol::MediaFrameFlags{.keyFrame = true},
                                           static_cast<std::int64_t>(index) * 20'000, 0, opusPacket()));
    }
    writeBytes(recording / record::kAudioFile, audio);
    writeText(recording / "session.json",
              std::format(R"({{"format": "gamescrcpy.session", "version": 2,
        "device": {{"model": "Emulator", "android": 15}},
        "startedAt": "2026-11-04T12:00:00Z", "frameRate": 30, "audio": "{}", "durationMs": 1000}})",
                         record::kAudioFile));

    const auto exported = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mkv, .audioOnly = true});
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE(exported->size() == 1);
    CHECK(exported->front().file == root.path() / "sound.mka");
    CHECK(exported->front().audio);
    CHECK(exported->front().width == 0);
    CHECK(exported->front().height == 0);
    const std::vector<std::uint8_t> bytes = readBytes(exported->front().file);
    REQUIRE(bytes.size() > 4);
    constexpr std::array<std::uint8_t, 4> kMatroskaMagic{0x1A, 0x45, 0xDF, 0xA3};
    CHECK(std::ranges::equal(std::span(bytes).first(4), kMatroskaMagic));

    const auto asM4a = record::exportMedia(
        recording, record::ExportOptions{.container = record::Container::Mp4, .audioOnly = true});
    REQUIRE_MESSAGE(asM4a, (asM4a ? std::string() : asM4a.error()));
    CHECK(asM4a->front().file == root.path() / "sound.m4a");
    const std::vector<std::uint8_t> m4a = readBytes(asM4a->front().file);
    CHECK(std::ranges::any_of(boxesIn(m4a), [](const Box& box) { return box.type == "ftyp"; }));
}

TEST_CASE("R12: a recording that is still running keeps only the header in its session file and the rest in a journal")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "live.gsrec",
                                                                   .device = {"Live", 15, 288, 640, 0},
                                                                   .startedAtMs = 1'793'534'400'000,
                                                                   .frameRate = 30.0,
                                                                   .journalEvery = std::chrono::milliseconds(20),
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    clock->advance(Microseconds{100'000});
    recorder->event(script::SessionEventKind::Press, "fire");
    clock->advance(Microseconds{50'000});
    recorder->operation(script::SessionText{3});
    clock->advance(Microseconds{250'000});
    recorder->event(script::SessionEventKind::Release, "fire");
    recorder->operation(script::SessionText{4});

    const fs::path sessionFile = root.path() / "live.gsrec" / record::kSessionFile;
    const fs::path journalFile = root.path() / "live.gsrec" / "session.journal";
    const auto entries = [&journalFile] {
        const std::vector<std::uint8_t> bytes = readBytes(journalFile);
        const std::string text(bytes.begin(), bytes.end());
        std::size_t count = 0;
        for (std::size_t from = 0; from < text.size();) {
            const std::size_t stop = text.find('\n', from);
            if (stop == std::string::npos) {
                break;
            }
            if (text.compare(from, 10, "{\"format\":") != 0) {
                ++count;
            }
            from = stop + 1;
        }
        return count;
    };
    const auto until = std::chrono::steady_clock::now() + 5s;
    while (std::chrono::steady_clock::now() < until && entries() < std::size_t{4}) {
        std::this_thread::sleep_for(1ms);
    }
    CHECK(entries() == std::size_t{4});

    const std::vector<std::uint8_t> sessionBytes = readBytes(sessionFile);
    const std::string headText(sessionBytes.begin(), sessionBytes.end());
    const auto only = script::parseSession(headText);
    REQUIRE(only);
    CHECK(only->events.empty());
    CHECK(only->operations.empty());
    CHECK(only->video.empty());

    const auto opened = record::openRecording(root.path() / "live.gsrec");
    REQUIRE_MESSAGE(opened, (opened ? std::string() : opened.error()));
    REQUIRE(opened->session.events.size() == 2);
    CHECK(opened->session.events[0]
          == script::SessionEvent{Microseconds{100'000}, script::SessionEventKind::Press, "fire", false});
    CHECK(opened->session.events[1]
          == script::SessionEvent{Microseconds{400'000}, script::SessionEventKind::Release, "fire", false});
    REQUIRE(opened->session.operations.size() == 2);
    CHECK(opened->session.operations[0] == script::SessionOperation{Microseconds{150'000}, script::SessionText{3}});
    CHECK(opened->session.operations[1] == script::SessionOperation{Microseconds{400'000}, script::SessionText{4}});
    CHECK(opened->session.journalEntriesLost == 0);

    static_cast<void>(recorder->stop());
}

TEST_CASE("R12: a recording that stops writes the whole session file once and leaves no journal")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "stopped.gsrec",
                                                                   .device = {"Stopped", 15, 288, 640, 0},
                                                                   .startedAtMs = 1'793'534'400'000,
                                                                   .frameRate = 30.0,
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    clock->advance(Microseconds{100'000});
    recorder->event(script::SessionEventKind::Press, "fire");
    recorder->operation(script::SessionText{3});
    clock->advance(Microseconds{250'000});
    recorder->event(script::SessionEventKind::Release, "fire");
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.events == 2);
    CHECK(summary.operations == 1);
    CHECK_FALSE(fs::exists(root.path() / "stopped.gsrec" / "session.journal"));

    const auto session = script::loadSession(root.path() / "stopped.gsrec" / "session.json");
    REQUIRE(session);
    CHECK(session->device == script::DeviceInfo{.model = "Stopped", .android = 15, .width = 288, .height = 640, .rotation = 0});
    CHECK(session->startedAtMs == 1'793'534'400'000);
    CHECK(session->frameRate == 30.0);
    CHECK(session->durationMs == 350);
    REQUIRE(session->events.size() == 2);
    CHECK(session->events[0] == script::SessionEvent{Microseconds{100'000}, script::SessionEventKind::Press, "fire", false});
    REQUIRE(session->operations.size() == 1);
    CHECK(session->operations[0] == script::SessionOperation{Microseconds{100'000}, script::SessionText{3}});
}

TEST_CASE("R12: appending ten operations to a recording of a hundred thousand grows the journal by only those ten")
{
    const Folder root;
    const auto clock = std::make_shared<ManualClock>();
    auto started = record::Recorder::start(record::RecorderOptions{.folder = root.path() / "many.gsrec",
                                                                   .journalEvery = std::chrono::milliseconds(5),
                                                                   .mostOperations = 200'000,
                                                                   .clock = clock});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    const fs::path journalFile = root.path() / "many.gsrec" / "session.journal";
    const auto entryLines = [&journalFile] {
        const std::vector<std::uint8_t> bytes = readBytes(journalFile);
        const std::string text(bytes.begin(), bytes.end());
        std::pair<std::size_t, std::uintmax_t> found{0, 0};
        for (std::size_t from = 0; from < text.size();) {
            const std::size_t stop = text.find('\n', from);
            if (stop == std::string::npos) {
                break;
            }
            if (text.compare(from, 10, "{\"format\":") != 0) {
                ++found.first;
                found.second += stop + 1 - from;
            }
            from = stop + 1;
        }
        return found;
    };
    const auto entries = [&entryLines] { return entryLines().first; };
    const auto deadline = std::chrono::steady_clock::now() + 60s;
    for (std::size_t index = 0; index < 100'000; ++index) {
        recorder->operation(script::SessionText{index % 97});
        clock->advance(Microseconds{100});
    }
    while (std::chrono::steady_clock::now() < deadline && entries() < std::size_t{100'000}) {
        std::this_thread::sleep_for(1ms);
    }
    REQUIRE(entries() == std::size_t{100'000});
    const std::uintmax_t before = entryLines().second;
    for (std::size_t index = 0; index < 10; ++index) {
        recorder->operation(script::SessionText{index});
        clock->advance(Microseconds{100});
    }
    while (std::chrono::steady_clock::now() < deadline && entries() < std::size_t{100'010}) {
        std::this_thread::sleep_for(1ms);
    }
    REQUIRE(entries() == std::size_t{100'010});
    const std::uintmax_t wrote = entryLines().second - before;
    CHECK(wrote > 0);
    CHECK(wrote < 4096);

    static_cast<void>(recorder->stop());
} 

TEST_CASE("recording: a recording killed at any moment keeps a readable session and whole packets")
{
    const Folder root;
    std::mt19937 random(20261104);
    std::uniform_int_distribution<int> runFor(10, 250);
    int checked = 0;
    for (int round = 0; round < 8; ++round) {
        const fs::path folder = root.path() / std::format("killed-{}.gsrec", round);
        gs::test::ChildProcess child(GS_RECORDER_CHILD, {folder.wstring(), media("emulator_h264.media").wstring()});
        REQUIRE(child.started());
        const auto deadline = std::chrono::steady_clock::now() + 10s;
        while (!fs::exists(folder / "video.media") && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(1ms);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(runFor(random)));
        child.kill();
        CAPTURE(round);
        const auto session = script::loadSession(folder / "session.json");
        REQUIRE(session);
        record::MediaReader reader(folder / "video.media", MediaChannel::Video);
        REQUIRE(reader.opened());
        std::size_t whole = 0;
        while (const auto packet = reader.next()) {
            ++whole;
        }
        CHECK(whole > 0);
        ++checked;
    }
    CHECK(checked == 8);
}

TEST_CASE("recording: the reader stops at a packet cut short and reads whole packets up to it")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    const Folder root;
    std::vector<std::uint8_t> cut(original.begin(), original.end() - 7);
    writeBytes(root.path() / "cut.media", cut);
    record::MediaReader reader(root.path() / "cut.media", MediaChannel::Video);
    REQUIRE(reader.opened());
    std::size_t whole = 0;
    while (const auto packet = reader.next()) {
        CHECK(packet->header.kind == packets[whole].header.kind);
        CHECK(packet->header.ptsUs == packets[whole].header.ptsUs);
        ++whole;
    }
    CHECK(whole == packets.size() - 1);
    CHECK(reader.truncated());
    reader.seek(0);
    CHECK_FALSE(reader.truncated());
    const auto header = reader.peek();
    REQUIRE(header);
    CHECK(header->kind == MediaKind::Session);
    reader.skip();
    CHECK(reader.position() == gs::protocol::kMediaHeaderSize + packets.front().header.size);
}

TEST_CASE("R10: an export of a recording whose picture file was cut short says it is incomplete")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame && first < 0) {
            first = packet.header.ptsUs;
        }
    }
    REQUIRE(first >= 0);
    const Folder root;
    const fs::path whole = root.path() / "whole.gsrec";
    writeBytes(whole / "video.media", original);
    writeText(whole / "session.json", sessionText(first, 6000));
    const auto intact = record::exportMp4(whole);
    REQUIRE_MESSAGE(intact, (intact ? std::string() : intact.error()));
    REQUIRE(intact->size() == 2);
    for (const record::ExportedVideo& video : *intact) {
        CHECK_FALSE(video.truncated);
    }

    const fs::path cut = root.path() / "cut.gsrec";
    writeBytes(cut / "video.media", std::vector<std::uint8_t>(original.begin(), original.end() - 7));
    writeText(cut / "session.json", sessionText(first, 6000));
    const auto made = record::exportMp4(cut);
    REQUIRE_MESSAGE(made, (made ? std::string() : made.error()));
    REQUIRE(made->size() == intact->size());
    CHECK_FALSE(made->front().truncated);
    CHECK(made->back().truncated);
    CHECK(made->back().durationUs > 0);
    CHECK(made->back().durationUs < intact->back().durationUs);
    const Movie movie = movieOf(made->back().file);
    REQUIRE(movie.tracks.size() == 1);
    CHECK(movie.tracks.front().samples > 0);
}

TEST_CASE("recording: MP4 export copies the stream into one video per video session, without encoding it again")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::vector<std::size_t> frames;
    std::vector<std::pair<std::int64_t, std::int64_t>> spans;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Session) {
            frames.push_back(0);
            spans.emplace_back(-1, -1);
        } else if (packet.header.kind == MediaKind::Frame) {
            ++frames.back();
            if (spans.back().first < 0) {
                spans.back().first = packet.header.ptsUs;
            }
            spans.back().second = packet.header.ptsUs;
        }
    }
    REQUIRE(frames.size() == 2);
    const Folder root;
    const fs::path recording = root.path() / "Pixel 8 2026-11-04 12.00.00.gsrec";
    writeBytes(recording / "video.media", original);
    writeText(recording / "session.json", sessionText(spans.front().first, 6000));

    const auto exported = record::exportMp4(recording);
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE(exported->size() == 2);
    CHECK((*exported)[0].file == root.path() / "Pixel 8 2026-11-04 12.00.00.mp4");
    CHECK((*exported)[1].file == root.path() / "Pixel 8 2026-11-04 12.00.00 (2).mp4");
    CHECK_FALSE(fs::exists(root.path() / "Pixel 8 2026-11-04 12.00.00.mp4.part"));
    const std::array<std::pair<double, double>, 2> sizes{std::pair{288.0, 640.0}, std::pair{640.0, 288.0}};
    for (std::size_t index = 0; index < exported->size(); ++index) {
        CAPTURE(index);
        const record::ExportedVideo& video = (*exported)[index];
        CHECK_FALSE(video.audio);
        CHECK(video.width == static_cast<int>(sizes[index].first));
        const Movie movie = movieOf(video.file);
        REQUIRE(movie.tracks.size() == 1);
        const Track& track = movie.tracks.front();
        CHECK(track.handler == "vide");
        CHECK(track.width == sizes[index].first);
        CHECK(track.height == sizes[index].second);
        CHECK(track.samples == frames[index]);
        const double expected = static_cast<double>(video.durationUs) / 1e6;
        const double frame = static_cast<double>(spans[index].second - spans[index].first) / 1e6 / (frames[index] - 1);
        CHECK(std::abs(track.seconds - expected) <= frame);
        CHECK(std::abs(movie.seconds - expected) <= frame);
        CHECK(std::abs(expected - static_cast<double>(spans[index].second - spans[index].first) / 1e6) <= 2 * frame);
    }

    const auto again = record::exportMp4(recording);
    REQUIRE(again);
    CHECK(again->size() == 2);
    CHECK_FALSE(record::exportMp4(root.path() / "missing.gsrec"));
}

TEST_CASE("R10: a recording counts a video session again only when the picture really changes")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::int64_t last = 0;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            last = packet.header.ptsUs;
        }
    }
    REQUIRE(first >= 0);
    const std::int64_t loopUs = last - first + 33'333;
    const Folder root;
    auto started = record::Recorder::start(record::RecorderOptions{
        .folder = root.path() / "loops.gsrec", .clock = std::make_shared<ManualClock>()});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    for (int loop = 0; loop < 3; ++loop) {
        for (const MediaPacket& packet : packets) {
            MediaPacket shifted = packet;
            shifted.header.ptsUs += loop * loopUs;
            recorder->video(shifted);
        }
    }
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem.empty());
    CHECK(summary.video);
    CHECK(summary.videoSessions == 1);
    CHECK(summary.width == 288);
    CHECK(summary.height == 640);
}

TEST_CASE("R11: a recording counts a video session again when the same description comes back with an earlier picture "
          "time")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
        }
    }
    REQUIRE(first > 0);
    const Folder root;
    auto started = record::Recorder::start(record::RecorderOptions{
        .folder = root.path() / "restarted.gsrec", .clock = std::make_shared<ManualClock>()});
    REQUIRE(started);
    const std::shared_ptr<record::Recorder> recorder = *started;
    for (const MediaPacket& packet : packets) {
        recorder->video(packet);
    }
    for (const MediaPacket& packet : packets) {
        MediaPacket restarted = packet;
        if (restarted.header.kind == MediaKind::Frame) {
            restarted.header.ptsUs -= first;
        }
        recorder->video(restarted);
    }
    const record::RecorderSummary summary = recorder->stop();
    CHECK(summary.problem.empty());
    CHECK(summary.videoSessions == 2);
}

TEST_CASE("R10: MP4 export keeps every loop of the same video session in one video")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::int64_t last = 0;
    std::size_t frames = 0;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            last = packet.header.ptsUs;
            ++frames;
        }
    }
    REQUIRE(first >= 0);
    REQUIRE(frames > 0);
    constexpr int kLoops = 3;
    const std::int64_t loopUs = last - first + 33'333;
    std::vector<std::uint8_t> stream = original;
    for (int loop = 1; loop < kLoops; ++loop) {
        for (const MediaPacket& packet : packets) {
            MediaPacket shifted = packet;
            if (shifted.header.kind == MediaKind::Frame) {
                shifted.header.ptsUs += loop * loopUs;
            }
            const std::vector<std::uint8_t> bytes = record::packetBytes(shifted);
            stream.insert(stream.end(), bytes.begin(), bytes.end());
        }
    }
    const Folder root;
    const fs::path recording = root.path() / "loops.gsrec";
    writeBytes(recording / "video.media", stream);
    writeText(recording / "session.json", sessionText(first, 6000));

    const auto exported = record::exportMp4(recording);
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE(exported->size() == 1);
    CHECK(exported->front().file == root.path() / "loops.mp4");
    CHECK_FALSE(fs::exists(root.path() / "loops.mp4.part"));
    CHECK(exported->front().width == 288);
    const Movie movie = movieOf(exported->front().file);
    REQUIRE(movie.tracks.size() == 1);
    CHECK(movie.tracks.front().samples == frames * kLoops);
}

TEST_CASE("R11: a picture that starts again at an earlier time, with the same description, is a video of its own")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::size_t frames = 0;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            ++frames;
        }
    }
    REQUIRE(first > 0);
    REQUIRE(frames > 0);
    std::vector<std::uint8_t> stream = original;
    for (const MediaPacket& packet : packets) {
        MediaPacket restarted = packet;
        if (restarted.header.kind == MediaKind::Frame) {
            restarted.header.ptsUs -= first;
        }
        const std::vector<std::uint8_t> bytes = record::packetBytes(restarted);
        stream.insert(stream.end(), bytes.begin(), bytes.end());
    }
    const Folder root;
    const fs::path recording = root.path() / "restarted.gsrec";
    writeBytes(recording / "video.media", stream);
    writeText(recording / "session.json", sessionText(first, 6000));

    const auto exported = record::exportMp4(recording);
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE(exported->size() == 2);
    for (const record::ExportedVideo& video : *exported) {
        const Movie movie = movieOf(video.file);
        REQUIRE(movie.tracks.size() == 1);
        CHECK(movie.tracks.front().samples == frames);
        CHECK(video.durationUs > static_cast<std::int64_t>(frames) * 1000);
    }
    CHECK(exported->front().durationUs == doctest::Approx(exported->back().durationUs).epsilon(0.1));
}

TEST_CASE("recording: MP4 export puts the recorded sound next to the picture")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::int64_t last = -1;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            last = packet.header.ptsUs;
        }
    }
    REQUIRE(first >= 0);
    std::vector<std::uint8_t> sound;
    append(sound, gs::protocol::encodeAudioSession(1, gs::protocol::AudioSessionInfo{gs::protocol::AudioCodec::Opus, 48'000, 2}));
    append(sound, gs::protocol::encodeMediaConfig(MediaChannel::Audio, 1, opusHead()));
    std::size_t clips = 0;
    for (std::int64_t at = first - 100'000; at < last; at += 20'000) {
        append(sound, gs::protocol::encodeMediaFrame(MediaChannel::Audio, 1, {}, at, 0, opusPacket()));
        clips += at >= first ? 1 : 0;
    }
    const Folder root;
    const fs::path recording = root.path() / "sound.gsrec";
    writeBytes(recording / "video.media", original);
    writeBytes(recording / "audio.media", sound);
    writeText(recording / "session.json", sessionText(first, 5000, R"(, "audio": "audio.media")"));
    const auto exported = record::exportMp4(recording);
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE(exported->size() == 1);
    CHECK(exported->front().audio);
    const Movie movie = movieOf(exported->front().file);
    REQUIRE(movie.tracks.size() == 2);
    const auto sounds = std::ranges::find(movie.tracks, std::string("soun"), &Track::handler);
    REQUIRE(sounds != movie.tracks.end());
    CHECK(sounds->samples == clips);
    CHECK(std::ranges::count(movie.tracks, std::string("vide"), &Track::handler) == 1);
}

TEST_CASE("R9: MP4 export keeps the sound on one clock through a hole, so it cannot run ahead of the picture")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::int64_t lastFrame = -1;
    std::int64_t secondSession = -1;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Session) {
            if (first >= 0) {
                secondSession = lastFrame;
                break;
            }
        } else if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            lastFrame = packet.header.ptsUs;
        }
    }
    REQUIRE(first >= 0);
    REQUIRE(secondSession > first);

    const std::int64_t start = first + 100'000;
    const std::int64_t holeFrom = first + 1'000'000;
    const std::int64_t holeTo = first + 1'300'000;
    std::vector<std::uint8_t> sound;
    append(sound, gs::protocol::encodeAudioSession(
                     1, gs::protocol::AudioSessionInfo{gs::protocol::AudioCodec::Opus, 48'000, 2}));
    append(sound, gs::protocol::encodeMediaConfig(MediaChannel::Audio, 1, opusHead()));
    std::uint32_t clips = 0;
    for (std::int64_t at = start; at < secondSession; at += 20'000) {
        if (at >= holeFrom && at < holeTo) {
            continue;
        }
        append(sound, gs::protocol::encodeMediaFrame(MediaChannel::Audio, 1, {}, at, 0, opusPacket()));
        ++clips;
    }
    REQUIRE(clips > 20);

    const Folder root;
    const fs::path recording = root.path() / "sync.gsrec";
    writeBytes(recording / "video.media", original);
    writeBytes(recording / "audio.media", sound);
    writeText(recording / "session.json", sessionText(first, 5000, R"(, "audio": "audio.media")"));
    const auto exported = record::exportMp4(recording);
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE(exported->size() == 2);
    CHECK(exported->front().audio);
    CHECK_FALSE((*exported)[1].audio);

    const Movie movie = movieOf(exported->front().file);
    const auto sounds = std::ranges::find(movie.tracks, std::string("soun"), &Track::handler);
    REQUIRE(sounds != movie.tracks.end());
    const std::uint32_t intro = static_cast<std::uint32_t>((start - first) * 48 / 1000);
    const std::uint32_t hole = static_cast<std::uint32_t>((holeTo - holeFrom) * 48 / 1000);
    CHECK(sounds->samples == clips + intro / 960 + hole / 960);
    CHECK(sounds->edits == 1);
    REQUIRE(sounds->durations.size() == sounds->samples);
    CHECK(std::ranges::all_of(sounds->durations, [](std::uint32_t duration) { return duration == 960U; }));
    CHECK(std::abs(sounds->seconds - static_cast<double>(sounds->samples) * 960.0 / 48'000.0) < 0.002);
}

TEST_CASE("R9: MP4 export keeps the sound after the audio session is opened again")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
        }
    }
    REQUIRE(first >= 0);

    std::vector<std::uint8_t> sound;
    append(sound, gs::protocol::encodeAudioSession(
                     1, gs::protocol::AudioSessionInfo{gs::protocol::AudioCodec::Opus, 48'000, 2}));
    append(sound, gs::protocol::encodeMediaConfig(MediaChannel::Audio, 1, opusHead()));
    for (std::int64_t at = first; at < first + 200'000; at += 20'000) {
        append(sound, gs::protocol::encodeMediaFrame(MediaChannel::Audio, 1, {}, at, 0, opusPacket()));
    }
    append(sound, gs::protocol::encodeAudioSession(
                     2, gs::protocol::AudioSessionInfo{gs::protocol::AudioCodec::Opus, 48'000, 2}));
    append(sound, gs::protocol::encodeMediaConfig(MediaChannel::Audio, 2, opusHead()));
    for (std::int64_t at = first + 200'000; at < first + 400'000; at += 20'000) {
        append(sound, gs::protocol::encodeMediaFrame(MediaChannel::Audio, 2, {}, at, 0, opusPacket()));
    }

    const Folder root;
    const fs::path recording = root.path() / "again.gsrec";
    writeBytes(recording / "video.media", original);
    writeBytes(recording / "audio.media", sound);
    writeText(recording / "session.json", sessionText(first, 5000, R"(, "audio": "audio.media")"));
    const auto exported = record::exportMp4(recording);
    REQUIRE_MESSAGE(exported, (exported ? std::string() : exported.error()));
    REQUIRE_FALSE(exported->empty());
    const Movie movie = movieOf(exported->front().file);
    const auto sounds = std::ranges::find(movie.tracks, std::string("soun"), &Track::handler);
    REQUIRE(sounds != movie.tracks.end());
    CHECK(sounds->samples == 20U);
    REQUIRE(sounds->durations.size() == sounds->samples);
    CHECK(std::ranges::all_of(sounds->durations, [](std::uint32_t duration) { return duration == 960U; }));
}

TEST_CASE("R9: the packet the export writes for a hole is twenty milliseconds of Opus silence")
{
    const std::vector<std::uint8_t> packet = record::opusSilencePacket(2);
    REQUIRE(packet.size() == 3);
    const AVCodec* codec = avcodec_find_decoder_by_name("opus");
    REQUIRE(codec != nullptr);
    AVCodecContext* context = avcodec_alloc_context3(codec);
    REQUIRE(context != nullptr);
    const std::vector<std::uint8_t> head = opusHead();
    const int preSkip = head[10] | (head[11] << 8);
    context->extradata = static_cast<std::uint8_t*>(av_mallocz(head.size() + AV_INPUT_BUFFER_PADDING_SIZE));
    REQUIRE(context->extradata != nullptr);
    std::memcpy(context->extradata, head.data(), head.size());
    context->extradata_size = static_cast<int>(head.size());
    context->pkt_timebase = AVRational{1, 1'000'000};
    REQUIRE(avcodec_open2(context, codec, nullptr) >= 0);
    AVPacket* input = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    REQUIRE(input != nullptr);
    REQUIRE(frame != nullptr);
    REQUIRE(av_new_packet(input, static_cast<int>(packet.size())) >= 0);
    std::memcpy(input->data, packet.data(), packet.size());
    input->pts = 0;
    REQUIRE(avcodec_send_packet(context, input) >= 0);
    REQUIRE(avcodec_send_packet(context, nullptr) >= 0);
    int frames = 0;
    float loudest = 0.0F;
    for (;;) {
        const int received = avcodec_receive_frame(context, frame);
        if (received == AVERROR(EAGAIN) || received == AVERROR_EOF) {
            break;
        }
        REQUIRE(received >= 0);
        ++frames;
        CHECK(frame->nb_samples + preSkip == 960);
        CHECK(frame->ch_layout.nb_channels == 2);
        for (int channel = 0; channel < frame->ch_layout.nb_channels; ++channel) {
            const auto* samples = reinterpret_cast<const float*>(frame->extended_data[channel]);
            for (int sample = 0; sample < frame->nb_samples; ++sample) {
                loudest = std::max(loudest, std::abs(samples[sample]));
            }
        }
        av_frame_unref(frame);
    }
    CHECK(frames == 1);
    CHECK(loudest < 1e-5F);
    av_packet_free(&input);
    av_frame_free(&frame);
    avcodec_free_context(&context);
}

TEST_CASE("recording: replaying a recording answers vision from the frame shown at the event's time")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::vector<Decoded> decoded = decodeAll(packets);
    REQUIRE(decoded.size() > 12);
    const auto landscape = std::ranges::find_if(decoded, [](const Decoded& each) {
        return each.frame.width() > each.frame.height();
    });
    REQUIRE(landscape != decoded.end());
    const std::int64_t start = decoded.front().ptsUs;
    const Decoded& probe = decoded[3];
    REQUIRE(probe.frame.width() == 288);

    gs::media::FrameSnapshots snapshots;
    snapshots.offer(probe.frame);
    const auto shot = snapshots.capture(true);
    REQUIRE(shot);
    const Crop crop = busiestCrop(*shot, 96, 40);
    const std::vector<std::uint8_t> rgb = gs::media::rgbOf(*shot, crop.x, crop.y, crop.width, crop.height);
    REQUIRE(rgb.size() == static_cast<std::size_t>(3 * crop.width * crop.height));

    const Folder root;
    const fs::path logic = root.path() / "logic";
    const fs::path recording = root.path() / "probe.gsrec";
    writeBitmap(logic / "res" / "probe.bmp", rgb, crop.width, crop.height);
    writeBytes(recording / "video.media", original);
    const double regionX = (crop.x - 4.0) / shot->width;
    const double regionY = (crop.y - 4.0) / shot->height;
    const double regionWidth = (crop.width + 8.0) / shot->width;
    const double regionHeight = (crop.height + 8.0) / shot->height;
    const Microseconds seen{probe.ptsUs - start + 1'000};
    const Microseconds rotated{landscape->ptsUs - start + 1'000};

    record::RecordedVision vision(logic, recording / "video.media", start);
    REQUIRE(vision.opened());
    script::FindQuery query;
    query.image = "res/probe.bmp";
    query.file = "res/probe.bmp";
    query.threshold = 0.9;
    query.region = script::Region{regionX, regionY, regionWidth, regionHeight};
    const script::VisionAnswer early = vision.find(Microseconds{decoded[1].ptsUs - start}, query);
    CHECK(early.problem.empty());
    CHECK(vision.shownPtsUs() == decoded[1].ptsUs);
    const script::VisionAnswer found = vision.find(seen, query);
    CHECK(vision.shownPtsUs() == probe.ptsUs);
    REQUIRE(found.problem.empty());
    REQUIRE(found.json.starts_with("{"));
    const double centerX = (crop.x + crop.width / 2.0) / shot->width;
    const double centerY = (crop.y + crop.height / 2.0) / shot->height;
    const auto number = [&found](std::string_view name) {
        const std::string key = "\"" + std::string(name) + "\":";
        const std::size_t at = found.json.find(key);
        return at == std::string::npos ? -1.0 : std::stod(found.json.substr(at + key.size()));
    };
    CHECK(std::abs(number("x") - centerX) < 2.0 / shot->width);
    CHECK(std::abs(number("y") - centerY) < 2.0 / shot->height);
    CHECK(number("score") >= 0.9);
    const script::VisionAnswer stillThere = vision.find(Microseconds{decoded[4].ptsUs - start - 1}, query);
    CHECK(vision.shownPtsUs() == probe.ptsUs);
    CHECK(stillThere.json == found.json);
    const script::VisionAnswer gone = vision.find(rotated, query);
    CHECK(vision.shownPtsUs() == landscape->ptsUs);
    CHECK(gone.json == "null");
    script::PixelQuery pixel;
    pixel.at = script::Point{0.5, 0.5};
    const script::VisionAnswer color = vision.pickColor(rotated, pixel);
    CHECK(color.json.size() == 9);
    CHECK(color.json.starts_with("\"#"));
    pixel.match = true;
    pixel.rgb = script::Rgb{1, 2, 3};
    pixel.tolerance = 0.0;
    CHECK(vision.pickColor(rotated, pixel).json == "false");
    script::FindQuery missing = query;
    missing.image = "res/missing.png";
    missing.file = "res/missing.png";
    CHECK(vision.find(rotated, missing).problem.starts_with("GS-API-016 res/missing.png cannot be read"));

    writeText(logic / "main.js", std::format(R"js(
controls.probe.onPress(async () => {{
    const seen = await vision.find("res/probe.bmp", {{ threshold: 0.9, region: {{ x: {}, y: {}, width: {}, height: {} }} }});
    log.info(seen === null ? "missing" : "seen");
}});
controls.other.onPress(async () => {{
    try {{
        await vision.find("res/missing.png");
    }} catch (error) {{
        log.info("refused");
    }}
}});
)js",
                                             regionX, regionY, regionWidth, regionHeight));
    ManualClock clock;
    script::RecordingServices services(clock, script::DeviceInfo{.model = "Emulator", .android = 15, .width = 288, .height = 640, .rotation = 0},
                                       {{"probe", "probe", "tap", true}, {"other", "other", "tap", true}}, {});
    record::RecordedVision replayed(logic, recording / "video.media", start);
    services.setVision(&replayed);
    std::vector<std::string> logged;
    const script::ScriptHost::Sink sink = [&logged](const script::Report& report) {
        if (report.kind == script::ReportKind::Log) {
            logged.push_back(report.message);
        }
    };
    script::ReplayOptions options;
    options.source = script::ScriptSource{.folder = logic, .entry = "main.js"};
    options.events = {
        script::SessionEvent{seen, script::SessionEventKind::Press, "probe", true},
        script::SessionEvent{seen + Microseconds{1'000}, script::SessionEventKind::Release, "probe", false},
        script::SessionEvent{rotated, script::SessionEventKind::Press, "probe", true},
        script::SessionEvent{rotated + Microseconds{1'000}, script::SessionEventKind::Release, "probe", false},
        script::SessionEvent{rotated + Microseconds{2'000}, script::SessionEventKind::Press, "other", true},
    };
    options.until = rotated + Microseconds{500'000};
    const script::ReplayResult result = script::replay(options, services, clock, sink);
    CHECK(result.loaded);
    CHECK(logged == std::vector<std::string>{"seen", "missing", "refused"});
}

TEST_CASE("R10: replay vision reads no picture where a frame does not decode, not the picture before it")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::size_t second = 0;
    for (std::size_t at = 0; at < packets.size(); ++at) {
        if (packets[at].header.kind == MediaKind::Session && at > 0) {
            second = at;
            break;
        }
    }
    REQUIRE(second > 0);
    REQUIRE(second + 2 < packets.size());
    REQUIRE(packets[0].header.kind == MediaKind::Session);
    REQUIRE(packets[1].header.kind == MediaKind::Config);
    REQUIRE(packets[2].header.kind == MediaKind::Frame);
    REQUIRE(packets[2].header.keyFrame);
    REQUIRE(packets[second + 2].header.kind == MediaKind::Frame);
    REQUIRE(packets[second + 2].header.keyFrame);
    const std::int64_t start = packets[2].header.ptsUs;
    const std::int64_t recovered = packets[second + 2].header.ptsUs;

    MediaPacket broken = packets[3];
    REQUIRE(broken.header.kind == MediaKind::Frame);
    broken.header.ptsUs = start + 33'333;
    broken.header.keyFrame = false;
    broken.payload = {};

    std::vector<std::uint8_t> stream;
    const auto add = [&stream](const MediaPacket& packet) {
        const std::vector<std::uint8_t> bytes = record::packetBytes(packet);
        stream.insert(stream.end(), bytes.begin(), bytes.end());
    };
    add(packets[0]);
    add(packets[1]);
    add(packets[2]);
    add(broken);
    add(packets[second]);
    add(packets[second + 1]);
    add(packets[second + 2]);

    const Folder root;
    const fs::path recording = root.path() / "broken.gsrec";
    writeBytes(recording / "video.media", stream);
    record::RecordedVision vision(root.path() / "logic", recording / "video.media", start);
    REQUIRE(vision.opened());
    script::PixelQuery pixel;
    pixel.at = script::Point{0.5, 0.5};
    const script::VisionAnswer before = vision.pickColor(Microseconds{0}, pixel);
    REQUIRE(before.json.size() == 9);
    CHECK(vision.shownPtsUs() == start);

    const script::VisionAnswer missing = vision.pickColor(Microseconds{33'333}, pixel);
    CHECK(missing.json == "null");
    CHECK(vision.shownPtsUs() == -1);
    CHECK(vision.pickColor(Microseconds{33'333}, pixel).json == "null");
    script::ColorQuery colour;
    colour.rgb = script::Rgb{1, 2, 3};
    colour.region = script::Region{0.0, 0.0, 1.0, 1.0};
    CHECK(vision.findColor(Microseconds{33'333}, colour).json == "null");

    const script::VisionAnswer back = vision.pickColor(Microseconds{recovered - start}, pixel);
    CHECK(back.json.size() == 9);
    CHECK(vision.shownPtsUs() == recovered);
}

TEST_CASE("R11: replay vision reads no picture past the last frame of a recording the phone kept writing while the "
          "session went on")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h264.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    REQUIRE(packets.size() > 4);
    REQUIRE(packets[2].header.kind == MediaKind::Frame);
    const std::int64_t start = packets[2].header.ptsUs;
    std::int64_t last = start;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            last = packet.header.ptsUs;
        }
    }
    REQUIRE(last > start);
    const Folder root;
    const fs::path recording = root.path() / "cut.gsrec";
    const std::vector<std::uint8_t> cut(original.begin(), original.end() - 7);
    writeBytes(recording / "video.media", cut);
    record::RecordedVision vision(root.path() / "logic", recording / "video.media", start);
    REQUIRE(vision.opened());
    script::PixelQuery pixel;
    pixel.at = script::Point{0.5, 0.5};
    REQUIRE(vision.pickColor(Microseconds{packets[3].header.ptsUs - start}, pixel).json.size() == 9);
    const Microseconds after{last - start + 5'000'000};
    CHECK(vision.pickColor(after, pixel).json == "null");
    script::ColorQuery colour;
    colour.rgb = script::Rgb{1, 2, 3};
    colour.region = script::Region{0.0, 0.0, 1.0, 1.0};
    CHECK(vision.findColor(after, colour).json == "null");
    CHECK(vision.capture(after, script::CaptureQuery{}).json == "null");
    CHECK(vision.changed(after, script::ChangeQuery{}).json == "false");
    CHECK(vision.readText(after, script::TextQuery{}).json == "null");
}

TEST_CASE("R11: replay vision reads no picture after the phone opened a new encoder without the picture changing")
{
    const std::vector<std::uint8_t> original = readBytes(media("emulator_h265.media"));
    const std::vector<MediaPacket> packets = packetsOf(original);
    std::int64_t first = -1;
    std::int64_t last = 0;
    for (const MediaPacket& packet : packets) {
        if (packet.header.kind == MediaKind::Frame) {
            first = first < 0 ? packet.header.ptsUs : first;
            last = packet.header.ptsUs;
        }
    }
    REQUIRE(first >= 0);
    std::vector<std::uint8_t> stream = original;
    for (const MediaPacket& packet : packets) {
        MediaPacket restarted = packet;
        if (restarted.header.kind == MediaKind::Frame) {
            restarted.header.ptsUs -= first;
        }
        const std::vector<std::uint8_t> bytes = record::packetBytes(restarted);
        stream.insert(stream.end(), bytes.begin(), bytes.end());
    }
    const Folder root;
    const fs::path recording = root.path() / "restart.gsrec";
    writeBytes(recording / "video.media", stream);
    record::RecordedVision vision(root.path() / "logic", recording / "video.media", first);
    REQUIRE(vision.opened());
    script::PixelQuery pixel;
    pixel.at = script::Point{0.5, 0.5};
    REQUIRE(vision.pickColor(Microseconds{0}, pixel).json.size() == 9);
    const Microseconds later{last - first + 500'000};
    CHECK(vision.pickColor(later, pixel).json == "null");
}

TEST_CASE("recording: recording folders and the videos exported from them are named after the recording")
{
    CHECK(record::safeFileName("Pixel 8 Pro") == "Pixel 8 Pro");
    CHECK(record::safeFileName("a<b>c:d\"e/f\\g|h?i*j") == "a_b_c_d_e_f_g_h_i_j");
    CHECK(record::safeFileName("  phone. ") == "phone");
    CHECK(record::safeFileName("") == "Phone");
    CHECK(record::exportPath("D:/Videos/GameScrcpy/Pixel 2026-11-04 10.30.00.gsrec", 0)
          == fs::path("D:/Videos/GameScrcpy/Pixel 2026-11-04 10.30.00.mp4"));
    CHECK(record::exportPath("D:/Videos/GameScrcpy/Pixel 2026-11-04 10.30.00.gsrec/", 2)
          == fs::path("D:/Videos/GameScrcpy/Pixel 2026-11-04 10.30.00 (3).mp4"));
    CHECK(record::exportPath("D:/Videos/demo", 1) == fs::path("D:/Videos/demo (2).mp4"));
    const Folder root;
    CHECK_FALSE(record::isRecordingFolder(root.path()));
    writeText(root.path() / "session.json", sessionText(0, 0));
    CHECK(record::isRecordingFolder(root.path()));
    CHECK_FALSE(record::openRecording(root.path() / "missing"));
}
