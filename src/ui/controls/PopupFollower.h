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
    Q_PROPERTY(bool holdsInput READ holdsInput WRITE setHoldsInput NOTIFY holdsInputChanged FINAL)

public:
    explicit PopupFollower(QObject* parent = nullptr);
    ~PopupFollower() override;

    [[nodiscard]] QObject* target() const { return m_popup; }
    void setTarget(QObject* popup);
    [[nodiscard]] bool dismissible() const { return m_dismissible; }
    void setDismissible(bool dismissible);
    [[nodiscard]] bool holdsInput() const { return m_holdsInput; }
    void setHoldsInput(bool holdsInput);

signals:
    void targetChanged();
    void dismissibleChanged();
    void holdsInputChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void rewatch();
    void follow();
    void recheckAnchor();
    void windowChanged();
    void activeChanged();
    void arrive();
    void leave();

private:
    void watchTransforms(QQuickItem* item);
    void dismiss();
    [[nodiscard]] QQuickItem* anchor() const;
    [[nodiscard]] QQuickItem* surface() const;
    [[nodiscard]] bool anchorInView() const;
    [[nodiscard]] bool holding() const;
    [[nodiscard]] bool dismissAt(const QPointF& scenePosition);

    QPointer<QObject> m_popup;
    QPointer<QQuickWindow> m_window;
    QList<QMetaObject::Connection> m_popupLinks;
    QList<QMetaObject::Connection> m_links;
    bool m_dismissible = false;
    bool m_holdsInput = false;
    bool m_leaving = false;
    bool m_anchorWasInView = false;
};
