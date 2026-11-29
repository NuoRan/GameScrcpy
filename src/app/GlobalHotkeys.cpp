#include "GlobalHotkeys.h"

#include "AppSettings.h"
#include "Commands.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QKeySequence>
#include <QStringList>

#include <windows.h>

#include <algorithm>
#include <optional>
#include <string>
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

QString mouseProblem()
{
    return QCoreApplication::translate("GlobalHotkeys", "Mouse buttons cannot be global shortcuts");
}

class SystemHotkeyRegistrar final : public HotkeyRegistrar
{
public:
    [[nodiscard]] Result registerHotkey(int id, Qt::KeyboardModifiers modifiers, std::uint32_t key) override
    {
        UINT flags = MOD_NOREPEAT;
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
        if (RegisterHotKey(nullptr, id, flags, key) == FALSE) {
            return GetLastError() == ERROR_HOTKEY_ALREADY_REGISTERED ? Result::Taken : Result::Refused;
        }
        return Result::Registered;
    }

    void unregisterHotkey(int id) override { UnregisterHotKey(nullptr, id); }
};

SystemHotkeyRegistrar& systemRegistrar()
{
    static SystemHotkeyRegistrar registrar;
    return registrar;
}

std::optional<std::uint32_t> functionKey(Qt::Key key)
{
    const int first = static_cast<int>(Qt::Key_F1);
    const int last = static_cast<int>(Qt::Key_F35);
    const int value = static_cast<int>(key);
    if (value < first || value > last) {
        return std::nullopt;
    }
    const int number = value - first + 1;
    if (number > 24) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(VK_F1 + number - 1);
}

std::optional<std::uint32_t> namedKey(Qt::Key key)
{
    switch (key) {
    case Qt::Key_Left:
        return VK_LEFT;
    case Qt::Key_Right:
        return VK_RIGHT;
    case Qt::Key_Up:
        return VK_UP;
    case Qt::Key_Down:
        return VK_DOWN;
    case Qt::Key_Home:
        return VK_HOME;
    case Qt::Key_End:
        return VK_END;
    case Qt::Key_PageUp:
        return VK_PRIOR;
    case Qt::Key_PageDown:
        return VK_NEXT;
    case Qt::Key_Insert:
        return VK_INSERT;
    case Qt::Key_Delete:
        return VK_DELETE;
    case Qt::Key_Space:
        return VK_SPACE;
    case Qt::Key_Tab:
        return VK_TAB;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return VK_RETURN;
    case Qt::Key_Backspace:
        return VK_BACK;
    case Qt::Key_Escape:
        return VK_ESCAPE;
    case Qt::Key_Pause:
        return VK_PAUSE;
    case Qt::Key_Print:
        return VK_SNAPSHOT;
    case Qt::Key_CapsLock:
        return VK_CAPITAL;
    case Qt::Key_NumLock:
        return VK_NUMLOCK;
    case Qt::Key_ScrollLock:
        return VK_SCROLL;
    default:
        return std::nullopt;
    }
}

std::optional<std::uint32_t> keypadKey(Qt::Key key)
{
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return static_cast<std::uint32_t>(VK_NUMPAD0 + (static_cast<int>(key) - static_cast<int>(Qt::Key_0)));
    }
    switch (key) {
    case Qt::Key_Asterisk:
        return VK_MULTIPLY;
    case Qt::Key_Plus:
        return VK_ADD;
    case Qt::Key_Minus:
        return VK_SUBTRACT;
    case Qt::Key_Period:
        return VK_DECIMAL;
    case Qt::Key_Slash:
        return VK_DIVIDE;
    default:
        return std::nullopt;
    }
}

std::optional<std::uint32_t> typedKey(Qt::Key key)
{
    const int value = static_cast<int>(key);
    if (value < 0x20 || value > 0xFF) {
        return std::nullopt;
    }
    const SHORT scanned = VkKeyScanW(static_cast<WCHAR>(value));
    if (scanned == -1) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(scanned & 0xFF);
}

}

std::optional<std::uint32_t> hotkeyVirtualKey(Qt::Key key, Qt::KeyboardModifiers modifiers)
{
    if (key == Qt::Key_unknown || key == Qt::Key(0) || hotkeyMouseButton(key)) {
        return std::nullopt;
    }
    if (modifiers.testFlag(Qt::KeypadModifier)) {
        if (const std::optional<std::uint32_t> pad = keypadKey(key)) {
            return pad;
        }
    }
    const int value = static_cast<int>(key);
    if ((value >= '0' && value <= '9') || (value >= 'A' && value <= 'Z')) {
        return static_cast<std::uint32_t>(value);
    }
    if (const std::optional<std::uint32_t> fn = functionKey(key)) {
        return fn;
    }
    if (const std::optional<std::uint32_t> named = namedKey(key)) {
        return named;
    }
    return typedKey(key);
}

