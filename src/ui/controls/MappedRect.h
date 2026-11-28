#pragma once

#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QPointer>
#include <QtCore/QRectF>
#include <QtQml/qqmlregistration.h>
#include <QtQuick/QQuickItem>

class MappedRect : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged FINAL)
    Q_PROPERTY(QQuickItem* to READ to WRITE setTo NOTIFY toChanged FINAL)
    Q_PROPERTY(qreal margin READ margin WRITE setMargin NOTIFY marginChanged FINAL)
    Q_PROPERTY(QRectF rect READ rect NOTIFY rectChanged FINAL)
    Q_PROPERTY(QRectF clippedRect READ clippedRect NOTIFY clippedRectChanged FINAL)

public:
    explicit MappedRect(QObject* parent = nullptr);

    [[nodiscard]] QQuickItem* item() const { return m_item; }
    void setItem(QQuickItem* item);

    [[nodiscard]] QQuickItem* to() const { return m_to; }
    void setTo(QQuickItem* to);

    [[nodiscard]] qreal margin() const noexcept { return m_margin; }
    void setMargin(qreal margin);

    [[nodiscard]] QRectF rect() const noexcept { return m_rect; }
    [[nodiscard]] QRectF clippedRect() const noexcept { return m_clippedRect; }

signals:
    void itemChanged();
    void toChanged();
    void marginChanged();
    void rectChanged();
    void clippedRectChanged();

private slots:
    void refresh();
    void rewatch();

private:
    void watchChain(QQuickItem* from);
    void watchTransforms(QQuickItem* item);

    QPointer<QQuickItem> m_item;
    QPointer<QQuickItem> m_to;
    qreal m_margin = 0;
    QRectF m_rect;
    QRectF m_clippedRect;
    QList<QMetaObject::Connection> m_links;
};
