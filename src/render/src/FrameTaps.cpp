#include "gs/render/FrameTaps.h"

#include <algorithm>
#include <vector>

namespace gs::render {

namespace {

[[nodiscard]] bool same(const std::weak_ptr<FrameSlot>& tap, const std::shared_ptr<FrameSlot>& slot)
{
    return !tap.owner_before(slot) && !slot.owner_before(tap);
}

}

void FrameTaps::add(const std::shared_ptr<FrameSlot>& slot)
{
    if (slot == nullptr) {
        return;
    }
    const std::scoped_lock lock(m_mutex);
    pruneLocked();
    if (std::ranges::none_of(m_slots, [&slot](const std::weak_ptr<FrameSlot>& tap) { return same(tap, slot); })) {
        m_slots.push_back(slot);
    }
    m_count.store(m_slots.size(), std::memory_order_release);
}

void FrameTaps::remove(const std::shared_ptr<FrameSlot>& slot)
{
    const std::scoped_lock lock(m_mutex);
    std::erase_if(m_slots, [&slot](const std::weak_ptr<FrameSlot>& tap) { return tap.expired() || same(tap, slot); });
    m_count.store(m_slots.size(), std::memory_order_release);
}

void FrameTaps::put(const media::VideoFrame& frame)
{
    if (count() == 0) {
        return;
    }
    const std::scoped_lock lock(m_mutex);
    bool expired = false;
    for (const std::weak_ptr<FrameSlot>& tap : m_slots) {
        if (const std::shared_ptr<FrameSlot> slot = tap.lock()) {
            slot->put(frame.share());
        } else {
            expired = true;
        }
    }
    if (expired) {
        pruneLocked();
    }
}

void FrameTaps::pruneLocked()
{
    std::erase_if(m_slots, [](const std::weak_ptr<FrameSlot>& tap) { return tap.expired(); });
    m_count.store(m_slots.size(), std::memory_order_release);
}

}
