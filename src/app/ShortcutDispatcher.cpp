#include "ShortcutDispatcher.h"

#include "Commands.h"
#include "DeviceCommands.h"
#include "KeyCapture.h"

#include <QCoreApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>

#include <utility>

namespace gs::app {

namespace {

bool openPopup(const QObject* object)
{
    return object != nullptr && object->metaObject()->indexOfProperty("closePolicy") >= 0 &&
           object->property("opened").toBool();
}

bool insidePopup(const QQuickItem* item)
{
    for (; item != nullptr; item = item->parentItem()) {
        if (openPopup(item->parent())) {
            return true;
        }
    }
    return false;
}

bool listOpen(const QQuickItem* item)
{
    if (item == nullptr) {
        return false;
    }
    const auto* popup = item->property("popup").value<QObject*>();
    return popup != nullptr && popup->property("visible").toBool();
}

bool modalOpen(const QQuickWindow& window)
{
    for (const QQuickItem* layer : window.contentItem()->childItems()) {
        for (const QQuickItem* item : layer->childItems()) {
            const QObject* popup = item->parent();
            if (item->isVisible() && openPopup(popup) && popup->property("modal").toBool()) {
                return true;
            }
        }
    }
    return false;
}

bool typesText(const QQuickItem* focus, const QKeyEvent& key)
{
    constexpr Qt::KeyboardModifiers altGr = Qt::ControlModifier | Qt::AltModifier;
    const QString text = key.text();
    return focus != nullptr && focus->flags().testFlag(QQuickItem::ItemAcceptsInputMethod) &&
           (key.modifiers() & altGr) == altGr && !text.isEmpty() && text.front().isPrint();
}

bool focusWants(QQuickWindow& window, const QKeyEvent& key)
{
    QKeyEvent query(QEvent::ShortcutOverride, key.key(), key.modifiers(), key.nativeScanCode(),
                    key.nativeVirtualKey(), key.nativeModifiers(), key.text(), key.isAutoRepeat(), key.count());
    query.ignore();
    QCoreApplication::sendEvent(&window, &query);
    return query.isAccepted();
}

quint32 keyCode(const QKeyEvent& key)
{
    return key.nativeVirtualKey() != 0 ? key.nativeVirtualKey() : static_cast<quint32>(key.key());
}

constexpr quint32 kButtonCode = 0x8000'0000U;

}

ShortcutDispatcher::ShortcutDispatcher(Commands& commands, WindowOf windowOf, QObject* parent)
    : QObject(parent), m_commands(commands), m_windowOf(std::move(windowOf))
{
}

bool ShortcutDispatcher::mouseButton(QQuickWindow& window, const QMouseEvent& mouse)
{
    const QKeyCombination keys = Commands::keysOf(mouse);
    if (Commands::portableKeys(keys).isEmpty()) {
        return false;
    }
    const quint32 code = kButtonCode | static_cast<quint32>(mouse.button());
    if (mouse.type() == QEvent::MouseButtonRelease) {
        return m_held.remove(code);
    }
    if (mouse.type() == QEvent::MouseButtonDblClick) {
        return m_held.contains(code);
    }
    m_held.remove(code);
    const auto* capture = qobject_cast<const KeyCapture*>(window.activeFocusItem());
    if (capture != nullptr && capture->recordsMouse()) {
        return false;
    }
    const WindowTarget windowTarget = m_windowOf ? m_windowOf(window) : WindowTarget{};
    const QString id = m_commands.match(keys, windowTarget.scope);
    if (id.isEmpty()) {
        return false;
    }
    if (windowTarget.mirror && m_blockedButton && m_blockedButton(windowTarget.device, mouse.button())) {
        return false;
    }
    const QString target = id == u"app.help" ? (m_topicOf ? m_topicOf(window) : QString())
                           : m_commands.targetOf(id) == CommandTarget::Editor ? windowTarget.editor
                                                                              : windowTarget.device;
    if (!m_commands.isEnabled(id, target) || modalOpen(window) || !m_commands.trigger(id, target)) {
        return false;
    }
    m_held.insert(code);
    return true;
}

bool ShortcutDispatcher::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    if (type == QEvent::ApplicationStateChange &&
        static_cast<const QApplicationStateChangeEvent*>(event)->applicationState() != Qt::ApplicationActive) {
        m_held.clear();
        return false;
    }
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick ||
        type == QEvent::MouseButtonRelease) {
        auto* window = qobject_cast<QQuickWindow*>(watched);
        return window != nullptr && mouseButton(*window, *static_cast<const QMouseEvent*>(event));
    }
    if (type != QEvent::KeyPress && type != QEvent::KeyRelease) {
        return false;
    }
    auto* window = qobject_cast<QQuickWindow*>(watched);
    if (window == nullptr) {
        return false;
    }
    const auto* key = static_cast<const QKeyEvent*>(event);
    const quint32 code = keyCode(*key);
    if (type == QEvent::KeyRelease) {
        return key->isAutoRepeat() ? m_held.contains(code) : m_held.remove(code);
    }
    if (key->isAutoRepeat()) {
        return m_held.contains(code);
    }
    m_held.remove(code);
    const bool escape = key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier;
    if (escape && m_escapeHeld && m_escapeHeld(*window)) {
        return false;
    }
    const WindowTarget windowTarget = m_windowOf ? m_windowOf(*window) : WindowTarget{};
    const QString id = m_commands.match(Commands::keysOf(*key), windowTarget.scope);
    if (id.isEmpty()) {
        if (!escape || !windowTarget.mirror || !m_escapeAction ||
            (m_blocked && m_blocked(windowTarget.device, *key))) {
            return false;
        }
        const QQuickItem* focus = window->activeFocusItem();
        if (insidePopup(focus) || listOpen(focus) || modalOpen(*window) ||
            (focus != nullptr && focus->flags().testFlag(QQuickItem::ItemAcceptsInputMethod))) {
            return false;
        }
        return m_escapeAction(*window);
    }
    if (windowTarget.mirror && m_blocked && m_blocked(windowTarget.device, *key)) {
        return false;
    }
    const QString target = id == u"app.help" ? (m_topicOf ? m_topicOf(*window) : QString())
                           : m_commands.targetOf(id) == CommandTarget::Editor ? windowTarget.editor
                                                                              : windowTarget.device;
    const QQuickItem* focus = window->activeFocusItem();
    const bool reserved = windowTarget.mirror && passesTyping(id);
    if (!m_commands.isEnabled(id, target) || insidePopup(focus) || listOpen(focus) || modalOpen(*window) ||
        (!reserved && (typesText(focus, *key) || focusWants(*window, *key))) || !m_commands.trigger(id, target)) {
        return false;
    }
    m_held.insert(code);
    return true;
}

}
