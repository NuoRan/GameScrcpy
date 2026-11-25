#pragma once

#include <QAbstractNativeEventFilter>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class Commands;

[[nodiscard]] std::optional<std::uint32_t> hotkeyVirtualKey(Qt::Key key, Qt::KeyboardModifiers modifiers);
[[nodiscard]] bool hotkeyMouseButton(Qt::Key key) noexcept;

class GlobalHotkeys final : public QObject, private QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList globals READ globals NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList eligible READ eligible CONSTANT FINAL)
    Q_PROPERTY(QVariantMap problems READ problems NOTIFY changed FINAL)

public:
    static constexpr std::array<std::string_view, 4> kCommands{
        "mirror.record", "device.keymap", "device.profile.next", "app.mainWindow"};

    explicit GlobalHotkeys(QObject* parent = nullptr);
    ~GlobalHotkeys() override;
    GlobalHotkeys(const GlobalHotkeys&) = delete;
    GlobalHotkeys& operator=(const GlobalHotkeys&) = delete;

    static GlobalHotkeys* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    static bool mayBeGlobal(const QString& command);

    void setCommands(Commands* commands);
    void reload();

    Q_INVOKABLE [[nodiscard]] bool isGlobal(const QString& command) const;
    Q_INVOKABLE void setGlobal(const QString& command, bool global);
    Q_INVOKABLE [[nodiscard]] QString problemOf(const QString& command) const;
    Q_INVOKABLE [[nodiscard]] int registeredCount() const noexcept
    {
        return static_cast<int>(m_registered.size());
    }

    [[nodiscard]] bool handleMessage(const void* message);
    [[nodiscard]] std::optional<std::uint32_t> registeredKeyOf(const QString& command) const;
    [[nodiscard]] std::optional<int> registeredIdOf(const QString& command) const;

    [[nodiscard]] QVariantList globals() const;
    [[nodiscard]] QVariantList eligible() const;
    [[nodiscard]] QVariantMap problems() const;

signals:
    void changed();

protected:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    struct Registered {
        QString command;
        std::uint32_t key = 0;
    };

    void reload();
    void unregisterAll();
    [[nodiscard]] bool registerOne(int id, const QString& command, std::uint32_t key);
    void noteProblem(const QString& command, const QString& problem);

    static inline GlobalHotkeys* s_instance = nullptr;

    Commands* m_commands = nullptr;
    QMetaObject::Connection m_shortcutsChanged;
    std::map<int, Registered, std::less<>> m_registered;
    QHash<QString, QString> m_problems;
};

}
