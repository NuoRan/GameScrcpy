#pragma once

#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QPointer>
#include <QtQml/qqmlregistration.h>
#include <QtQuick/QQuickItem>

class PopupFollower : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QObject* target READ target WRITE setTarget NOTIFY targetChanged FINAL)

public:
    explicit PopupFollower(QObject* parent = nullptr);

    [[nodiscard]] QObject* target() const { return m_popup; }
    void setTarget(QObject* popup);

signals:
    void targetChanged();

private slots:
    void rewatch();
    void follow();

private:
    void watchTransforms(QQuickItem* item);

    QPointer<QObject> m_popup;
    QList<QMetaObject::Connection> m_popupLinks;
    QList<QMetaObject::Connection> m_links;
};
