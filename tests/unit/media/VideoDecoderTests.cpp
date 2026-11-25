#include "gs/media/VideoDecoder.h"

#include <gs/protocol/Constants.h>

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
}

#include <d3d11.h>
#include <wrl/client.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

using namespace gs;
using gs::media::FrameSink;
using gs::media::VideoDecoder;
using gs::media::VideoDecodeErrorKind;
using gs::media::VideoDecoderOptions;
using gs::media::VideoFrame;
using Microsoft::WRL::ComPtr;

namespace {

std::vector<std::uint8_t> readRecording(std::string_view name)
{
    std::ifstream file(std::filesystem::path(GS_VIDEO_TEST_DATA_DIR) / name, std::ios::binary);
    REQUIRE(file);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::vector<protocol::MediaPacket> packetsOf(const std::vector<std::uint8_t>& recording)
{
    std::vector<protocol::MediaPacket> packets;
    for (std::size_t offset = 0; offset < recording.size();) {
        auto packet = protocol::decodeMediaPacket(protocol::MediaChannel::Video,
                                                  std::span(recording).subspan(offset));
        REQUIRE(packet);
        offset += protocol::kMediaHeaderSize + packet->header.size;
        packets.push_back(*packet);
    }
    return packets;
}

std::int64_t steadyMicros()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool sampleable(const VideoFrame& frame)
{
    auto* texture = reinterpret_cast<ID3D11Texture2D*>(frame.avFrame()->data[0]);
    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    return (description.BindFlags & D3D11_BIND_SHADER_RESOURCE) != 0;
}

std::uint64_t lumaHash(const VideoFrame& frame)
{
    const AVFrame* picture = frame.avFrame();
    AVFrame* downloaded = nullptr;
    if (frame.hardware()) {
        downloaded = av_frame_alloc();
        REQUIRE(av_hwframe_transfer_data(downloaded, picture, 0) >= 0);
        picture = downloaded;
    }
    std::uint64_t hash = 14695981039346656037ULL;
    for (int y = 0; y < frame.height(); ++y) {
        const std::uint8_t* row = picture->data[0] + static_cast<std::ptrdiff_t>(y) * picture->linesize[0];
        for (int x = 0; x < frame.width(); ++x) {
            hash = (hash ^ row[x]) * 1099511628211ULL;
        }
    }
    av_frame_free(&downloaded);
    return hash;
}

struct Recorder final : FrameSink {
    struct Picture {
        std::uint16_t session = 0;
        int width = 0;
        int height = 0;
        bool hardware = false;
        bool sampleable = false;
        std::int64_t ptsUs = 0;
        std::uint64_t luma = 0;
        std::int64_t receivedUs = 0;
    };

    void onFrame(VideoFrame frame) override
    {
        pictures.push_back({frame.session(), frame.width(), frame.height(), frame.hardware(),
                            frame.hardware() && sampleable(frame), frame.ptsUs(), lumaHash(frame),
                            frame.receivedUs()});
        held.push_back(std::move(frame));
        if (held.size() > 2) {
            held.pop_front();
        }
    }

    std::vector<Picture> pictures;
    std::deque<VideoFrame> held;
};

struct Outcome {
    std::size_t framePackets = 0;
    std::size_t hardwarePictures = 0;
    std::vector<std::uint64_t> luma;
};

Outcome decodeRecording(std::string_view name, ID3D11Device* device, VideoDecoderOptions options = {})
{
    const auto recording = readRecording(name);
    const auto packets = packetsOf(recording);
    VideoDecoder decoder(device, options);
    Recorder recorder;
    std::vector<protocol::MediaPacket> frames;
    std::vector<std::pair<std::int64_t, std::int64_t>> pushedAt;
    std::map<std::uint16_t, protocol::VideoSessionInfo> sessions;
    for (const auto& packet : packets) {
        CAPTURE(packet.header.session);
        const std::int64_t beforeUs = steadyMicros();
        const auto pushed = decoder.push(packet, recorder);
        const std::int64_t afterUs = steadyMicros();
        REQUIRE_MESSAGE(pushed, (pushed ? std::string() : pushed.error().message));
        if (packet.header.kind == protocol::MediaKind::Session) {
            sessions[packet.header.session] = std::get<protocol::VideoSessionInfo>(packet.session);
        } else if (packet.header.kind == protocol::MediaKind::Frame) {
            frames.push_back(packet);
            pushedAt.emplace_back(beforeUs, afterUs);
            CHECK(decoder.heldFrames() == 0);
        }
    }
    REQUIRE(recorder.pictures.size() == frames.size());
    Outcome outcome{frames.size(), 0, {}};
    for (std::size_t i = 0; i < frames.size(); ++i) {
        CAPTURE(i);
        const auto& picture = recorder.pictures[i];
        outcome.luma.push_back(picture.luma);
        const auto& session = sessions.at(frames[i].header.session);
        CHECK(picture.session == frames[i].header.session);
        CHECK(picture.ptsUs == frames[i].header.ptsUs);
        CHECK(picture.receivedUs >= pushedAt[i].first);
        CHECK(picture.receivedUs <= pushedAt[i].second);
        CHECK(picture.width == session.frameWidth);
        CHECK(picture.height == session.frameHeight);
        if (picture.hardware) {
            CHECK(picture.sampleable);
            ++outcome.hardwarePictures;
        }
    }
    return outcome;
}

}

TEST_CASE("R12: a repeated frame is not put through the decoder and is not an error")
{
    const auto recording = readRecording("emulator_h264.media");
    const auto packets = packetsOf(recording);
    REQUIRE(packets.size() > 3);
    const auto framed = std::ranges::find_if(
        packets, [](const protocol::MediaPacket& packet) {
            return packet.header.kind == protocol::MediaKind::Frame && packet.header.keyFrame;
        });
    REQUIRE(framed != packets.end());

    VideoDecoder decoder;
    Recorder recorder;
    for (auto it = packets.begin(); it != framed; ++it) {
        REQUIRE(decoder.push(*it, recorder));
    }
    const std::size_t before = recorder.pictures.size();

    protocol::MediaPacket repeated = *framed;
    repeated.header.keyFrame = false;
    repeated.header.discardable = true;
    repeated.header.repeated = true;
    repeated.header.size = 0;
    repeated.header.encodeDelayUs = 0;
    repeated.payload = {};
    CHECK(decoder.push(repeated, recorder).has_value());
    CHECK(recorder.pictures.size() == before);
    CHECK(decoder.heldFrames() == 0);

    for (auto it = framed; it != packets.end(); ++it) {
        CHECK(decoder.push(*it, recorder).has_value());
    }
    CHECK(recorder.pictures.size() > before);
}

TEST_CASE("video decoder: software decodes every frame, at the size of its session")
{
    for (std::string_view name : {"emulator_h264.media", "emulator_h265.media", "emulator_av1.media"}) {
        CAPTURE(name);
        const Outcome outcome = decodeRecording(name, nullptr);
        CHECK(outcome.framePackets > 40);
        CHECK(outcome.hardwarePictures == 0);
    }
}

TEST_CASE("video decoder: D3D11VA where the GPU decodes the codec, software elsewhere (MED-002)")
{
    ComPtr<ID3D11Device> device;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
                                 nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, nullptr))) {
        MESSAGE("no hardware D3D11 device: GPU decoding not tested");
        return;
    }
    for (std::string_view name : {"emulator_h264.media", "emulator_h265.media", "emulator_av1.media"}) {
        CAPTURE(name);
        const Outcome outcome = decodeRecording(name, device.Get());
        CHECK((outcome.hardwarePictures == 0 || outcome.hardwarePictures == outcome.framePackets));
        MESSAGE((std::string(name) + (outcome.hardwarePictures == 0 ? ": software" : ": GPU")));
        CHECK(outcome.luma == decodeRecording(name, nullptr).luma);
    }
}

