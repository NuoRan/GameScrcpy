#include "ProfileLibrary.h"

#include "ComponentLibrary.h"
#include "ExtensionExport.h"
#include "InputHost.h"
#include "ProblemText.h"
#include "ProfileStats.h"
#include "TranslateNoop.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Folder.h>
#include <gs/bp/Migrate.h>
#include <gs/ext/Archive.h>
#include <gs/input/KeyHints.h>
#include <gs/input/ProfileDiff.h>
#include <gs/input/ProfilePatch.h>
#include <gs/platform/AtomicFile.h>
#include <gs/script/LogicHost.h>

#include <nlohmann/json.hpp>

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QTemporaryDir>
#include <QThreadPool>

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace gs::app {

namespace {

constexpr qint64 kMostProfileBytes = 1024 * 1024;
constexpr qsizetype kMostNameBytes = 64;
constexpr qsizetype kMostNameChars = 64;
constexpr qsizetype kMostStemLength = 64;
constexpr qsizetype kMostPackageBytes = 255;
constexpr double kLongSide = 16.0;
constexpr double kShortSide = 9.0;
constexpr int kMostBases = 16;
constexpr const char* kTemplateContext = "ProfileTemplates";

struct ProfileTemplate {
    std::string_view id;
    const char* name;
    std::string_view icon;
};

constexpr std::array kTemplates{
    ProfileTemplate{.id = "shooter", .name = GS_TRANSLATE_NOOP("ProfileTemplates", "Shooter"), .icon = "crosshair"},
    ProfileTemplate{.id = "moba", .name = GS_TRANSLATE_NOOP("ProfileTemplates", "MOBA"), .icon = "target"},
    ProfileTemplate{.id = "racing", .name = GS_TRANSLATE_NOOP("ProfileTemplates", "Racing"), .icon = "gauge"},
    ProfileTemplate{.id = "action", .name = GS_TRANSLATE_NOOP("ProfileTemplates", "Action / RPG"), .icon = "zap"},
    ProfileTemplate{.id = "cards",
                    .name = GS_TRANSLATE_NOOP("ProfileTemplates", "Cards / Tapping"),
                    .icon = "mouse-pointer-click"},
    ProfileTemplate{.id = "blank", .name = GS_TRANSLATE_NOOP("ProfileTemplates", "Blank"), .icon = "plus"},
};

constexpr std::array kTemplateNames{
    GS_TRANSLATE_NOOP("ProfileTemplates", "Move"),       GS_TRANSLATE_NOOP("ProfileTemplates", "View"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Fire"),       GS_TRANSLATE_NOOP("ProfileTemplates", "Aim down sights"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Jump"),       GS_TRANSLATE_NOOP("ProfileTemplates", "Crouch"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Prone"),      GS_TRANSLATE_NOOP("ProfileTemplates", "Reload"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Interact"),   GS_TRANSLATE_NOOP("ProfileTemplates", "Grenade"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Bag"),        GS_TRANSLATE_NOOP("ProfileTemplates", "Map"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Attack"),     GS_TRANSLATE_NOOP("ProfileTemplates", "Skill 1"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Skill 2"),    GS_TRANSLATE_NOOP("ProfileTemplates", "Skill 3"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Spell"),      GS_TRANSLATE_NOOP("ProfileTemplates", "Recall"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Heal"),       GS_TRANSLATE_NOOP("ProfileTemplates", "Item"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Shop"),       GS_TRANSLATE_NOOP("ProfileTemplates", "Left"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Right"),      GS_TRANSLATE_NOOP("ProfileTemplates", "Accelerate"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Brake"),      GS_TRANSLATE_NOOP("ProfileTemplates", "Drift"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Nitro"),      GS_TRANSLATE_NOOP("ProfileTemplates", "Skill"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Burst"),      GS_TRANSLATE_NOOP("ProfileTemplates", "Dodge"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Member 1"),   GS_TRANSLATE_NOOP("ProfileTemplates", "Member 2"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Member 3"),   GS_TRANSLATE_NOOP("ProfileTemplates", "Member 4"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Card 1"),     GS_TRANSLATE_NOOP("ProfileTemplates", "Card 2"),
    GS_TRANSLATE_NOOP("ProfileTemplates", "Card 3"),     GS_TRANSLATE_NOOP("ProfileTemplates", "Card 4"),
};

QString toQString(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QString pathText(const std::filesystem::path& path)
{
    return QString::fromStdWString(path.wstring());
}

std::filesystem::path toPath(const QString& text)
{
    return {text.toStdWString()};
}

std::string_view bytesOf(const QByteArray& bytes)
{
    return {bytes.constData(), static_cast<std::size_t>(bytes.size())};
}

bool moveToTrash(const QString& path)
{
    return QFile::moveToTrash(path);
}

const std::filesystem::path& profileFile()
{
    static const std::filesystem::path name = "profile.json";
    return name;
}

const std::vector<std::string>& unpacked()
{
    static const std::vector<std::string> names{"node_modules"};
    return names;
}

bool hasSuffix(const QString& path, QStringView suffix)
{
    return path.endsWith(suffix, Qt::CaseInsensitive);
}

bool isLogicFolder(std::string_view name)
{
    return name == bp::kGlobalFolder || name == bp::kKeyFolder || name == bp::kLibraryFolder ||
           name == "components" || name == "controls";
}

bool isLogicFile(std::string_view name)
{
    return name.starts_with("logic.") || name == "task.gsbp" || name == "component.gsbp";
}

bool isLogicPath(std::string_view path)
{
    const std::size_t slash = path.find('/');
    return slash == std::string_view::npos ? isLogicFile(path) : isLogicFolder(path.substr(0, slash));
}

QStringList logicFilesIn(const QString& source, bool folder)
{
    const std::filesystem::path path = toPath(source);
    const ext::ArchiveListing listing = folder ? ext::inspectDirectory(path, {}, unpacked()) : ext::inspectArchive(path);
    QStringList files;
    for (const ext::ArchiveEntry& entry : listing.files) {
        if (isLogicPath(entry.path)) {
            files.append(QString::fromStdString(entry.path));
        }
    }
    return files;
}

bool dropLogic(const std::filesystem::path& folder)
{
    std::error_code error;
    std::vector<std::filesystem::path> dropped;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::string name = pathText(it->path().filename()).toStdString();
        std::error_code kind;
        if (it->is_directory(kind) ? isLogicFolder(name) : isLogicFile(name)) {
            dropped.push_back(it->path());
        }
    }
    if (error) {
        return false;
    }
    for (const std::filesystem::path& path : dropped) {
        std::filesystem::remove_all(path, error);
        if (error) {
            return false;
        }
    }
    return true;
}

std::vector<std::filesystem::path> carriedComponents(const input::Profile* profile)
{
    std::vector<std::filesystem::path> folders;
    const ComponentLibrary* library = ComponentLibrary::instance();
    if (profile == nullptr || library == nullptr) {
        return folders;
    }
    for (const input::Control& control : profile->controls) {
        QString ref = QString::fromStdString(input::componentRef(control));
        for (int depth = 0; ref.startsWith(u"mine/") && depth < kMostBases; ++depth) {
            const ComponentEntry* entry = library->find(ref);
            if (entry == nullptr) {
                break;
            }
            const std::filesystem::path folder = library->folderOf(ref);
            if (!folder.empty() && std::ranges::find(folders, folder) == folders.end()) {
                folders.push_back(folder);
            }
            ref = entry->parent;
        }
    }
    return folders;
}

std::vector<ExportedComponent> carriedChain(const input::Profile* profile)
{
    std::vector<ExportedComponent> chain;
    const ComponentLibrary* library = ComponentLibrary::instance();
    if (profile == nullptr || library == nullptr) {
        return chain;
    }
    for (const input::Control& control : profile->controls) {
        QString ref = QString::fromStdString(input::componentRef(control));
        for (int depth = 0; ref.startsWith(u"mine/") && depth < kMostBases; ++depth) {
            const ComponentEntry* entry = library->find(ref);
            if (entry == nullptr) {
                break;
            }
            if (std::ranges::none_of(chain, [&ref](const ExportedComponent& each) { return each.ref == ref; })) {
                chain.push_back({.ref = ref, .folder = library->folderOf(ref)});
            }
            ref = entry->parent;
        }
    }
    return chain;
}

bool relinkBases(const std::vector<std::filesystem::path>& fresh, const std::map<std::string, std::string>& renamed)
{
    bool changed = false;
    for (const std::filesystem::path& folder : fresh) {
        QFile file(pathText(folder / "component.ts"));
        if (!file.open(QIODevice::ReadOnly)) {
            continue;
        }
        QString code = QString::fromUtf8(file.readAll());
        file.close();
        const QString original = code;
        for (const auto& [from, to] : renamed) {
            const QString old = QString::fromStdString(from).section(u'/', 1);
            const QString now = QString::fromStdString(to).section(u'/', 1);
            if (old == now) {
                continue;
            }
            for (const QChar quote : {u'"', u'\''}) {
                code.replace(quote + QStringLiteral("../") + old + u'/', quote + QStringLiteral("../") + now + u'/');
            }
        }
        if (code != original && !platform::writeFileAtomically(folder / "component.ts", code.toStdString())) {
            changed = true;
        }
    }
    return changed;
}

bool copyListed(const ext::ArchiveListing& listing, const std::filesystem::path& from, const std::filesystem::path& to)
{
    std::error_code error;
    for (const ext::ArchiveEntry& entry : listing.files) {
        const std::filesystem::path relative = toPath(QString::fromStdString(entry.path));
        std::filesystem::create_directories((to / relative).parent_path(), error);
        if (!error) {
            std::filesystem::copy_file(from / relative, to / relative, error);
        }
        if (error) {
            std::error_code ignored;
            std::filesystem::remove_all(to, ignored);
            return false;
        }
    }
    return true;
}

QByteArray withName(QByteArray contents, const QString& name)
{
    const input::LoadResult loaded = input::loadProfile(bytesOf(contents));
    if (!loaded.ok()) {
        return contents;
    }
    input::Profile profile = loaded.profile;
    profile.meta.name = name.toStdString();
    return QByteArray::fromStdString(input::saveProfile(profile, bytesOf(contents)));
}

QVariantList markersOf(const input::Profile& profile, bool portrait)
{
    const input::ScreenGeometry screen = portrait ? input::ScreenGeometry{.width = kShortSide, .height = kLongSide}
                                                  : input::ScreenGeometry{.width = kLongSide, .height = kShortSide};
    QVariantList markers;
    for (const input::KeyHint& hint : input::keyHints(profile, screen, defaultLockKey())) {
        markers.append(QVariantMap{{QStringLiteral("type"), toQString(hint.type)},
                                   {QStringLiteral("x"), hint.center.x},
                                   {QStringLiteral("y"), hint.center.y},
                                   {QStringLiteral("rx"), hint.extent.x},
                                   {QStringLiteral("ry"), hint.extent.y},
                                   {QStringLiteral("cells"), hint.cells},
                                   {QStringLiteral("firstDeg"), hint.firstDeg}});
    }
    return markers;
}

QString limitedName(QString name)
{
    qsizetype points = 0;
    for (qsizetype i = 0; i < name.size(); ++i) {
        if (i > 0 && name[i].isLowSurrogate() && name[i - 1].isHighSurrogate()) {
            continue;
        }
        if (++points > kMostNameChars) {
            name.truncate(i);
            break;
        }
    }
    return name;
}

std::string templateText(const std::string& text)
{
    const bool known = std::ranges::any_of(kTemplateNames, [&](const char* name) { return text == name; });
    return known ? limitedName(QCoreApplication::translate(kTemplateContext, text.c_str())).toStdString() : text;
}

bool fitsName(const QString& name)
{
    return !name.contains(u'\n') && !name.contains(u'\r') &&
           name.toStdU32String().size() <= static_cast<std::size_t>(kMostNameChars);
}

std::optional<input::Profile> templateProfile(std::string_view id)
{
    QFile file(QStringLiteral(":/templates/%1.json").arg(toQString(id)));
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    const QByteArray bytes = file.read(kMostProfileBytes + 1);
    input::LoadResult loaded = input::loadProfile(bytesOf(bytes));
    if (!loaded.ok()) {
        return std::nullopt;
    }
    return std::move(loaded.profile);
}

bool reservedOnWindows(const QString& stem)
{
    const QString base = stem.section(u'.', 0, 0).trimmed().toLower();
    if (base == u"con" || base == u"prn" || base == u"aux" || base == u"nul") {
        return true;
    }
    return base.size() == 4 && (base.startsWith(u"com") || base.startsWith(u"lpt")) && base[3] >= u'1' &&
           base[3] <= u'9';
}

QString fileStem(const QString& name)
{
    const QString forbidden = QStringLiteral("<>:\"/\\|?*");
    QString stem;
    for (const QChar c : name) {
        stem.append(c.unicode() < 0x20 || forbidden.contains(c) ? QChar(u'-') : c);
    }
    if (stem.size() > kMostStemLength) {
        stem.truncate(kMostStemLength);
        if (stem.back().isHighSurrogate()) {
            stem.chop(1);
        }
    }
    stem = stem.trimmed();
    while (stem.endsWith(u'.')) {
        stem.chop(1);
        stem = stem.trimmed();
    }
    if (reservedOnWindows(stem)) {
        stem.prepend(u'_');
    }
    return stem;
}

int editsIn(const input::PatchOutcome& outcome, const QByteArray& patch)
{
    const QJsonObject document = QJsonDocument::fromJson(patch).object();
    int edits = static_cast<int>(outcome.touched.size());
    for (const QString& merged : {QStringLiteral("meta"), QStringLiteral("screen")}) {
        if (!document.value(merged).toObject().isEmpty()) {
            ++edits;
        }
    }
    if (document.contains(QStringLiteral("gamepad"))) {
        ++edits;
    }
    return edits;
}

struct BrokenJson {
    qsizetype line = 0;
    QString message;
};

BrokenJson brokenJson(const QByteArray& contents)
{
    BrokenJson broken;
    if (contents.isEmpty()) {
        return broken;
    }
    try {
        static_cast<void>(nlohmann::json::parse(contents.constData(), contents.constData() + contents.size()));
    } catch (const nlohmann::json::parse_error& error) {
        const auto at = static_cast<qsizetype>(error.byte);
        qsizetype line = 1;
        for (qsizetype index = 0; index < at && index < contents.size(); ++index) {
            if (contents.at(index) == '\n') {
                ++line;
            }
        }
        broken.line = line;
        broken.message = QString::fromStdString(error.what());
    } catch (const nlohmann::json::exception& error) {
        broken.message = QString::fromStdString(error.what());
    }
    return broken;
}

ProblemText::Message problemOf(const input::LoadResult& loaded, const QByteArray& contents)
{
    const auto error = std::ranges::find_if(
        loaded.diagnostics, [](const input::Diagnostic& d) { return d.severity == input::Severity::Error; });
    if (error == loaded.diagnostics.end()) {
        return ProblemText::of("profile.unusable");
    }
    switch (error->code) {
    case input::DiagnosticCode::TooLarge:
        return ProblemText::of("profile.too-large");
    case input::DiagnosticCode::MalformedJson: {
        const BrokenJson broken = brokenJson(contents);
        return broken.line > 0
                   ? ProblemText::of("profile.not-json-line", {QString::number(broken.line)}, broken.message)
                   : ProblemText::of("profile.not-json", {}, broken.message);
    }
    case input::DiagnosticCode::WrongFormat:
        return ProblemText::of("profile.not-a-profile");
    case input::DiagnosticCode::WrongVersion:
        return ProblemText::of("profile.wrong-version");
    default:
        break;
    }
    return ProblemText::of("profile.invalid", {toQString(error->path)});
}

}

ProfileLibrary::ProfileLibrary(std::filesystem::path directory, Discard discard, QObject* parent)
    : QObject(parent)
    , m_directory(std::move(directory))
    , m_discard(discard ? std::move(discard) : Discard(moveToTrash))
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
    std::error_code ignored;
    std::filesystem::create_directories(m_directory, ignored);
    std::vector<std::filesystem::path> leftovers;
    for (std::filesystem::directory_iterator it(m_directory, ignored);
         !ignored && it != std::filesystem::directory_iterator(); it.increment(ignored)) {
        std::error_code kind;
        if (it->is_directory(kind) && it->path().filename().wstring().starts_with(L".import-")) {
            leftovers.push_back(it->path());
        }
    }
    for (const std::filesystem::path& leftover : leftovers) {
        std::error_code removed;
        std::filesystem::remove_all(leftover, removed);
    }
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &ProfileLibrary::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &ProfileLibrary::reload);
    reload();
}

