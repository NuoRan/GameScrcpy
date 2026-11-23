#pragma once

#include "gs/media/AudioRegulator.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace gs::media {

inline constexpr std::chrono::milliseconds kFirstRetry{1000};
inline constexpr std::chrono::milliseconds kMostRetry{30000};

[[nodiscard]] std::chrono::milliseconds audioRetryDelay(int failedTries) noexcept;
[[nodiscard]] std::string audioProblemText(unsigned code);

class AudioOutput
{
public:
    AudioOutput(AudioRegulator& source, int channels, int sampleRate, const std::atomic<float>& gain);
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;

    [[nodiscard]] std::uint32_t periodFrames() const noexcept { return m_period.load(std::memory_order_relaxed); }
    [[nodiscard]] bool lowLatency() const noexcept { return m_lowLatency.load(std::memory_order_relaxed); }
    [[nodiscard]] std::string problem() const;

private:
    struct Wake;

    void run(const std::stop_token& stop);
    void setProblem(std::string problem);

    AudioRegulator& m_source;
    const int m_channels;
    const int m_sampleRate;
    const std::atomic<float>& m_gain;
    std::unique_ptr<Wake> m_wake;
    std::atomic<std::uint32_t> m_period{0};
    std::atomic<bool> m_lowLatency{false};
    mutable std::mutex m_problemMutex;
    std::string m_problem;
    std::jthread m_thread;
};

}
