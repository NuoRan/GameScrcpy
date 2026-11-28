#pragma once

#include <QtCore/QObject>
#include <QtCore/QVariantList>
#include <QtQml/qqmlregistration.h>

class ChildOrder : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit ChildOrder(QObject* parent = nullptr);

    Q_INVOKABLE void arrange(const QVariantList& items);
};