ProfileLibrary::~ProfileLibrary()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

ProfileLibrary* ProfileLibrary::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QVariantList ProfileLibrary::entries() const
{
    return m_list;
}

QString ProfileLibrary::folder() const
{
    return pathText(m_directory);
}

int ProfileLibrary::nameLimit() const noexcept
{
    return static_cast<int>(kMostNameChars);
}

const ProfileEntry* ProfileLibrary::find(const QString& id) const
{
    const auto found = std::ranges::find(m_entries, id, &ProfileEntry::id);
    return found != m_entries.end() ? &*found : nullptr;
}

std::shared_ptr<const input::Profile> ProfileLibrary::profile(const QString& id) const
{
    const ProfileEntry* entry = find(id);
    return entry != nullptr ? entry->profile : nullptr;
}

QString ProfileLibrary::neighbour(const QString& id, int step) const
{
    const ProfileEntry* current = find(id);
    std::vector<const ProfileEntry*> ring;
    for (const ProfileEntry& entry : m_entries) {
        if (entry.profile != nullptr && (current == nullptr || entry.app == current->app)) {
            ring.push_back(&entry);
        }
    }
    if (ring.empty()) {
        return {};
    }
    const auto at = std::ranges::find(ring, current);
    if (at == ring.end()) {
        return (step >= 0 ? ring.front() : ring.back())->id;
    }
    const auto size = static_cast<std::ptrdiff_t>(ring.size());
    const std::ptrdiff_t index = ((at - ring.begin()) + step % size + size) % size;
    return ring[static_cast<std::size_t>(index)]->id;
}

