#pragma once

#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QPointer>
#include <QtQml/qqmlregistration.h>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>

class PopupFollower : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QObject* target READ target WRITE setTarget NOTIFY targetChanged FINAL)
    Q_PROPERTY(bool dismissible READ dismissible WRITE setDismissible NOTIFY dismissibleChanged FINAL)

public:
    explicit PopupFollower(QObject* parent = nullptr);
    ~PopupFollower() override;

    [[nodiscard]] QObject* target() const { return m_popup; }
    void setTarget(QObject* popup);
    [[nodiscard]] bool dismissible() const { return m_dismissible; }
    void setDismissible(bool dismissible);

signals:
    void targetChanged();
    void dismissibleChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void rewatch();
    void follow();
    void recheckAnchor();
    void windowChanged();
    void activeChanged();

private:
    void watchTransforms(QQuickItem* item);
    void dismiss();
    [[nodiscard]] QQuickItem* anchor() const;
    [[nodiscard]] QQuickItem* surface() const;
    [[nodiscard]] bool anchorInView() const;
    [[nodiscard]] bool modal() const;
    [[nodiscard]] bool dismissWheelAt(const QPointF& scenePosition);

    QPointer<QObject> m_popup;
    QPointer<QQuickWindow> m_window;
    QList<QMetaObject::Connection> m_popupLinks;
    QList<QMetaObject::Connection> m_links;
    bool m_dismissible = false;
    bool m_anchorWasInView = false;
};
