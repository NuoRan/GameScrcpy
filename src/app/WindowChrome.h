#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtQml/qqmlregistration.h>

#include <cstdint>

namespace QWK {
class QuickWindowAgent;
}

namespace gs::app {

class WindowChrome : public QObject, private QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged FINAL)
    Q_PROPERTY(QQuickItem* titleBar READ titleBar WRITE setTitleBar NOTIFY titleBarChanged FINAL)
    Q_PROPERTY(QQuickItem* minimizeButton READ minimizeButton WRITE setMinimizeButton NOTIFY
                   minimizeButtonChanged FINAL)
    Q_PROPERTY(QQuickItem* maximizeButton READ maximizeButton WRITE setMaximizeButton NOTIFY
                   maximizeButtonChanged FINAL)
    Q_PROPERTY(QQuickItem* closeButton READ closeButton WRITE setCloseButton NOTIFY
                   closeButtonChanged FINAL)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged FINAL)
    Q_PROPERTY(bool translucent READ translucent WRITE setTranslucent NOTIFY translucentChanged FINAL)
    Q_PROPERTY(QString backdrop READ backdrop WRITE setBackdrop NOTIFY backdropChanged FINAL)
    Q_PROPERTY(bool backdropActive READ backdropActive NOTIFY backdropActiveChanged FINAL)

public:
    explicit WindowChrome(QObject* parent = nullptr);
    ~WindowChrome() override;

    Q_INVOKABLE bool attach();

    Q_INVOKABLE void setHitTestVisible(QQuickItem* item, bool visible = true);

    [[nodiscard]] QQuickWindow* window() const { return m_window; }
    void setWindow(QQuickWindow* window);

    [[nodiscard]] QQuickItem* titleBar() const { return m_titleBar; }
    void setTitleBar(QQuickItem* item);

    [[nodiscard]] QQuickItem* minimizeButton() const { return m_minimizeButton; }
    void setMinimizeButton(QQuickItem* item);

    [[nodiscard]] QQuickItem* maximizeButton() const { return m_maximizeButton; }
    void setMaximizeButton(QQuickItem* item);

    [[nodiscard]] QQuickItem* closeButton() const { return m_closeButton; }
    void setCloseButton(QQuickItem* item);

    [[nodiscard]] bool darkMode() const { return m_darkMode; }
    void setDarkMode(bool dark);

    [[nodiscard]] bool translucent() const { return m_translucent; }
    void setTranslucent(bool translucent);

    [[nodiscard]] QString backdrop() const { return m_backdrop; }
    void setBackdrop(const QString& backdrop);

    [[nodiscard]] bool backdropActive() const { return m_backdropActive; }

    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void windowChanged();
    void titleBarChanged();
    void minimizeButtonChanged();
    void maximizeButtonChanged();
    void closeButtonChanged();
    void darkModeChanged();
    void translucentChanged();
    void backdropChanged();
    void backdropActiveChanged();

private:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;
    void applyTitleBar();
    void applySystemButtons();
    void applyDarkMode();
    void applyBackdrop();
    void refreshBackdropActive();

    QPointer<QQuickWindow> m_window;
    QPointer<QQuickItem> m_titleBar;
    QPointer<QQuickItem> m_minimizeButton;
    QPointer<QQuickItem> m_maximizeButton;
    QPointer<QQuickItem> m_closeButton;
    bool m_darkMode = true;
    bool m_translucent = false;
    bool m_backdropActive = false;
    std::uintptr_t m_handle = 0;
    QString m_backdrop;
    QString m_appliedBackdrop;
    QWK::QuickWindowAgent* m_agent = nullptr;
};

}
