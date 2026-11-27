#include "AiDrafts.h"

#include "AiAssistant.h"
#include "AiChange.h"

#include <QCoreApplication>
#include <QVariantMap>

#include <algorithm>
#include <utility>

namespace gs::app {

using namespace Qt::StringLiterals;

namespace {

QString undoGone()
{
    return QCoreApplication::translate("AiDrafts", "This change can no longer be undone.");
}

}

QVariantMap AiDraftStore::changePreview(const QString& target) const
{
    const std::optional<AiDraftSnapshot> found = snapshot(target);
    if (!found) {
        return {};
    }
    return aiChangePreview(found->target, found->name, found->beforeProfile, found->afterProfile, found->files);
}

QString AiDraftStore::keep(const AiDraftSnapshot& snapshot, const QVariantMap& preview)
{
    while (m_kept.size() >= kMostKeptChanges && !m_order.empty()) {
        m_kept.erase(m_order.front());
        m_order.erase(m_order.begin());
    }
    const QString id = QString::number(++m_lastId);
    m_kept.insert_or_assign(id, Kept{.snapshot = snapshot, .preview = preview});
    m_order.push_back(id);
    return id;
}

QVariantMap AiDraftStore::rememberChange(const AiDraftSnapshot& snapshot)
{
    QVariantMap preview =
        aiChangePreview(snapshot.target, snapshot.name, snapshot.beforeProfile, snapshot.afterProfile, snapshot.files);
    const QString id = keep(snapshot, preview);
    preview.insert(u"undo"_s, id);
    preview.insert(u"applied"_s, true);
    m_lastChange = preview;
    emit lastChangeChanged();
    return preview;
}

QString AiDraftStore::undoChange(const QString& undoId)
{
    const auto found = m_kept.find(undoId);
    if (found == m_kept.end()) {
        return undoGone();
    }
    const AiDraftSnapshot before = found->second.snapshot;
    if (before.undo.empty()) {
        const QString nothing = draftRestore(before.undo);
        qInfo("ai draft %s: the change has nothing to put back", qUtf8Printable(before.target));
        m_kept.erase(found);
        std::erase(m_order, undoId);
        if (m_lastChange.value(u"undo"_s).toString() == undoId) {
            m_lastChange.clear();
            emit lastChangeChanged();
        }
        emit changed();
        return nothing;
    }
    QString problem;
    const bool restored = restore(before, problem);
    if (!restored) {
        qInfo("ai draft %s: the change could not be undone", qUtf8Printable(before.target));
        return problem.isEmpty() ? QCoreApplication::translate("AiDrafts", "This change could not be undone.")
                                 : problem;
    }
    qInfo("ai draft %s: the change was undone", qUtf8Printable(before.target));
    m_kept.erase(found);
    std::erase(m_order, undoId);
    if (m_lastChange.value(u"undo"_s).toString() == undoId) {
        m_lastChange.clear();
        emit lastChangeChanged();
    }
    emit changed();
    return {};
}

QString AiDraftStore::undoLatestChange(const QString& target)
{
    for (auto at = m_order.rbegin(); at != m_order.rend(); ++at) {
        const auto found = m_kept.find(*at);
        if (found != m_kept.end() && found->second.snapshot.target == target) {
            return undoChange(*at);
        }
    }
    return undoGone();
}

bool AiDraftStore::canUndoLatestChange(const QString& target) const
{
    return std::ranges::any_of(m_order, [this, &target](const QString& id) {
        const auto found = m_kept.find(id);
        return found != m_kept.end() && found->second.snapshot.target == target;
    });
}

bool AiDraftStore::canUndoChange(const QString& undoId) const
{
    return m_kept.contains(undoId);
}

void AiDraftStore::clearLastChange()
{
    if (m_lastChange.isEmpty()) {
        return;
    }
    m_lastChange.clear();
    emit lastChangeChanged();
}

AiDrafts::AiDrafts(QObject* parent)
    : QObject(parent)
{
    if (AiAssistant* assistant = AiAssistant::instance()) {
        attach(&assistant->drafts());
    }
}

AiDrafts::AiDrafts(AiDraftStore& store, QObject* parent)
    : QObject(parent)
{
    attach(&store);
}

QString AiDrafts::fileDiff(const QString& target, const QString& path) const
{
    return m_store != nullptr ? m_store->fileDiff(target, path) : QString();
}

QString AiDrafts::apply(const QString& target)
{
    const QString failed = QCoreApplication::translate("AiDrafts", "The draft could not be applied.");
    if (m_store == nullptr) {
        return failed;
    }
    std::optional<AiDraftSnapshot> before = m_store->snapshot(target);
    QString problem;
    DraftUndo undo;
    const bool applied = m_store->apply(target, problem, &undo);
    refresh();
    if (applied) {
        if (before && !undo.empty()) {
            before->undo = std::move(undo);
            static_cast<void>(m_store->rememberChange(*before));
        }
        qInfo("ai draft %s: applied by the user", qUtf8Printable(target));
        return {};
    }
    qInfo("ai draft %s: not applied", qUtf8Printable(target));
    return problem.isEmpty() ? failed : problem;
}

void AiDrafts::discard(const QString& target)
{
    if (m_store == nullptr) {
        return;
    }
    m_store->discard(target);
    qInfo("ai draft %s: discarded by the user", qUtf8Printable(target));
    refresh();
}

void AiDrafts::refresh()
{
    QVariantList next;
    if (m_store != nullptr) {
        for (const QString& target : m_store->targets()) {
            QVariantList files;
            int added = 0;
            int removed = 0;
            int conflicts = 0;
            for (const AiDraftFile& file : m_store->diff(target)) {
                files.append(QVariantMap{{u"path"_s, file.path},
                                         {u"state"_s, file.state},
                                         {u"added"_s, file.added},
                                         {u"removed"_s, file.removed},
                                         {u"conflict"_s, file.conflict}});
                added += file.added;
                removed += file.removed;
                conflicts += file.conflict ? 1 : 0;
            }
            if (files.isEmpty()) {
                continue;
            }
            const qsizetype colon = target.indexOf(u':');
            next.append(QVariantMap{{u"target"_s, target},
                                    {u"kind"_s, colon > 0 ? target.left(colon) : QString()},
                                    {u"id"_s, colon > 0 ? target.mid(colon + 1) : target},
                                    {u"files"_s, files},
                                    {u"added"_s, added},
                                    {u"removed"_s, removed},
                                    {u"conflicts"_s, conflicts}});
        }
    }
    if (next != m_drafts) {
        m_drafts = std::move(next);
        emit draftsChanged();
    }
}

QVariantMap AiDrafts::changePreview(const QString& target) const
{
    return m_store != nullptr ? m_store->changePreview(target) : QVariantMap();
}

QVariantMap AiDrafts::lastChange() const
{
    return m_store != nullptr ? m_store->lastChange() : QVariantMap();
}

QString AiDrafts::undoChange(const QString& undoId)
{
    if (m_store == nullptr) {
        return undoGone();
    }
    const QString problem = m_store->undoChange(undoId);
    refresh();
    return problem;
}

bool AiDrafts::canUndoChange(const QString& undoId) const
{
    return m_store != nullptr && m_store->canUndoChange(undoId);
}

QString AiDrafts::undoLatestChange(const QString& target)
{
    if (m_store == nullptr) {
        return undoGone();
    }
    const QString problem = m_store->undoLatestChange(target);
    refresh();
    return problem;
}

bool AiDrafts::canUndoLatestChange(const QString& target) const
{
    return m_store != nullptr && m_store->canUndoLatestChange(target);
}

void AiDrafts::clearLastChange()
{
    if (m_store != nullptr) {
        m_store->clearLastChange();
    }
}

void AiDrafts::attach(AiDraftStore* store)
{
    m_store = store;
    connect(store, &AiDraftStore::changed, this, &AiDrafts::refresh);
    connect(store, &AiDraftStore::lastChangeChanged, this, &AiDrafts::lastChangeChanged);
    refresh();
}

}