#include "Trash.h"

#include "ProblemText.h"
#include "UndoActions.h"

#include <gs/platform/AtomicFile.h>

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSEngine>
#include <QQmlEngine>
#include <QTimeZone>

#include <algorithm>
#include <chrono>
#include <functional>
#include <system_error>

namespace gs::app {

namespace {

constexpr const char* kInfoFile = "trash.json";
constexpr const char* kPayloadName = "item";
constexpr const char* kFormat = "gamescrcpy.trash";
constexpr int kFormatVersion = 1;

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

QString pathText(const std::filesystem::path& path)
{
    return QString::fromStdWString(path.wstring());
}

QString makeId(const QString& kind, const QDateTime& at, int serial)
{
    return QStringLiteral("%1-%2-%3").arg(kind, at.toString(QStringLiteral("yyyyMMdd-HHmmss")),
                                          QString::number(serial));
}

bool inside(const QString& path, const std::filesystem::path& folder)
{
    const QString root = QDir::cleanPath(QDir::fromNativeSeparators(pathText(folder)));
    const QString cleaned = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (cleaned.compare(root, Qt::CaseInsensitive) == 0) {
        return true;
    }
    return cleaned.startsWith(root.endsWith(u'/') ? root : root + u'/', Qt::CaseInsensitive);
}

bool moveAcrossVolumes(const std::filesystem::path& from, const std::filesystem::path& to,
                       std::error_code& error)
{
    std::filesystem::rename(from, to, error);
    if (!error) {
        return true;
    }
    if (error != std::errc::cross_device_link) {
        return false;
    }
    error.clear();
    std::filesystem::copy(from, to,
                          std::filesystem::copy_options::recursive | std::filesystem::copy_options::copy_symlinks,
                          error);
    if (error) {
        std::error_code cleanup;
        std::filesystem::remove_all(to, cleanup);
        return false;
    }
    std::error_code removed;
    std::filesystem::remove_all(from, removed);
    if (removed) {
        error = removed;
        return false;
    }
    return true;
}

}

QString freeNeighbour(const QString& path)
{
    const QFileInfo info(path);
    const QString folder = info.absolutePath();
    const QString base = info.fileName();
    for (int copy = 2; copy < 10'000; ++copy) {
        const QString candidate = QDir(folder).filePath(QStringLiteral("%1 (%2)").arg(base).arg(copy));
        if (!QFileInfo::exists(candidate)) {
            return candidate;
        }
    }
    return {};
}

void TrashModel::reset(std::vector<TrashEntry> entries)
{
    beginResetModel();
    m_entries = std::move(entries);
    endResetModel();
}

int TrashModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant TrashModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_entries.size())) {
        return {};
    }
    const TrashEntry& entry = m_entries[static_cast<std::size_t>(index.row())];
    switch (role) {
    case IdRole:
        return entry.id;
    case KindRole:
        return entry.kind;
    case NameRole:
        return entry.name;
    case OwnerRole:
        return entry.owner;
    case DeletedAtRole:
        return entry.deletedAt.toLocalTime();
    case OriginalPathRole:
        return QDir::toNativeSeparators(entry.originalPath);
    default:
        break;
    }
    return {};
}

QHash<int, QByteArray> TrashModel::roleNames() const
{
    return {{IdRole, "id"},       {KindRole, "kind"},           {NameRole, "name"},
            {OwnerRole, "owner"}, {DeletedAtRole, "deletedAt"}, {OriginalPathRole, "originalPath"}};
}

Trash::Trash(std::filesystem::path root, int keepDays, UndoActions* undo, QObject* parent)
    : QObject(parent), m_root(std::move(root)), m_keepDays(std::max(0, keepDays)), m_undo(undo)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
    std::error_code ignored;
    std::filesystem::create_directories(m_root, ignored);
    purge();
    reload();
}

Trash::~Trash()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

Trash* Trash::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString Trash::root() const
{
    return QDir::toNativeSeparators(pathText(m_root));
}

int Trash::count() const
{
    return static_cast<int>(m_model.all().size());
}

const TrashEntry* Trash::find(const QString& id) const
{
    const auto& entries = m_model.all();
    const auto found = std::ranges::find(entries, id, &TrashEntry::id);
    return found == entries.end() ? nullptr : &*found;
}

std::filesystem::path Trash::folderOf(const QString& id) const
{
    return m_root / toPath(id);
}

UndoActions* Trash::undoService() const
{
    return m_undo != nullptr ? m_undo : UndoActions::instance();
}

void Trash::setLastProblem(QString text)
{
    if (m_lastProblem == text) {
        return;
    }
    m_lastProblem = std::move(text);
    emit lastProblemChanged();
}

void Trash::setKeepDays(int days)
{
    const int kept = std::max(0, days);
    if (kept == m_keepDays) {
        return;
    }
    m_keepDays = kept;
    emit keepDaysChanged();
    purge();
}

TrashPut Trash::keep(const QString& path, const QString& kind, const QString& name,
                     const QString& owner)
{
    return keep(path, kind, name, owner, {}, true);
}

