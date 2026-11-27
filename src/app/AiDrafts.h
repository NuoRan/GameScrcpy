#pragma once

#include "DraftUndo.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <map>
#include <optional>
#include <vector>

namespace gs::app {

struct AiDraftFile {
    QString path;
    QString state;
    int added = 0;
    int removed = 0;
    bool conflict = false;
};

struct AiDraftSnapshot {
    QString target;
    QString name;
    QString beforeProfile;
    QString afterProfile;
    std::map<QString, QString> before;
    std::vector<AiDraftFile> files;
    DraftUndo undo;
};

class AiDraftStore : public QObject
{
    Q_OBJECT

public:
    static constexpr std::size_t kMostKeptChanges = 32;

    using QObject::QObject;

    [[nodiscard]] virtual QStringList targets() const = 0;
    [[nodiscard]] virtual std::vector<AiDraftFile> diff(const QString& target) const = 0;
    [[nodiscard]] virtual QString fileDiff(const QString& target, const QString& path) const = 0;
    virtual bool apply(const QString& target, QString& problem) = 0;
    virtual bool apply(const QString& target, QString& problem, DraftUndo* undo)
    {
        static_cast<void>(undo);
        return apply(target, problem);
    }
    virtual void discard(const QString& target) = 0;

    [[nodiscard]] virtual std::optional<AiDraftSnapshot> snapshot(const QString& target) const
    {
        static_cast<void>(target);
        return std::nullopt;
    }

    virtual bool restore(const AiDraftSnapshot& snapshot, QString& problem)
    {
        problem = draftRestore(snapshot.undo);
        return problem.isEmpty();
    }

    [[nodiscard]] virtual std::optional<DraftUndo> appliedUndo(const QString& target)
    {
        static_cast<void>(target);
        return std::nullopt;
    }

    [[nodiscard]] QVariantMap changePreview(const QString& target) const;
    [[nodiscard]] QVariantMap rememberChange(const AiDraftSnapshot& snapshot);
    [[nodiscard]] QVariantMap lastChange() const { return m_lastChange; }
    [[nodiscard]] QString undoChange(const QString& undoId);
    [[nodiscard]] QString undoLatestChange(const QString& target);
    [[nodiscard]] bool canUndoChange(const QString& undoId) const;
    [[nodiscard]] bool canUndoLatestChange(const QString& target) const;
    void clearLastChange();

signals:
    void changed();
    void lastChangeChanged();

private:
    struct Kept {
        AiDraftSnapshot snapshot;
        QVariantMap preview;
    };

    [[nodiscard]] QString keep(const AiDraftSnapshot& snapshot, const QVariantMap& preview);

    std::map<QString, Kept> m_kept;
    std::vector<QString> m_order;
    QVariantMap m_lastChange;
    quint64 m_lastId = 0;
};

class AiDrafts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantList drafts READ drafts NOTIFY draftsChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY draftsChanged FINAL)
    Q_PROPERTY(QVariantMap lastChange READ lastChange NOTIFY lastChangeChanged FINAL)

public:
    explicit AiDrafts(QObject* parent = nullptr);
    explicit AiDrafts(AiDraftStore& store, QObject* parent = nullptr);

    [[nodiscard]] QVariantList drafts() const { return m_drafts; }
    [[nodiscard]] int count() const { return static_cast<int>(m_drafts.size()); }
    [[nodiscard]] QVariantMap lastChange() const;

    Q_INVOKABLE QString fileDiff(const QString& target, const QString& path) const;
    Q_INVOKABLE QString apply(const QString& target);
    Q_INVOKABLE void discard(const QString& target);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantMap changePreview(const QString& target) const;
    Q_INVOKABLE QString undoChange(const QString& undoId);
    Q_INVOKABLE QString undoLatestChange(const QString& target);
    Q_INVOKABLE bool canUndoChange(const QString& undoId) const;
    Q_INVOKABLE bool canUndoLatestChange(const QString& target) const;
    Q_INVOKABLE void clearLastChange();

signals:
    void draftsChanged();
    void lastChangeChanged();

private:
    void attach(AiDraftStore* store);

    QPointer<AiDraftStore> m_store;
    QVariantList m_drafts;
};

}