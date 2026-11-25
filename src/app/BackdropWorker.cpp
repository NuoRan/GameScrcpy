#include "BackdropWorker.h"

#include "Backdrop.h"

#include <gs/base/Log.h>

#include <QImageReader>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string_view>

namespace gs::app {

namespace {
constexpr int kWallpaperReadSide = 2048;
}

WallpaperWorker::WallpaperWorker(std::shared_ptr<CallbackGate> gate, const platform::WallpaperReader* reader)
    : m_gate(std::move(gate)), m_reader(reader)
{
    m_thread.restart([this](const std::stop_token& stop) { run(stop); });
}

WallpaperWorker::~WallpaperWorker()
{
    {
        const std::lock_guard lock(m_mutex);
        m_closed = true;
    }
    m_wake.notify_all();
    m_thread.retire();
}

void WallpaperWorker::request(quint64 generation, std::uintptr_t monitor, const platform::WallpaperFacts& facts)
{
    {
        const std::lock_guard lock(m_mutex);
        m_jobs[monitor] = Job{.generation = generation, .monitor = monitor, .facts = facts};
    }
    m_wake.notify_all();
}

void WallpaperWorker::run(const std::stop_token& stop)
{
    platform::setCurrentThreadName("gs-backdrop");
    std::unique_lock lock(m_mutex);
    while (!stop.stop_requested()) {
        if (m_jobs.empty()) {
            m_wake.wait(lock, stop, [this] { return !m_jobs.empty() || m_closed; });
            continue;
        }
        Job job = m_jobs.begin()->second;
        m_jobs.erase(m_jobs.begin());
        lock.unlock();
        deliver(job);
        lock.lock();
    }
}

void WallpaperWorker::deliver(const Job& job)
{
    {
        const std::lock_guard lock(m_mutex);
        if (m_closed) {
            return;
        }
    }
    const platform::WallpaperFacts& facts = job.facts;
    QImage wallpaper;
    if (!facts.file.empty()) {
        QImageReader reader(QString::fromStdWString(facts.file));
        reader.setAutoTransform(false);
        if (const QSize whole = reader.size(); whole.isValid() && !whole.isEmpty()) {
            const int longSide = std::max(whole.width(), whole.height());
            if (longSide > kWallpaperReadSide) {
                const double scale = kWallpaperReadSide / static_cast<double>(longSide);
                reader.setScaledSize(QSize(std::max(1, static_cast<int>(std::lround(whole.width() * scale))),
                                           std::max(1, static_cast<int>(std::lround(whole.height() * scale)))));
            }
        }
        wallpaper = reader.read();
    }
    const QSize monitor(facts.monitor.width, facts.monitor.height);
    if (monitor.isEmpty()) {
        return;
    }
    const QRgb colour = qRgb(static_cast<int>((facts.colour >> 16) & 0xFFu),
                             static_cast<int>((facts.colour >> 8) & 0xFFu), static_cast<int>(facts.colour & 0xFFu));
    const QRect desktop(facts.desktop.left, facts.desktop.top, facts.desktop.width, facts.desktop.height);
    const QPoint monitorAt(facts.monitor.left, facts.monitor.top);
    const QImage made =
        wallpaperOnMonitor(wallpaper, facts.layout, monitor, desktop, monitorAt, colour, Backdrops::kMostSide);
    if (made.isNull()) {
        return;
    }
    const qreal brightness = brightestLuma(made);
    const QRect area(facts.monitor.left, facts.monitor.top, facts.monitor.width, facts.monitor.height);
    const quint64 generation = job.generation;
    const std::uintptr_t monitorId = job.monitor;
    static_cast<void>(m_gate->post([generation, monitorId, made, area, brightness] {
        if (Backdrops* backdrops = Backdrops::instance(); backdrops != nullptr) {
            backdrops->wallpaperArrived(generation, monitorId, made, area, brightness);
        }
    }));
}

}