TrashPut Trash::keep(const QString& path, const QString& kind, const QString& name, const QString& owner,
                     const QJsonObject& extra, bool withUndo, const QVariantMap& alsoMove)
{
    TrashPut outcome;
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (clean.isEmpty() || !QFileInfo::exists(clean)) {
        outcome.problem = ProblemText::of("trash.item-missing", {name}).summary;
        setLastProblem(outcome.problem);
        return outcome;
    }
    const std::filesystem::path source = toPath(clean);
    if (inside(clean, m_root)) {
        outcome.problem = ProblemText::of("trash.item-in-trash").summary;
        setLastProblem(outcome.problem);
        return outcome;
    }
    QJsonObject also;
    for (auto each = alsoMove.constBegin(); each != alsoMove.constEnd(); ++each) {
        const QString other = QDir::cleanPath(QDir::fromNativeSeparators(each.value().toString()));
        if (other.isEmpty() || !QFileInfo::exists(other)) {
            continue;
        }
        if (inside(other, m_root)) {
            continue;
        }
        also.insert(each.key(), QDir::toNativeSeparators(other));
    }

    const QDateTime now = QDateTime::currentDateTimeUtc();
    QString id = makeId(kind, now, ++m_lastSerial);
    while (std::filesystem::exists(folderOf(id))) {
        id = makeId(kind, now, ++m_lastSerial);
    }
    const std::filesystem::path folder = folderOf(id);
    const std::filesystem::path payload = folder / toPath(QString::fromLatin1(kPayloadName));

    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        qWarning("could not make %s for %s: %s", qUtf8Printable(QDir::toNativeSeparators(pathText(folder))),
                 qUtf8Printable(name), error.message().c_str());
        outcome.problem = ProblemText::of("trash.move-failed", {name}).summary;
        setLastProblem(outcome.problem);
        return outcome;
    }
    if (!moveAcrossVolumes(source, payload, error)) {
        std::error_code cleanup;
        std::filesystem::remove_all(folder, cleanup);
        qWarning("could not move %s into the trash: %s", qUtf8Printable(QDir::toNativeSeparators(clean)),
                 error.message().c_str());
        outcome.problem = ProblemText::of("trash.move-failed", {name}).summary;
        setLastProblem(outcome.problem);
        return outcome;
    }
    const auto putBackAll = [&folder, &source, &payload, &also] {
        std::error_code ignored;
        moveAcrossVolumes(payload, source, ignored);
        for (auto each = also.begin(); each != also.end(); ++each) {
            const std::filesystem::path stored = folder / toPath(QStringLiteral("also-") + each.key());
            moveAcrossVolumes(stored, toPath(each.value().toString()), ignored);
        }
        std::filesystem::remove_all(folder, ignored);
    };
    for (auto each = also.begin(); each != also.end(); ++each) {
        const std::filesystem::path stored = folder / toPath(QStringLiteral("also-") + each.key());
        if (!moveAcrossVolumes(toPath(each.value().toString()), stored, error)) {
            qWarning("could not move %s into the trash: %s",
                     qUtf8Printable(each.value().toString()), error.message().c_str());
            putBackAll();
            outcome.problem = ProblemText::of("trash.move-failed", {name}).summary;
            setLastProblem(outcome.problem);
            return outcome;
        }
    }

    QJsonObject stored = extra;
    if (!also.isEmpty()) {
        stored.insert(QStringLiteral("also"), also);
    }
    const QJsonObject info{{QStringLiteral("format"), QString::fromLatin1(kFormat)},
                           {QStringLiteral("version"), kFormatVersion},
                           {QStringLiteral("kind"), kind},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("owner"), owner},
                           {QStringLiteral("path"), QDir::toNativeSeparators(clean)},
                           {QStringLiteral("extra"), stored},
                           {QStringLiteral("deletedAt"), now.toString(Qt::ISODateWithMs)}};
    const std::string bytes = QJsonDocument(info).toJson(QJsonDocument::Indented).toStdString();
    const std::error_code written =
        platform::writeFileAtomically(folder / toPath(QString::fromLatin1(kInfoFile)), bytes);
    if (written) {
        putBackAll();
        qWarning("could not write the note of %s in the trash: %s",
                 qUtf8Printable(QDir::toNativeSeparators(clean)), written.message().c_str());
        outcome.problem = ProblemText::of("trash.move-failed", {name}).summary;
        setLastProblem(outcome.problem);
        return outcome;
    }

    outcome.id = id;
    setLastProblem({});
    reload();

    if (UndoActions* undo = undoService(); withUndo && undo != nullptr) {
        const QString kept = id;
        undo->record(QStringLiteral("delete"), tr("Deleted “%1”").arg(name), [this, kept] {
            return restore(kept);
        });
    }
    return outcome;
}

QVariantMap Trash::extraOf(const QString& id) const
{
    const TrashEntry* entry = find(id);
    return entry != nullptr ? entry->extra.toVariantMap() : QVariantMap{};
}

