#include "PopupWatch.h"

#include <QMetaProperty>

#include <utility>

namespace gs::app {

void PopupWatch::watch(QObject* overlay, QObject* context, std::function<void()> changed)
{
    clear();
    if (overlay == nullptr) {
        return;
    }
    const QMetaProperty property = propertyOf(overlay);
    if (!property.isValid() || !property.hasNotifySignal()) {
        return;
    }
    m_overlay = overlay;
    m_connection = QMetaObject::connect(overlay, property.notifySignal(), context, std::move(changed));
}

void PopupWatch::clear()
{
    if (m_connection) {
        QObject::disconnect(m_connection);
        m_connection = {};
    }
    m_overlay = nullptr;
}

bool PopupWatch::open() const
{
    if (m_overlay == nullptr) {
        return false;
    }
    const QMetaProperty property = propertyOf(m_overlay);
    return property.isValid() && property.read(m_overlay).toBool();
}

bool PopupWatch::watched() const noexcept
{
    return m_overlay != nullptr;
}

QMetaProperty PopupWatch::propertyOf(const QObject* overlay)
{
    const QMetaObject* meta = overlay->metaObject();
    const int index = meta->indexOfProperty("popupOpen");
    return index < 0 ? QMetaProperty() : meta->property(index);
}

}