TEST_CASE("video decoder: a renderer on WARP, as without a GPU (R12), gets software pictures")
{
    ComPtr<ID3D11Device> warp;
    REQUIRE(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                                        &warp, nullptr, nullptr)));
    const Outcome outcome = decodeRecording("emulator_h264.media", warp.Get());
    CHECK(outcome.hardwarePictures == 0);
    CHECK(outcome.luma == decodeRecording("emulator_h264.media", nullptr).luma);
}

TEST_CASE("R10: a hardware decoder that cannot open gives way to software right away")
{
    ComPtr<ID3D11Device> warp;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &warp,
                                 nullptr, nullptr))) {
        MESSAGE("no D3D11 device: the fallback is not tested");
        return;
    }
    const Outcome software = decodeRecording("emulator_h264.media", nullptr);
    const Outcome outcome =
        decodeRecording("emulator_h264.media", warp.Get(), VideoDecoderOptions{.hardwareFails = true});
    CHECK(outcome.framePackets == software.framePackets);
    CHECK(outcome.hardwarePictures == 0);
    CHECK(outcome.luma == software.luma);
}

TEST_CASE("video decoder: packets out of order are reported")
{
    const auto recording = readRecording("emulator_h264.media");
    const auto packets = packetsOf(recording);
    REQUIRE(packets.size() > 3);
    REQUIRE(packets[0].header.kind == protocol::MediaKind::Session);
    REQUIRE(packets[1].header.kind == protocol::MediaKind::Config);
    REQUIRE(packets[2].header.kind == protocol::MediaKind::Frame);
    Recorder recorder;

    VideoDecoder decoder;
    auto pushed = decoder.push(packets[2], recorder);
    REQUIRE_FALSE(pushed);
    CHECK(pushed.error().kind == VideoDecodeErrorKind::OutOfOrder);
    pushed = decoder.push(packets[1], recorder);
    REQUIRE_FALSE(pushed);
    CHECK(pushed.error().kind == VideoDecodeErrorKind::OutOfOrder);

    REQUIRE(decoder.push(packets[0], recorder));
    REQUIRE(decoder.push(packets[1], recorder));
    auto stray = packets[2];
    stray.header.session = static_cast<std::uint16_t>(stray.header.session + 1);
    pushed = decoder.push(stray, recorder);
    REQUIRE_FALSE(pushed);
    CHECK(pushed.error().kind == VideoDecodeErrorKind::OutOfOrder);
    CHECK(decoder.push(packets[2], recorder));
    CHECK(recorder.pictures.size() == 1);

    protocol::MediaPacket audio = packets[0];
    audio.session = protocol::AudioSessionInfo{};
    pushed = decoder.push(audio, recorder);
    REQUIRE_FALSE(pushed);
    CHECK(pushed.error().kind == VideoDecodeErrorKind::OutOfOrder);
}