const ProfileEntry* ProfileLibrary::linkedTo(const QString& package) const
{
    if (package.isEmpty()) {
        return nullptr;
    }
    const auto found = std::ranges::find_if(
        m_entries, [&](const ProfileEntry& entry) { return entry.profile != nullptr && entry.app == package; });
    return found != m_entries.end() ? &*found : nullptr;
}

QVariantList ProfileLibrary::profilesForGame(const QString& package) const
{
    QVariantList menu;
    if (package.isEmpty()) {
        return menu;
    }
    const auto add = [&menu](const ProfileEntry& entry, bool ownGame) {
        menu.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                {QStringLiteral("name"), entry.name},
                                {QStringLiteral("displayName"), entry.displayName},
                                {QStringLiteral("app"), entry.app},
                                {QStringLiteral("controls"), entry.controls},
                                {QStringLiteral("readOnly"), entry.readOnly()},
                                {QStringLiteral("thisGame"), ownGame}});
    };
    for (const ProfileEntry& entry : m_entries) {
        if (entry.profile != nullptr && entry.app == package) {
            add(entry, true);
        }
    }
    for (const ProfileEntry& entry : m_entries) {
        if (entry.profile != nullptr && entry.app != package) {
            add(entry, false);
        }
    }
    return menu;
}

int ProfileLibrary::usableCount() const
{
    return static_cast<int>(
        std::ranges::count_if(m_entries, [](const ProfileEntry& entry) { return entry.profile != nullptr; }));
}

bool ProfileLibrary::isProfileFile(const QUrl& url) const
{
    if (!url.isLocalFile()) {
        return false;
    }
    const QString path = url.toLocalFile();
    if (QFileInfo(path).isDir()) {
        return QFileInfo::exists(QDir(path).filePath(QStringLiteral("profile.json")));
    }
    return hasSuffix(path, u".json") || hasSuffix(path, u".gsprofile");
}

QString ProfileLibrary::importFolder(const QString& source, const QStringList& reserved,
                                     const QStringList& reservedNames, bool keysOnly, QString& name, QString& reason)
{
    QFile file(QDir(source).filePath(QStringLiteral("profile.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        reason = tr("The folder has no readable profile.json.");
        return {};
    }
    const QByteArray bytes = file.read(kMostProfileBytes + 1);
    const input::LoadResult loaded = input::loadProfile(bytesOf(bytes));
    if (!loaded.ok()) {
        reason = problemText(loaded);
        return {};
    }
    const std::filesystem::path from = toPath(source);
    ext::ArchiveListing listing = ext::inspectDirectory(from, {}, unpacked());
    if (!listing.ok()) {
        reason = tr("The folder is too large or has files that cannot be copied.");
        return {};
    }
    if (keysOnly) {
        std::erase_if(listing.files, [](const ext::ArchiveEntry& entry) { return isLogicPath(entry.path); });
    }
    const QString id = freeId(fileStem(QFileInfo(source).fileName()), reserved);
    if (!copyListed(listing, from, m_directory / toPath(id))) {
        reason = tr("The profile could not be saved.");
        return {};
    }
    const QString present = toQString(loaded.profile.meta.name);
    const QString chosen = present.isEmpty() ? QString() : uniqueName(present, reservedNames);
    if (!chosen.isEmpty() && chosen != present &&
        !write(m_directory / toPath(id) / profileFile(), bytesOf(withName(bytes, chosen)))) {
        std::error_code ignored;
        std::filesystem::remove_all(m_directory / toPath(id), ignored);
        reason = tr("The profile could not be saved.");
        return {};
    }
    name = present.isEmpty() ? QFileInfo(source).fileName() : chosen;
    return id;
}

QString ProfileLibrary::importPackage(const QString& source, const QStringList& reserved,
                                      const QStringList& reservedNames, bool keysOnly, QString& name, QString& reason)
{
    const std::filesystem::path archive = toPath(source);
    const std::optional<std::string> json =
        ext::readArchiveFile(archive, "profile.json", static_cast<std::uint64_t>(kMostProfileBytes));
    if (!json) {
        reason = tr("The package has no readable profile.json.");
        return {};
    }
    const input::LoadResult loaded = input::loadProfile(*json);
    if (!loaded.ok()) {
        reason = problemText(loaded);
        return {};
    }
    const QString id = freeId(fileStem(QFileInfo(source).completeBaseName()), reserved);
    const std::filesystem::path staging = m_directory / toPath(QStringLiteral(".import-") + id);
    const std::filesystem::path target = m_directory / toPath(id);
    std::error_code error;
    std::filesystem::remove_all(staging, error);
    if (!ext::extractArchive(archive, staging).empty()) {
        std::error_code ignored;
        std::filesystem::remove_all(staging, ignored);
        reason = tr("The package cannot be opened.");
        return {};
    }
    if (keysOnly && !dropLogic(staging)) {
        std::error_code ignored;
        std::filesystem::remove_all(staging, ignored);
        reason = tr("The profile could not be saved.");
        return {};
    }
    std::filesystem::rename(staging, target, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove_all(staging, ignored);
        reason = tr("The profile could not be saved.");
        return {};
    }
    const QString present = toQString(loaded.profile.meta.name);
    const QString chosen = present.isEmpty() ? QString() : uniqueName(present, reservedNames);
    if (!chosen.isEmpty() && chosen != present &&
        !write(target / profileFile(), bytesOf(withName(QByteArray::fromStdString(*json), chosen)))) {
        std::error_code ignored;
        std::filesystem::remove_all(target, ignored);
        reason = tr("The profile could not be saved.");
        return {};
    }
    name = present.isEmpty() ? QFileInfo(source).completeBaseName() : chosen;
    return id;
}

QVariantMap ProfileLibrary::importFiles(const QList<QUrl>& files, bool allowLogic)
{
    return importAll(files, allowLogic ? LogicChoice::Keep : LogicChoice::Ask);
}

QVariantMap ProfileLibrary::importKeysOnly(const QList<QUrl>& files)
{
    return importAll(files, LogicChoice::Drop);
}

QVariantMap ProfileLibrary::importAll(const QList<QUrl>& files, LogicChoice choice)
{
    m_busy = false;
    const QString library = QDir(folder()).canonicalPath();
    QStringList imported;
    QStringList ids;
    QStringList reserved;
    QStringList names;
    QVariantList failed;
    QVariantList logic;
    QStringList confirmed;
    bool wrote = false;
    for (const QUrl& url : files) {
        const QString source = url.toLocalFile();
        const QFileInfo info(source);
        const auto fail = [&](const QString& reason) {
            failed.append(QVariantMap{{QStringLiteral("file"), info.fileName()}, {QStringLiteral("reason"), reason}});
        };
        if (!url.isLocalFile()) {
            fail(tr("Only files on this computer can be imported."));
            continue;
        }
        if (info.isDir() || hasSuffix(source, u".gsprofile")) {
            if (info.isDir() && info.dir().canonicalPath() == library) {
                const ProfileEntry* entry = find(info.fileName());
                imported.append(entry != nullptr ? entry->name : info.fileName());
                if (entry != nullptr)
                    ids.append(entry->id);
                continue;
            }
            const QStringList logicFiles = logicFilesIn(source, info.isDir());
            const bool withLogic = !logicFiles.isEmpty();
            if (choice == LogicChoice::Ask && withLogic) {
                logic.append(QVariantMap{{QStringLiteral("file"), info.fileName()},
                                         {QStringLiteral("url"), url},
                                         {QStringLiteral("logic"), logicFiles}});
                continue;
            }
            const bool keysOnly = choice == LogicChoice::Drop;
            QString name;
            QString reason;
            const QString id = info.isDir() ? importFolder(source, reserved, names, keysOnly, name, reason)
                                            : importPackage(source, reserved, names, keysOnly, name, reason);
            if (id.isEmpty()) {
                fail(reason);
                continue;
            }
            if (!keysOnly) {
                adoptComponents(m_directory / toPath(id));
            }
            reserved.append(id);
            names.append(name);
            imported.append(name);
            ids.append(id);
            if (withLogic && !keysOnly) {
                confirmed.append(id);
            }
            wrote = true;
            continue;
        }
        QFile file(source);
        if (!file.open(QIODevice::ReadOnly)) {
            fail(tr("The file cannot be read."));
            continue;
        }
        const QByteArray bytes = file.read(kMostProfileBytes + 1);
        const input::LoadResult loaded = input::loadProfile(bytesOf(bytes));
        if (!loaded.ok()) {
            fail(problemText(loaded));
            continue;
        }
        const QString present = toQString(loaded.profile.meta.name);
        if (info.absoluteDir().canonicalPath() == library) {
            imported.append(present.isEmpty() ? info.completeBaseName() : present);
            const ProfileEntry* entry = find(info.completeBaseName());
            if (entry != nullptr)
                ids.append(entry->id);
            continue;
        }
        const QString name = present.isEmpty() ? info.completeBaseName() : uniqueName(present, names);
        const QString id = freeId(info.completeBaseName(), reserved);
        const QByteArray shown = present.isEmpty() || name == present ? bytes : withName(bytes, name);
        if (!write(m_directory / toPath(id + QStringLiteral(".json")), bytesOf(shown))) {
            fail(tr("The profile could not be saved."));
            continue;
        }
        reserved.append(id);
        names.append(name);
        imported.append(name);
        ids.append(id);
        wrote = true;
    }
    if (!confirmed.isEmpty()) {
        emit logicConfirmed(confirmed);
    }
    if (wrote) {
        reload();
    }
    return {{QStringLiteral("imported"), imported},
            {QStringLiteral("ids"), ids},
            {QStringLiteral("failed"), failed},
            {QStringLiteral("logic"), logic}};
}

QByteArray ProfileLibrary::contents(const QString& id) const
{
    const auto found = m_contents.find(id);
    return found != m_contents.end() ? found->second : QByteArray();
}

QString ProfileLibrary::importConverted(const QString& file, const QByteArray& bytes, QString& name, QString& reason)
{
    m_busy = false;
    const input::LoadResult loaded = input::loadProfile(bytesOf(bytes));
    if (!loaded.ok()) {
        reason = problemText(loaded);
        return {};
    }
    const QString stem = QFileInfo(file).completeBaseName();
    const QString id = freeId(fileStem(stem));
    const QString present = toQString(loaded.profile.meta.name);
    const QString chosen = present.isEmpty() ? stem : uniqueName(present);
    const QByteArray shown = present.isEmpty() || chosen == present ? bytes : withName(bytes, chosen);
    if (!write(m_directory / toPath(id + QStringLiteral(".json")), bytesOf(shown))) {
        reason = tr("The profile could not be saved.");
        return {};
    }
    name = chosen;
    reload();
    return id;
}

QString ProfileLibrary::applyAfterCreate(const QString& serial, const QString& id)
{
    if (m_applier == nullptr || serial.isEmpty() || find(id) == nullptr) {
        return {};
    }
    const ProfileApplyResult result = m_applier(serial, id);
    return result.ok ? result.previous : QString();
}

bool ProfileLibrary::undoApply(const QString& serial, const QString& applied, const QString& previous)
{
    if (m_applier == nullptr || serial.isEmpty() || applied.isEmpty()) {
        return false;
    }
    const ProfileEntry* current = find(applied);
    if (current == nullptr || current->profile == nullptr) {
        return false;
    }
    return m_applier(serial, previous).ok;
}

QVariantList ProfileLibrary::templates() const
{
    QVariantList list;
    for (const ProfileTemplate& each : kTemplates) {
        const std::optional<input::Profile> profile = templateProfile(each.id);
        if (!profile) {
            continue;
        }
        QStringList includes;
        for (const input::Control& control : profile->controls) {
            includes.append(toQString(templateText(control.name)));
        }
        list.append(QVariantMap{{QStringLiteral("id"), toQString(each.id)},
                                {QStringLiteral("name"), QCoreApplication::translate(kTemplateContext, each.name)},
                                {QStringLiteral("icon"), toQString(each.icon)},
                                {QStringLiteral("controls"), static_cast<int>(profile->controls.size())},
                                {QStringLiteral("includes"), includes},
                                {QStringLiteral("markers"), markersOf(*profile, false)},
                                {QStringLiteral("portraitMarkers"), markersOf(*profile, true)}});
    }
    return list;
}

QString ProfileLibrary::createFromTemplate(const QString& templateId, const QString& name, const QString& app,
                                           bool portrait)
{
    const std::string wanted = templateId.toStdString();
    const auto chosen = std::ranges::find(kTemplates, std::string_view(wanted), &ProfileTemplate::id);
    if (chosen == kTemplates.end() || app.toUtf8().size() > kMostPackageBytes) {
        return {};
    }
    std::optional<input::Profile> profile = templateProfile(chosen->id);
    if (!profile) {
        return {};
    }
    for (input::Control& control : profile->controls) {
        control.name = templateText(control.name);
    }
    const QString title = name.trimmed();
    profile->meta.name =
        limitedName(title.isEmpty() ? QCoreApplication::translate(kTemplateContext, chosen->name) : title).toStdString();
    profile->meta.app = app.toStdString();
    profile->meta.orientation = portrait ? input::Orientation::Portrait : input::Orientation::Landscape;
    return add(*profile);
}

QVariantMap ProfileLibrary::createAndApply(const QString& templateId, const QString& name, const QString& app,
                                           bool portrait, const QString& serial)
{
    QVariantMap made{{QStringLiteral("id"), QString()}, {QStringLiteral("applied"), false}};
    const QString id = createFromTemplate(templateId, name, app, portrait);
    made.insert(QStringLiteral("id"), id);
    if (id.isEmpty() || serial.isEmpty() || m_applier == nullptr) {
        return made;
    }
    const ProfileApplyResult result = m_applier(serial, id);
    made.insert(QStringLiteral("applied"), result.ok);
    made.insert(QStringLiteral("previous"), result.previous);
    return made;
}

QString ProfileLibrary::copyName(const QString& name) const
{
    QString base = name;
    QString copy = tr("%1 copy").arg(base);
    while (copy.toUtf8().size() > kMostNameBytes && !base.isEmpty()) {
        base.chop(1);
        copy = tr("%1 copy").arg(base.trimmed());
    }
    return copy;
}

QString ProfileLibrary::add(const input::Profile& profile)
{
    m_busy = false;
    input::Profile copy = profile;
    copy.meta.name = uniqueName(toQString(profile.meta.name)).toStdString();
    const std::string saved = input::saveProfile(copy);
    if (!input::loadProfile(saved).ok()) {
        return {};
    }
    const QString id = freeId(fileStem(toQString(profile.meta.name)));
    if (!write(m_directory / toPath(id + QStringLiteral(".json")), saved)) {
        return {};
    }
    reload();
    return id;
}

QString ProfileLibrary::duplicate(const QString& id)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    return entry == nullptr ? QString{} : duplicate(id, copyName(entry->name));
}

QString ProfileLibrary::duplicate(const QString& id, const QString& name)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->profile == nullptr) {
        return {};
    }
    input::Profile copy = *entry->profile;
    const QString stem = entry->readOnly() ? entry->id.section(u'/', -1) : entry->id;
    const bool asFolder = !entry->folder.empty() || !entry->extensionFolder.empty();
    return writeCopy(*entry, copy, name, stem + QStringLiteral("-copy"), {}, asFolder);
}

