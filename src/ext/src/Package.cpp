#include "gs/ext/Package.h"

#include "gs/ext/Archive.h"
#include "gs/ext/FilterSource.h"
#include "gs/ext/Signing.h"

#include <gs/platform/AtomicFile.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <system_error>
#include <utility>

namespace gs::ext {

namespace {

namespace fs = std::filesystem;

using Reader = std::function<std::optional<std::string>(std::string_view path, std::uint64_t maxBytes)>;

fs::path pathOf(std::string_view text)
{
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

std::string textOf(const fs::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::optional<std::string> readFrom(const fs::path& directory, std::string_view path, std::uint64_t maxBytes)
{
    std::ifstream in(directory / pathOf(path), std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::string text(static_cast<std::size_t>(maxBytes) + 1, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (in.bad()) {
        return std::nullopt;
    }
    text.resize(static_cast<std::size_t>(in.gcount()));
    if (text.size() > maxBytes) {
        return std::nullopt;
    }
    return text;
}

std::string randomName()
{
    constexpr std::string_view digits = "0123456789abcdef";
    std::random_device device;
    std::string name;
    for (int i = 0; i < 16; ++i) {
        name.push_back(digits[device() % digits.size()]);
    }
    return name;
}

void add(std::vector<Diagnostic>& diagnostics, Code code, std::string path, std::string detail = {})
{
    diagnostics.push_back({Severity::Error, code, std::move(path), std::move(detail)});
}

const ArchiveEntry* entryOf(const ArchiveListing& listing, std::string_view path)
{
    const auto at = std::ranges::lower_bound(listing.files, path, {}, &ArchiveEntry::path);
    return at != listing.files.end() && at->path == path ? &*at : nullptr;
}

bool fits(ParamType param, SettingType setting) noexcept
{
    switch (param) {
    case ParamType::Float:
        return setting == SettingType::Number || setting == SettingType::Integer;
    case ParamType::Int:
        return setting == SettingType::Integer;
    case ParamType::Bool:
        return setting == SettingType::Boolean;
    }
    return false;
}

std::string located(const std::string& file, std::string_view where)
{
    constexpr std::string_view line = "line ";
    return where.starts_with(line) ? file + ":" + std::string(where.substr(line.size())) : file;
}

void checkFilter(const Manifest& manifest, std::size_t index, const ArchiveListing& listing, const Reader& reader,
                 std::vector<Diagnostic>& diagnostics)
{
    const FilterContribution& filter = manifest.contributes.filters[index];
    const std::string field = "$.contributes.filters[" + std::to_string(index) + "].file";
    const ArchiveEntry* entry = entryOf(listing, filter.file);
    if (entry == nullptr) {
        add(diagnostics, Code::FileMissing, field, filter.file);
        return;
    }
    if (entry->size > kMaxFilterSourceBytes) {
        add(diagnostics, Code::TooLarge, field, std::to_string(entry->size));
        return;
    }
    const std::optional<std::string> text = reader(filter.file, kMaxFilterSourceBytes);
    if (!text) {
        add(diagnostics, Code::ArchiveCorrupt, field, filter.file);
        return;
    }
    FilterSource source = parseFilterSource(*text);
    for (Diagnostic& diagnostic : source.diagnostics) {
        diagnostic.path = located(filter.file, diagnostic.path);
        diagnostics.push_back(std::move(diagnostic));
    }
    for (const FilterTexture& texture : source.textures) {
        if (entryOf(listing, texture.file) == nullptr) {
            add(diagnostics, Code::FileMissing, filter.file + ":" + std::to_string(texture.line), texture.file);
        }
    }
    for (const FilterParam& param : source.params) {
        const auto setting = std::ranges::find(manifest.settings, param.name, &SettingDeclaration::key);
        if (setting != manifest.settings.end() && !fits(param.type, setting->type)) {
            add(diagnostics, Code::FilterSettingMismatch,
                "$.settings[" + std::to_string(setting - manifest.settings.begin()) + "].type", param.name);
        }
    }
}

void checkLocale(const Manifest& manifest, std::size_t index, const ArchiveListing& listing, const Reader& reader,
                 std::vector<Diagnostic>& diagnostics)
{
    const LocaleContribution& locale = manifest.contributes.locales[index];
    const std::string at = "$.contributes.locales[" + std::to_string(index) + "]";
    const ArchiveEntry* entry = entryOf(listing, locale.translations);
    if (entry == nullptr) {
        add(diagnostics, Code::FileMissing, at + ".translations", locale.translations);
    } else if (entry->size > kMaxTranslationBytes) {
        add(diagnostics, Code::TooLarge, at + ".translations", std::to_string(entry->size));
    } else if (const std::optional<std::string> bytes = reader(locale.translations, kMaxTranslationBytes); !bytes) {
        add(diagnostics, Code::ArchiveCorrupt, at + ".translations", locale.translations);
    } else if (!compiledTranslation(*bytes)) {
        add(diagnostics, Code::LocaleInvalid, at + ".translations",
            locale.translations + " is not a compiled Qt translation");
    }
    if (locale.help.empty()) {
        return;
    }
    const std::string folder = locale.help + "/";
    const bool articles = std::ranges::any_of(listing.files, [&folder](const ArchiveEntry& file) {
        return file.path.starts_with(folder) && file.path.ends_with(".md");
    });
    if (!articles) {
        add(diagnostics, Code::FileMissing, at + ".help", folder + "*.md");
    }
}

PackageCheck checkFiles(const ArchiveListing& listing, const Reader& reader, const LoadOptions& options)
{
    PackageCheck check;
    check.diagnostics = listing.problems;
    if (hasErrors(check.diagnostics)) {
        return check;
    }
    const std::string manifestFile(kManifestFileName);
    const ArchiveEntry* entry = entryOf(listing, manifestFile);
    if (entry == nullptr) {
        add(check.diagnostics, Code::ManifestMissing, manifestFile);
        return check;
    }
    if (entry->size > kMaxManifestBytes) {
        add(check.diagnostics, Code::TooLarge, manifestFile, std::to_string(entry->size));
        return check;
    }
    const std::optional<std::string> text = reader(manifestFile, kMaxManifestBytes);
    if (!text) {
        add(check.diagnostics, Code::ArchiveCorrupt, manifestFile);
        return check;
    }
    LoadedManifest loaded = loadManifest(*text, options);
    std::ranges::move(loaded.diagnostics, std::back_inserter(check.diagnostics));
    if (!loaded.usable) {
        return check;
    }
    for (std::size_t index = 0; index < loaded.manifest.contributes.filters.size(); ++index) {
        checkFilter(loaded.manifest, index, listing, reader, check.diagnostics);
    }
    if (const std::optional<NativeContribution>& native = loaded.manifest.contributes.native) {
        for (const auto& [architecture, file] : nativeDlls(*native)) {
            if (entryOf(listing, file) == nullptr) {
                add(check.diagnostics, Code::FileMissing, nativeDllField(architecture), file);
            }
        }
    }
    for (std::size_t index = 0; index < loaded.manifest.contributes.scripts.size(); ++index) {
        const ScriptContribution& script = loaded.manifest.contributes.scripts[index];
        if (entryOf(listing, script.entry) == nullptr) {
            add(check.diagnostics, Code::FileMissing, "$.contributes.scripts[" + std::to_string(index) + "].entry",
                script.entry);
        }
    }
    for (std::size_t index = 0; index < loaded.manifest.contributes.converters.size(); ++index) {
        const ConverterContribution& converter = loaded.manifest.contributes.converters[index];
        if (entryOf(listing, converter.script) == nullptr) {
            add(check.diagnostics, Code::FileMissing,
                "$.contributes.converters[" + std::to_string(index) + "].script", converter.script);
        }
    }
    for (std::size_t index = 0; index < loaded.manifest.contributes.locales.size(); ++index) {
        checkLocale(loaded.manifest, index, listing, reader, check.diagnostics);
    }
    const auto leftOut = std::ranges::find_if(listing.files, [](const ArchiveEntry& entry) {
        return !packablePath(entry.path);
    });
    if (leftOut != listing.files.end()) {
        const PackageContents contents{
            .files = listing.files,
            .problems = {},
            .read = [&reader](const std::string& path) { return reader(path, ArchiveLimits{}.maxFileBytes); }};
        if (checkSignature(contents, loaded.manifest.authorKey).state == SignatureState::Unsigned) {
            add(check.diagnostics, Code::SignatureMissing, leftOut->path,
                "an unsigned package cannot carry a file or folder whose name starts with a dot");
        }
    }
    check.manifest = std::move(loaded.manifest);
    return check;
}

bool safeFolderName(std::string_view name)
{
    return name.find('/') == std::string_view::npos && safeArchivePath(name);
}

constexpr std::string_view kRestoreSuffix = ".restore";

bool safeRestoreTarget(std::string_view relative)
{
    const std::size_t slash = relative.find('/');
    if (slash == std::string_view::npos || relative.find('/', slash + 1) != std::string_view::npos) {
        return false;
    }
    const std::string_view id = relative.substr(0, slash);
    return safeFolderName(id) && !id.starts_with('.') && safeFolderName(relative.substr(slash + 1));
}

bool restoreInterrupted(const fs::path& root, const fs::path& staging, std::string_view journalName,
                        std::vector<Diagnostic>& problems)
{
    const auto keep = [&problems](Code code, const fs::path& where, std::string detail) {
        problems.push_back({Severity::Error, code, textOf(where), std::move(detail)});
        return true;
    };
    const fs::path journal = staging / pathOf(journalName);
    std::ifstream in(journal, std::ios::binary);
    if (!in) {
        return keep(Code::FolderUnreadable, journal, "the restore record is lost");
    }
    const std::string relative{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    in.close();
    if (in.bad()) {
        return keep(Code::FolderUnreadable, journal, "the restore record is cut short");
    }
    if (!safeRestoreTarget(relative)) {
        problems.push_back({Severity::Warning, Code::ArchiveUnsafePath, std::string(journalName), relative});
        return false;
    }
    const fs::path backup = staging / pathOf(journalName.substr(0, journalName.size() - kRestoreSuffix.size()));
    const fs::path target = root / pathOf(relative);
    std::error_code error;
    const fs::file_status backupStatus = fs::status(backup, error);
    if (error && backupStatus.type() != fs::file_type::not_found) {
        return keep(Code::FolderUnreadable, backup, error.message());
    }
    if (backupStatus.type() != fs::file_type::directory) {
        problems.push_back({Severity::Error, Code::InstallMismatch, std::string(journalName),
                            "the old version recorded for " + relative + " is gone"});
        return false;
    }
    const fs::path parent = target.parent_path();
    if (fs::exists(parent, error)) {
        if (error) {
            return keep(Code::FolderUnreadable, parent, error.message());
        }
        if (!fs::is_directory(parent, error)) {
            return keep(Code::InstallRollbackFailed, target,
                        "the old version is kept in " + textOf(backup) + ": a file is in the way of its folder");
        }
        if (error) {
            return keep(Code::FolderUnreadable, parent, error.message());
        }
    }
    if (fs::exists(target, error)) {
        return false;
    }
    if (error) {
        return keep(Code::FolderUnreadable, target, error.message());
    }
    fs::create_directories(parent, error);
    if (!error) {
        fs::rename(backup, target, error);
    }
    if (error) {
        return keep(Code::InstallRollbackFailed, target,
                    "the old version is kept in " + textOf(backup) + ": " + error.message());
    }
    return false;
}

}

PackageCheck checkPackage(const std::filesystem::path& archive, const LoadOptions& options)
{
    return checkFiles(
        inspectArchive(archive),
        [&](std::string_view path, std::uint64_t maxBytes) { return readArchiveFile(archive, path, maxBytes); },
        options);
}

PackageCheck checkDirectory(const std::filesystem::path& directory, const LoadOptions& options)
{
    return checkFiles(
        inspectDirectory(directory),
        [&](std::string_view path, std::uint64_t maxBytes) { return readFrom(directory, path, maxBytes); },
        options);
}

namespace {

PackageCheck checkStaged(const std::filesystem::path& directory, const LoadOptions& options)
{
    return checkFiles(
        inspectDirectory(directory, ArchiveLimits{}, {}, true),
        [&](std::string_view path, std::uint64_t maxBytes) { return readFrom(directory, path, maxBytes); },
        options);
}

}

bool compiledTranslation(std::string_view bytes) noexcept
{
    static constexpr std::array<unsigned char, 16> kMagic{0x3C, 0xB8, 0x64, 0x18, 0xCA, 0xEF, 0x9C, 0x95,
                                                          0xCD, 0x21, 0x1C, 0xBF, 0x60, 0xA1, 0xBD, 0xDD};
    return std::ranges::equal(kMagic, bytes.substr(0, kMagic.size()), [](unsigned char wanted, char found) {
        return static_cast<unsigned char>(found) == wanted;
    });
}

std::filesystem::path installedDirectory(const std::filesystem::path& root, std::string_view id,
                                         const Version& version)
{
    const std::string versionText = version.text();
    if (!safeFolderName(id) || id.starts_with('.') || !safeFolderName(versionText)) {
        return {};
    }
    return root / pathOf(id) / pathOf(versionText);
}

InstalledExtension installPackage(const std::filesystem::path& archive, const std::filesystem::path& root,
                                  const LoadOptions& options, std::stop_token stop)
{
    InstalledExtension result;
    const fs::path staging = root / pathOf(kStagingFolder) / randomName();
    const ArchiveListing extracted = inspectArchive(archive);
    result.diagnostics = extractArchive(archive, staging, {}, stop);
    if (hasErrors(result.diagnostics)) {
        return result;
    }
    PackageCheck check = checkStaged(staging, options);
    result.diagnostics = std::move(check.diagnostics);
    result.manifest = std::move(check.manifest);
    std::error_code error;
    const fs::path target =
        result.manifest ? installedDirectory(root, result.manifest->id, result.manifest->version) : fs::path();
    if (result.manifest && target.empty()) {
        add(result.diagnostics, Code::IdInvalid, "$.id", result.manifest->id);
    }
    const PackageContents contents = directoryContents(staging, true);
    const auto listed = [](const std::vector<ArchiveEntry>& files, std::string_view path) {
        return std::ranges::any_of(files, [path](const ArchiveEntry& entry) { return entry.path == path; });
    };
    for (const ArchiveEntry& file : extracted.files) {
        if (!listed(contents.files, file.path)) {
            add(result.diagnostics, Code::ArchiveWriteFailed, file.path, "the package entry did not reach the folder");
        }
    }
    for (const ArchiveEntry& file : contents.files) {
        if (!listed(extracted.files, file.path)) {
            add(result.diagnostics, Code::ArchiveUnsafePath, file.path, "the file is not an entry of the package");
        }
    }
    PublisherKey remembered;
    SignatureCheck incoming;
    if (result.ok()) {
        const gs::Expected<PublisherKey, Diagnostic> published = publisherOf(root, result.manifest->id);
        if (!published) {
            result.diagnostics.push_back(published.error());
        } else {
            remembered = *published;
            incoming = checkSignature(contents, result.manifest->authorKey);
            if (std::optional<Diagnostic> refused = publisherProblem(remembered, incoming)) {
                result.diagnostics.push_back(std::move(*refused));
            }
        }
    }
    if (!result.ok()) {
        fs::remove_all(staging, error);
        return result;
    }
    if (stop.stop_requested()) {
        result.diagnostics.push_back({Severity::Error, Code::Cancelled, "$", {}});
        fs::remove_all(staging, error);
        return result;
    }
    if (const std::error_code flushed = platform::flushTree(staging)) {
        add(result.diagnostics, Code::ArchiveWriteFailed, textOf(staging), flushed.message());
        fs::remove_all(staging, error);
        return result;
    }
    const bool pinning = incoming.state == SignatureState::Valid && incoming.key && !remembered.key;
    if (pinning) {
        const std::error_code kept = rememberPublisher(root, result.manifest->id, *incoming.key);
        if (kept) {
            result.diagnostics.push_back({Severity::Error, Code::PublisherNotRemembered,
                                          std::string(kPublishersFolder) + "/" + result.manifest->id + ".pub",
                                          "the publisher key could not be kept, so the update is not installed: " +
                                              kept.message()});
            fs::remove_all(staging, error);
            return result;
        }
    }
    const std::string backupName = randomName();
    const fs::path previous = root / pathOf(kStagingFolder) / pathOf(backupName);
    const fs::path journal = root / pathOf(kStagingFolder) / pathOf(backupName + std::string(kRestoreSuffix));
    fs::create_directories(target.parent_path(), error);
    const bool replacing = !error && fs::exists(target, error);
    if (replacing) {
        error = platform::writeFileAtomically(journal, textOf(target.lexically_relative(root)),
                                             platform::WhenBusy::Wait);
        if (!error) {
            fs::rename(target, previous, error);
        }
    }
    if (!error) {
        fs::rename(staging, target, error);
    }
    if (error) {
        add(result.diagnostics, Code::ArchiveWriteFailed, textOf(target), error.message());
        const bool movedOut = replacing && !fs::exists(target, error);
        std::error_code rollback;
        if (movedOut) {
            fs::rename(previous, target, rollback);
        }
        if (rollback) {
            result.diagnostics.push_back({Severity::Error, Code::InstallRollbackFailed, textOf(previous),
                                          "the old version is kept in " + textOf(previous) +
                                              " and comes back at the next start: " + rollback.message()});
        } else {
            std::error_code ignored;
            fs::remove(journal, ignored);
        }
        fs::remove_all(staging, error);
        if (pinning) {
            const std::error_code undone = restorePublisher(root, result.manifest->id, remembered);
            if (undone) {
                result.diagnostics.push_back({Severity::Error, Code::PublisherNotRemembered,
                                              std::string(kPublishersFolder) + "/" + result.manifest->id + ".pub",
                                              "the publisher key of the failed update could not be taken back: " +
                                                  undone.message()});
            }
        }
        return result;
    }
    if (replacing) {
        fs::remove(journal, error);
        fs::remove_all(previous, error);
    }
    result.directory = target;
    return result;
}

std::vector<InstalledExtension> scanInstalled(const std::filesystem::path& root, const LoadOptions& options,
                                              std::vector<Diagnostic>* problems)
{
    std::vector<InstalledExtension> found;
    std::error_code error;
    for (auto ids = fs::directory_iterator(root, error); !error && ids != fs::directory_iterator();
         ids.increment(error)) {
        std::error_code ignored;
        const std::string id = textOf(ids->path().filename());
        if (id.starts_with('.') || ids->is_symlink(ignored) || !ids->is_directory(ignored)) {
            continue;
        }
        std::error_code inner;
        for (auto versions = fs::directory_iterator(ids->path(), inner);
             !inner && versions != fs::directory_iterator(); versions.increment(inner)) {
            if (versions->is_symlink(ignored) || !versions->is_directory(ignored)) {
                continue;
            }
            const std::string version = textOf(versions->path().filename());
            PackageCheck check = checkDirectory(versions->path(), options);
            InstalledExtension extension{versions->path(), std::move(check.manifest), std::move(check.diagnostics)};
            if (extension.manifest &&
                (extension.manifest->id != id || extension.manifest->version.text() != version)) {
                add(extension.diagnostics, Code::InstallMismatch, id + "/" + version,
                    extension.manifest->id + "/" + extension.manifest->version.text());
            }
            found.push_back(std::move(extension));
        }
        if (inner && inner != std::errc::no_such_file_or_directory && problems != nullptr) {
            problems->push_back(
                {Severity::Error, Code::FolderUnreadable, textOf(ids->path()), inner.message()});
        }
    }
    if (error && error != std::errc::no_such_file_or_directory && problems != nullptr) {
        problems->push_back({Severity::Error, Code::FolderUnreadable, textOf(root), error.message()});
    }
    std::ranges::sort(found, {}, &InstalledExtension::directory);
    return found;
}

bool removeInstalled(const std::filesystem::path& root, std::string_view id, const Version& version)
{
    const fs::path target = installedDirectory(root, id, version);
    std::error_code error;
    if (target.empty() || !fs::exists(target, error)) {
        return false;
    }
    fs::remove_all(target, error);
    if (error) {
        return false;
    }
    std::error_code ignored;
    fs::remove(target.parent_path(), ignored);
    return true;
}

void clearStaging(const std::filesystem::path& root, std::vector<Diagnostic>* problems)
{
    const fs::path staging = root / pathOf(kStagingFolder);
    std::vector<std::string> journals;
    std::error_code error;
    for (auto at = fs::directory_iterator(staging, error); !error && at != fs::directory_iterator();
         at.increment(error)) {
        std::string name = textOf(at->path().filename());
        if (name.ends_with(kRestoreSuffix)) {
            journals.push_back(std::move(name));
        }
    }
    if (error && error != std::errc::no_such_file_or_directory && problems != nullptr) {
        problems->push_back({Severity::Warning, Code::FolderUnreadable, textOf(staging), error.message()});
    }
    std::vector<Diagnostic> found;
    std::set<std::string, std::less<>> kept;
    for (const std::string& name : journals) {
        const bool keep = restoreInterrupted(root, staging, name, found);
        if (keep) {
            kept.insert(name.substr(0, name.size() - kRestoreSuffix.size()));
            continue;
        }
        std::error_code removed;
        fs::remove(staging / pathOf(name), removed);
        if (removed) {
            found.push_back({Severity::Warning, Code::FolderUnreadable, textOf(staging / pathOf(name)),
                             removed.message()});
        }
    }
    std::error_code listing;
    for (auto at = fs::directory_iterator(staging, listing); !listing && at != fs::directory_iterator();
         at.increment(listing)) {
        const std::string name = textOf(at->path().filename());
        if (name.ends_with(kRestoreSuffix) || kept.contains(name)) {
            continue;
        }
        std::error_code ignored;
        fs::remove_all(at->path(), ignored);
        if (ignored) {
            found.push_back({Severity::Error, Code::FolderUnreadable, textOf(at->path()),
                             "the leftover of an interrupted install could not be removed: " + ignored.message()});
        }
    }
    if (listing && listing != std::errc::no_such_file_or_directory) {
        found.push_back({Severity::Warning, Code::FolderUnreadable, textOf(staging), listing.message()});
    }
    if (kept.empty()) {
        std::error_code gone;
        fs::remove_all(staging, gone);
        if (gone) {
            found.push_back({Severity::Warning, Code::FolderUnreadable, textOf(staging), gone.message()});
        }
    }
    if (problems != nullptr) {
        problems->insert(problems->end(), found.begin(), found.end());
    }
}

}
