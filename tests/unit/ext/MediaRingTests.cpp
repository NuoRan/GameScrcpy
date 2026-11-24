#include "MediaRing.h"

#include <gs/exthost/Media.h>

#include <doctest/doctest.h>

#include <memory>
#include <vector>

using namespace gs::exthost;
using namespace gs::exthost::detail;

namespace {

constexpr std::size_t kBlockFrames = 480;
constexpr std::size_t kRecordBytes = 32;
constexpr std::size_t kBlockBytes = kRecordBytes + kBlockFrames * 2 * sizeof(float);

std::size_t blocksThatFit() noexcept
{
    return kSoundRingBytes / kBlockBytes;
}

}

TEST_CASE("R11: sound that does not fit in the ring is counted, and the first drop is said once (ADR-0112)")
{
    const std::shared_ptr<StreamBox> box = std::make_shared<StreamBox>(7, nullptr, StreamBox::Hooks{});
    std::vector<float> samples(kBlockFrames * 2, 0.25F);
    const SoundView block{.format = SampleFormat::F32,
                          .channels = 2,
                          .rate = kSoundRate,
                          .frames = kBlockFrames,
                          .data = samples.data(),
                          .timeUs = 1};
    const std::size_t fits = blocksThatFit();
    REQUIRE(fits > 1);
    for (std::size_t at = 0; at < fits; ++at) {
        CAPTURE(at);
        REQUIRE(box->writeSound(block) == Written::Yes);
        REQUIRE(box->droppedSound() == 0);
    }
    CHECK(box->writeSound(block) == Written::Yes);
    CHECK(box->droppedSound() == 1);
    CHECK(box->writeSound(block) == Written::Yes);
    CHECK(box->droppedSound() == 2);
}

TEST_CASE("R11: a reading that leaves room again lets sound through without counting a drop (ADR-0112)")
{
    std::vector<float> samples(kBlockFrames * 2, 0.5F);
    const SoundView block{.format = SampleFormat::F32,
                          .channels = 2,
                          .rate = kSoundRate,
                          .frames = kBlockFrames,
                          .data = samples.data(),
                          .timeUs = 2};
    constexpr std::size_t kRingBytes = std::size_t{1} << 16;
    const std::shared_ptr<SoundRing> ring = SoundRing::make(kRingBytes);
    REQUIRE(ring != nullptr);
    const std::size_t fits = kRingBytes / kBlockBytes;
    for (std::size_t at = 0; at < fits; ++at) {
        CAPTURE(at);
        REQUIRE(ring->write(block));
    }
    CHECK_FALSE(ring->write(block));
    REQUIRE(ring->read().has_value());
    CHECK(ring->write(block));
}
