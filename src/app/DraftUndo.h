#pragma once

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

namespace gs::app {

struct DraftUndoFile {
    QString shown;
    std::filesystem::path live;
    QByteArray before;
    QByteArray afterHash;
    bool existedBefore = false;
    bool existsAfter = true;
};

struct DraftUndo {
    QString target;
    std::filesystem::path removeFolder;
    std::filesystem::path putBackFile;
    QByteArray putBackBytes;
    std::vector<DraftUndoFile> files;
    std::vector<std::filesystem::path> madeFolders;

    [[nodiscard]] bool empty() const noexcept
    {
        return removeFolder.empty() && putBackFile.empty() && files.empty() && madeFolders.empty();
    }
};

[[nodiscard]] QByteArray draftDigest(const QByteArray& bytes);
[[nodiscard]] std::size_t draftUndoBytes(const DraftUndo& undo);
[[nodiscard]] std::optional<std::size_t> draftUndoDropped(const std::vector<std::size_t>& kept, std::size_t wanted,
                                                          std::size_t mostCount, std::size_t mostBytes);
[[nodiscard]] QString draftRestore(const DraftUndo& undo);
[[nodiscard]] QString draftProblemText(const QString& problem);

}