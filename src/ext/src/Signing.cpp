#include "gs/ext/Signing.h"

#include "gs/ext/Archive.h"
#include "gs/ext/Package.h"

#include <gs/platform/AtomicFile.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <system_error>
#include <utility>

namespace gs::ext {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kMostPublisherFileBytes = 4096;
constexpr std::size_t kMostPinMarkBytes = 64;

fs::path pathOf(std::string_view text)
{
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

std::string textOf(const fs::path& path)
{
    const std::u8string text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::string hexOf(const Digest512& digest)
{
    constexpr std::string_view kDigits = "0123456789abcdef";
    std::string text;
    text.reserve(2 * digest.size());
    for (const std::uint8_t byte : digest) {
        text.push_back(kDigits[byte >> 4]);
        text.push_back(kDigits[byte & 0x0f]);
    }
    return text;
}

fs::path publisherFile(const fs::path& root, std::string_view id)
{
    if (root.empty() || !validExtensionId(id)) {
        return {};
    }
    return root / pathOf(kPublishersFolder) / pathOf(std::string(id) + ".pub");
}

fs::path pinMarkFile(const fs::path& root, std::string_view id)
{
    if (root.empty() || !validExtensionId(id)) {
        return {};
    }
    return root / pathOf(kPublishersFolder) / pathOf(std::string(id) + ".pinned");
}

Diagnostic unreadable(const fs::path& folder, const std::error_code& error)
{
    return {Severity::Error, Code::FolderUnreadable, textOf(folder), error.message()};
}

}

std::string checksumsOf(const PackageContents& contents, std::vector<Diagnostic>& problems)
{
    std::string sums;
    for (const ArchiveEntry& file : contents.files) {
        if (file.path == kChecksumsFile || file.path == kChecksumsSignatureFile) {
            continue;
        }
        const std::optional<std::string> data = contents.read ? contents.read(file.path) : std::nullopt;
        if (!data) {
            problems.push_back({Severity::Error, Code::ArchiveUnreadable, file.path, {}});
            continue;
        }
        sums += hexOf(sha512(*data));
        sums += "  ";
        sums += file.path;
        sums += '\n';
    }
    return sums;
}

std::string signingComment(const Manifest& manifest)
{
    return "file:SHA512SUMS\thashed\textension:" + manifest.id + " " + manifest.version.text();
}

std::vector<Diagnostic> packSigned(const fs::path& directory, const fs::path& archive, const MinisignSecretKey& key,
                                   std::string_view trustedComment)
{
    const PackageContents contents = directoryContents(directory);
    if (hasErrors(contents.problems)) {
        return contents.problems;
    }
    std::vector<Diagnostic> problems;
    std::string sums = checksumsOf(contents, problems);
    if (hasErrors(problems)) {
        return problems;
    }
    std::string signature = signMinisign(sums, key, trustedComment);
    const std::vector<PackedFile> added{
        PackedFile{.path = std::string(kChecksumsFile), .data = std::move(sums)},
        PackedFile{.path = std::string(kChecksumsSignatureFile), .data = std::move(signature)}};
    return packDirectory(directory, archive, ArchiveLimits{}, std::vector<std::string>{}, added);
}

std::optional<MinisignKey> rememberedPublisher(const fs::path& root, std::string_view id)
{
    const fs::path file = publisherFile(root, id);
    std::string text;
    if (file.empty() || platform::readFile(file, kMostPublisherFileBytes, text, platform::WhenBusy::GiveUp)) {
        return std::nullopt;
    }
    const std::size_t first = text.find('\n');
    if (first == std::string::npos) {
        return std::nullopt;
    }
    std::string_view line = std::string_view(text).substr(first + 1);
    line = line.substr(0, line.find('\n'));
    if (line.ends_with('\r')) {
        line.remove_suffix(1);
    }
    return parseMinisignKey(line);
}

std::error_code rememberPublisher(const fs::path& root, std::string_view id, const MinisignKey& key)
{
    const fs::path file = publisherFile(root, id);
    const fs::path pinned = pinMarkFile(root, id);
    if (file.empty() || pinned.empty()) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    if (error) {
        return error;
    }
    if (const std::error_code written =
            platform::writeFileAtomically(file, minisignPublicKeyFile(key), platform::WhenBusy::Wait)) {
        return written;
    }
    return platform::writeFileAtomically(pinned, minisignKeyId(key) + "\n", platform::WhenBusy::Wait);
}

std::error_code forgetPublisher(const fs::path& root, std::string_view id)
{
    const fs::path file = publisherFile(root, id);
    const fs::path pinned = pinMarkFile(root, id);
    if (file.empty() || pinned.empty()) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    const std::error_code forgotten = platform::removeFile(file);
    const std::error_code unpinned = platform::removeFile(pinned);
    return forgotten ? forgotten : unpinned;
}

std::error_code restorePublisher(const fs::path& root, std::string_view id, const PublisherKey& before)
{
    if (!before.pinned) {
        return forgetPublisher(root, id);
    }
    if (before.key) {
        return rememberPublisher(root, id, *before.key);
    }
    const fs::path file = publisherFile(root, id);
    const fs::path pinned = pinMarkFile(root, id);
    if (file.empty() || pinned.empty()) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    const std::error_code forgotten = platform::removeFile(file);
    if (forgotten) {
        return forgotten;
    }
    std::error_code error;
    fs::create_directories(pinned.parent_path(), error);
    if (error) {
        return error;
    }
    return platform::writeFileAtomically(pinned, before.keyId.value_or(std::string()) + "\n",
                                        platform::WhenBusy::Wait);
}

gs::Expected<PublisherKey, Diagnostic> publisherOf(const fs::path& root, std::string_view id)
{
    PublisherKey found;
    const fs::path file = publisherFile(root, id);
    if (const std::optional<MinisignKey> remembered = rememberedPublisher(root, id)) {
        return PublisherKey{.key = remembered, .pinned = true};
    }
    if (!file.empty()) {
        std::error_code error;
        if (fs::exists(file, error)) {
            return gs::makeUnexpected(Diagnostic{Severity::Error, Code::PublisherNotRemembered, textOf(file),
                                                 "the remembered publisher key cannot be read; remove the file to "
                                                 "trust the key of a new package"});
        }
        if (error) {
            return gs::makeUnexpected(unreadable(file, error));
        }
    }
    const fs::path marked = pinMarkFile(root, id);
    if (!marked.empty()) {
        std::error_code error;
        found.pinned = fs::exists(marked, error);
        if (error) {
            return gs::makeUnexpected(unreadable(marked, error));
        }
        if (found.pinned) {
            std::string text;
            if (const std::error_code read =
                    platform::readFile(marked, kMostPinMarkBytes, text, platform::WhenBusy::GiveUp)) {
                return gs::makeUnexpected(unreadable(marked, read));
            }
            while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
                text.pop_back();
            }
            if (!text.empty()) {
                found.keyId = std::move(text);
            }
        }
    }
    if (root.empty() || !validExtensionId(id)) {
        return found;
    }
    std::error_code error;
    const fs::path folder = root / pathOf(id);
    for (auto at = fs::directory_iterator(folder, error); !error && at != fs::directory_iterator();
         at.increment(error)) {
        std::error_code ignored;
        if (at->is_symlink(ignored) || !at->is_directory(ignored)) {
            continue;
        }
        const PackageCheck check = checkDirectory(at->path());
        if (!check.manifest || check.manifest->id != id) {
            continue;
        }
        const SignatureCheck signature = checkSignedSums(directoryContents(at->path()), check.manifest->authorKey);
        if (signature.state == SignatureState::Valid && signature.key) {
            return PublisherKey{.key = signature.key, .pinned = true};
        }
    }
    if (error && error != std::errc::no_such_file_or_directory) {
        return gs::makeUnexpected(unreadable(folder, error));
    }
    return found;
}

std::optional<Diagnostic> publisherProblem(const PublisherKey& installed, const SignatureCheck& incoming)
{
    if (incoming.state == SignatureState::Invalid) {
        return Diagnostic{Severity::Error, Code::SignatureInvalid, std::string(kChecksumsSignatureFile),
                          incoming.problem};
    }
    if (!installed.pinned) {
        return std::nullopt;
    }
    const std::string installedId =
        installed.key ? minisignKeyId(*installed.key) : installed.keyId.value_or(std::string());
    if (incoming.state != SignatureState::Valid || !incoming.key) {
        return Diagnostic{Severity::Error, Code::SignatureMissing, std::string(kChecksumsSignatureFile),
                          installedId.empty() ? "this extension was installed from a signed package"
                                              : "the installed version is signed with key " + installedId};
    }
    const std::string incomingId = minisignKeyId(*incoming.key);
    if (!installedId.empty() && incomingId != installedId) {
        return Diagnostic{Severity::Error, Code::PublisherChanged, "$.authorKey",
                          "signed with key " + incomingId + ", the installed version with key " + installedId};
    }
    return std::nullopt;
}

}
