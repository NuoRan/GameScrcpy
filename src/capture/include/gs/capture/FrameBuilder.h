#pragma once

#include "gs/capture/CaptureSource.h"

#include <gs/media/VideoDecoder.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>

struct ID3D11Device;

namespace gs::capture {

void bgraToNv12(const std::uint8_t* pixels, std::ptrdiff_t pitch, int width, int height, std::uint8_t* luma,
                std::ptrdiff_t lumaPitch, std::uint8_t* chroma, std::ptrdiff_t chromaPitch) noexcept;

struct H264QueueTrim {
    std::size_t drop = 0;
    bool dropArrival = false;
    bool waitForKey = false;
};

[[nodiscard]] constexpr H264QueueTrim h264QueueTrim(std::size_t queued, std::optional<std::size_t> newestKey,
                                                    bool arrivalIsKey, bool awaitingKey, std::size_t limit) noexcept
{
    if (awaitingKey && !arrivalIsKey) {
        return {.dropArrival = true, .waitForKey = true};
    }
    if (queued < limit) {
        return {};
    }
    if (arrivalIsKey) {
        return {.drop = queued};
    }
    if (!newestKey) {
        return {.drop = queued, .dropArrival = true, .waitForKey = true};
    }
    if (*newestKey == 0) {
        return {.dropArrival = true};
    }
    return {.drop = *newestKey};
}

class FrameBuilder
{
public:
    using Deliver = std::function<void(media::VideoFrame frame)>;

    FrameBuilder(ID3D11Device* device, Deliver deliver);
    ~FrameBuilder();
    FrameBuilder(const FrameBuilder&) = delete;
    FrameBuilder& operator=(const FrameBuilder&) = delete;

    void build(const CaptureSample& sample);
    void reset();
    [[nodiscard]] std::string problem() const;
    [[nodiscard]] CaptureProblem problemCode() const;
    [[nodiscard]] std::optional<std::chrono::steady_clock::time_point> problemSince() const;
    [[nodiscard]] std::uint64_t dropped() const noexcept;
    [[nodiscard]] std::uint16_t session() const noexcept;

private:
    struct State;
    std::unique_ptr<State> m_state;
};

}