QString ProfileLibrary::writeCopy(const ProfileEntry& source, const input::Profile& profile, const QString& name,
                                  const QString& stem, const Fill& fill, bool asFolder)
{
    m_busy = false;
    if (name.trimmed().isEmpty()) {
        return {};
    }
    const QString shownName = uniqueName(name);
    input::Profile copy = profile;
    copy.meta.name = shownName.toStdString();
    const std::string saved = input::saveProfile(copy);
    if (!input::loadProfile(saved).ok()) {
        return {};
    }
    const QString target = freeId(stem.isEmpty() ? fileStem(shownName) : stem);
    const std::filesystem::path& origin = source.folder.empty() ? source.extensionFolder : source.folder;
    if (asFolder) {
        const std::filesystem::path destination = m_directory / toPath(target);
        bool filled = true;
        bool busy = false;
        if (!origin.empty()) {
            const ext::ArchiveListing listing = ext::inspectDirectory(origin, {}, unpacked());
            filled = listing.ok() && copyListed(listing, origin, destination);
        } else {
            std::error_code made;
            std::filesystem::create_directories(destination, made);
            std::error_code kind;
            filled = !made && std::filesystem::is_directory(destination, kind) && !kind;
        }
        if (filled && fill) {
            filled = fill(destination, busy);
        }
        if (!filled || !write(destination / profileFile(), saved)) {
            std::error_code ignored;
            std::filesystem::remove_all(destination, ignored);
            if (!filled) {
                m_busy = busy;
            }
            return {};
        }
        if (!source.readOnly()) {
            emit profileDuplicated(source.id, target);
        } else if (!logicFilesIn(pathText(destination), true).isEmpty()) {
            emit logicConfirmed({target});
        }
        reload();
        return target;
    }
    if (!write(m_directory / toPath(target + QStringLiteral(".json")), saved)) {
        return {};
    }
    reload();
    return target;
}

