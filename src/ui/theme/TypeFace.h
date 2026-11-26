#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtGui/QFont>
#include <QtQml/qqmlregistration.h>

class TypeFace : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    [[nodiscard]] static QFont make(const QString& family, double pixels, int weight, double tracking, bool tabular);
    [[nodiscard]] Q_INVOKABLE QFont font(const QString& family, double pixels, int weight, double tracking,
                                         bool tabular) const;
};
