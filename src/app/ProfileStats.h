#pragma once

#include <gs/input/Profile.h>

#include <QString>
#include <QVariantMap>

#include <filesystem>
#include <memory>

namespace gs::app {

struct ProfileStatJob {
    QString id;
    std::filesystem::path folder;
    std::shared_ptr<const input::Profile> profile;
    int patchEdits = 0;
    int controls = 0;
    int conflicts = 0;
};

struct ProfileStats {
    int controls = 0;
    int conflicts = 0;
    int logicFiles = 0;
    int logicChanged = 0;
    int resources = 0;
    int patchEdits = 0;
};

[[nodiscard]] ProfileStats profileStatsOf(const ProfileStatJob& job);
[[nodiscard]] QVariantMap statsMap(const ProfileStats& stats);

}