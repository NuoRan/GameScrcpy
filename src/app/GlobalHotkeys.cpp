#include "GlobalHotkeys.h"

#include "AppSettings.h"
#include "Commands.h"

#include <QCoreApplication>
#include <QKeySequence>

#include <windows.h>

#include <algorithm>
#include <optional>
#include <utility>

namespace gs::app {

namespace {

constexpr int kFirstId = 0x4753;

QString registerProblem()
{
    return QCoreApplication::translate("GlobalHotkeys", "Another program is already using these keys");
}

QString invalidProblem()
{
    return QCoreApplication::translate("GlobalHotkeys", "These keys cannot be a global shortcut");
}

std::optional<UINT> virtualKeyOf(Qt::Key key)
{
    if (key == Qt::Key_unknown || key == Qt::Key(0)) {
        return std::nullopt;
    }
    const int native = QKeySequence(key)[0].toCombined() & ~Qt::KeyboardModifierMask;
    if (native <= 0 || native > 0xFF) {
        return std::nullopt;
    }
    return static_cast<UINT>(native);
}

}

GlobalHotkeys::GlobalHotkeys(QObject* parent)
    : QObject(parent)
{
    if (s_instance == nullptr) {
        s_instance = this;
        if (QCoreApplication* application = QCoreApplication::instance()) {
            application->installNativeEventFilter(this);
        }
    }
}

GlobalHotkeys::~GlobalHotkeys()
{
    unregisterAll();
    if (s_instance == this) {
        s_instance = nullptr;
        if (QCoreApplication* application = QCoreApplication::instance()) {
            application->removeNativeEventFilter(this);
        }
    }
}

GlobalHotkeys* GlobalHotkeys::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool GlobalHotkeys::mayBeGlobal(const QString& command)
{
    return std::ranges::any_of(kCommands, [&command](std::string_view id) {
        return command == QLatin1StringView(id.data(), static_cast<qsizetype>(id.size()));
    });
}

bool GlobalHotkeys::allowed(const QString& command) const
{
    return m_active && mayBeGlobal(command);
}

QString GlobalHotkeys::keyOf(const QString& command) const
{
    const AppSettings* settings = AppSettings::instance();
    if (settings == nullptr) {
        return {};
    }
    const auto& stored = settings->globalShortcuts();
    const auto found = stored.find(command.toStdString());
    return found == stored.end() ? QString() : QString::fromStdString(found->second);
}

QString GlobalHotkeys::problemOf(const QString& command) const
{
    return m_problems.value(command);
}

QStringList GlobalHotkeys::keyCapsOf(const QString& command) const
{
    return Commands::keyCaps(Commands::parseKeys(keyOf(command)));
}

bool GlobalHotkeys::setKey(const QString& command, const QString& keys)
{
    if (!mayBeGlobal(command)) {
        return false;
    }
    AppSettings* settings = AppSettings::instance();
    if (settings == nullptr) {
        return false;
    }
    std::map<std::string, std::string, std::less<>> stored = settings->globalShortcuts();
    const std::string id = command.toStdString();
    if (keys.isEmpty()) {
        stored.erase(id);
    } else {
        stored.insert_or_assign(id, keys.toStdString());
    }
    store(stored);
    return true;
}

void GlobalHotkeys::clearKey(const QString& command)
{
    static_cast<void>(setKey(command, QString()));
}

void GlobalHotkeys::store(const std::map<std::string, std::string, std::less<>>& keys)
{
    AppSettings* settings = AppSettings::instance();
    if (settings == nullptr) {
        return;
    }
    settings->setGlobalShortcuts(keys);
    reload();
}

void GlobalHotkeys::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    m_active = active;
    emit activeChanged();
    if (m_active) {
        reload();
    } else {
        unregisterAll();
    }
}

void GlobalHotkeys::reload()
{
    unregisterAll();
    m_problems.clear();
    if (!m_active) {
        emit changed();
        return;
    }
    const AppSettings* settings = AppSettings::instance();
    if (settings == nullptr) {
        emit changed();
        return;
    }
    int id = kFirstId;
    for (const auto& [command, keys] : settings->globalShortcuts()) {
        const QString name = QString::fromStdString(command);
        if (!mayBeGlobal(name) || keys.empty()) {
            continue;
        }
        registerOne(id, name, QString::fromStdString(keys));
        ++id;
    }
    emit changed();
}

void GlobalHotkeys::unregisterAll()
{
    for (const auto& entry : m_registered) {
        UnregisterHotKey(nullptr, entry.first);
    }
    m_registered.clear();
}

bool GlobalHotkeys::registerOne(int id, const QString& command, const QString& keys)
{
    const QKeyCombination combination = Commands::parseKeys(keys);
    const std::optional<UINT> key = virtualKeyOf(combination.key());
    if (!key) {
        noteProblem(command, invalidProblem());
        return false;
    }
    UINT flags = MOD_NOREPEAT;
    const Qt::KeyboardModifiers modifiers = combination.keyboardModifiers();
    if (modifiers.testFlag(Qt::ControlModifier)) {
        flags |= MOD_CONTROL;
    }
    if (modifiers.testFlag(Qt::AltModifier)) {
        flags |= MOD_ALT;
    }
    if (modifiers.testFlag(Qt::ShiftModifier)) {
        flags |= MOD_SHIFT;
    }
    if (modifiers.testFlag(Qt::MetaModifier)) {
        flags |= MOD_WIN;
    }
    if (RegisterHotKey(nullptr, id, flags, *key) == FALSE) {
        noteProblem(command, registerProblem());
        return false;
    }
    m_registered.insert_or_assign(id, command);
    return true;
}

void GlobalHotkeys::noteProblem(const QString& command, const QString& problem)
{
    m_problems.insert(command, problem);
    qWarning("global shortcut for %s is not registered: %s", qUtf8Printable(command), qUtf8Printable(problem));
}

bool GlobalHotkeys::nativeEventFilter(const QByteArray& eventType, void* message, qintptr*)
{
    if (!m_active || eventType != "windows_generic_MSG" || message == nullptr) {
        return false;
    }
    const auto* msg = static_cast<const MSG*>(message);
    if (msg->message != WM_HOTKEY) {
        return false;
    }
    const auto found = m_registered.find(static_cast<int>(msg->wParam));
    if (found == m_registered.end()) {
        return false;
    }
    const QString command = found->second;
    if (m_commands != nullptr) {
        if (!m_commands->isEnabled(command) || !m_commands->trigger(command)) {
            qInfo("the global shortcut for %s did nothing now", qUtf8Printable(command));
            return false;
        }
    }
    emit pressed(command);
    return false;
}

}
