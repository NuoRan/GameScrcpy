#pragma once

#include <gs/base/Log.h>

#include <QImage>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>

namespace gs::app {

class ScreenshotWaits
{
public:
    using Done = std::function<void(const QImage&)>;
    static constexpr std::size_t kMost = 16;

    void add(std::uint32_t id, Done done)
    {
        while (m_waits.size() >= kMost) {
            const auto oldest = m_waits.begin();
            const std::uint32_t droppedId = oldest->first;
            Done dropped = std::move(oldest->second);
            m_waits.erase(oldest);
            log::warning("screenshots",
                         "screenshot request {} is dropped: {} requests are already waiting, so that picture is not "
                         "taken",
                         droppedId, kMost);
            if (dropped) {
                dropped(QImage());
            }
        }
        m_waits.insert_or_assign(id, std::move(done));
    }

    [[nodiscard]] bool finish(std::uint32_t id, const QImage& image)
    {
        const auto found = m_waits.find(id);
        if (found == m_waits.end()) {
            return false;
        }
        Done done = std::move(found->second);
        m_waits.erase(found);
        if (done) {
            done(image);
        }
        return true;
    }

    [[nodiscard]] std::size_t size() const noexcept { return m_waits.size(); }

private:
    std::map<std::uint32_t, Done> m_waits;
};

}
