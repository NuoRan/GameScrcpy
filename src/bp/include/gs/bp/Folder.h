#pragma once

#include <gs/bp/Asset.h>

#include <gs/input/Profile.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

struct Context;

enum class FileRole : std::uint8_t { Start, Variables, Key, Library, Interface, Legacy, Other };

struct FolderFile {
    std::string file;
    FileRole role = FileRole::Other;
    std::string control;
    std::string title;
    std::string shape;
    std::vector<std::string> keys;
    bool nameOutdated = false;
    bool missing = false;
    bool unreadable = false;
};

struct FolderState {
    std::vector<FolderFile> files;
    std::string problem;
    bool legacy = false;
};

struct FolderPlan {
    std::string file;
    std::string contents;
    bool write = false;
    std::string remove;
    std::string problem;
};

[[nodiscard]] FolderState readFolder(const std::filesystem::path& folder, const input::Profile* profile);

[[nodiscard]] std::string keyFolderOf(FileRole role);
[[nodiscard]] std::string roleFileName(FileRole role);
[[nodiscard]] FileRole roleOfFile(std::string_view file);

[[nodiscard]] std::string keyFileTitle(const input::Profile& profile, std::string_view control);
[[nodiscard]] std::vector<std::string> keyNamesOf(const input::Profile& profile, std::string_view control);
[[nodiscard]] std::string keyFileStem(const input::Profile& profile, std::string_view control);
[[nodiscard]] std::string fileNameFor(std::string_view title, const std::vector<std::string>& taken);
[[nodiscard]] std::string baseNameOf(std::string_view file);
[[nodiscard]] std::string folderOfFile(std::string_view file);
[[nodiscard]] std::string controlOfKeyFile(const std::filesystem::path& folder, std::string_view file);

[[nodiscard]] FolderPlan planKeyFile(const std::filesystem::path& folder, const input::Profile& profile,
                                     const Context& environment, std::string_view control);
[[nodiscard]] FolderPlan planKeyRename(const std::filesystem::path& folder, const input::Profile& profile,
                                       std::string_view file, std::string_view control);
[[nodiscard]] bool keyFileIsDefault(const std::filesystem::path& folder, std::string_view file,
                                    const Context& environment);

}