TEST_CASE("ADR-0114: a frame the decoder refuses is not counted as held, and the next pictures keep their own arrival")
{
    const auto recording = readRecording("emulator_h264.media");
    const auto packets = packetsOf(recording);
    REQUIRE(packets.size() > 6);
    REQUIRE(packets[0].header.kind == protocol::MediaKind::Session);
    REQUIRE(packets[1].header.kind == protocol::MediaKind::Config);
    VideoDecoder decoder;
    Recorder recorder;
    REQUIRE(decoder.push(packets[0], recorder));
    REQUIRE(decoder.push(packets[1], recorder));
    CHECK(decoder.heldFrames() == 0);
    REQUIRE(packets[2].header.kind == protocol::MediaKind::Frame);
    REQUIRE(decoder.push(packets[2], recorder));
    CHECK(decoder.heldFrames() == 0);
    REQUIRE(recorder.pictures.size() == 1);

    auto refused = packets[3];
    refused.payload = refused.payload.first(0);
    const auto pushed = decoder.push(refused, recorder);
    REQUIRE_FALSE(pushed);
    CHECK(pushed.error().kind == VideoDecodeErrorKind::Failed);
    CHECK(decoder.heldFrames() == 0);
    CHECK(recorder.pictures.size() == 1);

    for (std::size_t i = 3; i < 6; ++i) {
        CAPTURE(i);
        REQUIRE(packets[i].header.kind == protocol::MediaKind::Frame);
        const std::int64_t beforeUs = steadyMicros();
        REQUIRE(decoder.push(packets[i], recorder));
        const std::int64_t afterUs = steadyMicros();
        CHECK(decoder.heldFrames() == 0);
        REQUIRE(recorder.pictures.size() == i - 1);
        const auto& picture = recorder.pictures.back();
        CHECK(picture.ptsUs == packets[i].header.ptsUs);
        CHECK(picture.receivedUs >= beforeUs);
        CHECK(picture.receivedUs <= afterUs);
    }
}

