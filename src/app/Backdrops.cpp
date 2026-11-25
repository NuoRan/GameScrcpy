#include "Backdrop.h"

#include "AppSettings.h"
#include "BackdropWorker.h"
#include "DeviceManager.h"
#include "MirrorWindow.h"
#include "ScriptWorkbench.h"
#include "Settings.h"

#include <QCoreApplication>
#include <QScreen>
#include <QWindow>
#include <QtGui/qscreen_platform.h>

#include <algorithm>
#include <chrono>
#include <string_view>

#include <windows.h>

namespace gs::app {

Backdrop::Backdrop(QWindow* window, QObject* parent) : QObject(parent), m_window(window) {}

void Backdrop::apply(BackdropKind kind, QUrl url, QRect monitor, qreal brightness, const QString& serial)
{
    const bool serialMoved = serial != m_serial;
    if (kind == m_kind && url == m_url && monitor == m_monitor &&
        qFuzzyCompare(brightness + 1.0, m_brightness + 1.0)) {
        if (serialMoved) {
            m_serial = serial;
            emit serialChanged();
        }
        return;
    }
    m_kind = kind;
    m_url = std::move(url);
    m_monitor = monitor;
    m_brightness = brightness;
    m_serial = serial;
    ++m_revision;
    emit changed();
    if (serialMoved) {
        emit serialChanged();
    }
}

Backdrops* Backdrops::create(QQmlEngine*, QJSEngine*)
{
    if (s_instance == nullptr) {
        return new Backdrops(nullptr);
    }
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

Backdrops::Backdrops(QObject* parent) : QObject(parent)
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
    m_gate = std::make_shared<CallbackGate>(this);
    publishStudio();
    m_reader = platform::makeWallpaperReader();
    if (QCoreApplication* application = QCoreApplication::instance(); application != nullptr) {
        application->installNativeEventFilter(this);
    }
}

Backdrops::~Backdrops()
{
    if (m_gate != nullptr) {
        m_gate->close();
    }
    m_worker.reset();
    if (QCoreApplication* application = QCoreApplication::instance(); application != nullptr) {
        application->removeNativeEventFilter(this);
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void Backdrops::setDevices(DeviceManager* devices)
{
    if (devices == m_devices) {
        return;
    }
    if (m_devices != nullptr) {
        QObject::disconnect(m_devices, nullptr, this, nullptr);
    }
    m_devices = devices;
    if (m_devices != nullptr) {
        connect(m_devices, &QAbstractItemModel::dataChanged, this, &Backdrops::modelChanged);
        connect(m_devices, &QAbstractItemModel::rowsInserted, this, &Backdrops::modelChanged);
        connect(m_devices, &QAbstractItemModel::rowsRemoved, this, &Backdrops::modelChanged);
        connect(m_devices, &QAbstractItemModel::modelReset, this, &Backdrops::modelChanged);
    }
    refreshAll();
}

void Backdrops::setSettings(AppSettings* settings)
{
    if (settings == m_settings) {
        return;
    }
    if (m_settings != nullptr) {
        QObject::disconnect(m_settings, nullptr, this, nullptr);
    }
    m_settings = settings;
    if (m_settings != nullptr) {
        connect(m_settings, &AppSettings::appearanceChanged, this, &Backdrops::settingsChanged);
    }
    refreshAll();
}

void Backdrops::setWallpaperReader(std::unique_ptr<platform::WallpaperReader> reader)
{
    if (reader == nullptr) {
        return;
    }
    m_reader = std::move(reader);
    forgetWallpapers();
    refreshAll();
}

void Backdrops::wallpaperChanged()
{
    forgetWallpapers();
    refreshAll();
}

Backdrop* Backdrops::forWindow(QWindow* window)
{
    if (window == nullptr) {
        return nullptr;
    }
    for (const QPointer<Backdrop>& kept : m_backdrops) {
        if (kept != nullptr && kept->window() == window) {
            refresh(*kept);
            return kept;
        }
    }
    auto* made = new Backdrop(window, this);
    m_backdrops.push_back(made);
    connect(made, &QObject::destroyed, this, [this, made] {
        m_backdrops.erase(std::remove_if(m_backdrops.begin(), m_backdrops.end(),
                                         [made](const QPointer<Backdrop>& kept) {
                                             return kept.isNull() || kept == made;
                                         }),
                          m_backdrops.end());
    });
    const auto followScreen = [this, made] {
        QObject::disconnect(made->m_screenLink);
        if (QScreen* screen = made->m_window != nullptr ? made->m_window->screen() : nullptr; screen != nullptr) {
            made->m_screenLink = connect(screen, &QScreen::geometryChanged, this, [this, made] { refresh(*made); });
        }
        refresh(*made);
    };
    connect(window, &QWindow::screenChanged, this, followScreen);
    followScreen();
    return made;
}

void Backdrops::attachWindow(QWindow* window)
{
    if (window == nullptr) {
        return;
    }
    window->setProperty("backdrop", QVariant::fromValue(forWindow(window)));
}

bool Backdrops::nativeEventFilter(const QByteArray& eventType, void* message, qintptr*)
{
    if (eventType != "windows_generic_MSG" || message == nullptr) {
        return false;
    }
    const auto* native = static_cast<const MSG*>(message);
    if (native->message == WM_SETTINGCHANGE && native->lParam != 0 &&
        std::wstring_view(reinterpret_cast<const wchar_t*>(native->lParam)) == L"DeskWallpaper") {
        wallpaperChanged();
    } else if (native->message == WM_DISPLAYCHANGE) {
        wallpaperChanged();
    }
    return false;
}

void Backdrops::settingsChanged()
{
    refreshAll();
}

void Backdrops::modelChanged()
{
    refreshAll();
}

void Backdrops::forgetWallpapers()
{
    m_wallpapers.clear();
    ++m_wallpaperGeneration;
}

void Backdrops::publishStudio()
{
    const QImage light = studioLight(kStudioSide, kStudioSide);
    m_studioKey = QStringLiteral("studio/1");
    BackdropImageProvider::publish(m_studioKey, light);
    m_studioBrightness = brightestLuma(light);
}

void Backdrops::refreshAll()
{
    for (const QPointer<Backdrop>& kept : m_backdrops) {
        if (kept != nullptr) {
            refresh(*kept);
        }
    }
}

void Backdrops::refresh(Backdrop& backdrop)
{
    if (m_refreshing) {
        return;
    }
    m_refreshing = true;
    const QString own = windowSerial(backdrop);
    const QString subject = own.isEmpty() ? streamingPhone() : own;
    if (!phoneBackdropWanted()) {
        showSolid(backdrop);
    } else if (!subject.isEmpty() && streaming(subject)) {
        showPhone(backdrop, subject);
    } else if (wallpaperBackdropWanted()) {
        showWallpaper(backdrop);
    } else {
        showStudio(backdrop);
    }
    m_refreshing = false;
}

QString Backdrops::windowSerial(const Backdrop& backdrop) const
{
    QWindow* window = backdrop.window();
    if (window == nullptr) {
        return {};
    }
    if (const auto* mirror = qobject_cast<const MirrorWindow*>(window); mirror != nullptr) {
        return mirror->serial();
    }
    if (auto* bench = qobject_cast<ScriptWorkbench*>(window->property("bench").value<QObject*>()); bench != nullptr) {
        return bench->phone();
    }
    return window->property("serial").toString();
}

bool Backdrops::phoneBackdropWanted() const
{
    return m_settings == nullptr ||
           m_settings->effective({}).appearance.backdropStreaming != settings::BackdropStreaming::Solid;
}

bool Backdrops::wallpaperBackdropWanted() const
{
    return m_settings == nullptr || m_settings->effective({}).appearance.backdropIdle != settings::BackdropIdle::Studio;
}

QString Backdrops::streamingPhone() const
{
    return m_devices == nullptr ? QString() : m_devices->streamingSerial();
}

bool Backdrops::streaming(const QString& serial) const
{
    return m_devices != nullptr && m_devices->isStreaming(serial);
}

QImage Backdrops::thumbnailOf(const QString& serial) const
{
    return m_devices == nullptr ? QImage() : m_devices->thumbnailOfSerial(serial);
}

std::uintptr_t Backdrops::monitorOf(const Backdrop& backdrop) const
{
    const QWindow* window = backdrop.window();
    if (window == nullptr || window->screen() == nullptr) {
        return 0;
    }
    if (const auto* native = window->screen()->nativeInterface<QNativeInterface::QWindowsScreen>();
        native != nullptr) {
        return reinterpret_cast<std::uintptr_t>(native->handle());
    }
    return 0;
}

void Backdrops::showPhone(Backdrop& backdrop, const QString& serial)
{
    Phone& entry = m_phones[serial];
    if (entry.throttle.offer(thumbnailOf(serial), std::chrono::steady_clock::now())) {
        const QString key = QStringLiteral("phone/") + serial + u'_' + QString::number(++entry.revision);
        BackdropImageProvider::publish(key, entry.throttle.shown());
        entry.brightness = brightestLuma(entry.throttle.shown());
    }
    if (entry.revision <= 0) {
        showSolid(backdrop);
        return;
    }
    const QString key = QStringLiteral("phone/") + serial + u'_' + QString::number(entry.revision);
    backdrop.apply(BackdropKind::Phone, QUrl(QStringLiteral("image://backdrop/") + key), screenRect(backdrop),
                   entry.brightness, serial);
}

QRect Backdrops::screenRect(const Backdrop& backdrop) const
{
    const QWindow* window = backdrop.window();
    return window != nullptr && window->screen() != nullptr ? window->screen()->geometry() : QRect();
}

void Backdrops::showWallpaper(Backdrop& backdrop)
{
    const std::uintptr_t monitor = monitorOf(backdrop);
    if (monitor == 0) {
        showStudio(backdrop);
        return;
    }
    if (!m_wallpapers.contains(monitor)) {
        askWallpaper(monitor);
    }
    const auto found = m_wallpapers.find(monitor);
    if (found != m_wallpapers.end() && found->second.ready) {
        backdrop.apply(BackdropKind::Wallpaper, found->second.url, found->second.monitor, found->second.brightness,
                       windowSerial(backdrop));
        return;
    }
    showStudio(backdrop);
}

void Backdrops::showStudio(Backdrop& backdrop)
{
    backdrop.apply(BackdropKind::Studio, QUrl(QStringLiteral("image://backdrop/") + m_studioKey), QRect(),
                   m_studioBrightness, windowSerial(backdrop));
}

void Backdrops::showSolid(Backdrop& backdrop)
{
    backdrop.apply(BackdropKind::Solid, QUrl(), QRect(), 0.0, windowSerial(backdrop));
}

void Backdrops::askWallpaper(std::uintptr_t monitor)
{
    if (monitor == 0) {
        return;
    }
    Wallpaper& entry = m_wallpapers[monitor];
    if (entry.asked) {
        return;
    }
    entry.asked = true;
    if (m_reader == nullptr) {
        return;
    }
    const std::optional<platform::WallpaperFacts> facts = m_reader->ofMonitor(monitor);
    if (!facts.has_value()) {
        return;
    }
    if (m_worker == nullptr) {
        m_worker = std::make_unique<WallpaperWorker>(m_gate, m_reader.get());
    }
    m_worker->request(m_wallpaperGeneration, monitor, *facts);
}

void Backdrops::wallpaperArrived(quint64 generation, std::uintptr_t monitor, QImage image, QRect monitorRect,
                                 qreal brightness)
{
    if (generation != m_wallpaperGeneration) {
        return;
    }
    const QString key = QStringLiteral("wallpaper/") + QString::number(monitor) + u'_' + QString::number(generation);
    BackdropImageProvider::publish(key, image);
    Wallpaper& entry = m_wallpapers[monitor];
    entry.url = QUrl(QStringLiteral("image://backdrop/") + key);
    entry.monitor = monitorRect;
    entry.brightness = brightness;
    entry.ready = true;
    entry.asked = true;
    refreshAll();
}

}