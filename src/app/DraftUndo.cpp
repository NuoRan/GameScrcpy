#include "DraftUndo.h"

#include <gs/platform/AtomicFile.h>

#include <QCryptographicHash>
#include <QCoreApplication>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace gs::app {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMostBytes = std::size_t{64} << 20;

QString pathText(const fs::path& file)
{
    return QString::fromStdWString(file.wstring());
}

QString putBackProblem(const QString& file, const std::error_code& error)
{
    if (platform::fileBusy(error)) {
        return QCoreApplication::translate("DraftUndo", "%1 was not put back: another program is using the file")
            .arg(file);
    }
    return QCoreApplication::translate("DraftUndo", "%1 was not put back (error %2)").arg(file).arg(error.value());
}

QString changedSince(const QString& file)
{
    return QCoreApplication::translate("DraftUndo", "%1 changed after the change was applied, so nothing was put back")
        .arg(file);
}

std::optional<QByteArray> readBytes(const fs::path& file, std::error_code& error)
{
    std::string contents;
    error = platform::readFile(file, kMostBytes, contents, platform::WhenBusy::GiveUp);
    if (error) {
        return std::nullopt;
    }
    return QByteArray::fromStdString(contents);
}

}

QString draftProblemText(const QString& problem)
{
    return problem.isEmpty()
               ? QCoreApplication::translate("DraftUndo", "The draft cannot be shown, and GameScrcpy did not say why")
               : problem;
}

QByteArray draftDigest(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}

std::size_t draftUndoBytes(const DraftUndo& undo)
{
    std::size_t bytes = undo.putBackBytes.size() + undo.target.size() * sizeof(QChar);
    for (const DraftUndoFile& file : undo.files) {
        bytes += file.before.size() + file.afterHash.size() + file.shown.size() * sizeof(QChar);
    }
    for (const std::filesystem::path& folder : undo.madeFolders) {
        bytes += folder.native().size() * sizeof(std::filesystem::path::value_type);
    }
    return bytes;
}

std::optional<std::size_t> draftUndoDropped(const std::vector<std::size_t>& kept, std::size_t wanted,
                                            std::size_t mostCount, std::size_t mostBytes)
{
    if (wanted > mostBytes) {
        return std::nullopt;
    }
    std::size_t held = 0;
    for (const std::size_t each : kept) {
        held += each;
    }
    std::size_t dropped = 0;
    while (dropped < kept.size() && (kept.size() - dropped >= mostCount || held + wanted > mostBytes)) {
        held -= kept[dropped];
        ++dropped;
    }
    return dropped;
}

QString draftRestore(const DraftUndo& undo)
{
    if (undo.empty()) {
        return QCoreApplication::translate("DraftUndo", "This change kept nothing to put back.");
    }
    for (const DraftUndoFile& file : undo.files) {
        std::error_code error;
        const fs::file_type kind = fs::status(file.live, error).type();
        if (error && kind != fs::file_type::not_found) {
            return putBackProblem(file.shown, error);
        }
        const bool present = kind == fs::file_type::regular;
        if (!file.existsAfter) {
            if (present) {
                return changedSince(file.shown);
            }
            continue;
        }
        if (!present) {
            return changedSince(file.shown);
        }
        const std::optional<QByteArray> now = readBytes(file.live, error);
        if (!now) {
            return putBackProblem(file.shown, error);
        }
        if (draftDigest(*now) != file.afterHash) {
            return changedSince(file.shown);
        }
    }
    if (!undo.putBackFile.empty()) {
        std::error_code error;
        if (fs::exists(undo.putBackFile, error)) {
            return changedSince(pathText(undo.putBackFile));
        }
        if (error) {
            return putBackProblem(pathText(undo.putBackFile), error);
        }
    }
    for (const DraftUndoFile& file : undo.files) {
        std::error_code error;
        if (!file.existedBefore) {
            error = platform::removeFile(file.live);
            if (platform::fileMissing(error)) {
                error.clear();
            }
        } else {
            fs::create_directories(file.live.parent_path(), error);
            if (!error) {
                error = platform::writeFileAtomically(file.live, file.before.toStdString());
            }
        }
        if (error) {
            return putBackProblem(file.shown, error);
        }
    }
    if (!undo.removeFolder.empty()) {
        std::error_code error;
        fs::remove_all(undo.removeFolder, error);
        if (error) {
            return putBackProblem(pathText(undo.removeFolder), error);
        }
    }
    std::vector<fs::path> made = undo.madeFolders;
    std::ranges::sort(made, [](const fs::path& left, const fs::path& right) {
        return std::distance(left.begin(), left.end()) > std::distance(right.begin(), right.end());
    });
    for (const fs::path& folder : made) {
        std::error_code error;
        fs::remove(folder, error);
        if (error && error != std::errc::directory_not_empty) {
            return putBackProblem(pathText(folder), error);
        }
    }
    if (!undo.putBackFile.empty()) {
        std::error_code error;
        fs::create_directories(undo.putBackFile.parent_path(), error);
        if (!error) {
            error = platform::writeFileAtomically(undo.putBackFile, undo.putBackBytes.toStdString());
        }
        if (error) {
            return putBackProblem(pathText(undo.putBackFile), error);
        }
    }
    return {};
}

}