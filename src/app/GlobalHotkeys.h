#pragma once

#include <QAbstractNativeEventFilter>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <map>
#include <string_view>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class Commands;

class GlobalHotkeys final : public QObject, private QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged FINAL)

public:
    static constexpr std::array<std::string_view, 4> kCommands{
        "mirror.record", "device.keymap", "device.profile.next", "app.mainWindow"};

    explicit GlobalHotkeys(QObject* parent = nullptr);
    ~GlobalHotkeys() override;
    GlobalHotkeys(const GlobalHotkeys&) = delete;
    GlobalHotkeys& operator=(const GlobalHotkeys&) = delete;

    static GlobalHotkeys* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static bool mayBeGlobal(const QString& command);
    void setCommands(Commands* commands) { m_commands = commands; }

    [[nodiscard]] bool active() const noexcept { return m_active; }
    void setActive(bool active);

    Q_INVOKABLE [[nodiscard]] bool allowed(const QString& command) const;
    Q_INVOKABLE [[nodiscard]] QString keyOf(const QString& command) const;
    Q_INVOKABLE [[nodiscard]] QString problemOf(const QString& command) const;
    Q_INVOKABLE [[nodiscard]] QStringList keyCapsOf(const QString& command) const;
    Q_INVOKABLE bool setKey(const QString& command, const QString& keys);
    Q_INVOKABLE void clearKey(const QString& command);
    Q_INVOKABLE [[nodiscard]] int registeredCount() const noexcept
    {
        return static_cast<int>(m_registered.size());
    }

signals:
    void activeChanged();
    void changed();
    void pressed(const QString& command);

protected:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    void reload();
    void unregisterAll();
    [[nodiscard]] bool registerOne(int id, const QString& command, const QString& keys);
    void noteProblem(const QString& command, const QString& problem);
    void store(const std::map<std::string, std::string, std::less<>>& keys);

    static inline GlobalHotkeys* s_instance = nullptr;

    bool m_active = false;
    Commands* m_commands = nullptr;
    std::map<int, QString, std::less<>> m_registered;
    QHash<QString, QString> m_problems;
};

}
