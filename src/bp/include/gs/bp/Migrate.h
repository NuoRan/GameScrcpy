#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

struct MigrationState {
    bool needed = false;
    bool done = false;
    std::string backup;
    std::string problem;
    std::vector<std::string> written;
    std::vector<std::string> skipped;
    std::vector<std::string> problems;
};

[[nodiscard]] MigrationState migrationState(const std::filesystem::path& folder);
[[nodiscard]] MigrationState migrateProfile(const std::filesystem::path& folder);
[[nodiscard]] bool restoreMigration(const std::filesystem::path& folder, std::string& problem);

}