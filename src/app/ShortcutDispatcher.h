#pragma once

#include "CommandTable.h"

#include <QKeyEvent>
#include <QObject>
#include <QSet>
#include <QString>

#include <functional>
#include <utility>

class QMouseEvent;
class QQuickWindow;

namespace gs::app {

class Commands;

class ShortcutDispatcher final : public QObject
{
    Q_OBJECT

public:
    struct WindowTarget {
        CommandScope scope = CommandScope::Hub;
        QString device;
        QString editor;
        bool mirror = false;
    };
    using WindowOf = std::function<WindowTarget(const QQuickWindow&)>;
    using Blocked = std::function<bool(const QString& serial, const QKeyEvent& key)>;
    using BlockedButton = std::function<bool(const QString& serial, Qt::MouseButton button)>;
    using TopicOf = std::function<QString(const QQuickWindow&)>;
    using EscapeHeld = std::function<bool(const QQuickWindow&)>;
    using EscapeAction = std::function<bool(QQuickWindow&)>;

    ShortcutDispatcher(Commands& commands, WindowOf windowOf, QObject* parent = nullptr);

    void setBlocked(Blocked blocked) { m_blocked = std::move(blocked); }
    void setBlockedButton(BlockedButton blocked) { m_blockedButton = std::move(blocked); }
    void setHelpTopic(TopicOf topicOf) { m_topicOf = std::move(topicOf); }
    void setEscapeHeld(EscapeHeld held) { m_escapeHeld = std::move(held); }
    void setEscapeAction(EscapeAction action) { m_escapeAction = std::move(action); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool mouseButton(QQuickWindow& window, const QMouseEvent& mouse);

    Commands& m_commands;
    WindowOf m_windowOf;
    Blocked m_blocked;
    BlockedButton m_blockedButton;
    TopicOf m_topicOf;
    EscapeHeld m_escapeHeld;
    EscapeAction m_escapeAction;
    QSet<quint32> m_held;
};

}
