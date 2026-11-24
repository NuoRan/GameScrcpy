#pragma once

#include <QtCore/QAbstractItemModel>
#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QPointer>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtQml/qqmlregistration.h>

class SelectModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed)
    Q_PROPERTY(QString textRole READ textRole WRITE setTextRole NOTIFY changed)
    Q_PROPERTY(QString valueRole READ valueRole WRITE setValueRole NOTIFY changed)
    Q_PROPERTY(QStringList texts READ texts NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)

public:
    explicit SelectModel(QObject* parent = nullptr);

    [[nodiscard]] QVariant source() const;
    void setSource(const QVariant& source);

    [[nodiscard]] QString textRole() const;
    void setTextRole(const QString& role);

    [[nodiscard]] QString valueRole() const;
    void setValueRole(const QString& role);

    [[nodiscard]] QStringList texts() const;
    [[nodiscard]] int count() const;

    [[nodiscard]] Q_INVOKABLE QString textAt(int index) const;
    [[nodiscard]] Q_INVOKABLE QVariant valueAt(int index) const;
    [[nodiscard]] Q_INVOKABLE int indexOfValue(const QVariant& value) const;

signals:
    void changed();

private:
    void hook();
    void unhook();
    [[nodiscard]] int roleOf(const QString& name, int fallback) const;
    [[nodiscard]] QVariantList rows() const;

    QVariant m_source;
    bool m_objectSource = false;
    QString m_textRole;
    QString m_valueRole;
    QPointer<QAbstractItemModel> m_model;
    QList<QMetaObject::Connection> m_links;
};
