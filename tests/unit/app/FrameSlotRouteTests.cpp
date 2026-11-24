#include <gs/media/VideoDecoder.h>
#include <gs/render/FrameSlot.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <vector>

using gs::media::VideoFrame;
using gs::render::FrameSlot;

namespace {

VideoFrame makeFrame(int width, int height, std::int64_t ptsUs)
{
    const auto chromaPitch = (width + 1) / 2 * 2;
    std::vector<std::uint8_t> luma(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 16);
    std::vector<std::uint8_t> chroma(static_cast<std::size_t>(chromaPitch) * static_cast<std::size_t>((height + 1) / 2),
                                     128);
    return VideoFrame::copyNv12(luma.data(), width, chroma.data(), chromaPitch, width, height, ptsUs, 1, 0);
}

}

TEST_CASE("ADR-0114: a frame wakes the interface route only when it finds the slot empty")
{
    FrameSlot slot;
    int owner = 0;
    int gui = 0;
    slot.setGuiWaker(&owner, [&gui] { ++gui; });
    slot.put(makeFrame(4, 4, 1'000));
    CHECK(gui == 1);
    slot.put(makeFrame(4, 4, 2'000));
    CHECK(gui == 1);
    (void)slot.take();
    (void)slot.take();
    slot.wakeGui();
    CHECK(gui == 2);
}

TEST_CASE("ADR-0114: a view with a render route is woken through it instead of the interface route")
{
    FrameSlot slot;
    int view = 0;
    int gui = 0;
    int render = 0;
    slot.setGuiWaker(&view, [&gui] { ++gui; });
    slot.setRenderWaker(&view, [&render] { ++render; });
    slot.put(makeFrame(4, 4, 1'000));
    CHECK(render == 1);
    CHECK(gui == 0);
    slot.clearRenderWaker(&view);
    (void)slot.take();
    slot.put(makeFrame(4, 4, 2'000));
    CHECK(render == 1);
    CHECK(gui == 1);
}

TEST_CASE("R11: two views sharing one picture are both woken, and closing one leaves the other waking")
{
    FrameSlot slot;
    int mirrorView = 0;
    int gridView = 0;
    int mirrorWakes = 0;
    int gridWakes = 0;
    slot.setGuiWaker(&mirrorView, [&mirrorWakes] { ++mirrorWakes; });
    slot.setGuiWaker(&gridView, [&gridWakes] { ++gridWakes; });
    slot.put(makeFrame(4, 4, 1'000));
    CHECK(mirrorWakes == 1);
    CHECK(gridWakes == 1);
    (void)slot.take();
    (void)slot.take();
    slot.clearGuiWaker(&gridView);
    slot.put(makeFrame(4, 4, 2'000));
    CHECK(mirrorWakes == 2);
    CHECK(gridWakes == 1);
    slot.clearGuiWaker(&mirrorView);
    (void)slot.take();
    slot.put(makeFrame(4, 4, 3'000));
    CHECK(mirrorWakes == 2);
    CHECK(gridWakes == 1);
}

TEST_CASE("R11: a view's render route replaces its own interface route, and the other view keeps its own")
{
    FrameSlot slot;
    int mirrorView = 0;
    int gridView = 0;
    int mirrorGui = 0;
    int mirrorRender = 0;
    int gridGui = 0;
    slot.setGuiWaker(&mirrorView, [&mirrorGui] { ++mirrorGui; });
    slot.setGuiWaker(&gridView, [&gridGui] { ++gridGui; });
    slot.setRenderWaker(&mirrorView, [&mirrorRender] { ++mirrorRender; });
    slot.put(makeFrame(4, 4, 1'000));
    CHECK(mirrorRender == 1);
    CHECK(mirrorGui == 0);
    CHECK(gridGui == 1);
    (void)slot.take();
    (void)slot.take();
    slot.clearRenderWaker(&mirrorView);
    slot.put(makeFrame(4, 4, 2'000));
    CHECK(mirrorRender == 1);
    CHECK(mirrorGui == 1);
    CHECK(gridGui == 2);
}

TEST_CASE("ADR-0114: the screen listener sees every recorded frame")
{
    FrameSlot slot;
    std::vector<std::int64_t> screens;
    slot.setScreenListener(
        [&screens](std::int64_t, std::int64_t, std::int64_t, std::int64_t screenUs) { screens.push_back(screenUs); });
    slot.recordScreen(1, 2, 3, 4);
    slot.recordScreen(5, 6, 7, 8);
    REQUIRE(screens.size() == 2);
    CHECK(screens[0] == 4);
    CHECK(screens[1] == 8);
    slot.setScreenListener({});
    slot.recordScreen(9, 10, 11, 12);
    CHECK(screens.size() == 2);
}

TEST_CASE("ADR-0114: screen statistics give the mean and the 95th percentile, then reset")
{
    FrameSlot slot;
    for (int i = 1; i <= 100; ++i) {
        const std::int64_t screenUs = static_cast<std::int64_t>(i) * 1'000;
        slot.recordScreen(static_cast<std::int64_t>(i), 0, 1'000, screenUs);
    }
    const std::optional<gs::render::ScreenStats> stats = slot.takeScreenStats();
    REQUIRE(stats);
    CHECK(stats->arrivalToScreenMs == doctest::Approx(50.5));
    CHECK(stats->arrivalToScreenP95Ms == doctest::Approx(95.0));
    CHECK(stats->renderToScreenMs == doctest::Approx(49.5));
    CHECK(stats->renderToScreenP95Ms == doctest::Approx(94.0));
    CHECK_FALSE(slot.takeScreenStats());
}

TEST_CASE("ADR-0114: screen samples per interval stay bounded")
{
    FrameSlot slot;
    for (int i = 0; i < 2'000; ++i) {
        slot.recordScreen(0, 0, 0, static_cast<std::int64_t>(i) * 1'000);
    }
    const std::optional<gs::render::ScreenStats> stats = slot.takeScreenStats();
    REQUIRE(stats);
    CHECK(stats->arrivalToScreenMs == doctest::Approx((976.0 + 1'999.0) / 2.0));
}

TEST_CASE("ADR-0114: the presentation mode is kept until it changes")
{
    FrameSlot slot;
    CHECK(slot.presentationMode() == gs::render::PresentationMode::Unknown);
    slot.setPresentationMode(gs::render::PresentationMode::HardwareOverlay);
    CHECK(slot.presentationMode() == gs::render::PresentationMode::HardwareOverlay);
}

TEST_CASE("ADR-0115: GPU time samples give the mean, the median, the 95th percentile and the maximum, then reset")
{
    FrameSlot slot;
    CHECK_FALSE(slot.gpuTiming());
    slot.setGpuTiming(true);
    CHECK(slot.gpuTiming());
    for (int i = 1; i <= 100; ++i) {
        slot.recordGpuTime(static_cast<double>(i));
    }
    const std::optional<gs::render::GpuTimingStats> stats = slot.takeGpuTimingStats();
    REQUIRE(stats);
    CHECK(stats->count == 100);
    CHECK(stats->meanMs == doctest::Approx(50.5));
    CHECK(stats->p50Ms == doctest::Approx(50.0));
    CHECK(stats->p95Ms == doctest::Approx(95.0));
    CHECK(stats->maxMs == doctest::Approx(100.0));
    CHECK_FALSE(slot.takeGpuTimingStats());
}

TEST_CASE("ADR-0115: GPU time samples per interval stay bounded")
{
    FrameSlot slot;
    slot.setGpuTiming(true);
    for (int i = 0; i < 2'000; ++i) {
        slot.recordGpuTime(static_cast<double>(i));
    }
    const std::optional<gs::render::GpuTimingStats> stats = slot.takeGpuTimingStats();
    REQUIRE(stats);
    CHECK(stats->count == FrameSlot::kMostGpuSamples);
    CHECK(stats->meanMs == doctest::Approx((976.0 + 1'999.0) / 2.0));
    CHECK(stats->p95Ms == doctest::Approx(1'948.0));
    CHECK(stats->maxMs == doctest::Approx(1'999.0));
}

TEST_CASE("ADR-0115: switching GPU timing off stops samples and drops the ones already taken")
{
    FrameSlot slot;
    slot.recordGpuTime(1.0);
    CHECK_FALSE(slot.takeGpuTimingStats());
    slot.setGpuTiming(true);
    slot.recordGpuTime(2.0);
    slot.setGpuTiming(false);
    slot.recordGpuTime(3.0);
    CHECK_FALSE(slot.takeGpuTimingStats());
}

TEST_CASE("ADR-0115: the GPU time listener sees every kept sample until it is removed")
{
    FrameSlot slot;
    std::vector<double> samples;
    slot.setGpuTiming(true);
    slot.setGpuTimeListener([&samples](double ms) { samples.push_back(ms); });
    slot.recordGpuTime(1.5);
    slot.recordGpuTime(2.5);
    REQUIRE(samples.size() == 2);
    CHECK(samples[0] == doctest::Approx(1.5));
    CHECK(samples[1] == doctest::Approx(2.5));
    slot.setGpuTimeListener({});
    slot.recordGpuTime(3.5);
    CHECK(samples.size() == 2);
    slot.setGpuTiming(false);
    slot.setGpuTimeListener([&samples](double ms) { samples.push_back(ms); });
    slot.recordGpuTime(4.5);
    CHECK(samples.size() == 2);
}
