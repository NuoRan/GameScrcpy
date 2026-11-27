#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace gs::bp {

struct MigrationState {
    bool needed = false;
    bool done = false;
    bool partial = false;
    bool noticeSeen = false;
    std::string backup;
    std::string problem;
    std::vector<std::string> written;
    std::vector<std::string> removed;
    std::vector<std::string> skipped;
    std::vector<std::string> problems;
};

[[nodiscard]] MigrationState migrationState(const std::filesystem::path& folder);
[[nodiscard]] MigrationState migrateProfile(const std::filesystem::path& folder);

struct MigrationOfferView {
    bool needed = false;
    std::vector<std::string> written;
    std::vector<std::string> removed;
    std::vector<std::string> skipped;
    std::string problem;
};

[[nodiscard]] MigrationOfferView migrationPlan(const std::filesystem::path& folder);
[[nodiscard]] bool restoreMigration(const std::filesystem::path& folder, std::string& problem);
[[nodiscard]] bool renameMigratedFile(const std::filesystem::path& folder, std::string_view from,
                                      std::string_view to);
[[nodiscard]] bool markMigrationNoticeSeen(const std::filesystem::path& folder);

}
