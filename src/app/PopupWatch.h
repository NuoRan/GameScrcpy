#pragma once

#include <QMetaObject>
#include <QMetaProperty>
#include <QObject>
#include <QPointer>

#include <functional>

namespace gs::app {

class PopupWatch
{
public:
    void watch(QObject* overlay, QObject* context, std::function<void()> changed);
    void clear();
    [[nodiscard]] bool open() const;
    [[nodiscard]] bool watched() const noexcept;

private:
    [[nodiscard]] static QMetaProperty propertyOf(const QObject* overlay);

    QPointer<QObject> m_overlay;
    QMetaObject::Connection m_connection;
};

}