QString Trash::restore(const QString& id)
{
    const TrashEntry* entry = find(id);
    if (entry == nullptr) {
        return ProblemText::of("trash.restore-gone").summary;
    }
    const std::filesystem::path payload = folderOf(id) / toPath(QString::fromLatin1(kPayloadName));
    if (!std::filesystem::exists(payload) || entry->originalPath.isEmpty()) {
        return ProblemText::of("trash.restore-gone").summary;
    }
    QString target = QDir::cleanPath(QDir::fromNativeSeparators(entry->originalPath));
    if (std::filesystem::exists(toPath(target))) {
        target = freeNeighbour(target);
    }
    if (target.isEmpty()) {
        return ProblemText::of("trash.restore-failed", {entry->name}).summary;
    }
    std::error_code error;
    std::filesystem::create_directories(toPath(target).parent_path(), error);
    error = {};
    if (!moveAcrossVolumes(payload, toPath(target), error)) {
        qWarning("could not put %s back: %s", qUtf8Printable(QDir::toNativeSeparators(target)),
                 error.message().c_str());
        return ProblemText::of("trash.restore-failed", {entry->name}).summary;
    }
    const QJsonObject also = entry->extra.value(QStringLiteral("also")).toObject();
    for (auto each = also.begin(); each != also.end(); ++each) {
        const std::filesystem::path stored = folderOf(id) / toPath(QStringLiteral("also-") + each.key());
        std::error_code back;
        if (!moveAcrossVolumes(stored, toPath(each.value().toString()), back)) {
            qWarning("could not put %s back: %s", qUtf8Printable(each.value().toString()),
                     back.message().c_str());
        }
    }
    std::error_code ignored;
    std::filesystem::remove_all(folderOf(id), ignored);
    reload();
    emit restored(target);
    return {};
}

QString Trash::empty()
{
    const auto& entries = m_model.all();
    if (entries.empty()) {
        return {};
    }
    QString failed;
    for (const TrashEntry& entry : entries) {
        std::error_code error;
        std::filesystem::remove_all(folderOf(entry.id), error);
        if (error && failed.isEmpty()) {
            failed = entry.name;
        }
    }
    reload();
    if (!failed.isEmpty()) {
        return ProblemText::of("trash.empty-failed").summary;
    }
    return {};
}

int Trash::purge()
{
    if (m_keepDays <= 0) {
        return 0;
    }
    const QDateTime cutoff = QDateTime::currentDateTimeUtc().addDays(-m_keepDays);
    int removed = 0;
    std::error_code error;
    for (std::filesystem::directory_iterator it(m_root, error);
         !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
        std::error_code kind;
        if (!it->is_directory(kind)) {
            continue;
        }
        TrashEntry entry;
        if (!readEntry(it->path(), entry) || !entry.deletedAt.isValid()) {
            continue;
        }
        if (entry.deletedAt < cutoff) {
            std::error_code gone;
            std::filesystem::remove_all(it->path(), gone);
            if (!gone) {
                ++removed;
            }
        }
    }
    if (removed > 0) {
        reload();
    }
    return removed;
}

bool Trash::readEntry(const std::filesystem::path& folder, TrashEntry& entry) const
{
    std::string bytes;
    const std::error_code error =
        platform::readFile(folder / toPath(QString::fromLatin1(kInfoFile)), 64 * 1024, bytes,
                           platform::WhenBusy::GiveUp);
    if (error) {
        return false;
    }
    const QJsonObject info =
        QJsonDocument::fromJson(QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size()))).object();
    if (info.value(QStringLiteral("format")).toString() != QString::fromLatin1(kFormat)) {
        return false;
    }
    entry.id = pathText(folder.filename());
    entry.kind = info.value(QStringLiteral("kind")).toString();
    entry.name = info.value(QStringLiteral("name")).toString();
    entry.owner = info.value(QStringLiteral("owner")).toString();
    entry.originalPath = info.value(QStringLiteral("path")).toString();
    entry.extra = info.value(QStringLiteral("extra")).toObject();
    entry.deletedAt = QDateTime::fromString(info.value(QStringLiteral("deletedAt")).toString(), Qt::ISODate);
    if (!entry.deletedAt.isValid()) {
        std::error_code ignored;
        const auto written = std::filesystem::last_write_time(folder, ignored);
        if (!ignored) {
            const auto since =
                std::chrono::duration_cast<std::chrono::seconds>(written.time_since_epoch()).count();
            entry.deletedAt = QDateTime::fromSecsSinceEpoch(since, QTimeZone::UTC);
        }
    }
    return !entry.kind.isEmpty();
}

void Trash::reload()
{
    std::vector<TrashEntry> entries;
    std::error_code error;
    for (std::filesystem::directory_iterator it(m_root, error);
         !error && it != std::filesystem::directory_iterator(); it.increment(error)) {
        std::error_code kind;
        if (!it->is_directory(kind)) {
            continue;
        }
        TrashEntry entry;
        if (readEntry(it->path(), entry)) {
            entries.push_back(std::move(entry));
        }
    }
    std::ranges::sort(entries, [](const TrashEntry& left, const TrashEntry& right) {
        if (left.deletedAt != right.deletedAt) {
            return left.deletedAt > right.deletedAt;
        }
        return left.id > right.id;
    });
    m_model.reset(std::move(entries));
    emit changed();
}

}