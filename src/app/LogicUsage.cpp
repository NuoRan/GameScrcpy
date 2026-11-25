#include "LogicUsage.h"

#include "BlueprintApi.h"

#include <gs/bp/Api.h>

#include <QDir>
#include <QFuture>
#include <QtConcurrent>

#include <algorithm>

namespace gs::app {

namespace {

QString qs(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::string utf8(const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

std::filesystem::path toPath(const QString& text)
{
    return std::filesystem::path(text.toStdWString());
}

}

int UsageRowsModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_places.size());
}

QVariant UsageRowsModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_places.size())) {
        return {};
    }
    const bp::UsagePlace& place = m_places[static_cast<std::size_t>(index.row())];
    switch (role) {
    case FileRole:
        return qs(place.file);
    case FileNameRole:
        return qs(place.file).section(u'/', -1);
    case PageRole:
        return qs(place.page);
    case PageTitleRole:
        return qs(place.pageTitle);
    case NodeRole:
        return qs(place.node);
    case TitleRole:
        return qs(place.title);
    case DetailRole:
        return qs(place.detail);
    case HereRole:
        return place.file == m_here;
    default:
        return {};
    }
}

QHash<int, QByteArray> UsageRowsModel::roleNames() const
{
    return {{FileRole, "file"},       {FileNameRole, "fileName"}, {PageRole, "page"},
            {PageTitleRole, "pageTitle"}, {NodeRole, "node"},   {TitleRole, "title"},
            {DetailRole, "detail"},    {HereRole, "here"}};
}

void UsageRowsModel::reset(std::vector<bp::UsagePlace> places, QString here)
{
    beginResetModel();
    m_places = std::move(places);
    m_here = std::move(here);
    endResetModel();
}

void UsageRowsModel::setHere(QString here)
{
    if (here == m_here) {
        return;
    }
    m_here = std::move(here);
    if (!m_places.empty()) {
        emit dataChanged(index(0, 0), index(static_cast<int>(m_places.size()) - 1, 0), {HereRole});
    }
}

LogicUsage::LogicUsage(QString folder, QObject* parent)
    : QObject(parent), m_folder(QDir::cleanPath(QDir::fromNativeSeparators(std::move(folder)))), m_rows(this)
{
    connect(&m_watch, &QFutureWatcherBase::finished, this, &LogicUsage::scanDone);
}

LogicUsage::~LogicUsage() = default;

int LogicUsage::indexedFiles() const noexcept
{
    return m_index != nullptr ? static_cast<int>(m_index->size()) : 0;
}

void LogicUsage::setTexts(std::function<QVariantMap()> texts)
{
    m_texts = std::move(texts);
}

QString LogicUsage::codeKey(const QString& file, const QString& name) const
{
    return qs(bp::codeUseKey(utf8(file), utf8(name)));
}

QString LogicUsage::typeKey(const QString& file, const QString& type) const
{
    if (type.startsWith(u"struct:")) {
        return qs(bp::structUseKey(utf8(file), utf8(type.mid(7))));
    }
    if (type.startsWith(u"enum:")) {
        return qs(bp::enumUseKey(utf8(file), utf8(type.mid(5))));
    }
    return {};
}

QString LogicUsage::resourceKey(const QString& kind, const QString& name) const
{
    return qs(bp::resourceUseKey(utf8(kind), utf8(name)));
}

QVariantList LogicUsage::exportsIn(const QString& file) const
{
    QVariantList list;
    if (m_index == nullptr) {
        return list;
    }
    for (const bp::CodeExport& entry : m_index->exportsOf(utf8(file))) {
        list.append(QVariantMap{{QStringLiteral("name"), qs(entry.name)},
                                {QStringLiteral("line"), entry.line},
                                {QStringLiteral("dispatcher"), entry.dispatcher}});
    }
    return list;
}

QVariantList LogicUsage::resources() const
{
    QVariantList list;
    if (m_index == nullptr) {
        return list;
    }
    const bp::ResourceNames& names = m_index->resources();
    const auto add = [&list](QString kind, const std::vector<std::string>& items) {
        for (const std::string& name : items) {
            list.append(QVariantMap{{QStringLiteral("kind"), std::move(kind)},
                                    {QStringLiteral("name"), qs(name)}});
        }
    };
    add(QStringLiteral("template"), names.templates);
    add(QStringLiteral("region"), names.regions);
    add(QStringLiteral("point"), names.points);
    add(QStringLiteral("path"), names.paths);
    add(QStringLiteral("color"), names.colors);
    return list;
}

void LogicUsage::find(const QString& key)
{
    m_key = key;
    if (m_key.isEmpty() || m_index == nullptr) {
        m_count = 0;
        m_fileCount = 0;
        m_rows.reset({}, m_current);
        emit found();
        return;
    }
    const bp::UsageAnswer answer = m_index->usesOf(utf8(m_key));
    m_count = static_cast<int>(answer.places.size());
    m_fileCount = answer.files;
    std::vector<bp::UsagePlace> places = answer.places;
    std::ranges::sort(places, [](const bp::UsagePlace& left, const bp::UsagePlace& right) {
        if (left.file != right.file) {
            return left.file < right.file;
        }
        if (left.page != right.page) {
            return left.page < right.page;
        }
        return left.title < right.title;
    });
    m_rows.reset(std::move(places), m_current);
    emit found();
}

void LogicUsage::setCurrentFile(QString path)
{
    QString clean = QDir::cleanPath(QDir::fromNativeSeparators(std::move(path)));
    const QString root = m_folder + u'/';
    if (clean.startsWith(root, Qt::CaseInsensitive)) {
        clean = clean.mid(root.size());
    }
    if (clean == m_current) {
        return;
    }
    m_current = std::move(clean);
    m_rows.setHere(m_current);
}

void LogicUsage::refresh()
{
    if (m_scanning) {
        m_wanted = true;
        return;
    }
    startScan();
}

void LogicUsage::startScan()
{
    m_wanted = false;
    m_scanning = true;
    bp::OpenTexts open;
    if (m_texts) {
        const QVariantMap texts = m_texts();
        for (auto it = texts.cbegin(); it != texts.cend(); ++it) {
            const QString path = it.key();
            if (!path.endsWith(QStringLiteral(".gsbp")) && !path.endsWith(QStringLiteral(".ts"))
                && !path.endsWith(QStringLiteral(".js"))) {
                continue;
            }
            open.emplace(utf8(path), utf8(it.value().toString()));
        }
    }
    if (m_worker == nullptr) {
        m_worker = std::make_shared<bp::UsageIndex>(blueprintApi(), blueprintLabels());
    }
    std::shared_ptr<bp::UsageIndex> worker = m_worker;
    const std::filesystem::path folder = toPath(m_folder);
    m_watch.setFuture(QtConcurrent::run([worker, folder, open = std::move(open)] {
        ScanResult made;
        made.scan = worker->scan(folder, open);
        if (made.scan.rebuilt > 0 || made.scan.removed > 0) {
            made.index = worker->snapshot();
        }
        return made;
    }));
}

void LogicUsage::scanDone()
{
    const ScanResult made = m_watch.result();
    m_scanning = false;
    if (made.index != nullptr) {
        m_index = made.index;
        emit changed();
        if (!m_key.isEmpty()) {
            find(m_key);
        }
    }
    if (m_wanted) {
        startScan();
    }
}

}