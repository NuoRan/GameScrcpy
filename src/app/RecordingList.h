#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace gs::app {

class AppSettings;

class RecordingListModel final : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The device manager keeps the recordings of a phone")
    Q_PROPERTY(QString serial READ serial NOTIFY phoneChanged FINAL)
    Q_PROPERTY(QString phone READ phone NOTIFY phoneChanged FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY countChanged FINAL)

public:
    enum Role {
        FolderRole = Qt::UserRole + 1,
        NameRole,
        WhenRole,
        DurationRole,
        SizeRole,
        OperationsRole,
        ProfileIdRole,
        ProfileNameRole,
        ThumbnailRole,
        ThumbnailAspectRole,
        BrokenRole,
        ReasonRole,
        VideoRole,
        TruncatedRole,
        NoteRole,
        SerialRole,
    };

    explicit RecordingListModel(AppSettings* settings, QObject* parent = nullptr);
    RecordingListModel(const RecordingListModel&) = delete;
    RecordingListModel& operator=(const RecordingListModel&) = delete;

    [[nodiscard]] QString serial() const { return m_serial; }
    [[nodiscard]] QString phone() const { return m_phone; }
    [[nodiscard]] bool loading() const noexcept { return m_loading; }
    [[nodiscard]] int count() const;
    [[nodiscard]] QVariantList entries() const { return m_entries; }

    void setPhone(QString serial, QString phone);
    Q_INVOKABLE void refresh();

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

signals:
    void phoneChanged();
    void loadingChanged();
    void countChanged();

private:
    void adopt(int ticket, QVariantList entries);

    AppSettings* m_settings = nullptr;
    QString m_serial;
    QString m_phone;
    QVariantList m_entries;
    bool m_loading = false;
    int m_ticket = 0;
};

}