bool hotkeyMouseButton(Qt::Key key) noexcept
{
    return Commands::isMouseKey(key);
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
    if (m_shortcutsChanged) {
        QObject::disconnect(m_shortcutsChanged);
    }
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

void GlobalHotkeys::setCommands(Commands* commands)
{
    if (commands == m_commands) {
        return;
    }
    if (m_shortcutsChanged) {
        QObject::disconnect(m_shortcutsChanged);
    }
    m_commands = commands;
    if (m_commands != nullptr) {
        m_shortcutsChanged = QObject::connect(m_commands, &Commands::shortcutsChanged, this, [this] { reload(); });
    }
    reload();
}

bool GlobalHotkeys::isGlobal(const QString& command) const
{
    const AppSettings* settings = AppSettings::instance();
    if (settings == nullptr) {
        return false;
    }
    const std::vector<std::string>& global = settings->globalShortcuts();
    return std::ranges::find(global, command.toStdString()) != global.end();
}

QString GlobalHotkeys::problemOf(const QString& command) const
{
    return m_problems.value(command);
}

QVariantList GlobalHotkeys::globals() const
{
    QVariantList list;
    for (const std::string_view command : kCommands) {
        const QString name = QString::fromUtf8(command.data(), static_cast<qsizetype>(command.size()));
        if (isGlobal(name)) {
            list.append(name);
        }
    }
    return list;
}

QVariantList GlobalHotkeys::eligible() const
{
    QVariantList list;
    for (const std::string_view command : kCommands) {
        list.append(QString::fromUtf8(command.data(), static_cast<qsizetype>(command.size())));
    }
    return list;
}

QVariantMap GlobalHotkeys::problems() const
{
    QVariantMap map;
    for (auto it = m_problems.constBegin(); it != m_problems.constEnd(); ++it) {
        map.insert(it.key(), it.value());
    }
    return map;
}

void GlobalHotkeys::setGlobal(const QString& command, bool global)
{
    if (!mayBeGlobal(command)) {
        return;
    }
    AppSettings* settings = AppSettings::instance();
    if (settings == nullptr) {
        return;
    }
    std::vector<std::string> stored = settings->globalShortcuts();
    const std::string id = command.toStdString();
    const auto found = std::ranges::find(stored, id);
    if (global && found == stored.end()) {
        stored.push_back(id);
    } else if (!global && found != stored.end()) {
        stored.erase(found);
    } else {
        return;
    }
    settings->setGlobalShortcuts(stored);
    reload();
}

void GlobalHotkeys::reload()
{
    unregisterAll();
    m_problems.clear();
    const AppSettings* settings = AppSettings::instance();
    int id = kFirstId;
    if (settings != nullptr && m_commands != nullptr) {
        for (const std::string& command : settings->globalShortcuts()) {
            const QString name = QString::fromStdString(command);
            if (!mayBeGlobal(name)) {
                continue;
            }
            const QKeyCombination keys = m_commands->shortcut(name);
            if (keys.key() == Qt::Key_unknown || keys.key() == Qt::Key(0)) {
                continue;
            }
            if (hotkeyMouseButton(keys.key())) {
                noteProblem(name, mouseProblem());
                continue;
            }
            const std::optional<std::uint32_t> key = hotkeyVirtualKey(keys.key(), keys.keyboardModifiers());
            if (!key) {
                noteProblem(name, invalidProblem());
                continue;
            }
            static_cast<void>(registerOne(id, name, *key));
            ++id;
        }
    }
    emit changed();
}

void GlobalHotkeys::unregisterAll()
{
    HotkeyRegistrar* owner = registrar();
    for (const auto& entry : m_registered) {
        owner->unregisterHotkey(entry.first);
    }
    m_registered.clear();
}

bool GlobalHotkeys::registerOne(int id, const QString& command, std::uint32_t key)
{
    const QKeyCombination keys = m_commands != nullptr ? m_commands->shortcut(command) : QKeyCombination();
    switch (registrar()->registerHotkey(id, keys.keyboardModifiers(), key)) {
    case HotkeyRegistrar::Result::Taken:
        noteProblem(command, registerProblem());
        return false;
    case HotkeyRegistrar::Result::Refused:
        noteProblem(command, invalidProblem());
        return false;
    case HotkeyRegistrar::Result::Registered:
        break;
    }
    m_registered.insert_or_assign(id, Registered{.command = command, .key = key});
    return true;
}

HotkeyRegistrar* GlobalHotkeys::registrar()
{
    return m_registrar != nullptr ? m_registrar : &systemRegistrar();
}

void GlobalHotkeys::setRegistrar(HotkeyRegistrar* registrar)
{
    if (registrar == m_registrar) {
        return;
    }
    unregisterAll();
    m_registrar = registrar;
    reload();
}

void GlobalHotkeys::noteProblem(const QString& command, const QString& problem)
{
    m_problems.insert(command, problem);
    qWarning("global shortcut for %s is not registered: %s", qUtf8Printable(command), qUtf8Printable(problem));
}

std::optional<std::uint32_t> GlobalHotkeys::registeredKeyOf(const QString& command) const
{
    for (const auto& entry : m_registered) {
        if (entry.second.command == command) {
            return entry.second.key;
        }
    }
    return std::nullopt;
}

std::optional<int> GlobalHotkeys::registeredIdOf(const QString& command) const
{
    for (const auto& entry : m_registered) {
        if (entry.second.command == command) {
            return entry.first;
        }
    }
    return std::nullopt;
}

bool GlobalHotkeys::handleMessage(const void* message)
{
    if (message == nullptr) {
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
    if (m_commands != nullptr) {
        const QString command = found->second.command;
        if (!m_commands->isEnabled(command) || !m_commands->trigger(command)) {
            qInfo("the global shortcut for %s did nothing now", qUtf8Printable(command));
        }
    }
    return true;
}

bool GlobalHotkeys::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
    if (eventType != "windows_generic_MSG") {
        return false;
    }
    const bool handled = handleMessage(message);
    if (handled && result != nullptr) {
        *result = 0;
    }
    return handled;
}

}
