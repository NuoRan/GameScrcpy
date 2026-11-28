#pragma once

#include <QMetaObject>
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
    QPointer<QObject> m_overlay;
    QMetaObject::Connection m_connection;
};

}
