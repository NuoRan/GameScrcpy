#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class Converters;
class ProfileLibrary;

class ProfileExport final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit ProfileExport(ProfileLibrary& library, Converters& converters, QObject* parent = nullptr);

    static ProfileExport* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static ProfileExport* instance() noexcept { return s_instance; }

    Q_INVOKABLE QVariantList choices(const QString& id) const;
    Q_INVOKABLE QVariantMap exportAs(const QString& id, const QString& format, const QUrl& target, bool withLogic,
                                     bool withVision);

signals:
    void exported(bool ok, const QString& message);

private:
    static inline ProfileExport* s_instance = nullptr;

    ProfileLibrary& m_library;
    Converters& m_converters;
};

}