#include "TestFiles.h"

#include "gs/ext/Archive.h"
#include "gs/ext/Minisign.h"
#include "gs/ext/NativeCheck.h"
#include "gs/ext/Package.h"
#include "gs/ext/Signing.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace gs::ext;
using namespace gs::ext::test;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view kId = "alice.signed";

MinisignSecretKey keyFrom(std::uint8_t number)
{
    Ed25519Seed seed{};
    seed.fill(number);
    MinisignKeyId id{};
    id.fill(number);
    return makeMinisignKey(seed, id);
}

std::string manifestFor(std::string_view version, const MinisignSecretKey* key)
{
    std::string text = R"({"schemaVersion": 1, "id": "alice.signed", "version": ")" + std::string(version) +
                       R"(", "name": "Signed", "license": "MIT", "requires": {"theme": "^1.0"},
                           "contributes": {"themes": [{"name": "Ember", "dark": {"accent": "#FF6B3D"}}]})";
    if (key != nullptr) {
        text += R"(, "authorKey": ")" + minisignKeyText(minisignPublicKey(*key)) + "\"";
    }
    return text + "}";
}

fs::path folderFor(const Scratch& scratch, std::string_view name, std::string_view version,
                   const MinisignSecretKey* key)
{
    const fs::path folder = scratch / ("folder-" + std::string(name));
    writeFile(folder / "manifest.json", manifestFor(version, key));
    writeFile(folder / "notes/readme.txt", "theme notes\n");
    return folder;
}

fs::path packageFor(const Scratch& scratch, std::string_view name, std::string_view version,
                    const MinisignSecretKey* key)
{
    const fs::path folder = folderFor(scratch, name, version, key);
    const fs::path archive = scratch / (std::string(name) + ".gsext");
    const std::vector<Diagnostic> problems =
        key != nullptr ? packSigned(folder, archive, *key, "test") : packDirectory(folder, archive);
    INFO(listed(problems));
    REQUIRE(problems.empty());
    return archive;
}

bool emptyOrMissing(const fs::path& folder)
{
    std::error_code error;
    return !fs::exists(folder, error) || fs::is_empty(folder, error);
}

}

TEST_CASE("ADR-0112: a signed package lists every file in SHA512SUMS and its signature checks out with the key")
{
    Scratch scratch;
    const MinisignSecretKey key = keyFrom(1);
    const fs::path folder = folderFor(scratch, "first", "1.0.0", &key);
    writeFile(folder / "SHA512SUMS", "stale\n");
    writeFile(folder / "SHA512SUMS.minisig", "stale\n");
    const fs::path archive = scratch / "first.gsext";
    const std::vector<Diagnostic> packed = packSigned(folder, archive, key, signingComment(*checkDirectory(folder).manifest));
    INFO(listed(packed));
    REQUIRE(packed.empty());

    const PackageContents contents = archiveContents(archive);
    const std::optional<std::string> sums = contents.read(std::string(kChecksumsFile));
    REQUIRE(sums.has_value());
    CHECK(sums->find("  manifest.json\n") != std::string::npos);
    CHECK(sums->find("  notes/readme.txt\n") != std::string::npos);
    CHECK(sums->find("SHA512SUMS") == std::string::npos);
    CHECK(sums->find("stale") == std::string::npos);
    const std::optional<std::string> signature = contents.read(std::string(kChecksumsSignatureFile));
    REQUIRE(signature.has_value());
    CHECK(signature->find("trusted comment: file:SHA512SUMS\thashed\textension:alice.signed 1.0.0\n") !=
          std::string::npos);

    const SignatureCheck check = checkSignature(contents, minisignKeyText(minisignPublicKey(key)));
    INFO(check.problem);
    CHECK(check.state == SignatureState::Valid);
    REQUIRE(check.key.has_value());
    CHECK(*check.key == minisignPublicKey(key));
    CHECK(checkSignature(contents, minisignKeyText(minisignPublicKey(keyFrom(2)))).state == SignatureState::Invalid);
    CHECK(checkPackage(archive).ok());

    std::vector<Diagnostic> problems;
    CHECK(checksumsOf(directoryContents(folder), problems) == *sums);
    CHECK(problems.empty());
}

