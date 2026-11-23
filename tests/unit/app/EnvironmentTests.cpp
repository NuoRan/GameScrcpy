#include <gs/capture/Encoders.h>
#include <gs/render/GraphicsDevice.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdlib>
#include <memory>

namespace {

bool continuousIntegration()
{
    char* value = nullptr;
    std::size_t size = 0;
    _dupenv_s(&value, &size, "CI");
    const bool set = value != nullptr && value[0] != '\0';
    std::free(value);
    return set;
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