QString ProfileLibrary::ensureFolder(const QString& id)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly() || entry->profile == nullptr) {
        return {};
    }
    if (!entry->folder.empty()) {
        return pathText(entry->folder);
    }
    const auto contents = m_contents.find(id);
    if (contents == m_contents.end()) {
        return {};
    }
    const std::filesystem::path original = entry->path;
    const std::filesystem::path folder = m_directory / toPath(id);
    std::error_code error;
    const bool existed = std::filesystem::exists(folder, error);
    if (!error && !existed) {
        std::filesystem::create_directory(folder, error);
    }
    if (error) {
        return {};
    }
    if (!write(folder / profileFile(), bytesOf(contents->second))) {
        if (!existed) {
            std::error_code ignored;
            std::filesystem::remove(folder, ignored);
        }
        return {};
    }
    if (const std::error_code removed = platform::removeFile(original)) {
        qWarning("profile %s: now a folder; the old file could not be removed (error %d) and is ignored",
                 qUtf8Printable(pathText(original)), removed.value());
    }
    reload();
    return pathText(folder);
}

bool ProfileLibrary::setApp(const QString& id, const QString& package)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly() || entry->profile == nullptr ||
        package.toUtf8().size() > kMostPackageBytes) {
        return false;
    }
    input::Profile linked = *entry->profile;
    linked.meta.app = package.toStdString();
    const auto current = m_contents.find(id);
    const std::string saved = current != m_contents.end()
                                  ? input::saveProfile(linked, bytesOf(current->second))
                                  : input::saveProfile(linked);
    if (!write(entry->path, saved)) {
        return false;
    }
    reload();
    return true;
}

bool ProfileLibrary::rename(const QString& id, const QString& name)
{
    m_busy = false;
    m_renameProblem.clear();
    const ProfileEntry* entry = find(id);
    const QString title = name.trimmed();
    if (entry == nullptr) {
        m_renameProblem = tr("The profile is no longer there");
        return false;
    }
    if (entry->readOnly()) {
        m_renameProblem = tr("A profile from an extension cannot be renamed");
        return false;
    }
    if (entry->profile == nullptr) {
        m_renameProblem = entry->error;
        return false;
    }
    if (title.isEmpty()) {
        m_renameProblem = tr("The name cannot be empty");
        return false;
    }
    if (!fitsName(title)) {
        m_renameProblem = tr("The name must be 64 characters or fewer, on one line");
        return false;
    }
    if (toQString(entry->profile->meta.name) == title) {
        return true;
    }
    if (nameTakenBy(title, id)) {
        m_renameProblem = tr("Another profile is called %1").arg(title);
        return false;
    }
    input::Profile renamed = *entry->profile;
    renamed.meta.name = title.toStdString();
    const auto current = m_contents.find(id);
    const std::string saved = current != m_contents.end()
                                  ? input::saveProfile(renamed, bytesOf(current->second))
                                  : input::saveProfile(renamed);
    if (!write(entry->path, saved)) {
        if (m_busy) {
            m_renameProblem = tr("Another program is using the file");
        }
        return false;
    }
    reload();
    return true;
}

bool ProfileLibrary::nameTakenBy(const QString& name, const QString& exceptId) const
{
    return std::ranges::any_of(
        m_entries, [&](const ProfileEntry& entry) { return entry.id != exceptId && entry.name == name; });
}

bool ProfileLibrary::save(const QString& id, const input::Profile& profile)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr) {
        return false;
    }
    if (entry->readOnly()) {
        return savePatch(*entry, profile);
    }
    const auto current = m_contents.find(id);
    const std::string saved = current != m_contents.end() ? input::saveProfile(profile, bytesOf(current->second))
                                                         : input::saveProfile(profile);
    if (!write(entry->path, saved)) {
        return false;
    }
    reload();
    return true;
}

bool ProfileLibrary::restore(const QString& id)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || !entry->readOnly() || !entry->userPatch) {
        return false;
    }
    const std::error_code error = platform::removeFile(patchPath(id));
    m_busy = platform::fileBusy(error);
    reload();
    return !error;
}

bool ProfileLibrary::remove(const QString& id)
{
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly()) {
        return false;
    }
    const QString path = pathText(entry->folder.empty() ? entry->path : entry->folder);
    const QString kept = m_keep ? m_keep(path, entry->name, entry->app) : QString{};
    const bool removed = m_keep ? kept.isEmpty() : m_discard(path);
    if (removed) {
        emit profileRemoved(id);
    }
    reload();
    return removed;
}

void ProfileLibrary::setKeep(Keep keep)
{
    m_keep = std::move(keep);
}

bool ProfileLibrary::exportTo(const QString& id, const QUrl& target) const
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    const auto contents = m_contents.find(id);
    if (entry == nullptr || contents == m_contents.end() || !target.isLocalFile()) {
        return false;
    }
    const QString file = target.toLocalFile();
    if (hasSuffix(file, u".json")) {
        return write(toPath(file), bytesOf(contents->second));
    }
    if (!entry->folder.empty()) {
        const std::vector<std::filesystem::path> carried = carriedComponents(entry->profile.get());
        if (carried.empty()) {
            return ext::packDirectory(entry->folder, toPath(file), {}, unpacked()).empty();
        }
        const QTemporaryDir temporary;
        if (!temporary.isValid()) {
            return false;
        }
        const std::filesystem::path staging = toPath(temporary.path()) / "profile";
        std::error_code error;
        std::filesystem::copy(entry->folder, staging, std::filesystem::copy_options::recursive, error);
        for (const std::filesystem::path& folder : carried) {
            if (!error) {
                std::filesystem::create_directories(staging / "components", error);
            }
            if (!error) {
                std::filesystem::copy(folder, staging / "components" / folder.filename(),
                                      std::filesystem::copy_options::recursive, error);
            }
        }
        return !error && ext::packDirectory(staging, toPath(file), {}, unpacked()).empty();
    }
    const QTemporaryDir temporary;
    if (!temporary.isValid()) {
        return false;
    }
    const std::filesystem::path staging = toPath(temporary.path()) / "profile";
    std::error_code error;
    std::filesystem::create_directories(staging, error);
    if (!error) {
        error = platform::writeFileAtomically(staging / profileFile(), bytesOf(contents->second));
    }
    if (error) {
        return false;
    }
    return ext::packDirectory(staging, toPath(file), {}, unpacked()).empty();
}

bool ProfileLibrary::exportPackage(const QString& id, const QString& fileOrUrl) const
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    const std::optional<std::filesystem::path> target = exportTarget(fileOrUrl);
    if (entry == nullptr || entry->readOnly() || entry->profile == nullptr || !target) {
        return false;
    }
    const ExportedProfile exported{
        .id = entry->id, .name = entry->name, .folder = entry->folder, .profile = *entry->profile};
    return exportProfilePackage(exported, carriedChain(entry->profile.get()), *target);
}

QVariantList ProfileLibrary::exportChoices(const QString& id) const
{
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->profile == nullptr) {
        return {};
    }
    return {QVariantMap{{QStringLiteral("format"), QStringLiteral("profile")},
                        {QStringLiteral("kind"), QStringLiteral("profile")},
                        {QStringLiteral("title"), tr("GameScrcpy profile")},
                        {QStringLiteral("detail"), QStringLiteral(".gsprofile")},
                        {QStringLiteral("suffix"), QStringLiteral("gsprofile")}},
            QVariantMap{{QStringLiteral("format"), QStringLiteral("extension")},
                        {QStringLiteral("kind"), QStringLiteral("extension")},
                        {QStringLiteral("title"), tr("Extension package")},
                        {QStringLiteral("detail"), QStringLiteral(".gsext")},
                        {QStringLiteral("suffix"), QStringLiteral("gsext")}}};
}

QVariantMap ProfileLibrary::exportWith(const QString& id, const QString& format, const QUrl& target, bool withLogic,
                                       bool withVision)
{
    m_busy = false;
    QVariantMap outcome{{QStringLiteral("ok"), false}};
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->profile == nullptr) {
        outcome.insert(QStringLiteral("problem"), tr("This profile is no longer there."));
        return outcome;
    }
    const std::optional<std::filesystem::path> path = target.isLocalFile() ? exportTarget(target.toLocalFile())
                                                                          : std::nullopt;
    if (!path) {
        outcome.insert(QStringLiteral("problem"), tr("Choose a file on this computer to export to."));
        return outcome;
    }
    if (format == u"extension") {
        if (entry->readOnly()) {
            outcome.insert(QStringLiteral("problem"),
                           tr("A profile from an extension cannot be packed again; copy it to your profiles first."));
            return outcome;
        }
        const QTemporaryDir temporary;
        if (!temporary.isValid()) {
            return outcome;
        }
        bool ok = false;
        const std::filesystem::path staging = stagingFor(*entry, temporary, withLogic, withVision, ok);
        if (!ok) {
            return outcome;
        }
        ExportedProfile exported{.id = entry->id, .name = entry->name, .folder = staging, .profile = *entry->profile};
        outcome.insert(QStringLiteral("ok"),
                       exportProfilePackage(exported, carriedChain(entry->profile.get()), *path));
        return outcome;
    }
    if (format != u"profile") {
        outcome.insert(QStringLiteral("problem"), tr("This format is no longer offered."));
        return outcome;
    }
    if (hasSuffix(pathText(*path), u".json")) {
        const auto contents = m_contents.find(id);
        outcome.insert(QStringLiteral("ok"),
                       contents != m_contents.end() && write(*path, bytesOf(contents->second)));
        return outcome;
    }
    const QTemporaryDir temporary;
    if (!temporary.isValid()) {
        return outcome;
    }
    bool ok = false;
    const std::filesystem::path staging = stagingFor(*entry, temporary, withLogic, withVision, ok);
    if (!ok || !ext::packDirectory(staging, *path, {}, unpacked()).empty()) {
        return outcome;
    }
    outcome.insert(QStringLiteral("ok"), true);
    return outcome;
}

