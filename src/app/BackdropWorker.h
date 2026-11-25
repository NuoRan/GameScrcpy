#pragma once

#include "WorkerLifetime.h"

#include <gs/platform/DesktopWallpaper.h>
#include <gs/platform/Thread.h>

#include <QImage>
#include <QString>

#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

namespace gs::app {

class Backdrops;

class WallpaperWorker
{
public:
    WallpaperWorker(std::shared_ptr<CallbackGate> gate, const platform::WallpaperReader* reader);
    ~WallpaperWorker();
    WallpaperWorker(const WallpaperWorker&) = delete;
    WallpaperWorker& operator=(const WallpaperWorker&) = delete;

    void request(quint64 generation, std::uintptr_t monitor, const platform::WallpaperFacts& facts);

private:
    struct Job {
        quint64 generation = 0;
        std::uintptr_t monitor = 0;
        platform::WallpaperFacts facts;
    };

    void run(const std::stop_token& stop);
    void deliver(const Job& job);

    std::shared_ptr<CallbackGate> m_gate;
    const platform::WallpaperReader* m_reader;
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::map<std::uintptr_t, Job> m_jobs;
    bool m_closed = false;
    ThreadSlot m_thread{"backdrop"};
};

}