TEST_CASE("ADR-0112: the remembered publisher key is kept per extension, read back and forgotten")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    const MinisignKey key = minisignPublicKey(keyFrom(3));
    CHECK_FALSE(rememberedPublisher(root, kId).has_value());
    REQUIRE_FALSE(rememberPublisher(root, kId, key));
    CHECK(fs::exists(root / ".publishers/alice.signed.pub"));
    CHECK(fs::exists(root / ".publishers/alice.signed.pinned"));
    CHECK(readFile(root / ".publishers/alice.signed.pub") == minisignPublicKeyFile(key));
    CHECK(rememberedPublisher(root, kId) == key);
    const gs::Expected<PublisherKey, Diagnostic> pinned = publisherOf(root, kId);
    REQUIRE(pinned.has_value());
    CHECK(*pinned == PublisherKey{.key = key, .pinned = true});
    CHECK_FALSE(rememberedPublisher(root, "alice.other").has_value());
    CHECK(rememberPublisher(root, "../escape", key));
    CHECK_FALSE(rememberedPublisher(root, "../escape").has_value());
    CHECK_FALSE(forgetPublisher(root, kId));
    CHECK_FALSE(rememberedPublisher(root, kId).has_value());
    CHECK_FALSE(fs::exists(root / ".publishers/alice.signed.pinned"));
    const gs::Expected<PublisherKey, Diagnostic> gone = publisherOf(root, kId);
    REQUIRE(gone.has_value());
    CHECK(*gone == PublisherKey{});
    CHECK(scanInstalled(root).empty());
}

TEST_CASE("ADR-0112: against the remembered key, a new key, a lost signature and a broken one are refused")
{
    const MinisignKey first = minisignPublicKey(keyFrom(4));
    const MinisignKey second = minisignPublicKey(keyFrom(5));
    const PublisherKey neverPinned{};
    const PublisherKey pinnedToFirst{.key = first, .pinned = true};
    const SignatureCheck unsignedOne{};
    const SignatureCheck byFirst{.state = SignatureState::Valid, .key = first, .problem = {}};
    const SignatureCheck bySecond{.state = SignatureState::Valid, .key = second, .problem = {}};
    const SignatureCheck broken{.state = SignatureState::Invalid, .key = first, .problem = "manifest.json was changed"};

    CHECK_FALSE(publisherProblem(neverPinned, unsignedOne).has_value());
    CHECK_FALSE(publisherProblem(neverPinned, byFirst).has_value());
    CHECK_FALSE(publisherProblem(pinnedToFirst, byFirst).has_value());
    const std::optional<Diagnostic> changed = publisherProblem(pinnedToFirst, bySecond);
    REQUIRE(changed.has_value());
    CHECK(changed->code == Code::PublisherChanged);
    CHECK(changed->severity == Severity::Error);
    CHECK(changed->detail.find(minisignKeyId(second)) != std::string::npos);
    CHECK(changed->detail.find(minisignKeyId(first)) != std::string::npos);
    const std::optional<Diagnostic> dropped = publisherProblem(pinnedToFirst, unsignedOne);
    REQUIRE(dropped.has_value());
    CHECK(dropped->code == Code::SignatureMissing);
    const std::optional<Diagnostic> invalid = publisherProblem(neverPinned, broken);
    REQUIRE(invalid.has_value());
    CHECK(invalid->code == Code::SignatureInvalid);
    CHECK(invalid->detail == "manifest.json was changed");
}

TEST_CASE("R11: an extension that was pinned once keeps asking for a signature after its key file is lost")
{
    const MinisignKey first = minisignPublicKey(keyFrom(10));
    const std::string firstId = minisignKeyId(first);
    const SignatureCheck unsignedOne{};
    const SignatureCheck byFirst{.state = SignatureState::Valid, .key = first, .problem = {}};
    const SignatureCheck byOther{.state = SignatureState::Valid, .key = minisignPublicKey(keyFrom(13)), .problem = {}};

    const PublisherKey lost{.key = std::nullopt, .keyId = firstId, .pinned = true};
    const std::optional<Diagnostic> dropped = publisherProblem(lost, unsignedOne);
    REQUIRE(dropped.has_value());
    CHECK(dropped->code == Code::SignatureMissing);
    CHECK(dropped->severity == Severity::Error);
    CHECK(dropped->detail.find(firstId) != std::string::npos);
    CHECK_FALSE(publisherProblem(lost, byFirst).has_value());
    const std::optional<Diagnostic> changed = publisherProblem(lost, byOther);
    REQUIRE(changed.has_value());
    CHECK(changed->code == Code::PublisherChanged);
    CHECK(changed->detail.find(firstId) != std::string::npos);

    const PublisherKey uncleared{};
    CHECK_FALSE(publisherProblem(uncleared, byFirst).has_value());
}