std::filesystem::path ProfileLibrary::stagingFor(const ProfileEntry& entry, const QTemporaryDir& temporary,
                                                 bool withLogic, bool withVision, bool& ok) const
{
    ok = false;
    const std::filesystem::path staging = toPath(temporary.path()) / "profile";
    std::error_code error;
    std::filesystem::create_directories(staging, error);
    const auto contents = m_contents.find(entry.id);
    if (error || contents == m_contents.end() ||
        platform::writeFileAtomically(staging / profileFile(), bytesOf(contents->second))) {
        return staging;
    }
    if (entry.folder.empty()) {
        ok = true;
        return staging;
    }
    const ext::ArchiveListing listing = ext::inspectDirectory(entry.folder, {}, unpacked());
    if (!listing.ok()) {
        return staging;
    }
    for (const ext::ArchiveEntry& file : listing.files) {
        const bool logic = isLogicPath(file.path);
        if (file.path == "profile.json" || (!withLogic && logic) || (!withVision && file.path.starts_with("res/"))) {
            continue;
        }
        const std::filesystem::path relative = toPath(QString::fromStdString(file.path));
        std::filesystem::create_directories((staging / relative).parent_path(), error);
        if (!error) {
            std::filesystem::copy_file(entry.folder / relative, staging / relative, error);
        }
        if (error) {
            return staging;
        }
    }
    for (const std::filesystem::path& folder : carriedComponents(entry.profile.get())) {
        std::filesystem::create_directories(staging / "components", error);
        if (!error) {
            std::filesystem::copy(folder, staging / "components" / folder.filename(),
                                  std::filesystem::copy_options::recursive, error);
        }
        if (error) {
            return staging;
        }
    }
    ok = true;
    return staging;
}

QVariantList ProfileLibrary::usersOf(const QString& ref) const
{
    const std::string wanted = ref.toStdString();
    QVariantList users;
    for (const ProfileEntry& entry : m_entries) {
        if (entry.profile == nullptr) {
            continue;
        }
        const auto count = std::ranges::count_if(entry.profile->controls, [&](const input::Control& control) {
            return input::componentRef(control) == wanted;
        });
        if (count > 0) {
            users.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                     {QStringLiteral("name"), entry.name},
                                     {QStringLiteral("count"), static_cast<int>(count)}});
        }
    }
    return users;
}

QVariantMap ProfileLibrary::usage() const
{
    QVariantMap all;
    for (const ProfileEntry& entry : m_entries) {
        if (entry.profile == nullptr) {
            continue;
        }
        QHash<QString, int> counts;
        for (const input::Control& control : entry.profile->controls) {
            const std::string ref = input::componentRef(control);
            if (ref.empty()) {
                continue;
            }
            ++counts[QString::fromStdString(ref)];
        }
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
            QVariantList users = all.value(it.key()).toList();
            users.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                     {QStringLiteral("name"), entry.name},
                                     {QStringLiteral("count"), it.value()}});
            all.insert(it.key(), users);
        }
    }
    return all;
}

void ProfileLibrary::adoptComponents(const std::filesystem::path& folder)
{
    const std::filesystem::path carried = folder / "components";
    std::error_code error;
    if (!std::filesystem::is_directory(carried, error)) {
        return;
    }
    std::map<std::string, std::string> renamed;
    if (ComponentLibrary* library = ComponentLibrary::instance()) {
        std::vector<QString> before;
        for (const ComponentEntry& entry : library->entries()) {
            before.push_back(entry.ref);
        }
        std::vector<std::filesystem::path> fresh;
        for (std::filesystem::directory_iterator it(carried, error), end; !error && it != end; it.increment(error)) {
            std::error_code kind;
            if (!it->is_directory(kind)) {
                continue;
            }
            const QString installed = library->install(it->path());
            if (!installed.isEmpty()) {
                renamed.emplace("mine/" + pathText(it->path().filename()).toStdString(), installed.toStdString());
                if (std::ranges::find(before, installed) == before.end()) {
                    fresh.push_back(library->folderOf(installed));
                }
            }
        }
        if (relinkBases(fresh, renamed)) {
            library->reload();
        }
    }
    std::error_code ignored;
    std::filesystem::remove_all(carried, ignored);
    if (renamed.empty()) {
        return;
    }
    std::string profileBytes;
    if (platform::readFile(folder / "profile.json", static_cast<std::size_t>(kMostProfileBytes + 1), profileBytes,
                           platform::WhenBusy::GiveUp)) {
        return;
    }
    const QByteArray bytes(profileBytes.data(), static_cast<qsizetype>(profileBytes.size()));
    input::LoadResult loaded = input::loadProfile(bytesOf(bytes));
    if (!loaded.ok()) {
        return;
    }
    bool changed = false;
    for (input::Control& control : loaded.profile.controls) {
        auto* placed = std::get_if<input::ComponentControl>(&control.kind);
        std::string& ref = placed != nullptr ? placed->component : control.component;
        if (const auto found = renamed.find(ref); found != renamed.end() && found->second != ref) {
            ref = found->second;
            changed = true;
        }
    }
    if (changed) {
        static_cast<void>(write(folder / "profile.json", input::saveProfile(loaded.profile, bytesOf(bytes))));
    }
}

bool ProfileLibrary::write(const std::filesystem::path& path, std::string_view contents) const
{
    const std::error_code error = platform::writeFileAtomically(path, contents);
    m_busy = platform::fileBusy(error);
    return !error;
}

QString ProfileLibrary::exportName(const QString& id) const
{
    const ProfileEntry* entry = find(id);
    if (entry == nullptr) {
        return {};
    }
    return entry->id.section(u'/', -1) + (entry->folder.empty() ? QStringLiteral(".json") : QStringLiteral(".gsprofile"));
}

QString ProfileLibrary::nameOf(const QString& id) const
{
    const ProfileEntry* entry = find(id);
    return entry == nullptr ? QString() : entry->displayName;
}

void ProfileLibrary::reveal(const QString& id) const
{
    if (const ProfileEntry* entry = find(id); entry != nullptr && !entry->readOnly()) {
        const std::filesystem::path& shown = entry->folder.empty() ? entry->path : entry->folder;
        QProcess::startDetached(QStringLiteral("explorer.exe"),
                                {QStringLiteral("/select,"), QDir::toNativeSeparators(pathText(shown))});
    }
}

QString ProfileLibrary::openFolder() const
{
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(folder()))) {
        return tr("The profiles folder could not be opened");
    }
    return {};
}

namespace {

QVariantMap migrationResultOf(const bp::MigrationState& state)
{
    QVariantMap made;
    made.insert(QStringLiteral("needed"), state.needed);
    made.insert(QStringLiteral("done"), state.done);
    made.insert(QStringLiteral("partial"), state.partial);
    made.insert(QStringLiteral("backup"), toQString(state.backup));
    made.insert(QStringLiteral("problem"), toQString(state.problem));
    QStringList written;
    for (const std::string& file : state.written) {
        written.append(toQString(file));
    }
    QStringList removed;
    for (const std::string& file : state.removed) {
        removed.append(toQString(file));
    }
    QStringList problems;
    for (const std::string& text : state.problems) {
        problems.append(toQString(text));
    }
    QStringList skipped;
    for (const std::string& text : state.skipped) {
        skipped.append(toQString(text));
    }
    made.insert(QStringLiteral("written"), written);
    made.insert(QStringLiteral("removed"), removed);
    made.insert(QStringLiteral("problems"), problems);
    made.insert(QStringLiteral("skipped"), skipped);
    return made;
}

}

QVariantMap ProfileLibrary::migrationState(const QString& id) const
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly() || entry->folder.empty()) {
        return {};
    }
    return migrationResultOf(bp::migrationState(entry->folder));
}

QVariantMap ProfileLibrary::migrate(const QString& id)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly() || entry->folder.empty()) {
        return {};
    }
    const QVariantMap made = migrationResultOf(bp::migrateProfile(entry->folder));
    reload();
    return made;
}

QVariantMap ProfileLibrary::undoMigration(const QString& id)
{
    m_busy = false;
    const ProfileEntry* entry = find(id);
    if (entry == nullptr || entry->readOnly() || entry->folder.empty()) {
        return {};
    }
    std::string problem;
    const bool undone = bp::restoreMigration(entry->folder, problem);
    QVariantMap made = migrationResultOf(bp::migrationState(entry->folder));
    made.insert(QStringLiteral("problem"), undone ? QString() : toQString(problem));
    reload();
    return made;
}

