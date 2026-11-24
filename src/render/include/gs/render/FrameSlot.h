#pragma once

#include <gs/media/VideoDecoder.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace gs::render {

enum class PresentationMode : std::uint8_t {
    Unknown,
    Composed,
    HardwareOverlay,
};

struct ScreenStats {
    double arrivalToScreenMs = 0.0;
    double arrivalToScreenP95Ms = 0.0;
    double renderToScreenMs = 0.0;
    double renderToScreenP95Ms = 0.0;
};

struct GpuTimingStats {
    double meanMs = 0.0;
    double p50Ms = 0.0;
    double p95Ms = 0.0;
    double maxMs = 0.0;
    std::size_t count = 0;
};

class FrameSlot
{
public:
    using ShownListener = std::function<void(std::int64_t ptsUs, std::int64_t shownUs)>;
    using ScreenListener = std::function<void(std::int64_t ptsUs, std::int64_t receivedUs, std::int64_t takenUs,
                                              std::int64_t screenUs)>;
    using GpuTimeListener = std::function<void(double ms)>;

    static constexpr std::size_t kMostQueued = 2;
    static constexpr std::size_t kMostScreenSamples = 1024;
    static constexpr std::size_t kMostGpuSamples = 1024;

    void put(media::VideoFrame frame);
    [[nodiscard]] media::VideoFrame take(std::int64_t* takenUs = nullptr);
    [[nodiscard]] bool pending() const;

    void setGuiWaker(const void* owner, std::function<void()> waker);
    void clearGuiWaker(const void* owner);
    void setRenderWaker(const void* owner, std::function<void()> waker);
    void clearRenderWaker(const void* owner);
    void wakeGui();
    void setShownListener(ShownListener listener);
    void setScreenListener(ScreenListener listener);
    void setDisplayIntervalUs(std::int64_t intervalUs);

    void recordScreen(std::int64_t ptsUs, std::int64_t receivedUs, std::int64_t takenUs, std::int64_t screenUs);
    [[nodiscard]] std::optional<ScreenStats> takeScreenStats();
    void setGpuTimeListener(GpuTimeListener listener);
    void setGpuTiming(bool on);
    [[nodiscard]] bool gpuTiming() const noexcept;
    void recordGpuTime(double ms);
    [[nodiscard]] std::optional<GpuTimingStats> takeGpuTimingStats();
    void setPresentationMode(PresentationMode mode) noexcept;
    [[nodiscard]] PresentationMode presentationMode() const noexcept;

    [[nodiscard]] std::uint64_t replaced() const;
    [[nodiscard]] std::uint64_t taken() const;
    void recordDiscarded(std::uint64_t frames);
    [[nodiscard]] std::uint64_t discarded() const;
    void recordLatePresentation(std::uint64_t frames);
    [[nodiscard]] std::uint64_t latePresentations() const;
    [[nodiscard]] std::optional<double> takeArrivalToRenderMs();
    [[nodiscard]] bool paced() const;

private:
    struct ScreenSample {
        std::int64_t ptsUs = 0;
        std::int64_t receivedUs = 0;
        std::int64_t takenUs = 0;
        std::int64_t screenUs = 0;
    };

    [[nodiscard]] bool pacedLocked() const noexcept;
    void addScreenLocked(const ScreenSample& sample);
    void addGpuLocked(double ms);
    [[nodiscard]] std::vector<std::function<void()>> frameWakersLocked() const;

    struct Waker {
        std::function<void()> gui;
        std::function<void()> render;
    };

    mutable std::mutex m_mutex;
    std::deque<media::VideoFrame> m_frames;
    std::map<const void*, Waker> m_wakers;
    std::shared_ptr<const ShownListener> m_shown;
    std::shared_ptr<const ScreenListener> m_screen;
    std::uint64_t m_replaced = 0;
    std::uint64_t m_taken = 0;
    std::uint64_t m_discarded = 0;
    std::uint64_t m_late = 0;
    std::int64_t m_waitedUs = 0;
    std::uint64_t m_waitedFrames = 0;
    std::int64_t m_displayIntervalUs = -1;
    std::int64_t m_lastPtsUs = 0;
    std::int64_t m_frameIntervalUs = 0;
    std::array<ScreenSample, kMostScreenSamples> m_screenSamples{};
    std::size_t m_screenCount = 0;
    std::size_t m_screenNext = 0;
    std::shared_ptr<const GpuTimeListener> m_gpuListener;
    std::array<double, kMostGpuSamples> m_gpuSamples{};
    std::size_t m_gpuCount = 0;
    std::size_t m_gpuNext = 0;
    std::atomic<bool> m_gpuTiming{false};
    std::atomic<PresentationMode> m_mode{PresentationMode::Unknown};
};

}
