#include "FrostSource.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace {

std::vector<FrostSource*>& allSources()
{
    static std::vector<FrostSource*> sources;
    return sources;
}

std::vector<FrostSources*>& allReaders()
{
    static std::vector<FrostSources*> readers;
    return readers;
}

void announce()
{
    std::vector<QPointer<FrostSources>> readers;
    readers.reserve(allReaders().size());
    for (FrostSources* reader : allReaders()) {
        readers.emplace_back(reader);
    }
    for (const QPointer<FrostSources>& reader : readers) {
        if (reader != nullptr) {
            reader->refresh();
        }
    }
}

using PaintPath = std::vector<std::pair<qreal, qsizetype>>;

PaintPath paintPathOf(QQuickItem* item)
{
    PaintPath path;
    for (QQuickItem* at = item; at->parentItem() != nullptr; at = at->parentItem()) {
        path.emplace_back(at->z(), at->parentItem()->childItems().indexOf(at));
    }
    std::reverse(path.begin(), path.end());
    return path;
}

void dropLinks(QList<QMetaObject::Connection>& links)
{
    for (const QMetaObject::Connection& link : std::as_const(links)) {
        QObject::disconnect(link);
    }
    links.clear();
}

}

FrostSource::FrostSource(QObject* parent) : QObject(parent)
{
    allSources().push_back(this);
}

FrostSource::~FrostSource()
{
    dropLinks(m_links);
    std::erase(allSources(), this);
    if (m_window != nullptr) {
        m_window = nullptr;
        announce();
    }
}

void FrostSource::setItem(QQuickItem* item)
{
    if (item == m_item) {
        return;
    }
    m_item = item;
    emit itemChanged();
    rewatch();
}

void FrostSource::rewatch()
{
    dropLinks(m_links);
    if (m_item != nullptr) {
        m_links << connect(m_item, &QQuickItem::windowChanged, this, &FrostSource::follow);
        m_links << connect(m_item, &QQuickItem::visibleChanged, this, &FrostSource::follow);
        m_links << connect(m_item, &QObject::destroyed, this, [this] {
            emit itemChanged();
            rewatch();
        });
        for (QQuickItem* at = m_item; at != nullptr; at = at->parentItem()) {
            m_links << connect(at, &QQuickItem::zChanged, this, [] { announce(); });
            m_links << connect(at, &QQuickItem::parentChanged, this, &FrostSource::rewatch);
            if (QQuickItem* const above = at->parentItem(); above != nullptr) {
                m_links << connect(above, &QQuickItem::childrenChanged, this, [] { announce(); });
            }
        }
    }
    m_window = m_item != nullptr && m_item->isVisible() ? m_item->window() : nullptr;
    announce();
}

void FrostSource::follow()
{
    QQuickWindow* const next = m_item != nullptr && m_item->isVisible() ? m_item->window() : nullptr;
    if (next == m_window) {
        return;
    }
    m_window = next;
    announce();
}

FrostSources::FrostSources(QObject* parent) : QObject(parent)
{
    allReaders().push_back(this);
}

FrostSources::~FrostSources()
{
    dropLinks(m_links);
    std::erase(allReaders(), this);
}

void FrostSources::setItem(QQuickItem* item)
{
    if (item == m_item) {
        return;
    }
    m_item = item;
    emit itemChanged();
    rewatch();
}

void FrostSources::rewatch()
{
    dropLinks(m_links);
    if (m_item != nullptr) {
        m_links << connect(m_item, &QQuickItem::windowChanged, this, &FrostSources::follow);
        m_links << connect(m_item, &QObject::destroyed, this, [this] {
            emit itemChanged();
            rewatch();
        });
        for (QQuickItem* at = m_item; at != nullptr; at = at->parentItem()) {
            m_links << connect(at, &QQuickItem::zChanged, this, &FrostSources::refresh);
            m_links << connect(at, &QQuickItem::parentChanged, this, &FrostSources::rewatch);
            if (QQuickItem* const above = at->parentItem(); above != nullptr) {
                m_links << connect(above, &QQuickItem::childrenChanged, this, &FrostSources::refresh);
            }
        }
    }
    m_window = m_item != nullptr ? m_item->window() : nullptr;
    refresh();
}

void FrostSources::follow()
{
    m_window = m_item != nullptr ? m_item->window() : nullptr;
    refresh();
}

void FrostSources::refresh()
{
    if ((m_item != nullptr ? m_item->window() : nullptr) != m_window) {
        return;
    }
    QQuickWindow* const window = m_window;
    std::vector<std::pair<PaintPath, QQuickItem*>> shown;
    if (window != nullptr) {
        const PaintPath reader = paintPathOf(m_item);
        const std::vector<QPointer<FrostSource>> sources(allSources().begin(), allSources().end());
        for (const QPointer<FrostSource>& source : sources) {
            if (source == nullptr) {
                continue;
            }
            QQuickItem* const behind = source->item();
            if (source->shownIn() != window || behind == nullptr || behind == m_item || behind->isAncestorOf(m_item)) {
                continue;
            }
            PaintPath path = paintPathOf(behind);
            if (path < reader) {
                shown.emplace_back(std::move(path), behind);
            }
        }
    }
    std::stable_sort(shown.begin(), shown.end(),
                     [](const auto& lower, const auto& upper) { return lower.first < upper.first; });
    QList<QObject*> next;
    next.reserve(static_cast<qsizetype>(shown.size()));
    for (const auto& entry : shown) {
        next << entry.second;
    }
    if (next != m_items) {
        m_items = next;
        emit itemsChanged();
    }
}
