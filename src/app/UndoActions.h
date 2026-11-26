#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <vector>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class UndoActions : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap latest READ latest NOTIFY latestChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY latestChanged FINAL)

public:
    static constexpr int kMostKept = 8;

    explicit UndoActions(QObject* parent = nullptr);
    ~UndoActions() override;
    UndoActions(const UndoActions&) = delete;
    UndoActions& operator=(const UndoActions&) = delete;

    static UndoActions* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static UndoActions* instance() noexcept { return s_instance; }

    QString record(const QString& kind, const QString& text, std::function<QString()> undo);
    [[nodiscard]] QVariantMap latest() const;
    [[nodiscard]] int count() const noexcept { return static_cast<int>(m_entries.size()); }

    Q_INVOKABLE QString undo(const QString& id);
    Q_INVOKABLE void dismiss(const QString& id);

signals:
    void latestChanged();
    void undone(const QString& id, const QString& problem);

private:
    struct Entry {
        QString id;
        QString kind;
        QString text;
        std::function<QString()> undo;
    };

    [[nodiscard]] static QVariantMap mapOf(const Entry& entry);

    static inline UndoActions* s_instance = nullptr;

    std::vector<Entry> m_entries;
    int m_lastId = 0;
};

struct UndoActionsSingleton
{
    Q_GADGET
    QML_FOREIGN(UndoActions)
    QML_NAMED_ELEMENT(UndoActions)
    QML_SINGLETON

public:
    static UndoActions* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine)
    {
        return UndoActions::create(qmlEngine, jsEngine);
    }
};

}
