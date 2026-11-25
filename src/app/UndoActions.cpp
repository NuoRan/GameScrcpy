#include "UndoActions.h"

#include <QJSEngine>
#include <QQmlEngine>

#include <algorithm>
#include <utility>

namespace gs::app {

UndoActions::UndoActions(QObject* parent) : QObject(parent)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
}

UndoActions::~UndoActions()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

UndoActions* UndoActions::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QVariantMap UndoActions::mapOf(const Entry& entry)
{
    return QVariantMap{{QStringLiteral("id"), entry.id},
                       {QStringLiteral("kind"), entry.kind},
                       {QStringLiteral("text"), entry.text}};
}

QString UndoActions::record(const QString& kind, const QString& text, std::function<QString()> undo)
{
    Entry entry{.id = QStringLiteral("undo-%1").arg(++m_lastId),
                .kind = kind,
                .text = text,
                .undo = std::move(undo)};
    const QString id = entry.id;
    m_entries.push_back(std::move(entry));
    if (m_entries.size() > static_cast<std::size_t>(kMostKept)) {
        m_entries.erase(m_entries.begin());
    }
    emit latestChanged();
    return id;
}

QVariantMap UndoActions::latest() const
{
    return m_entries.empty() ? QVariantMap{} : mapOf(m_entries.back());
}

QString UndoActions::undo(const QString& id)
{
    const auto found = std::ranges::find(m_entries, id, &Entry::id);
    if (found == m_entries.end()) {
        return QStringLiteral("undo.unknown");
    }
    Entry entry = std::move(*found);
    m_entries.erase(found);
    const QString problem = entry.undo ? entry.undo() : QString{};
    emit latestChanged();
    emit undone(id, problem);
    return problem;
}

void UndoActions::dismiss(const QString& id)
{
    const auto found = std::ranges::find(m_entries, id, &Entry::id);
    if (found != m_entries.end()) {
        m_entries.erase(found);
        emit latestChanged();
    }
}

}