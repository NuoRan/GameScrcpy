#include "MappedRect.h"

#include <QtCore/QMetaMethod>
#include <QtCore/QMetaProperty>
#include <QtQml/QQmlListReference>

#include <algorithm>

MappedRect::MappedRect(QObject* parent) : QObject(parent) {}

void MappedRect::setItem(QQuickItem* item)
{
    if (item == m_item) {
        return;
    }
    m_item = item;
    emit itemChanged();
    rewatch();
}

void MappedRect::setTo(QQuickItem* to)
{
    if (to == m_to) {
        return;
    }
    m_to = to;
    emit toChanged();
    rewatch();
}

void MappedRect::setMargin(qreal margin)
{
    if (margin == m_margin) {
        return;
    }
    m_margin = margin;
    emit marginChanged();
    refresh();
}

void MappedRect::rewatch()
{
    for (const QMetaObject::Connection& link : std::as_const(m_links)) {
        disconnect(link);
    }
    m_links.clear();
    if (m_item != nullptr) {
        m_links << connect(m_item, &QObject::destroyed, this, [this] {
            emit itemChanged();
            rewatch();
        });
    }
    if (m_to != nullptr) {
        m_links << connect(m_to, &QObject::destroyed, this, [this] {
            emit toChanged();
            rewatch();
        });
    }
    watchChain(m_item);
    watchChain(m_to);
    refresh();
}

void MappedRect::watchChain(QQuickItem* from)
{
    for (QQuickItem* item = from; item != nullptr; item = item->parentItem()) {
        m_links << connect(item, &QQuickItem::xChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::yChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::widthChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::heightChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::scaleChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::rotationChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::transformOriginChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::clipChanged, this, &MappedRect::refresh);
        m_links << connect(item, &QQuickItem::parentChanged, this, &MappedRect::rewatch);
        watchTransforms(item);
    }
}

void MappedRect::watchTransforms(QQuickItem* item)
{
    QQmlListReference transforms(item, "transform");
    if (!transforms.isValid()) {
        return;
    }
    const QMetaMethod refresher = staticMetaObject.method(staticMetaObject.indexOfSlot("refresh()"));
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
                m_links << connect(transform, described.notifySignal(), this, refresher);
            }
        }
    }
}

void MappedRect::refresh()
{
    QRectF next;
    QRectF clipped;
    if (m_item != nullptr) {
        const QRectF local(-m_margin, -m_margin, m_item->width() + 2 * m_margin, m_item->height() + 2 * m_margin);
        next = m_to != nullptr ? m_item->mapRectToItem(m_to, local) : m_item->mapRectToScene(local);
        QPointF topLeft = next.topLeft();
        QPointF bottomRight = next.bottomRight();
        for (QQuickItem* above = m_item->parentItem(); above != nullptr; above = above->parentItem()) {
            if (!above->clip()) {
                continue;
            }
            const QRectF box = m_to != nullptr ? above->mapRectToItem(m_to, above->clipRect())
                                               : above->mapRectToScene(above->clipRect());
            topLeft = QPointF(std::max(topLeft.x(), box.left()), std::max(topLeft.y(), box.top()));
            bottomRight = QPointF(std::min(bottomRight.x(), box.right()), std::min(bottomRight.y(), box.bottom()));
        }
        clipped = QRectF(topLeft, QPointF(std::max(topLeft.x(), bottomRight.x()), std::max(topLeft.y(), bottomRight.y())));
    }
    if (next != m_rect) {
        m_rect = next;
        emit rectChanged();
    }
    if (clipped != m_clippedRect) {
        m_clippedRect = clipped;
        emit clippedRectChanged();
    }
}
