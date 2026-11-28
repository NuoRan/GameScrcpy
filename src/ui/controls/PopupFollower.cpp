#include "PopupFollower.h"

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtQml/QQmlListReference>
#include <QtQml/qqmlinfo.h>

PopupFollower::PopupFollower(QObject* parent) : QObject(parent) {}

void PopupFollower::setTarget(QObject* popup)
{
    if (popup == m_popup) {
        return;
    }
    for (const QMetaObject::Connection& link : std::as_const(m_popupLinks)) {
        disconnect(link);
    }
    m_popupLinks.clear();
    m_popup = popup;
    if (m_popup != nullptr) {
        const QMetaObject* meta = m_popup->metaObject();
        const int parentIndex = meta->indexOfProperty("parent");
        const int visibleIndex = meta->indexOfProperty("visible");
        const QMetaProperty parent = parentIndex >= 0 ? meta->property(parentIndex) : QMetaProperty();
        const QMetaProperty visible = visibleIndex >= 0 ? meta->property(visibleIndex) : QMetaProperty();
        if (!parent.hasNotifySignal() || !visible.hasNotifySignal() || meta->indexOfProperty("contentItem") < 0) {
            qmlWarning(this) << "PopupFollower needs a Popup, got " << meta->className();
        } else {
            const QMetaMethod rewatcher = staticMetaObject.method(staticMetaObject.indexOfSlot("rewatch()"));
            m_popupLinks << connect(m_popup, parent.notifySignal(), this, rewatcher);
            m_popupLinks << connect(m_popup, visible.notifySignal(), this, rewatcher);
            m_popupLinks << connect(m_popup, &QObject::destroyed, this, &PopupFollower::rewatch);
        }
    }
    emit targetChanged();
    rewatch();
}

void PopupFollower::rewatch()
{
    for (const QMetaObject::Connection& link : std::as_const(m_links)) {
        disconnect(link);
    }
    m_links.clear();
    if (m_popup == nullptr || !m_popup->property("visible").toBool()) {
        return;
    }
    auto* anchor = qobject_cast<QQuickItem*>(m_popup->property("parent").value<QObject*>());
    for (QQuickItem* item = anchor; item != nullptr; item = item->parentItem()) {
        m_links << connect(item, &QQuickItem::scaleChanged, this, &PopupFollower::follow);
        m_links << connect(item, &QQuickItem::rotationChanged, this, &PopupFollower::follow);
        m_links << connect(item, &QQuickItem::transformOriginChanged, this, &PopupFollower::follow);
        m_links << connect(item, &QQuickItem::parentChanged, this, &PopupFollower::rewatch);
        watchTransforms(item);
    }
}

void PopupFollower::watchTransforms(QQuickItem* item)
{
    QQmlListReference transforms(item, "transform");
    if (!transforms.isValid()) {
        return;
    }
    const QMetaMethod follower = staticMetaObject.method(staticMetaObject.indexOfSlot("follow()"));
    for (qsizetype index = 0; index < transforms.count(); ++index) {
        QObject* transform = transforms.at(index);
        if (transform == nullptr) {
            continue;
        }
        const QMetaObject* meta = transform->metaObject();
        for (int property = QQuickTransform::staticMetaObject.propertyCount(); property < meta->propertyCount();
             ++property) {
            const QMetaProperty described = meta->property(property);
            if (described.hasNotifySignal()) {
                m_links << connect(transform, described.notifySignal(), this, follower);
            }
        }
    }
}

void PopupFollower::follow()
{
    if (m_popup == nullptr) {
        return;
    }
    auto* content = qobject_cast<QQuickItem*>(m_popup->property("contentItem").value<QObject*>());
    QQuickItem* surface = content != nullptr ? content->parentItem() : nullptr;
    if (surface != nullptr && surface->isVisible()) {
        surface->polish();
    }
}
