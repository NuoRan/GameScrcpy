#include "RecordingList.h"

#include "AppSettings.h"
#include "Recordings.h"

#include <utility>

namespace gs::app {

RecordingListModel::RecordingListModel(AppSettings* settings, QObject* parent)
    : QAbstractListModel(parent), m_settings(settings)
{
    Recordings* recordings = Recordings::instance();
    Q_ASSERT(recordings != nullptr);
    if (recordings != nullptr) {
        connect(recordings, &Recordings::recordingsListed, this, &RecordingListModel::adopt);
    }
    if (m_settings != nullptr) {
        connect(m_settings, &AppSettings::valuesChanged, this, [this] { refresh(); });
    }
}

int RecordingListModel::count() const
{
    return static_cast<int>(m_entries.size());
}

void RecordingListModel::setPhone(QString serial, QString phone)
{
    if (serial == m_serial && phone == m_phone) {
        return;
    }
    m_serial = std::move(serial);
    m_phone = std::move(phone);
    emit phoneChanged();
    refresh();
}

void RecordingListModel::refresh()
{
    Recordings* recordings = Recordings::instance();
    if (recordings == nullptr) {
        return;
    }
    if (!m_loading) {
        m_loading = true;
        emit loadingChanged();
    }
    m_ticket = recordings->listRecordings(m_serial, m_phone);
}

void RecordingListModel::adopt(int ticket, QVariantList entries)
{
    if (ticket != m_ticket) {
        return;
    }
    beginResetModel();
    m_entries = std::move(entries);
    endResetModel();
    if (m_loading) {
        m_loading = false;
        emit loadingChanged();
    }
    emit countChanged();
}

int RecordingListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant RecordingListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_entries.size())) {
        return {};
    }
    const QVariantMap entry = m_entries[index.row()].toMap();
    switch (role) {
    case FolderRole:
        return entry.value(QStringLiteral("folder"));
    case NameRole:
        return entry.value(QStringLiteral("name"));
    case WhenRole:
        return entry.value(QStringLiteral("when"));
    case DurationRole:
        return entry.value(QStringLiteral("duration"));
    case SizeRole:
        return entry.value(QStringLiteral("size"));
    case OperationsRole:
        return entry.value(QStringLiteral("operations"));
    case ProfileIdRole:
        return entry.value(QStringLiteral("profileId"));
    case ProfileNameRole:
        return entry.value(QStringLiteral("profileName"));
    case ThumbnailRole:
        return entry.value(QStringLiteral("thumbnail"));
    case ThumbnailAspectRole:
        return entry.value(QStringLiteral("thumbnailAspect"));
    case BrokenRole:
        return entry.value(QStringLiteral("broken"));
    case ReasonRole:
        return entry.value(QStringLiteral("reason"));
    case VideoRole:
        return entry.value(QStringLiteral("video"));
    case TruncatedRole:
        return entry.value(QStringLiteral("truncated"));
    case NoteRole:
        return entry.value(QStringLiteral("note"));
    case SerialRole:
        return entry.value(QStringLiteral("serial"));
    default:
        return {};
    }
}

QHash<int, QByteArray> RecordingListModel::roleNames() const
{
    return {{FolderRole, QByteArrayLiteral("folder")},       {NameRole, QByteArrayLiteral("name")},
            {WhenRole, QByteArrayLiteral("when")},           {DurationRole, QByteArrayLiteral("duration")},
            {SizeRole, QByteArrayLiteral("size")},           {OperationsRole, QByteArrayLiteral("operations")},
            {ProfileIdRole, QByteArrayLiteral("profileId")}, {ProfileNameRole, QByteArrayLiteral("profileName")},
            {ThumbnailRole, QByteArrayLiteral("thumbnail")}, {ThumbnailAspectRole, QByteArrayLiteral("thumbnailAspect")},
            {BrokenRole, QByteArrayLiteral("broken")},       {ReasonRole, QByteArrayLiteral("reason")},
            {VideoRole, QByteArrayLiteral("video")},         {TruncatedRole, QByteArrayLiteral("truncated")},
            {NoteRole, QByteArrayLiteral("note")},           {SerialRole, QByteArrayLiteral("serial")}};
}

}