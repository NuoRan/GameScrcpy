#include "ChildOrder.h"

#include <QtCore/QList>
#include <QtQml/qqmlinfo.h>
#include <QtQuick/QQuickItem>

ChildOrder::ChildOrder(QObject* parent) : QObject(parent) {}

void ChildOrder::arrange(const QVariantList& items)
{
    QList<QQuickItem*> order;
    order.reserve(items.size());
    for (const QVariant& value : items) {
        auto* item = qobject_cast<QQuickItem*>(value.value<QObject*>());
        if (item == nullptr) {
            qmlWarning(this) << "ChildOrder.arrange() takes items only";
            return;
        }
        if (item->parentItem() == nullptr
            || (!order.isEmpty() && item->parentItem() != order.constFirst()->parentItem())) {
            qmlWarning(this) << "ChildOrder.arrange() takes children of one parent";
            return;
        }
        if (order.contains(item)) {
            qmlWarning(this) << "ChildOrder.arrange() takes each item once";
            return;
        }
        order.append(item);
    }
    for (qsizetype at = order.size() - 2; at >= 0; --at) {
        order.at(at)->stackBefore(order.at(at + 1));
    }
}