void ProfileLibrary::setExtensionProfiles(std::vector<ExtensionProfile> profiles)
{
    if (profiles == m_extensionProfiles) {
        return;
    }
    m_extensionProfiles = std::move(profiles);
    reload();
}

void ProfileLibrary::reload()
{
    std::vector<ProfileEntry> entries;
    std::map<QString, QByteArray> contents;
    std::vector<std::filesystem::path> files;
    std::vector<std::filesystem::path> incomplete;
    std::error_code error;
    for (std::filesystem::directory_iterator it(m_directory, error), end; !error && it != end; it.increment(error)) {
        const std::filesystem::path& path = it->path();
        const std::wstring leaf = path.filename().wstring();
        std::error_code kind;
        if (it->is_directory(kind)) {
            std::error_code missing;
            if (leaf.starts_with(L'.') || leaf == L"patches") {
                continue;
            }
            if (!std::filesystem::is_regular_file(path / profileFile(), missing)) {
                incomplete.push_back(path);
                continue;
            }
            QByteArray bytes;
            ProfileEntry entry = read(path / profileFile(), QString::fromStdWString(leaf), bytes);
            entry.folder = path;
            entry.logic = !logicEntryOf(path).empty();
            entry.modified = QFileInfo(pathText(path / profileFile())).lastModified();
            contents.emplace(entry.id, std::move(bytes));
            entries.push_back(std::move(entry));
        } else if (it->is_regular_file(kind) &&
                   QString::fromStdWString(path.extension().wstring()).compare(u".json", Qt::CaseInsensitive) == 0) {
            files.push_back(path);
        }
    }
    for (const std::filesystem::path& path : files) {
        const QString id = QString::fromStdWString(path.stem().wstring());
        if (contents.contains(id)) {
            qWarning("profile %s: a folder with the same name is used instead", qUtf8Printable(pathText(path)));
            continue;
        }
        QByteArray bytes;
        ProfileEntry entry = read(path, id, bytes);
        entry.modified = QFileInfo(pathText(path)).lastModified();
        contents.emplace(entry.id, std::move(bytes));
        entries.push_back(std::move(entry));
    }
    if (error) {
        setScanProblem(tr("The folder of profiles cannot be read: %1")
                           .arg(QString::fromStdString(error.message())));
        return;
    }
    setScanProblem({});
    std::vector<ProfileEntry> contributed;
    for (const ExtensionProfile& source : m_extensionProfiles) {
        ProfileEntry entry;
        entry.id = source.id;
        entry.name = source.id.section(u'/', -1);
        entry.extensionId = source.extensionId;
        entry.extensionName = source.extensionName;
        entry.version = source.version;
        entry.patchedBy = source.patchedBy;
        entry.patchCounts = source.patchCounts;
        entry.conflicts = source.conflicts;
        entry.extensionFolder = source.folder;
        entry.logic = !source.folder.empty() && !logicEntryOf(source.folder).empty();
        QByteArray shown = source.json;
        applyUserPatch(entry, shown);
        describe(entry, shown);
        contents.emplace(entry.id, std::move(shown));
        contributed.push_back(std::move(entry));
    }
    const auto byName = [](const ProfileEntry& a, const ProfileEntry& b) {
        const int order = QString::localeAwareCompare(a.name, b.name);
        return order != 0 ? order < 0 : a.id < b.id;
    };
    std::ranges::sort(entries, byName);
    std::ranges::sort(contributed, byName);
    std::ranges::move(contributed, std::back_inserter(entries));
    assignDisplayNames(entries);

    QStringList changed;
    for (const auto& [id, bytes] : contents) {
        const auto before = m_contents.find(id);
        if (before != m_contents.end() && before->second != bytes) {
            changed.append(id);
        }
    }
    const QStringList rewritten = changed;
    QStringList listed;
    QVariantList next;
    next.reserve(static_cast<qsizetype>(entries.size()));
    for (const ProfileEntry& entry : entries) {
        listed.append(entry.id);
        next.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                {QStringLiteral("name"), entry.name},
                                {QStringLiteral("displayName"), entry.displayName},
                                {QStringLiteral("app"), entry.app},
                                {QStringLiteral("portrait"), entry.portrait},
                                {QStringLiteral("controls"), entry.controls},
                                {QStringLiteral("warnings"), entry.warnings},
                                {QStringLiteral("error"), entry.error},
                                {QStringLiteral("errorDetail"), entry.errorDetail},
                                {QStringLiteral("markers"), entry.markers},
                                {QStringLiteral("modified"), entry.modified},
                                {QStringLiteral("readOnly"), entry.readOnly()},
                                {QStringLiteral("extensionName"), entry.extensionName},
                                {QStringLiteral("version"), entry.version},
                                {QStringLiteral("patchedBy"), entry.patchedBy},
                                {QStringLiteral("patchCounts"), entry.patchCounts},
                                {QStringLiteral("conflicts"), entry.conflicts},
                                {QStringLiteral("userPatch"), entry.userPatch},
                                {QStringLiteral("userEdits"), entry.userEdits},
                                {QStringLiteral("userPatchProblem"), entry.userPatchProblem},
                                {QStringLiteral("folder"), !entry.folder.empty()},
                                {QStringLiteral("logic"), entry.logic}});
    }
    const auto touch = [&changed](const QString& id) {
        if (!id.isEmpty() && !changed.contains(id)) {
            changed.append(id);
        }
    };
    QHash<QString, QVariantMap> wasListed;
    for (const QVariant& row : m_list) {
        const QVariantMap map = row.toMap();
        const QString id = map.value(QStringLiteral("id")).toString();
        if (!id.isEmpty()) {
            wasListed.insert(id, map);
        }
    }
    for (qsizetype at = 0; at < next.size(); ++at) {
        const QString id = listed.at(at);
        const auto before = wasListed.constFind(id);
        if (before == wasListed.constEnd() || *before != next.at(at).toMap()) {
            touch(id);
        }
    }
    for (const QString& id : wasListed.keys()) {
        if (!listed.contains(id)) {
            touch(id);
        }
    }
    for (ProfileEntry& entry : entries) {
        const ProfileEntry* old = find(entry.id);
        const auto before = m_contents.find(entry.id);
        if (entry.profile != nullptr && old != nullptr && old->profile != nullptr && old->path == entry.path &&
            before != m_contents.end() && before->second == contents[entry.id]) {
            entry.profile = old->profile;
        }
    }
    m_entries = std::move(entries);
    m_contents = std::move(contents);
    m_list = std::move(next);

    const QStringList watched = m_watcher.files() + m_watcher.directories();
    if (!watched.isEmpty()) {
        m_watcher.removePaths(watched);
    }
    m_watcher.addPath(folder());
    for (const std::filesystem::path& waiting : incomplete) {
        m_watcher.addPath(pathText(waiting));
    }
    for (const ProfileEntry& entry : m_entries) {
        if (!entry.readOnly()) {
            m_watcher.addPath(pathText(entry.path));
        }
        if (!entry.folder.empty()) {
            m_watcher.addPath(pathText(entry.folder));
        }
    }
    emit entriesChanged(changed);
    for (const QString& id : rewritten) {
        emit profileChanged(id);
    }
    requestStats();
}

void ProfileLibrary::setScanProblem(QString text)
{
    if (m_scanProblem == text) {
        return;
    }
    m_scanProblem = std::move(text);
    emit scanProblemChanged();
}

void ProfileLibrary::assignDisplayNames(std::vector<ProfileEntry>& entries) const
{
    std::map<QString, int> taken;
    for (ProfileEntry& entry : entries) {
        entry.displayName = entry.name;
        const QString key = entry.name.toCaseFolded();
        int& count = taken[key];
        ++count;
        if (count > 1) {
            entry.displayName = QStringLiteral("%1 (%2)").arg(entry.name).arg(count);
        }
    }
}

void ProfileLibrary::requestStats()
{
    if (m_statsBusy) {
        m_statsPending = true;
        return;
    }
    if (QCoreApplication::instance() == nullptr) {
        return;
    }
    std::vector<ProfileStatJob> jobs;
    jobs.reserve(m_entries.size());
    for (const ProfileEntry& entry : m_entries) {
        jobs.push_back({.id = entry.id,
                        .folder = entry.folder.empty() ? entry.extensionFolder : entry.folder,
                        .profile = entry.profile,
                        .patchEdits = entry.userEdits,
                        .controls = entry.controls,
                        .conflicts = 0});
    }
    m_statsBusy = true;
    const quint64 generation = ++m_statsGeneration;
    const QPointer<ProfileLibrary> self(this);
    QThreadPool::globalInstance()->start([self, jobs = std::move(jobs), generation] {
        QVariantMap made;
        for (const ProfileStatJob& job : jobs) {
            made.insert(job.id, statsMap(profileStatsOf(job)));
        }
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, generation, made = std::move(made)] {
                if (self != nullptr) {
                    self->statsReady(generation, made);
                }
            },
            Qt::QueuedConnection);
    });
}

