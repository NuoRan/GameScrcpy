#pragma once

#include <QtCore/QObject>
#include <QtCore/QStringList>
#include <QtGui/QFont>
#include <QtQml/qqmlregistration.h>

class TypeFace : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    [[nodiscard]] static QFont make(const QStringList& families, double pixels, int weight, double tracking,
                                    bool tabular);
    [[nodiscard]] Q_INVOKABLE QFont font(const QStringList& families, double pixels, int weight, double tracking,
                                         bool tabular) const;
    [[nodiscard]] Q_INVOKABLE QFont slanted(QFont upright) const;
};
