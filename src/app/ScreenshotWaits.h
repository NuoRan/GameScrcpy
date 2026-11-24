#pragma once

#include <gs/base/Log.h>

#include <QCoreApplication>
#include <QImage>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

namespace gs::app {

class ScreenshotWaits
{
    Q_DECLARE_TR_FUNCTIONS(ScreenshotWaits)

public:
    using Done = std::function<void(const QImage&, const QString&)>;
    static constexpr std::size_t kMost = 16;

    void add(std::uint32_t id, const void* owner, Done done)
    {
        while (m_waits.size() >= kMost) {
            const auto oldest = m_waits.begin();
            const std::uint32_t droppedId = oldest->first;
            Done dropped = std::move(oldest->second.done);
            m_waits.erase(oldest);
            log::warning("screenshots",
                         "screenshot request {} is dropped: {} requests are already waiting, so that picture is not "
                         "taken",
                         droppedId, kMost);
            if (dropped) {
                dropped(QImage(), tr("%1 screenshots are already waiting, so this one was not taken").arg(kMost));
            }
        }
        m_waits.insert_or_assign(id, Wait{owner, std::move(done)});
    }

    [[nodiscard]] bool finish(std::uint32_t id, const QImage& image)
    {
        const auto found = m_waits.find(id);
        if (found == m_waits.end()) {
            return false;
        }
        Done done = std::move(found->second.done);
        m_waits.erase(found);
        if (done) {
            done(image, QString());
        }
        return true;
    }

    [[nodiscard]] std::size_t failAll(const void* owner, const QString& problem)
    {
        std::vector<Done> ended;
        for (auto wait = m_waits.begin(); wait != m_waits.end();) {
            if (wait->second.owner != owner) {
                ++wait;
                continue;
            }
            ended.push_back(std::move(wait->second.done));
            wait = m_waits.erase(wait);
        }
        if (!ended.empty()) {
            log::warning("screenshots", "{} screenshot requests are dropped: {}", ended.size(), problem.toStdString());
        }
        for (const Done& done : ended) {
            if (done) {
                done(QImage(), problem);
            }
        }
        return ended.size();
    }

    [[nodiscard]] std::size_t size() const noexcept { return m_waits.size(); }

private:
    struct Wait {
        const void* owner;
        Done done;
    };

    std::map<std::uint32_t, Wait> m_waits;
};

}