void ProfileLibrary::statsReady(quint64 generation, const QVariantMap& made)
{
    m_statsBusy = false;
    if (generation == m_statsGeneration && m_stats != made) {
        m_stats = made;
        emit statsChanged();
    }
    if (m_statsPending) {
        m_statsPending = false;
        requestStats();
    }
}

ProfileEntry ProfileLibrary::read(const std::filesystem::path& path, const QString& id, QByteArray& contents) const
{
    ProfileEntry entry;
    entry.path = path;
    entry.id = id;
    entry.name = entry.id;
    std::string bytes;
    const std::error_code error = platform::readFile(path, static_cast<std::size_t>(kMostProfileBytes + 1), bytes,
                                                     platform::WhenBusy::GiveUp);
    if (error) {
        const ProblemText::Message message =
            ProblemText::of(error == std::errc::file_too_large ? "profile.too-large" : "profile.unreadable");
        entry.error = message.summary;
        return entry;
    }
    contents = QByteArray(bytes.data(), static_cast<qsizetype>(bytes.size()));
    describe(entry, contents);
    return entry;
}

void ProfileLibrary::describe(ProfileEntry& entry, const QByteArray& contents) const
{
    const input::LoadResult loaded = input::loadProfile(bytesOf(contents));
    if (!loaded.profile.meta.name.empty()) {
        entry.name = toQString(loaded.profile.meta.name);
    }
    entry.app = toQString(loaded.profile.meta.app);
    entry.portrait = loaded.profile.meta.orientation == input::Orientation::Portrait;
    entry.controls = static_cast<int>(loaded.profile.controls.size());
    entry.warnings = static_cast<int>(std::ranges::count_if(
        loaded.diagnostics, [](const input::Diagnostic& d) { return d.severity == input::Severity::Warning; }));
    if (!loaded.ok()) {
        const ProblemText::Message message = problemOf(loaded, contents);
        entry.error = message.summary;
        entry.errorDetail = message.detail;
        return;
    }
    entry.profile = std::make_shared<const input::Profile>(loaded.profile);
    entry.markers = markersOf(*entry.profile, entry.portrait);
}

std::filesystem::path ProfileLibrary::patchPath(const QString& id) const
{
    const qsizetype slash = id.lastIndexOf(u'/');
    if (slash <= 0 || slash + 1 >= id.size()) {
        return {};
    }
    return m_directory / "patches" / toPath(id.left(slash)) / toPath(id.mid(slash + 1) + QStringLiteral(".json"));
}

void ProfileLibrary::applyUserPatch(ProfileEntry& entry, QByteArray& contents) const
{
    const std::filesystem::path path = patchPath(entry.id);
    if (path.empty()) {
        return;
    }
    QFile file(pathText(path));
    if (!file.exists()) {
        return;
    }
    entry.userPatch = true;
    entry.modified = QFileInfo(file).lastModified();
    std::string patchBytes;
    const std::error_code readError = platform::readFile(
        path, static_cast<std::size_t>(kMostProfileBytes + 1), patchBytes, platform::WhenBusy::GiveUp);
    if (readError) {
        entry.userPatchProblem = tr("Your changes to this profile cannot be read.");
        return;
    }
    const QByteArray patch(patchBytes.data(), static_cast<qsizetype>(patchBytes.size()));
    const input::PatchOutcome outcome = input::applyPatch(bytesOf(contents), bytesOf(patch));
    if (!outcome.applied) {
        entry.userPatchProblem = tr("Your changes no longer fit this profile.");
        return;
    }
    contents = QByteArray::fromStdString(outcome.profile);
    entry.userEdits = editsIn(outcome, patch);
}

bool ProfileLibrary::savePatch(const ProfileEntry& entry, const input::Profile& profile)
{
    const auto source = std::ranges::find(m_extensionProfiles, entry.id, &ExtensionProfile::id);
    const std::filesystem::path path = patchPath(entry.id);
    if (source == m_extensionProfiles.end() || path.empty()) {
        return false;
    }
    const input::LoadResult base = input::loadProfile(bytesOf(source->json));
    if (!base.ok()) {
        return false;
    }
    const input::ProfileDiff diff = input::diffProfiles(base.profile, profile);
    if (!diff.exact) {
        return false;
    }
    std::error_code error;
    if (diff.empty) {
        std::filesystem::remove(path, error);
        reload();
        return !error;
    }
    const input::PatchOutcome outcome = input::applyPatch(bytesOf(source->json), diff.patch);
    const input::LoadResult wanted = input::loadProfile(input::saveProfile(profile));
    if (!outcome.applied || !wanted.ok() || input::loadProfile(outcome.profile).profile != wanted.profile) {
        return false;
    }
    std::filesystem::create_directories(path.parent_path(), error);
    if (error || !write(path, diff.patch)) {
        return false;
    }
    reload();
    return true;
}

QString ProfileLibrary::freeId(const QString& base, const QStringList& reserved) const
{
    const QString stem = base.isEmpty() ? QStringLiteral("profile") : base;
    const auto taken = [&](const QString& id) {
        return QFileInfo::exists(pathText(m_directory / toPath(id + QStringLiteral(".json")))) ||
               QFileInfo::exists(pathText(m_directory / toPath(id))) || reserved.contains(id, Qt::CaseInsensitive);
    };
    if (!taken(stem)) {
        return stem;
    }
    for (int n = 2;; ++n) {
        const QString candidate = stem + u'-' + QString::number(n);
        if (!taken(candidate)) {
            return candidate;
        }
    }
}

QString ProfileLibrary::uniqueName(const QString& name, const QStringList& reserved) const
{
    const QString base = name.trimmed();
    if (base.isEmpty()) {
        return base;
    }
    const auto taken = [&](const QString& candidate) {
        if (reserved.contains(candidate, Qt::CaseInsensitive)) {
            return true;
        }
        return std::ranges::any_of(m_entries, [&candidate](const ProfileEntry& entry) {
            return QString::compare(entry.name, candidate, Qt::CaseInsensitive) == 0;
        });
    };
    if (!taken(base)) {
        return base;
    }
    for (int n = 2;; ++n) {
        const QString suffix = QStringLiteral(" (%1)").arg(n);
        QString stem = base;
        while (stem.size() + suffix.size() > kMostNameChars && !stem.isEmpty()) {
            stem.chop(1);
            if (!stem.isEmpty() && stem.back().isHighSurrogate()) {
                stem.chop(1);
            }
        }
        const QString candidate = stem.trimmed() + suffix;
        if (!taken(candidate)) {
            return candidate;
        }
    }
}

std::string logicEntryOf(const std::filesystem::path& folder)
{
    for (const char* name : {"logic.ts", "logic.js", "logic.gsbp"}) {
        std::error_code error;
        if (std::filesystem::is_regular_file(folder / name, error)) {
            return name;
        }
    }
    std::error_code error;
    const std::string start =
        std::string(bp::kGlobalFolder) + "/" + bp::roleFileName(bp::FileRole::Start) + std::string(bp::kExtension);
    if (std::filesystem::is_regular_file(folder / std::filesystem::path(std::u8string(start.begin(), start.end())),
                                         error)) {
        return start;
    }
    const std::string keys(bp::kKeyFolder);
    const bool parts =
        !script::controlModules(folder).empty() ||
        std::filesystem::is_directory(folder / std::filesystem::path(std::u8string(keys.begin(), keys.end())), error);
    return parts ? std::string("logic.ts") : std::string();
}

ProfileChoice chooseForApp(const ProfileLibrary& library,
                           const std::map<std::string, std::string, std::less<>>& remembered,
                           const QString& package, const QString& current)
{
    if (package.isEmpty()) {
        return {};
    }
    QString chosen;
    bool decided = false;
    if (const auto found = remembered.find(package.toStdString()); found != remembered.end()) {
        const QString id = QString::fromStdString(found->second);
        if (id.isEmpty() || library.profile(id) != nullptr) {
            chosen = id;
            decided = true;
        }
    }
    if (!decided) {
        if (const ProfileEntry* linked = library.linkedTo(package)) {
            chosen = linked->id;
            decided = true;
        }
    }
    if (!decided) {
        const ProfileEntry* inUse = library.find(current);
        if (inUse == nullptr || inUse->app.isEmpty()) {
            return {};
        }
    }
    if (chosen == current) {
        return {};
    }
    return {.change = true, .id = chosen};
}

bool offersStart(const ProfileLibrary& library, const std::map<std::string, std::string, std::less<>>& remembered,
                 const std::vector<std::string>& closed, const QString& package, bool game)
{
    if (package.isEmpty() || library.linkedTo(package) != nullptr) {
        return false;
    }
    const std::string key = package.toStdString();
    if (std::ranges::find(closed, key) != closed.end()) {
        return false;
    }
    if (const auto found = remembered.find(key); found != remembered.end()) {
        return !found->second.empty() && library.profile(QString::fromStdString(found->second)) == nullptr;
    }
    return game;
}

QString ProfileLibrary::problemText(const input::LoadResult& loaded) const
{
    return problemOf(loaded, {}).summary;
}

}
