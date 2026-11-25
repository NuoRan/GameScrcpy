#include "ProfileStats.h"

#include <gs/bp/Api.h>
#include <gs/bp/Context.h>
#include <gs/bp/Folder.h>
#include <gs/input/Profile.h>
#include <gs/script/ApiFiles.h>
#include <gs/script/Resources.h>

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QStringList>
#include <QStringView>

#include <cctype>
#include <memory>
#include <string>
#include <utility>

namespace gs::app {

namespace {

constexpr int kMostDepth = 12;
constexpr qsizetype kMostFiles = 2000;

class RawLabels final : public bp::Labels
{
public:
    [[nodiscard]] std::string text(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string english(std::string_view key) const override { return std::string(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return std::string(key); }
};

const bp::Labels& rawLabels()
{
    static const RawLabels labels;
    return labels;
}

std::shared_ptr<const bp::Api> plainApi()
{
    static const std::shared_ptr<const bp::Api> api = [] {
        std::string report;
        std::string declarations;
        for (const script::ApiFile& file : script::apiFiles()) {
            if (file.path.ends_with("api-report.json")) {
                report = file.contents;
            } else if (file.path.ends_with("gamescrcpy.d.ts")) {
                declarations = file.contents;
            }
        }
        return bp::loadApi(report, declarations).api;
    }();
    return api;
}

bp::Context contextOf(const input::Profile& profile)
{
    bp::Context context;
    context.api = plainApi();
    context.labels = &rawLabels();
    for (const input::Control& control : profile.controls) {
        const std::size_t index = control.kind.index();
        std::string type = index < input::kControlTypeNames.size() ? std::string(input::kControlTypeNames[index])
                                                                   : std::string();
        if (!type.empty()) {
            type[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(type[0])));
        }
        context.controls.push_back(
            {.id = control.id, .name = control.name, .type = std::move(type), .key = {}, .component = control.component,
             .settings = {}});
    }
    return context;
}

bool skippedFolder(const QString& name, int depth)
{
    if (name.startsWith(u'.') || name.compare(QStringView(u"node_modules"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    return depth == 0 && (name.compare(QStringView(u"types"), Qt::CaseInsensitive) == 0 ||
                          name.compare(QStringView(u"tests"), Qt::CaseInsensitive) == 0);
}

bool logicFile(const QString& name)
{
    const auto ends = [&name](QStringView suffix) { return name.endsWith(suffix, Qt::CaseInsensitive); };
    if (name.startsWith(u'.') || ends(QStringView(u".d.ts")) || ends(QStringView(u".d.mts"))) {
        return false;
    }
    return ends(QStringView(u".ts")) || ends(QStringView(u".mts")) || ends(QStringView(u".js"));
}

void logicFilesInto(QStringList& files, const QDir& folder, const QString& relative, int depth)
{
    if (depth > kMostDepth) {
        return;
    }
    const QDir directory(relative.isEmpty() ? folder.path() : folder.filePath(relative));
    for (const QFileInfo& info : directory.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot |
                                                            QDir::NoSymLinks,
                                                        QDir::DirsLast | QDir::Name | QDir::IgnoreCase)) {
        if (files.size() >= kMostFiles) {
            return;
        }
        const QString name = info.fileName();
        const QString path = relative.isEmpty() ? name : relative + u'/' + name;
        if (info.isDir()) {
            if (!skippedFolder(name, depth)) {
                logicFilesInto(files, folder, path, depth + 1);
            }
        } else if (logicFile(name)) {
            files.append(path);
        }
    }
}

int resourceCount(const std::filesystem::path& folder)
{
    const script::LoadedResources loaded = script::loadResources(folder / "res" / "resources.json");
    if (!loaded) {
        return 0;
    }
    const script::Resources& resources = *loaded;
    return static_cast<int>(resources.templates.size() + resources.regions.size() + resources.points.size() +
                            resources.paths.size() + resources.colors.size());
}

}

ProfileStats profileStatsOf(const ProfileStatJob& job)
{
    ProfileStats stats;
    stats.patchEdits = job.patchEdits;
    if (job.profile != nullptr) {
        stats.controls = static_cast<int>(job.profile->controls.size());
        stats.conflicts = static_cast<int>(input::inputConflicts(*job.profile).size());
    } else {
        stats.controls = job.controls;
        stats.conflicts = job.conflicts;
    }
    if (job.folder.empty()) {
        return stats;
    }
    QStringList code;
    logicFilesInto(code, QDir(QString::fromStdWString(job.folder.wstring())), {}, 0);
    const bp::FolderState folder = bp::readFolder(job.folder, job.profile.get());
    stats.logicFiles = static_cast<int>(code.size() + folder.files.size());
    stats.logicChanged = static_cast<int>(code.size());
    if (job.profile != nullptr && !folder.files.empty()) {
        const bp::Context environment = contextOf(*job.profile);
        for (const bp::FolderFile& file : folder.files) {
            if (file.role != bp::FileRole::Key || !bp::keyFileIsDefault(job.folder, file.file, environment)) {
                ++stats.logicChanged;
            }
        }
    } else {
        stats.logicChanged = stats.logicFiles;
    }
    stats.resources = resourceCount(job.folder);
    return stats;
}

QVariantMap statsMap(const ProfileStats& stats)
{
    return QVariantMap{{QStringLiteral("controls"), stats.controls},
                       {QStringLiteral("conflicts"), stats.conflicts},
                       {QStringLiteral("logicFiles"), stats.logicFiles},
                       {QStringLiteral("logicChanged"), stats.logicChanged},
                       {QStringLiteral("resources"), stats.resources},
                       {QStringLiteral("patchEdits"), stats.patchEdits}};
}

}