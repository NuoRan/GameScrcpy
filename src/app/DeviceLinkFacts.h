#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace gs::app {

class DeviceLinkFacts final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager holds the link facts of each phone")
    Q_PROPERTY(QString deviceId READ deviceId NOTIFY deviceIdChanged FINAL)
    Q_PROPERTY(QVariantMap facts READ facts NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList pictureChoices READ pictureChoices NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList touchChoices READ touchChoices NOTIFY changed FINAL)
    Q_PROPERTY(QVariantMap capture READ capture NOTIFY changed FINAL)
    Q_PROPERTY(QString note READ note NOTIFY changed FINAL)

public:
    explicit DeviceLinkFacts(QString deviceId, QObject* parent = nullptr);

    [[nodiscard]] QString deviceId() const { return m_deviceId; }
    void setDeviceId(const QString& deviceId);

    [[nodiscard]] QVariantMap facts() const { return m_facts; }
    [[nodiscard]] QVariantList pictureChoices() const;
    [[nodiscard]] QVariantList touchChoices() const;
    [[nodiscard]] QVariantMap capture() const;
    [[nodiscard]] QString note() const;

    void setFacts(QVariantMap facts);

signals:
    void deviceIdChanged();
    void changed();

private:
    QString m_deviceId;
    QVariantMap m_facts;
};

class DeviceBackdrop final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager holds the keymap background of each phone")
    Q_PROPERTY(QString serial READ serial NOTIFY serialChanged FINAL)
    Q_PROPERTY(QUrl url READ url NOTIFY changed FINAL)
    Q_PROPERTY(bool landscape READ landscape NOTIFY changed FINAL)
    Q_PROPERTY(bool canShoot READ canShoot NOTIFY changed FINAL)
    Q_PROPERTY(bool shooting READ shooting NOTIFY changed FINAL)

public:
    explicit DeviceBackdrop(QString serial, QObject* parent = nullptr);

    [[nodiscard]] QString serial() const { return m_serial; }
    void setSerial(const QString& serial);

    [[nodiscard]] QUrl url() const
    {
        if (m_url.isEmpty()) {
            return {};
        }
        QUrl shown = m_url;
        shown.setQuery(QStringLiteral("v=%1").arg(m_version));
        return shown;
    }
    [[nodiscard]] bool landscape() const noexcept { return m_landscape; }
    [[nodiscard]] bool canShoot() const noexcept { return m_canShoot; }
    [[nodiscard]] bool shooting() const noexcept { return m_shooting; }

    void setShown(QUrl url, int version, bool landscape, bool canShoot, bool shooting);

signals:
    void serialChanged();
    void changed();

private:
    QString m_serial;
    QUrl m_url;
    int m_version = 0;
    bool m_landscape = false;
    bool m_canShoot = false;
    bool m_shooting = false;
};

class DevicePicture final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager holds the latest picture of each phone")
    Q_PROPERTY(QString serial READ serial CONSTANT FINAL)
    Q_PROPERTY(QImage image READ image NOTIFY changed FINAL)
    Q_PROPERTY(bool hasImage READ hasImage NOTIFY changed FINAL)
    Q_PROPERTY(QSize size READ size NOTIFY changed FINAL)

public:
    explicit DevicePicture(QString serial, QObject* parent = nullptr);

    [[nodiscard]] QString serial() const { return m_serial; }
    [[nodiscard]] QImage image() const { return m_image; }
    [[nodiscard]] bool hasImage() const noexcept { return !m_image.isNull(); }
    [[nodiscard]] QSize size() const { return m_image.size(); }

    void setImage(QImage image);

signals:
    void changed();

private:
    QString m_serial;
    QImage m_image;
};

}
