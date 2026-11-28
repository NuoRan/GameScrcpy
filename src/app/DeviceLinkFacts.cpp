#include "DeviceLinkFacts.h"

#include <utility>

namespace gs::app {

DeviceLinkFacts::DeviceLinkFacts(QString deviceId, QObject* parent)
    : QObject(parent), m_deviceId(std::move(deviceId))
{
}

void DeviceLinkFacts::setDeviceId(const QString& deviceId)
{
    if (deviceId == m_deviceId) {
        return;
    }
    m_deviceId = deviceId;
    emit deviceIdChanged();
}

QVariantList DeviceLinkFacts::pictureChoices() const
{
    return m_facts.value(QStringLiteral("pictureChoices")).toList();
}

QVariantList DeviceLinkFacts::touchChoices() const
{
    return m_facts.value(QStringLiteral("touchChoices")).toList();
}

QVariantMap DeviceLinkFacts::capture() const
{
    return m_facts.value(QStringLiteral("capture")).toMap();
}

QString DeviceLinkFacts::note() const
{
    return m_facts.value(QStringLiteral("note")).toString();
}

void DeviceLinkFacts::setFacts(QVariantMap facts)
{
    if (facts == m_facts) {
        return;
    }
    m_facts = std::move(facts);
    emit changed();
}

DeviceBackdrop::DeviceBackdrop(QString serial, QObject* parent) : QObject(parent), m_serial(std::move(serial))
{
}

void DeviceBackdrop::setSerial(const QString& serial)
{
    if (serial == m_serial) {
        return;
    }
    m_serial = serial;
    emit serialChanged();
}

void DeviceBackdrop::setShown(QUrl url, int version, bool landscape, bool canShoot, bool shooting)
{
    if (url == m_url && version == m_version && landscape == m_landscape && canShoot == m_canShoot
        && shooting == m_shooting) {
        return;
    }
    m_url = std::move(url);
    m_version = version;
    m_landscape = landscape;
    m_canShoot = canShoot;
    m_shooting = shooting;
    emit changed();
}

DevicePicture::DevicePicture(QString serial, QObject* parent) : QObject(parent), m_serial(std::move(serial))
{
}

void DevicePicture::setImage(QImage image)
{
    if (image.cacheKey() == m_image.cacheKey()) {
        return;
    }
    m_image = std::move(image);
    emit changed();
}

}
