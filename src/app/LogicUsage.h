#pragma once

#include <gs/bp/Usage.h>

#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <memory>
#include <vector>

namespace gs::app {

class UsageRowsModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role { FileRole = Qt::UserRole + 1, FileNameRole, PageRole, PageTitleRole, NodeRole, TitleRole, DetailRole,
                HereRole };

    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void reset(std::vector<bp::UsagePlace> places, QString here);
    void setHere(QString here);

private:
    std::vector<bp::UsagePlace> m_places;
    QString m_here;
};

class LogicUsage final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The usage index belongs to a profile and is read from its logic workbench")
    Q_PROPERTY(bool ready READ ready NOTIFY changed FINAL)
    Q_PROPERTY(int indexedFiles READ indexedFiles NOTIFY changed FINAL)
    Q_PROPERTY(QString key READ key NOTIFY found FINAL)
    Q_PROPERTY(int count READ count NOTIFY found FINAL)
    Q_PROPERTY(int fileCount READ fileCount NOTIFY found FINAL)
    Q_PROPERTY(QAbstractItemModel* rows READ rows CONSTANT FINAL)

public:
    explicit LogicUsage(QString folder, QObject* parent = nullptr);
    ~LogicUsage() override;
    LogicUsage(const LogicUsage&) = delete;
    LogicUsage& operator=(const LogicUsage&) = delete;

    [[nodiscard]] bool ready() const noexcept { return m_index != nullptr; }
    [[nodiscard]] int indexedFiles() const noexcept;
    [[nodiscard]] QString key() const { return m_key; }
    [[nodiscard]] int count() const { return m_count; }
    [[nodiscard]] int fileCount() const { return m_fileCount; }
    [[nodiscard]] QAbstractItemModel* rows() { return &m_rows; }
    [[nodiscard]] const std::shared_ptr<const bp::UsageIndex>& index() const noexcept { return m_index; }

    void setTexts(std::function<QVariantMap()> texts);
    void setCurrentFile(QString path);
    Q_INVOKABLE void refresh();

    Q_INVOKABLE QString codeKey(const QString& file, const QString& name) const;
    Q_INVOKABLE QString typeKey(const QString& file, const QString& type) const;
    Q_INVOKABLE QString resourceKey(const QString& kind, const QString& name) const;
    Q_INVOKABLE void find(const QString& key);
    Q_INVOKABLE QVariantList exportsIn(const QString& file) const;
    Q_INVOKABLE QVariantList resources() const;

signals:
    void changed();
    void found();

private:
    struct ScanResult {
        bp::UsageScan scan;
        std::shared_ptr<const bp::UsageIndex> index;
    };

    void startScan();
    void scanDone();

    QString m_folder;
    QString m_current;
    std::shared_ptr<bp::UsageIndex> m_worker;
    std::shared_ptr<const bp::UsageIndex> m_index;
    QFutureWatcher<ScanResult> m_watch;
    std::function<QVariantMap()> m_texts;
    UsageRowsModel m_rows;
    QString m_key;
    int m_count = 0;
    int m_fileCount = 0;
    bool m_scanning = false;
    bool m_wanted = false;
};

}