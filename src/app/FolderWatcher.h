#pragma once

#include <QFileSystemWatcher>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <utility>
#include <vector>

namespace gs::app {

class FolderWatcher final : public QFileSystemWatcher
{
public:
    class Release
    {
    public:
        Release() = default;
        ~Release();
        Release(const Release&) = delete;
        Release& operator=(const Release&) = delete;
        Release(Release&& other) noexcept = default;
        Release& operator=(Release&&) = delete;

    private:
        friend class FolderWatcher;
        std::vector<std::pair<QPointer<FolderWatcher>, QStringList>> m_taken;
    };

    explicit FolderWatcher(QObject* parent = nullptr);
    ~FolderWatcher() override;
    FolderWatcher(const FolderWatcher&) = delete;
    FolderWatcher& operator=(const FolderWatcher&) = delete;

    [[nodiscard]] static Release releaseInside(const QStringList& folders);
};

}