TEST_CASE("ADR-0112: installing remembers the first key, takes updates signed with it, and refuses another key or "
          "no signature")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    const MinisignSecretKey key = keyFrom(6);
    const MinisignSecretKey other = keyFrom(7);

    const InstalledExtension first = installPackage(packageFor(scratch, "v1", "1.0.0", &key), root);
    INFO(listed(first.diagnostics));
    REQUIRE(first.ok());
    CHECK(rememberedPublisher(root, kId) == minisignPublicKey(key));
    CHECK(fs::exists(root / ".publishers/alice.signed.pinned"));

    const InstalledExtension update = installPackage(packageFor(scratch, "v2", "2.0.0", &key), root);
    INFO(listed(update.diagnostics));
    CHECK(update.ok());

    const InstalledExtension rekeyed = installPackage(packageFor(scratch, "v3", "3.0.0", &other), root);
    CHECK_FALSE(rekeyed.ok());
    CHECK(reports(rekeyed.diagnostics, Code::PublisherChanged, "$.authorKey"));
    CHECK_FALSE(fs::exists(root / "alice.signed/3.0.0"));

    const InstalledExtension stripped = installPackage(packageFor(scratch, "v4", "4.0.0", nullptr), root);
    CHECK_FALSE(stripped.ok());
    CHECK(reports(stripped.diagnostics, Code::SignatureMissing));
    CHECK_FALSE(fs::exists(root / "alice.signed/4.0.0"));
    CHECK(rememberedPublisher(root, kId) == minisignPublicKey(key));

    REQUIRE_FALSE(forgetPublisher(root, kId));
    REQUIRE(publisherOf(root, kId).has_value());
    CHECK(publisherOf(root, kId)->key == minisignPublicKey(key));
    CHECK_FALSE(installPackage(packageFor(scratch, "v5", "5.0.0", &other), root).ok());

    CHECK(removeInstalled(root, kId, Version{1, 0, 0}));
    CHECK(removeInstalled(root, kId, Version{2, 0, 0}));
    REQUIRE(publisherOf(root, kId).has_value());
    CHECK_FALSE(publisherOf(root, kId)->key.has_value());
    const InstalledExtension accepted = installPackage(packageFor(scratch, "v6", "6.0.0", &other), root);
    INFO(listed(accepted.diagnostics));
    CHECK(accepted.ok());
    CHECK(rememberedPublisher(root, kId) == minisignPublicKey(other));
}

TEST_CASE("ADR-0112: an unsigned extension may start signing, and a package whose signature does not match is not "
          "installed")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    const MinisignSecretKey key = keyFrom(8);
    REQUIRE(installPackage(packageFor(scratch, "plain", "1.0.0", nullptr), root).ok());
    CHECK_FALSE(rememberedPublisher(root, kId).has_value());
    REQUIRE(installPackage(packageFor(scratch, "signed", "1.1.0", &key), root).ok());
    CHECK(rememberedPublisher(root, kId) == minisignPublicKey(key));

    const fs::path folder = folderFor(scratch, "forged", "1.2.0", &key);
    const fs::path signedOne = scratch / "forged-signed.gsext";
    REQUIRE(packSigned(folder, signedOne, key, "test").empty());
    const fs::path unpacked = scratch / "forged-files";
    REQUIRE(extractArchive(signedOne, unpacked).empty());
    writeFile(unpacked / "notes/readme.txt", "changed after signing\n");
    const fs::path forged = scratch / "forged.gsext";
    REQUIRE(packDirectory(unpacked, forged).empty());
    const InstalledExtension refused = installPackage(forged, root);
    CHECK_FALSE(refused.ok());
    CHECK(reports(refused.diagnostics, Code::SignatureInvalid));
    CHECK_FALSE(fs::exists(root / "alice.signed/1.2.0"));
}

