#include "SelectModel.h"

#include <utility>

SelectModel::SelectModel(QObject* parent) : QObject(parent) {}

QVariant SelectModel::source() const
{
    return m_source;
}

void SelectModel::setSource(const QVariant& source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    m_objectSource = source.metaType().flags().testFlag(QMetaType::PointerToQObject);
    unhook();
    hook();
    emit changed();
}

QString SelectModel::textRole() const
{
    return m_textRole;
}

void SelectModel::setTextRole(const QString& role)
{
    if (m_textRole == role) {
        return;
    }
    m_textRole = role;
    emit changed();
}

QString SelectModel::valueRole() const
{
    return m_valueRole;
}

void SelectModel::setValueRole(const QString& role)
{
    if (m_valueRole == role) {
        return;
    }
    m_valueRole = role;
    emit changed();
}

int SelectModel::count() const
{
    if (m_model != nullptr) {
        return m_model->rowCount();
    }
    return static_cast<int>(rows().size());
}

QStringList SelectModel::texts() const
{
    const int rows = count();
    QStringList all;
    all.reserve(rows);
    for (int index = 0; index < rows; ++index) {
        all.append(textAt(index));
    }
    return all;
}

QString SelectModel::textAt(int index) const
{
    if (index < 0 || index >= count()) {
        return {};
    }
    if (m_model != nullptr) {
        const QModelIndex cell = m_model->index(index, 0);
        if (!m_textRole.isEmpty()) {
            const QString named = m_model->data(cell, roleOf(m_textRole, Qt::DisplayRole)).toString();
            if (!named.isEmpty()) {
                return named;
            }
        }
        return m_model->data(cell, Qt::DisplayRole).toString();
    }
    const QVariant row = rows().value(index);
    if (row.canConvert<QVariantMap>()) {
        return row.toMap().value(m_textRole).toString();
    }
    return row.toString();
}

QVariant SelectModel::valueAt(int index) const
{
    if (index < 0 || index >= count()) {
        return {};
    }
    if (m_model != nullptr) {
        const QModelIndex cell = m_model->index(index, 0);
        return m_model->data(cell, roleOf(m_valueRole, Qt::DisplayRole));
    }
    const QVariant row = rows().value(index);
    if (row.canConvert<QVariantMap>() && !m_valueRole.isEmpty()) {
        return row.toMap().value(m_valueRole);
    }
    return row;
}

int SelectModel::indexOfValue(const QVariant& value) const
{
    const int rows = count();
    for (int index = 0; index < rows; ++index) {
        if (valueAt(index) == value) {
            return index;
        }
    }
    return -1;
}

int SelectModel::roleOf(const QString& name, int fallback) const
{
    if (m_model == nullptr || name.isEmpty()) {
        return fallback;
    }
    const QHash<int, QByteArray> roles = m_model->roleNames();
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it) {
        if (QString::fromUtf8(it.value()) == name) {
            return it.key();
        }
    }
    return fallback;
}

QVariantList SelectModel::rows() const
{
    if (m_objectSource) {
        return {};
    }
    return m_source.toList();
}

void SelectModel::hook()
{
    if (!m_objectSource) {
        return;
    }
    m_model = m_source.value<QAbstractItemModel*>();
    if (m_model == nullptr) {
        return;
    }
    const auto announce = [this] { emit changed(); };
    m_links = {
        connect(m_model, &QAbstractItemModel::modelReset, this, announce),
        connect(m_model, &QAbstractItemModel::dataChanged, this, announce),
        connect(m_model, &QAbstractItemModel::rowsInserted, this, announce),
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, announce),
        connect(m_model, &QAbstractItemModel::rowsMoved, this, announce),
        connect(m_model, &QAbstractItemModel::layoutChanged, this, announce),
        connect(m_model, &QObject::destroyed, this, announce),
    };
}

void SelectModel::unhook()
{
    for (const QMetaObject::Connection& link : std::as_const(m_links)) {
        disconnect(link);
    }
    m_links.clear();
    m_model = nullptr;
}
