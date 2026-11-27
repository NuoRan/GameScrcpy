#pragma once

#include <QByteArray>
#include <QString>

#include <filesystem>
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
    bool wholeFolder = false;
    std::filesystem::path putBackFile;
    QByteArray putBackBytes;
    std::vector<DraftUndoFile> files;

    [[nodiscard]] bool empty() const noexcept
    {
        return removeFolder.empty() && putBackFile.empty() && files.empty();
    }
};

[[nodiscard]] QByteArray draftDigest(const QByteArray& bytes);
[[nodiscard]] QString draftRestore(const DraftUndo& undo);
[[nodiscard]] QString draftProblemText(const QString& problem);

}