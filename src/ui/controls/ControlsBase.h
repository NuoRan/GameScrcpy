#pragma once

#include <QtCore/QAbstractItemModel>
#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtQml/qqmlregistration.h>

class SelectModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(SelectModel)
    Q_PROPERTY(QVariant source READ source WRITE setSource NOTIFY changed)
    Q_PROPERTY(QString textRole READ textRole WRITE setTextRole NOTIFY changed)
    Q_PROPERTY(QString valueRole READ valueRole WRITE setValueRole NOTIFY changed)
    Q_PROPERTY(QStringList texts READ texts NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)

public:
    explicit SelectModel(QObject *parent = nullptr);

    QVariant source() const;
    void setSource(const QVariant &source);

    QString textRole() const;
    void setTextRole(const QString &role);

    QString valueRole() const;
    void setValueRole(const QString &role);

    QStringList texts() const;
    int count() const;

    Q_INVOKABLE QString textAt(int index) const;
    Q_INVOKABLE QVariant valueAt(int index) const;
    Q_INVOKABLE int indexOfValue(const QVariant &value) const;

Q_SIGNALS:
    void changed();

private:
    void hook();
    void unhook();
    int roleOf(const QString &name, int fallback) const;

    QVariant m_source;
    QString m_textRole;
    QString m_valueRole;
    QAbstractItemModel *m_model = nullptr;
    QList<QMetaObject::Connection> m_links;
};