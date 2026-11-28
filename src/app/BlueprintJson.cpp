#include "BlueprintJson.h"

#include <QJSValue>
#include <QMetaType>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace gs::app {

nlohmann::json jsonOf(const QVariant& value)
{
    if (value.metaType() == QMetaType::fromType<QJSValue>()) {
        return jsonOf(value.value<QJSValue>().toVariant());
    }
    switch (value.typeId()) {
    case QMetaType::UnknownType:
    case QMetaType::Nullptr:
        return nullptr;
    case QMetaType::Bool:
        return value.toBool();
    case QMetaType::Int:
    case QMetaType::LongLong:
    case QMetaType::UInt:
    case QMetaType::ULongLong:
        return value.toLongLong();
    case QMetaType::Double:
    case QMetaType::Float:
        return value.toDouble();
    case QMetaType::QString:
        return value.toString().toStdString();
    case QMetaType::QStringList:
    case QMetaType::QVariantList: {
        nlohmann::json list = nlohmann::json::array();
        for (const QVariant& item : value.toList()) {
            list.push_back(jsonOf(item));
        }
        return list;
    }
    case QMetaType::QVariantMap: {
        nlohmann::json map = nlohmann::json::object();
        const QVariantMap entries = value.toMap();
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
            map[it.key().toStdString()] = jsonOf(it.value());
        }
        return map;
    }
    default:
        break;
    }
    if (value.canConvert<QVariantMap>()) {
        return jsonOf(QVariant(value.toMap()));
    }
    if (value.canConvert<QVariantList>()) {
        return jsonOf(QVariant(value.toList()));
    }
    return value.toString().toStdString();
}

}