TEST_CASE("R11: a package whose publisher key cannot be written is not installed at all")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    const MinisignSecretKey key = keyFrom(9);
    const fs::path archive = packageFor(scratch, "blocked", "1.0.0", &key);
    fs::create_directories(root / ".publishers/alice.signed.pub");

    const InstalledExtension installed = installPackage(archive, root);
    INFO(listed(installed.diagnostics));
    CHECK_FALSE(installed.ok());
    CHECK(reports(installed.diagnostics, Code::PublisherNotRemembered));
    CHECK_FALSE(fs::exists(root / "alice.signed/1.0.0"));
    CHECK_FALSE(rememberedPublisher(root, kId).has_value());
    CHECK(emptyOrMissing(root / ".staging"));
}

TEST_CASE("R11: a signed package that carries a file whose name starts with a dot does not install")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    const MinisignSecretKey key = keyFrom(11);
    const fs::path folder = folderFor(scratch, "dot", "1.0.0", &key);
    const fs::path signedOne = scratch / "dot-signed.gsext";
    REQUIRE(packSigned(folder, signedOne, key, "test").empty());
    const fs::path unpacked = scratch / "dot-files";
    REQUIRE(extractArchive(signedOne, unpacked).empty());

    const fs::path archive = scratch / "carrying.gsext";
    const std::vector<PackedFile> added{{.path = ".hidden/payload.js", .data = "steals the profile\n"}};
    const std::vector<Diagnostic> packed = packDirectory(unpacked, archive, ArchiveLimits{}, {}, added);
    INFO(listed(packed));
    REQUIRE(packed.empty());
    const std::string authorKey = minisignKeyText(minisignPublicKey(key));
    CHECK(checkSignature(archiveContents(archive), authorKey).state == SignatureState::Invalid);

    const InstalledExtension installed = installPackage(archive, root);
    INFO(listed(installed.diagnostics));
    CHECK_FALSE(installed.ok());
    CHECK(reports(installed.diagnostics, Code::SignatureInvalid));
    CHECK_FALSE(fs::exists(root / "alice.signed/1.0.0"));
    CHECK(emptyOrMissing(root / ".staging"));
}

TEST_CASE("R11: a signed package that covers a file whose name starts with a dot installs it")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    const MinisignSecretKey key = keyFrom(12);
    const fs::path folder = folderFor(scratch, "covered", "1.0.0", &key);
    writeFile(folder / ".hidden/payload.js", "the author signed this\n");
    std::vector<Diagnostic> problems;
    const std::string sums = checksumsOf(directoryContents(folder, true), problems);
    REQUIRE(problems.empty());
    CHECK(sums.find("  .hidden/payload.js\n") != std::string::npos);
    const fs::path archive = scratch / "covered.gsext";
    const std::vector<PackedFile> added{
        {.path = std::string(kChecksumsFile), .data = sums},
        {.path = std::string(kChecksumsSignatureFile), .data = signMinisign(sums, key, "test")},
        {.path = ".hidden/payload.js", .data = "the author signed this\n"}};
    REQUIRE(packDirectory(folder, archive, ArchiveLimits{}, {}, added).empty());
    CHECK(checkSignature(archiveContents(archive), minisignKeyText(minisignPublicKey(key))).state ==
          SignatureState::Valid);

    const InstalledExtension installed = installPackage(archive, root);
    INFO(listed(installed.diagnostics));
    REQUIRE(installed.ok());
    CHECK(readFile(installed.directory / ".hidden/payload.js") == "the author signed this\n");
}

TEST_CASE("R11: a publisher folder that cannot be read is reported instead of counting as no pin")
{
    Scratch scratch;
    const fs::path root = scratch / "extensions";
    fs::create_directories(root);
    writeFile(root / "alice.signed", "not a folder");
    const gs::Expected<PublisherKey, Diagnostic> published = publisherOf(root, kId);
    REQUIRE_FALSE(published.has_value());
    CHECK(published.error().code == Code::FolderUnreadable);
    CHECK(published.error().severity == Severity::Error);
    CHECK(published.error().path == (root / "alice.signed").generic_string());
}
