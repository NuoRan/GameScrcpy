#include "FolderWatcher.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>

namespace gs::app {

namespace {

std::vector<FolderWatcher*>& live()
{
    static std::vector<FolderWatcher*> watchers;
    return watchers;
}

QString cleanOf(const QString& path)
{
    return path.isEmpty() ? QString() : QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

bool within(const QString& path, const QString& folder)
{
    return path.compare(folder, Qt::CaseInsensitive) == 0 ||
           (path.size() > folder.size() && path.startsWith(folder, Qt::CaseInsensitive) &&
            (folder.endsWith(u'/') || path.at(folder.size()) == u'/'));
}

}

FolderWatcher::FolderWatcher(QObject* parent) : QFileSystemWatcher(parent)
{
    live().push_back(this);
}

FolderWatcher::~FolderWatcher()
{
    std::erase(live(), this);
}

FolderWatcher::Release FolderWatcher::releaseInside(const QStringList& folders)
{
    Release release;
    QStringList roots;
    for (const QString& folder : folders) {
        if (const QString root = cleanOf(folder); !root.isEmpty()) {
            roots.append(root);
        }
    }
    if (roots.isEmpty()) {
        return release;
    }
    for (FolderWatcher* watcher : live()) {
        QStringList taken;
        for (const QString& path : watcher->files() + watcher->directories()) {
            const QString clean = cleanOf(path);
            if (std::ranges::any_of(roots, [&clean](const QString& root) { return within(clean, root); })) {
                taken.append(path);
            }
        }
        if (!taken.isEmpty()) {
            watcher->removePaths(taken);
            release.m_taken.emplace_back(watcher, std::move(taken));
        }
    }
    return release;
}

FolderWatcher::Release::~Release()
{
    for (auto& [watcher, paths] : m_taken) {
        if (watcher.isNull()) {
            continue;
        }
        QStringList still;
        for (const QString& path : paths) {
            if (QFileInfo::exists(path)) {
                still.append(path);
            }
        }
        if (!still.isEmpty()) {
            watcher->addPaths(still);
        }
    }
}

}
