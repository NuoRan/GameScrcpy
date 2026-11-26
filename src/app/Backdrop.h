#pragma once

#include "BackdropSource.h"
#include "WorkerLifetime.h"

#include <QAbstractNativeEventFilter>
#include <QImage>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QUrl>
#include <QVariant>
#include <QWindow>
#include <QtQml/qqmlregistration.h>
#include <QQuickImageProvider>

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

class QJSEngine;
class QQmlEngine;
namespace gs::app {

class AppSettings;
class DeviceManager;
class WallpaperWorker;

class BackdropImageProvider final : public QQuickImageProvider
{
public:
    BackdropImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    static void publish(const QString& key, const QImage& image);
    static void forget(const QString& key);
};

class Backdrop final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Every window asks the backdrops object for its own backdrop")
    Q_PROPERTY(QString kind READ kind NOTIFY changed FINAL)
    Q_PROPERTY(QUrl url READ url NOTIFY changed FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)
    Q_PROPERTY(QRect monitor READ monitor NOTIFY changed FINAL)
    Q_PROPERTY(qreal brightness READ brightness NOTIFY changed FINAL)
    Q_PROPERTY(QString serial READ serial NOTIFY serialChanged FINAL)

public:
    explicit Backdrop(QWindow* window, QObject* parent = nullptr);

    [[nodiscard]] QString kind() const { return backdropKindName(m_kind); }
    [[nodiscard]] QUrl url() const { return m_url; }
    [[nodiscard]] int revision() const noexcept { return m_revision; }
    [[nodiscard]] QRect monitor() const { return m_monitor; }
    [[nodiscard]] qreal brightness() const noexcept { return m_brightness; }
    [[nodiscard]] QString serial() const { return m_serial; }
    [[nodiscard]] QWindow* window() const { return m_window; }

signals:
    void changed();
    void serialChanged();

private:
    friend class Backdrops;

    void apply(BackdropKind kind, QUrl url, QRect monitor, qreal brightness, const QString& serial);

    QPointer<QWindow> m_window;
    QString m_serial;
    BackdropKind m_kind = BackdropKind::Solid;
    QUrl m_url;
    int m_revision = 0;
    QRect m_monitor;
    qreal m_brightness = 0.0;
    QMetaObject::Connection m_screenLink;
};

class Backdrops : public QObject, private QAbstractNativeEventFilter
{
    Q_OBJECT

public:
    explicit Backdrops(QObject* parent = nullptr);
    ~Backdrops() override;
    Backdrops(const Backdrops&) = delete;
    Backdrops& operator=(const Backdrops&) = delete;

    static constexpr int kMostSide = 256;
    static constexpr int kStudioSide = 96;

    static Backdrops* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static Backdrops* instance() noexcept { return s_instance; }

    void setDevices(DeviceManager* devices);
    void setSettings(AppSettings* settings);
    void setWallpaperReader(std::unique_ptr<platform::WallpaperReader> reader);
    void wallpaperChanged();

    [[nodiscard]] Q_INVOKABLE gs::app::Backdrop* forWindow(QWindow* window);
    Q_INVOKABLE void attachWindow(QWindow* window);

signals:
    void changed();

private:
    friend class Backdrop;
    friend class WallpaperWorker;

    struct Phone {
        BackdropThrottle throttle;
        qreal brightness = 0.0;
        int revision = 0;
        QString key;
    };

    struct Wallpaper {
        QUrl url;
        qreal brightness = 0.0;
        bool ready = false;
        bool asked = false;
    };

    void refresh(Backdrop& backdrop);
    void refreshAll();
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;
    void settingsChanged();
    void modelChanged();
    void forgetWallpapers();
    void publishStudio();
    void askWallpaper(std::uintptr_t monitor);
    void wallpaperArrived(quint64 generation, std::uintptr_t monitor, QImage image, qreal brightness);

    [[nodiscard]] QString windowSerial(const Backdrop& backdrop) const;
    [[nodiscard]] QRect screenRect(const Backdrop& backdrop) const;
    [[nodiscard]] QString streamingPhone() const;
    [[nodiscard]] bool streaming(const QString& serial) const;
    [[nodiscard]] QImage thumbnailOf(const QString& serial) const;
    [[nodiscard]] std::uintptr_t monitorOf(const Backdrop& backdrop) const;
    [[nodiscard]] bool phoneBackdropWanted() const;
    [[nodiscard]] bool wallpaperBackdropWanted() const;
    void showPhone(Backdrop& backdrop, const QString& serial);
    void showWallpaper(Backdrop& backdrop);
    void showStudio(Backdrop& backdrop);
    void showSolid(Backdrop& backdrop);

    static inline Backdrops* s_instance = nullptr;

    DeviceManager* m_devices = nullptr;
    AppSettings* m_settings = nullptr;
    std::map<QString, Phone> m_phones;
    std::map<std::uintptr_t, Wallpaper> m_wallpapers;
    std::vector<QPointer<Backdrop>> m_backdrops;
    std::unique_ptr<platform::WallpaperReader> m_reader;
    std::shared_ptr<CallbackGate> m_gate;
    std::unique_ptr<WallpaperWorker> m_worker;
    QString m_studioKey;
    qreal m_studioBrightness = 0.0;
    quint64 m_wallpaperGeneration = 0;
    bool m_refreshing = false;
};

struct BackdropsSingleton
{
    Q_GADGET
    QML_FOREIGN(Backdrops)
    QML_NAMED_ELEMENT(Backdrops)
    QML_SINGLETON

public:
    static Backdrops* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine)
    {
        return Backdrops::create(qmlEngine, jsEngine);
    }
};

}
