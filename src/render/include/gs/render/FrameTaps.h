#pragma once

#include "gs/render/FrameSlot.h"

#include <gs/media/VideoDecoder.h>

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

namespace gs::render {

class FrameTaps
{
public:
    void add(const std::shared_ptr<FrameSlot>& slot);
    void remove(const std::shared_ptr<FrameSlot>& slot);
    [[nodiscard]] std::size_t count() const noexcept { return m_count.load(std::memory_order_acquire); }
    void put(const media::VideoFrame& frame);

private:
    void pruneLocked();

    mutable std::mutex m_mutex;
    std::vector<std::weak_ptr<FrameSlot>> m_slots;
    std::atomic<std::size_t> m_count{0};
};

}
