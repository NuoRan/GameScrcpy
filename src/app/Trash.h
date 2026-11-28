#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <filesystem>
#include <functional>
#include <system_error>
#include <vector>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

class UndoActions;

struct TrashEntry {
    QString id;
    QString kind;
    QString name;
    QString owner;
    QString originalPath;
    QDateTime deletedAt;
    QJsonObject extra;
};

class TrashModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        KindRole,
        NameRole,
        OwnerRole,
        DeletedAtRole,
        OriginalPathRole
    };

    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void reset(std::vector<TrashEntry> entries);
    [[nodiscard]] const std::vector<TrashEntry>& all() const noexcept { return m_entries; }

private:
    std::vector<TrashEntry> m_entries;
};

struct TrashPut {
    QString id;
    QString problem;
    QString detail;

    [[nodiscard]] bool ok() const noexcept { return problem.isEmpty(); }
};

struct TrashRestore {
    QString problem;
    QStringList left;
    QString path;

    [[nodiscard]] bool ok() const noexcept { return problem.isEmpty(); }
};

class Trash final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QAbstractItemModel* items READ items CONSTANT FINAL)
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)
    Q_PROPERTY(int keepDays READ keepDays NOTIFY keepDaysChanged FINAL)
    Q_PROPERTY(QString lastProblem READ lastProblem NOTIFY lastProblemChanged FINAL)
    Q_PROPERTY(QString lastProblemDetail READ lastProblemDetail NOTIFY lastProblemChanged FINAL)

public:
    static constexpr int kDefaultKeepDays = 30;

    using Mover = std::function<bool(const std::filesystem::path& from, const std::filesystem::path& to,
                                     std::error_code& error)>;

    explicit Trash(std::filesystem::path root, int keepDays = kDefaultKeepDays, UndoActions* undo = nullptr,
                   QObject* parent = nullptr);
    ~Trash() override;
    Trash(const Trash&) = delete;
    Trash& operator=(const Trash&) = delete;

    static Trash* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static Trash* instance() noexcept { return s_instance; }

    [[nodiscard]] QAbstractItemModel* items() { return &m_model; }
    [[nodiscard]] int count() const;
    [[nodiscard]] int keepDays() const noexcept { return m_keepDays; }
    [[nodiscard]] QString lastProblem() const { return m_lastProblem; }
    [[nodiscard]] QString lastProblemDetail() const { return m_lastProblemDetail; }
    [[nodiscard]] QString root() const;
    [[nodiscard]] const std::vector<TrashEntry>& entries() const noexcept { return m_model.all(); }

    void setKeepDays(int days);
    void setMover(Mover mover);
    TrashPut keep(const QString& path, const QString& kind, const QString& name, const QString& owner);
    TrashPut keep(const QString& path, const QString& kind, const QString& name, const QString& owner,
                  const QJsonObject& extra, bool withUndo, const QVariantMap& alsoMove = {});
    Q_INVOKABLE QString restore(const QString& id);
    [[nodiscard]] TrashRestore restoreTraced(const QString& id);
    Q_INVOKABLE QVariantMap extraOf(const QString& id) const;
    Q_INVOKABLE QString empty();
    Q_INVOKABLE void reload();
    Q_INVOKABLE int purge();

signals:
    void changed();
    void keepDaysChanged();
    void lastProblemChanged();
    void restored(const QString& path);

private:
    [[nodiscard]] const TrashEntry* find(const QString& id) const;
    [[nodiscard]] std::filesystem::path folderOf(const QString& id) const;
    [[nodiscard]] bool move(const std::filesystem::path& from, const std::filesystem::path& to,
                            std::error_code& error) const;
    [[nodiscard]] bool readEntry(const std::filesystem::path& folder, TrashEntry& entry) const;
    [[nodiscard]] UndoActions* undoService() const;
    void setLastProblem(QString text, QString detail = {});

    static inline Trash* s_instance = nullptr;

    std::filesystem::path m_root;
    int m_keepDays = kDefaultKeepDays;
    int m_lastSerial = 0;
    QString m_lastProblem;
    QString m_lastProblemDetail;
    UndoActions* m_undo = nullptr;
    Mover m_mover;
    TrashModel m_model;
};

[[nodiscard]] QString freeNeighbour(const QString& path);

}
