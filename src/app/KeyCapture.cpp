#include "KeyCapture.h"

#include "Commands.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickWindow>

namespace gs::app {

namespace {

bool navigation(const QKeyEvent& event)
{
    return (event.key() == Qt::Key_Tab || event.key() == Qt::Key_Backtab) &&
           !event.modifiers().testAnyFlags(Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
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
    if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier && !m_recordsEscape) {
        emit cancelled();
        return;
    }
    if (event->key() == Qt::Key_Backspace && event->modifiers() == Qt::NoModifier) {
        emit cleared();
        return;
    }
    const QString keys = Commands::portableKeys(Commands::keysOf(*event));
    if (!keys.isEmpty()) {
        emit captured(keys);
    }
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
                emit captured(keys);
                return true;
            }
        }
        if (!contains(mapFromScene(press->scenePosition()))) {
            emit cancelled();
        }
    }
    return QObject::eventFilter(watched, event);
}

}
