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
    Q_PROPERTY(PressOutside pressOutside READ pressOutside WRITE setPressOutside NOTIFY pressOutsideChanged FINAL)
    Q_PROPERTY(bool passesInput READ passesInput NOTIFY passesInputChanged FINAL)

public:
    enum PressOutside { Stays, Closes, ClosesOutsideParent };
    Q_ENUM(PressOutside)

    explicit PopupFollower(QObject* parent = nullptr);
    ~PopupFollower() override;

    [[nodiscard]] QObject* target() const { return m_popup; }
    void setTarget(QObject* popup);
    [[nodiscard]] bool dismissible() const { return m_dismissible; }
    void setDismissible(bool dismissible);
    [[nodiscard]] PressOutside pressOutside() const { return m_pressOutside; }
    void setPressOutside(PressOutside pressOutside);
    [[nodiscard]] bool passesInput() const { return m_passesInput; }

signals:
    void targetChanged();
    void dismissibleChanged();
    void pressOutsideChanged();
    void passesInputChanged();

private slots:
    void rewatch();
    void follow();
    void recheckAnchor();
    void windowChanged();
    void activeChanged();
    void arrive();
    void leave();

private:
    class Router;

    struct Contact {
        enum Kind { Mouse, Touch, Wheel } kind;
        Qt::MouseButton button = Qt::NoButton;
    };

    void watchTransforms(QQuickItem* item);
    void dismiss();
    void setPassesInput(bool passesInput);
    [[nodiscard]] QQuickItem* anchor() const;
    [[nodiscard]] QQuickItem* surface() const;
    [[nodiscard]] bool anchorInView() const;
    [[nodiscard]] bool shown() const;
    [[nodiscard]] bool closesOnWheel() const;
    [[nodiscard]] bool closesOnPressAt(const QPointF& scenePosition) const;
    [[nodiscard]] static QQuickItem* surfaceOf(const QObject* popup);
    [[nodiscard]] static QQuickItem* overlayOf(const QObject* window);
    [[nodiscard]] static PopupFollower* followerOf(const QQuickItem* layer);
    [[nodiscard]] static bool takes(const QQuickItem* item, Contact contact);
    [[nodiscard]] static bool reaches(QQuickItem* item, const QPointF& scenePosition, Contact contact);
    [[nodiscard]] static bool holds(QQuickItem* layer, const QPointF& scenePosition, Contact contact);
    [[nodiscard]] static bool dismissAt(const QObject* window, const QPointF& scenePosition);
    [[nodiscard]] static bool pressAt(const QObject* window, const QList<QPointF>& scenePositions, Contact contact);
    static void passLeaving(const QObject* window);

    QPointer<QObject> m_popup;
    QPointer<QQuickWindow> m_window;
    QList<QMetaObject::Connection> m_popupLinks;
    QList<QMetaObject::Connection> m_links;
    bool m_dismissible = false;
    PressOutside m_pressOutside = Stays;
    bool m_passesInput = false;
    bool m_leaving = false;
    bool m_anchorWasInView = false;
};