TEST_CASE("R11: a frame the graphics card cannot decode waits for the next key frame instead of turning the whole "
          "session software")
{
    ComPtr<ID3D11Device> device;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
                                 nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, nullptr))) {
        MESSAGE("no hardware D3D11 device: the failure path is not tested");
        return;
    }
    if (decodeRecording("emulator_h264.media", device.Get()).hardwarePictures == 0) {
        MESSAGE("this graphics card does not decode h264: the failure path is not tested");
        return;
    }
    const auto recording = readRecording("emulator_h264.media");
    const auto packets = packetsOf(recording);
    REQUIRE(packets.size() > 6);
    REQUIRE(packets[2].header.keyFrame);
    REQUIRE_FALSE(packets[3].header.keyFrame);
    Recorder recorder;
    VideoDecoder decoder(device.Get(), VideoDecoderOptions{.hardwareFrameFailures = 1});
    REQUIRE(decoder.push(packets[0], recorder));
    REQUIRE(decoder.push(packets[1], recorder));
    CHECK(decoder.hardware());

    const auto refused = decoder.push(packets[2], recorder);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().kind == VideoDecodeErrorKind::Failed);
    CHECK(recorder.pictures.empty());
    CHECK_FALSE(decoder.hardware());

    const auto waited = decoder.push(packets[3], recorder);
    REQUIRE_FALSE(waited);
    CHECK(waited.error().kind == VideoDecodeErrorKind::NeedsKeyFrame);
    CHECK(recorder.pictures.empty());

    const auto again = decoder.push(packets[2], recorder);
    INFO((again ? std::string() : again.error().message));
    REQUIRE(again);
    REQUIRE(recorder.pictures.size() == 1);
    CHECK(decoder.hardware());
}

TEST_CASE("R11: a graphics card that keeps failing takes the rest of the video session on the processor, and the next "
          "session tries it again")
{
    ComPtr<ID3D11Device> device;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_VIDEO_SUPPORT,
                                 nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, nullptr))) {
        MESSAGE("no hardware D3D11 device: the failure path is not tested");
        return;
    }
    if (decodeRecording("emulator_h264.media", device.Get()).hardwarePictures == 0) {
        MESSAGE("this graphics card does not decode h264: the failure path is not tested");
        return;
    }
    const auto recording = readRecording("emulator_h264.media");
    const auto packets = packetsOf(recording);
    REQUIRE(packets.size() > 6);
    REQUIRE(packets[2].header.keyFrame);
    REQUIRE_FALSE(packets[3].header.keyFrame);
    Recorder recorder;
    VideoDecoder decoder(device.Get(), VideoDecoderOptions{.hardwareFrameFailures = 2});
    REQUIRE(decoder.push(packets[0], recorder));
    REQUIRE(decoder.push(packets[1], recorder));
    CHECK(decoder.hardware());

    REQUIRE_FALSE(decoder.push(packets[2], recorder));
    CHECK_FALSE(decoder.hardware());
    CHECK(recorder.pictures.empty());

    const auto waited = decoder.push(packets[3], recorder);
    REQUIRE_FALSE(waited);
    CHECK(waited.error().kind == VideoDecodeErrorKind::NeedsKeyFrame);
    CHECK(recorder.pictures.empty());

    REQUIRE_FALSE(decoder.push(packets[2], recorder));
    CHECK_FALSE(decoder.hardware());
    const auto onProcessor = decoder.push(packets[2], recorder);
    INFO((onProcessor ? std::string() : onProcessor.error().message));
    REQUIRE(onProcessor);
    REQUIRE(recorder.pictures.size() == 1);
    CHECK_FALSE(recorder.pictures.back().hardware);

    Recorder after;
    REQUIRE(decoder.push(packets[0], after));
    REQUIRE(decoder.push(packets[1], after));
    CHECK(decoder.hardware());
}
