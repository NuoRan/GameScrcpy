#include "SpeechEngines.h"

#include <gs/capture/Encoders.h>
#include <gs/capture/FrameBuilder.h>
#include <gs/platform/Speech.h>
#include <gs/platform/TextReader.h>
#include <gs/render/GraphicsDevice.h>

#include <doctest/doctest.h>

#include <d3d11.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

using Microsoft::WRL::ComPtr;

bool continuousIntegration()
{
    char* value = nullptr;
    std::size_t size = 0;
    _dupenv_s(&value, &size, "CI");
    const bool set = value != nullptr && value[0] != '\0';
    std::free(value);
    return set;
}

void requireOrReport(bool present, const std::string& what)
{
    MESSAGE(what << ": " << (present ? "present" : "absent"));
    if (continuousIntegration()) {
        CHECK_MESSAGE(present, what << " is missing on the CI machine");
    }
}

bool mjpegDecoder()
{
    std::ifstream file(std::filesystem::path(GS_CAPTURE_TEST_DATA_DIR) / "halves-32x16.jpg.hex");
    if (!file) {
        return false;
    }
    std::vector<std::uint8_t> bytes;
    std::string token;
    while (file >> token) {
        bytes.push_back(static_cast<std::uint8_t>(std::stoul(token, nullptr, 16)));
    }
    const std::unique_ptr<gs::render::GraphicsDevice> device = gs::render::GraphicsDevice::create(false, true);
    if (device == nullptr) {
        return false;
    }
    bool decoded = false;
    gs::capture::FrameBuilder builder(device->device(), [&decoded](gs::media::VideoFrame frame) {
        decoded = frame.width() > 0;
    });
    builder.build({.kind = gs::capture::SampleKind::Mjpg,
                   .width = 32,
                   .height = 16,
                   .bytes = bytes,
                   .ptsUs = 20});
    return decoded;
}

bool videoProcessor()
{
    ComPtr<ID3D11Device> device;
    D3D_FEATURE_LEVEL reached = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device,
                                 &reached, nullptr))) {
        return false;
    }
    D3D11_VIDEO_PROCESSOR_CONTENT_DESC desc{};
    desc.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
    desc.InputWidth = 1280;
    desc.InputHeight = 720;
    desc.OutputWidth = 1280;
    desc.OutputHeight = 720;
    desc.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
    ComPtr<ID3D11VideoDevice> video;
    if (FAILED(device.As(&video))) {
        return false;
    }
    ComPtr<ID3D11VideoProcessorEnumerator> enumerator;
    return SUCCEEDED(video->CreateVideoProcessorEnumerator(&desc, &enumerator)) && enumerator != nullptr;
}

}

TEST_CASE("the CI machine has an H.264 encoder, an AAC encoder and a Direct3D 11 device" *
          doctest::skip(!continuousIntegration()))
{
    gs::capture::VideoEncoder video(nullptr, [](const gs::protocol::MediaPacket&) {});
    CHECK_MESSAGE(video.problem().empty(), "no H.264 encoder: " << video.problem());

    gs::capture::AudioEncoder audio([](const gs::capture::EncodedSound&) {});
    CHECK_MESSAGE(audio.problem().empty(), "no AAC encoder: " << audio.problem());

    const std::unique_ptr<gs::render::GraphicsDevice> device = gs::render::GraphicsDevice::create(false, true);
    CHECK_MESSAGE(device != nullptr, "no Direct3D 11 device, not even WARP");
}

TEST_CASE("R11: the capabilities the tests quietly skip without are reported, and the CI machine must have them")
{
    requireOrReport(!gs::platform::textLanguages().empty(), "an OCR language pack");

    gs::app::SystemSpeechEngine speech(gs::platform::SpeechOutput::Nowhere);
    speech.settle();
    const gs::app::SpeechEngineInfo info = speech.info();
    requireOrReport(info.say, "a system voice to speak with");
    requireOrReport(!speech.speech().voices().empty(), "a speech recognizer voice");
    requireOrReport(mjpegDecoder(), "an MJPEG decoder");
    requireOrReport(videoProcessor(), "a Direct3D 11 video processor");
}