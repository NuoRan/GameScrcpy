#include "KeyCapture.h"

#include "Commands.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QWheelEvent>

#include <utility>

namespace gs::app {

namespace {

constexpr Qt::KeyboardModifiers kShortcutModifiers =
    Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier | Qt::MetaModifier;

bool navigation(const QKeyEvent& event)
{
    return (event.key() == Qt::Key_Tab || event.key() == Qt::Key_Backtab) &&
           !event.modifiers().testAnyFlags(Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
}

bool modifierKey(int key)
{
    switch (key) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Meta:
    case Qt::Key_Alt:
    case Qt::Key_AltGr:
    case Qt::Key_CapsLock:
    case Qt::Key_NumLock:
    case Qt::Key_ScrollLock:
    case Qt::Key_Super_L:
    case Qt::Key_Super_R:
    case Qt::Key_Hyper_L:
    case Qt::Key_Hyper_R:
        return true;
    default:
        return false;
    }
}

}

KeyCapture::KeyCapture(QQuickItem* parent) : QQuickItem(parent)
{
}

bool KeyCapture::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        event->setAccepted(!navigation(*static_cast<QKeyEvent*>(event)));
        return true;
    }
    return QQuickItem::event(event);
}

void KeyCapture::keyPressEvent(QKeyEvent* event)
{
    if (navigation(*event)) {
        event->ignore();
        return;
    }
    event->accept();
    if (event->isAutoRepeat() || modifierKey(event->key())) {
        return;
    }
    if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier && !m_recordsEscape) {
        m_pendingKey = 0;
        emit cancelled();
        return;
    }
    if (event->key() == Qt::Key_Backspace && event->modifiers() == Qt::NoModifier) {
        m_pendingKey = 0;
        emit cleared();
        return;
    }
    if ((event->modifiers() & kShortcutModifiers) == Qt::NoModifier) {
        m_pendingKey = event->key();
        return;
    }
    m_pendingKey = 0;
    const QString keys = Commands::portableKeys(Commands::keysOf(*event));
    if (!keys.isEmpty()) {
        emit captured(keys);
    }
}

void KeyCapture::keyReleaseEvent(QKeyEvent* event)
{
    if (navigation(*event)) {
        event->ignore();
        return;
    }
    if (event->isAutoRepeat() || m_pendingKey == 0 || event->key() != m_pendingKey) {
        QQuickItem::keyReleaseEvent(event);
        return;
    }
    event->accept();
    const Qt::Key key = static_cast<Qt::Key>(std::exchange(m_pendingKey, 0));
    const QString keys = Commands::portableKeys(QKeyCombination(event->modifiers() & kShortcutModifiers, key));
    if (!keys.isEmpty()) {
        emit captured(keys);
    }
}

void KeyCapture::wheelEvent(QWheelEvent* event)
{
    event->setAccepted(isEnabled());
}

void KeyCapture::itemChange(ItemChange change, const ItemChangeData& value)
{
    if (change == ItemEnabledHasChanged && !value.boolValue) {
        m_pendingKey = 0;
    }
    QQuickItem::itemChange(change, value);
}

void KeyCapture::focusInEvent(QFocusEvent* event)
{
    if (QQuickWindow* host = window()) {
        host->installEventFilter(this);
    }
    QQuickItem::focusInEvent(event);
}

void KeyCapture::focusOutEvent(QFocusEvent* event)
{
    m_pendingKey = 0;
    if (QQuickWindow* host = window()) {
        host->removeEventFilter(this);
    }
    QQuickItem::focusOutEvent(event);
}

bool KeyCapture::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress && watched == window()) {
        const auto* press = static_cast<QMouseEvent*>(event);
        if (m_recordsMouse) {
            const QString keys = Commands::portableKeys(Commands::keysOf(*press));
            if (!keys.isEmpty()) {
                m_pendingKey = 0;
                emit captured(keys);
                return true;
            }
        }
        if (!contains(mapFromScene(press->scenePosition()))) {
            m_pendingKey = 0;
            emit cancelled();
        }
    }
    return QObject::eventFilter(watched, event);
}

}
