#include "AppSettings.h"
#include "ExtensionHelp.h"
#include "ExtensionHost.h"
#include "Trash.h"
#include "UndoActions.h"

#include "unit/ext/TestFiles.h"

#include <gs/ext/Archive.h>
#include <gs/ext/Package.h>

#include <doctest/doctest.h>

#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

using gs::app::AppSettings;
using gs::app::ExtensionHost;
using namespace gs::ext::test;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view kShader = R"(//! PARAM strength float 0.5 0 1 0.05
//! PARAM lines float 3 1 8
//! PARAM steps int 2 1 4
//! PASS glow
float4 glow(float2 uv)
{
    return Source.Sample(Linear, uv) * (strength + lines + steps);
}
)";

constexpr std::string_view kSettings =
    R"({"key": "strength", "type": "number", "title": "Strength", "min": 0, "max": 1, "default": 0.5, "scope": "device"},
       {"key": "steps", "type": "integer", "title": "Steps", "min": 1, "max": 4, "default": 3})";

std::string manifest(std::string_view id, std::string_view version, std::string_view name, std::string_view more)
{
    return R"({"schemaVersion": 1, "id": ")" + std::string(id) + R"(", "version": ")" + std::string(version) +
           R"(", "name": ")" + std::string(name) + R"(", "license": "MIT", "requires": {"filter": "^1.0"},
           "contributes": {"filters": [{"name": "Glow", "file": "shaders/glow.hlsl"}]},
           "settings": [)" +
           std::string(kSettings) + "]" + std::string(more) + "}";
}

void writeExtension(const fs::path& folder, const std::string& manifestText)
{
    writeFile(folder / "manifest.json", manifestText);
    writeFile(folder / "shaders/glow.hlsl", kShader);
}

QString textOf(const fs::path& path)
{
    return QString::fromStdWString(path.wstring());
}

QString urlOf(const fs::path& path)
{
    return QUrl::fromLocalFile(textOf(path)).toString();
}

QVariantMap itemWith(const QVariantList& items, const QString& field, const QString& value)
{
    for (const QVariant& item : items) {
        QVariantMap map = item.toMap();
        if (map.value(field).toString() == value) {
            return map;
        }
    }
    return {};
}

QVariantMap entryOf(const ExtensionHost& host, const QString& id)
{
    return itemWith(host.entries(), QStringLiteral("id"), id);
}

QStringList idsOf(const ExtensionHost& host)
{
    QStringList ids;
    const QVariantList entries = host.entries();
    for (const QVariant& entry : entries) {
        ids.append(entry.toMap().value(QStringLiteral("id")).toString());
    }
    return ids;
}

struct Fixture {
    Scratch scratch;
    fs::path data = scratch / "data";
    fs::path user = scratch / "user";
    fs::path builtin = scratch / "builtin";

    void add(const fs::path& root, std::string_view id, std::string_view version, std::string_view name = "Glow",
             std::string_view more = {}) const
    {
        writeExtension(root / pathOf(id) / pathOf(version), manifest(id, version, name, more));
    }

    [[nodiscard]] fs::path pack(std::string_view id, std::string_view version, std::string_view more) const
    {
        const std::string stem = std::string(id) + "-" + std::string(version);
        const fs::path folder = scratch / ("package-" + stem);
        writeExtension(folder, manifest(id, version, "Glow", more));
        const fs::path archive = scratch / (stem + ".gsext");
        REQUIRE(gs::ext::packDirectory(folder, archive).empty());
        return archive;
    }
};

}

TEST_CASE("R12: an extension entry always gives authors as a list, empty when the manifest names none")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0", "Glow", R"(, "authors": ["Alice"])");
    fixture.add(fixture.user, "bob.aura", "1.0.0", "Aura");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const QVariantMap named = entryOf(host, QStringLiteral("alice.glow"));
    REQUIRE_FALSE(named.isEmpty());
    CHECK(named.value(QStringLiteral("authors")).metaType() == QMetaType::fromType<QVariantList>());
    CHECK(named.value(QStringLiteral("authors")).toList() == QVariantList{QStringLiteral("Alice")});

    const QVariantMap none = entryOf(host, QStringLiteral("bob.aura"));
    REQUIRE_FALSE(none.isEmpty());
    CHECK(none.value(QStringLiteral("authors")).metaType() == QMetaType::fromType<QVariantList>());
    CHECK(none.value(QStringLiteral("authors")).toList().isEmpty());
}

TEST_CASE("the extension list shows built-in extensions first, then the others by name, each off until enabled")
{
    const Fixture fixture;
    fixture.add(fixture.builtin, "gamescrcpy.glow", "1.0.0", "Zenith");
    fixture.add(fixture.user, "alice.glow", "2.0.0", "Glow", R"(, "description": "Soft light", "authors": ["Alice"])");
    fixture.add(fixture.user, "bob.aura", "1.0.0", "Aura");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, fixture.builtin});
    host.start(false);

    const QStringList order{QStringLiteral("gamescrcpy.glow"), QStringLiteral("bob.aura"), QStringLiteral("alice.glow")};
    CHECK(idsOf(host) == order);
    const QVariantList entries = host.entries();
    QSet<QString> keys;
    for (const QVariant& entry : entries) {
        keys.insert(entry.toMap().value(QStringLiteral("key")).toString());
    }
    CHECK(keys.size() == entries.size());
    CHECK_FALSE(keys.contains(QString()));

    const QVariantMap builtin = entryOf(host, QStringLiteral("gamescrcpy.glow"));
    CHECK(builtin.value(QStringLiteral("builtin")).toBool());
    CHECK(builtin.value(QStringLiteral("usable")).toBool());
    CHECK_FALSE(builtin.value(QStringLiteral("enabled")).toBool());
    CHECK_FALSE(builtin.value(QStringLiteral("active")).toBool());

    const QVariantMap glow = entryOf(host, QStringLiteral("alice.glow"));
    CHECK(glow.value(QStringLiteral("version")).toString() == "2.0.0");
    CHECK(glow.value(QStringLiteral("name")).toString() == "Glow");
    CHECK(glow.value(QStringLiteral("description")).toString() == "Soft light");
    CHECK(glow.value(QStringLiteral("authors")).toStringList() == QStringList{QStringLiteral("Alice")});
    CHECK(glow.value(QStringLiteral("license")).toString() == "MIT");
    CHECK_FALSE(glow.value(QStringLiteral("builtin")).toBool());
    CHECK(glow.value(QStringLiteral("usable")).toBool());
    CHECK_FALSE(glow.value(QStringLiteral("enabled")).toBool());
    CHECK_FALSE(glow.value(QStringLiteral("active")).toBool());
    CHECK(glow.value(QStringLiteral("points")).toStringList().contains(QStringLiteral("filter")));
    CHECK(glow.value(QStringLiteral("hasSettings")).toBool());
    CHECK(glow.value(QStringLiteral("permissions")).toList().isEmpty());

    REQUIRE(host.enable(QStringLiteral("alice.glow"), true));
    CHECK(entryOf(host, QStringLiteral("alice.glow")).value(QStringLiteral("enabled")).toBool());
    CHECK(entryOf(host, QStringLiteral("alice.glow")).value(QStringLiteral("active")).toBool());
    CHECK_FALSE(entryOf(host, QStringLiteral("bob.aura")).value(QStringLiteral("enabled")).toBool());
    CHECK(host.filters("").size() == 1);

    REQUIRE(host.enable(QStringLiteral("alice.glow"), false));
    CHECK_FALSE(entryOf(host, QStringLiteral("alice.glow")).value(QStringLiteral("enabled")).toBool());
    CHECK_FALSE(entryOf(host, QStringLiteral("alice.glow")).value(QStringLiteral("active")).toBool());
    CHECK(host.filters("").empty());
    CHECK_FALSE(host.enable(QStringLiteral("nobody.here"), true));
}

TEST_CASE("an unusable user extension folder is listed with a reason and a hint, and can be removed")
{
    const Fixture fixture;
    const fs::path folder = fixture.user / "alice.broken/1.0.0";
    QString code;
    SUBCASE("the manifest is missing")
    {
        writeFile(folder / "shaders/glow.hlsl", kShader);
        code = QStringLiteral("manifest-missing");
    }
    SUBCASE("the manifest is not valid JSON")
    {
        writeExtension(folder, R"({"schemaVersion": 1, "id": )");
        code = QStringLiteral("malformed-json");
    }
    SUBCASE("the manifest names a filter file that is missing")
    {
        writeFile(folder / "manifest.json", manifest("alice.broken", "1.0.0", "Broken", ""));
        code = QStringLiteral("file-missing");
    }
    writeFile(fixture.data / "settings.json",
              R"({"format": "gamescrcpy.settings", "version": 1, "extensions": {"alice.broken": {"enabled": true}}})");
    writeFile(fixture.user / ".consent/alice.broken.json", "{}");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const QVariantList entries = host.entries();
    REQUIRE(entries.size() == 1);
    const QVariantMap entry = entries.first().toMap();
    CHECK(entry.value(QStringLiteral("id")).toString() == "alice.broken");
    CHECK(entry.value(QStringLiteral("version")).toString() == "1.0.0");
    CHECK_FALSE(entry.value(QStringLiteral("usable")).toBool());
    CHECK_FALSE(entry.value(QStringLiteral("builtin")).toBool());
    CHECK_FALSE(entry.value(QStringLiteral("active")).toBool());
    const QVariantMap problem = itemWith(entry.value(QStringLiteral("problems")).toList(), QStringLiteral("code"), code);
    CHECK(problem.value(QStringLiteral("severity")).toString() == "error");
    CHECK_FALSE(problem.value(QStringLiteral("hint")).toString().isEmpty());
    CHECK_FALSE(host.enable(QStringLiteral("alice.broken"), true));
    CHECK(entry.value(QStringLiteral("folder")).toString() == "alice.broken/1.0.0");

    CHECK_FALSE(host.remove(QStringLiteral("alice.broken"), QStringLiteral("1.0.0")));
    CHECK(fs::exists(folder));
    CHECK(host.removeFolder(entry.value(QStringLiteral("folder")).toString()));
    CHECK_FALSE(fs::exists(fixture.user / "alice.broken"));
    CHECK(host.entries().isEmpty());
    CHECK_FALSE(settings.extensions().contains("alice.broken"));
    CHECK_FALSE(fs::exists(fixture.user / ".consent/alice.broken.json"));
}

TEST_CASE("a package is inspected from a path or a file URL before installing and then reports the installed version")
{
    const Fixture fixture;
    const fs::path archive =
        fixture.pack("alice.glow", "1.0.0",
                     R"(, "description": "Soft light", "authors": ["Alice", "Bob"],
                        "dependencies": {"bob.base": "^1.0", "carol.extra": {"version": "^2.0", "optional": true}})");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const QVariantMap before = host.inspect(textOf(archive));
    CHECK(before.value(QStringLiteral("ok")).toBool());
    CHECK(before.value(QStringLiteral("id")).toString() == "alice.glow");
    CHECK(before.value(QStringLiteral("version")).toString() == "1.0.0");
    CHECK(before.value(QStringLiteral("name")).toString() == "Glow");
    CHECK(before.value(QStringLiteral("description")).toString() == "Soft light");
    const QStringList authors{QStringLiteral("Alice"), QStringLiteral("Bob")};
    CHECK(before.value(QStringLiteral("authors")).toStringList() == authors);
    CHECK(before.value(QStringLiteral("permissions")).toList().isEmpty());
    CHECK(before.value(QStringLiteral("installedVersion")).toString().isEmpty());
    const QVariantList dependencies = before.value(QStringLiteral("dependencies")).toList();
    CHECK(dependencies.size() == 2);
    const QVariantMap base = itemWith(dependencies, QStringLiteral("id"), QStringLiteral("bob.base"));
    CHECK(base.value(QStringLiteral("range")).toString() == "^1.0");
    CHECK_FALSE(base.value(QStringLiteral("optional")).toBool());
    const QVariantMap extra = itemWith(dependencies, QStringLiteral("id"), QStringLiteral("carol.extra"));
    CHECK(extra.value(QStringLiteral("range")).toString() == "^2.0");
    CHECK(extra.value(QStringLiteral("optional")).toBool());

    const QVariantMap fromUrl = host.inspect(urlOf(archive));
    CHECK(fromUrl.value(QStringLiteral("ok")).toBool());
    CHECK(fromUrl.value(QStringLiteral("id")).toString() == "alice.glow");
    CHECK(fromUrl.value(QStringLiteral("version")).toString() == "1.0.0");

    const gs::ext::InstalledExtension installed = host.install(archive);
    INFO(listed(installed.diagnostics));
    REQUIRE(installed.ok());
    CHECK(host.inspect(textOf(archive)).value(QStringLiteral("installedVersion")).toString() == "1.0.0");

    const QVariantMap missing = host.inspect(textOf(fixture.scratch / "missing.gsext"));
    CHECK_FALSE(missing.value(QStringLiteral("ok")).toBool());
    CHECK_FALSE(missing.value(QStringLiteral("problems")).toList().isEmpty());
}

TEST_CASE("removing deletes a user extension from disk and from the list but refuses built-in ones and unknown versions")
{
    const Fixture fixture;
    fixture.add(fixture.builtin, "gamescrcpy.glow", "1.0.0");
    fixture.add(fixture.user, "alice.glow", "2.0.0");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, fixture.builtin});
    host.start(false);
    REQUIRE(host.enable(QStringLiteral("alice.glow"), true));

    CHECK_FALSE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("two")));
    CHECK_FALSE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    CHECK_FALSE(host.remove(QStringLiteral("nobody.here"), QStringLiteral("1.0.0")));
    CHECK_FALSE(host.remove(QStringLiteral("gamescrcpy.glow"), QStringLiteral("1.0.0")));
    CHECK(fs::exists(fixture.builtin / "gamescrcpy.glow/1.0.0/manifest.json"));
    CHECK(fs::exists(fixture.user / "alice.glow/2.0.0/manifest.json"));
    CHECK(idsOf(host).size() == 2);

    CHECK(host.remove(QStringLiteral("alice.glow"), QStringLiteral("2.0.0")));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow"));
    CHECK(entryOf(host, QStringLiteral("alice.glow")).isEmpty());
    CHECK(idsOf(host) == QStringList{QStringLiteral("gamescrcpy.glow")});
    CHECK_FALSE(settings.extensions().contains("alice.glow"));
    CHECK(host.filters("").empty());
}

TEST_CASE("R12: removing an extension puts its folder, its settings and its data in the trash, and undo brings all three back")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    writeFile(fixture.data / "settings.json",
              R"({"format": "gamescrcpy.settings", "version": 1,
                  "extensions": {"alice.glow": {"enabled": true, "values": {"strength": 0.25}}}})");
    writeFile(fixture.user / ".consent/alice.glow.json", "{}");
    writeFile(fixture.data / "script-store/.extensions/alice.glow/main/phone.json", R"({"n": 3})");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {.user = fixture.user, .data = fixture.data});
    host.start(false);
    gs::app::UndoActions undo;
    gs::app::Trash trash(fixture.data / "trash", gs::app::Trash::kDefaultKeepDays, &undo);
    REQUIRE(host.enable(QStringLiteral("alice.glow"), true));
    REQUIRE(settings.extensions().contains("alice.glow"));
    CHECK(undo.count() == 0);

    REQUIRE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow/1.0.0"));
    CHECK_FALSE(fs::exists(fixture.data / "script-store/.extensions/alice.glow"));
    CHECK_FALSE(settings.extensions().contains("alice.glow"));
    REQUIRE(trash.count() == 1);
    CHECK(trash.entries().front().kind == QStringLiteral("extension"));
    REQUIRE(undo.count() == 1);
    CHECK(undo.latest().value(QStringLiteral("kind")).toString() == QStringLiteral("remove-extension"));

    const QString undoId = undo.latest().value(QStringLiteral("id")).toString();
    CHECK(undo.undo(undoId).isEmpty());
    CHECK(fs::exists(fixture.user / "alice.glow/1.0.0/manifest.json"));
    CHECK(fs::exists(fixture.data / "script-store/.extensions/alice.glow/main/phone.json"));
    REQUIRE(settings.extensions().contains("alice.glow"));
    CHECK(settings.extensions().at("alice.glow").enabled);
    CHECK(settings.extensions().at("alice.glow").values.at("strength") == gs::app::settings::Scalar{0.25});
    const QStringList restored = idsOf(host);
    CHECK(restored.contains(QStringLiteral("alice.glow")));
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: undoing a removal that cannot bring the script data back keeps the settings out and says what stayed in "
          "the trash")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    writeFile(fixture.data / "settings.json",
              R"({"format": "gamescrcpy.settings", "version": 1,
                  "extensions": {"alice.glow": {"enabled": true, "values": {"strength": 0.5}}}})");
    writeFile(fixture.data / "script-store/.extensions/alice.glow/main/phone.json", R"({"n": 3})");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {.user = fixture.user, .data = fixture.data});
    host.start(false);
    gs::app::UndoActions undo;
    gs::app::Trash trash(fixture.data / "trash", gs::app::Trash::kDefaultKeepDays, &undo);
    REQUIRE(host.enable(QStringLiteral("alice.glow"), true));
    REQUIRE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    REQUIRE(trash.count() == 1);
    const QString kept = trash.entries().front().id;

    trash.setMover([](const fs::path& from, const fs::path& to, std::error_code& error) {
        if (from.filename() == L"also-store") {
            error = std::make_error_code(std::errc::permission_denied);
            return false;
        }
        std::filesystem::rename(from, to, error);
        if (!error) {
            return true;
        }
        if (error != std::errc::cross_device_link) {
            return false;
        }
        error.clear();
        std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, error);
        if (error) {
            return false;
        }
        std::error_code removed;
        std::filesystem::remove_all(from, removed);
        error = removed;
        return !error;
    });
    const QString problem = undo.undo(undo.latest().value(QStringLiteral("id")).toString());
    CHECK_FALSE(problem.isEmpty());
    CHECK_FALSE(settings.extensions().contains("alice.glow"));
    CHECK(trash.count() == 1);
    CHECK(trash.entries().front().id == kept);
    CHECK(fs::exists(fixture.data / "trash" / kept.toStdWString() / "item/manifest.json"));
    CHECK(fs::exists(fixture.data / "trash" / kept.toStdWString() / "also-store/main/phone.json"));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow/1.0.0"));
}

TEST_CASE("R12: an undo whose settings snapshot cannot be read brings the files back, says the settings did not come "
          "back, and logs why")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    writeFile(fixture.data / "settings.json",
              R"({"format": "gamescrcpy.settings", "version": 1,
                  "extensions": {"alice.glow": {"enabled": true, "values": {"strength": 0.5}}}})");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {.user = fixture.user, .data = fixture.data});
    host.start(false);
    gs::app::UndoActions undo;
    gs::app::Trash trash(fixture.data / "trash", gs::app::Trash::kDefaultKeepDays, &undo);
    REQUIRE(host.enable(QStringLiteral("alice.glow"), true));
    REQUIRE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    REQUIRE(trash.count() == 1);
    const QString kept = trash.entries().front().id;
    const fs::path note = fixture.data / "trash" / kept.toStdWString() / "trash.json";
    REQUIRE(fs::exists(note));
    QFile file(QString::fromStdWString(note.wstring()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    QJsonObject info = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    QJsonObject extra = info.value(QStringLiteral("extra")).toObject();
    extra.insert(QStringLiteral("settings"), QStringLiteral("{not json"));
    info.insert(QStringLiteral("extra"), extra);
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(info).toJson());
    file.close();
    trash.reload();

    const QString problem = undo.undo(undo.latest().value(QStringLiteral("id")).toString());
    CHECK_FALSE(problem.isEmpty());
    CHECK(fs::exists(fixture.user / "alice.glow/1.0.0/manifest.json"));
    CHECK_FALSE(settings.extensions().contains("alice.glow"));
    CHECK(trash.count() == 0);
}

TEST_CASE("R12: an uninstall whose folder stays in the trash no longer lists the extension")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    writeFile(fixture.data / "script-store/.extensions/alice.glow/main/phone.json", R"({"n": 3})");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {.user = fixture.user, .data = fixture.data});
    host.start(false);
    REQUIRE(idsOf(host).contains(QStringLiteral("alice.glow")));
    gs::app::UndoActions undo;
    gs::app::Trash trash(fixture.data / "trash", gs::app::Trash::kDefaultKeepDays, &undo);
    trash.setMover([](const fs::path& from, const fs::path& to, std::error_code& error) {
        if (to.filename().wstring().starts_with(L"also-") || from.filename() == fs::path(L"item")) {
            error = std::make_error_code(std::errc::permission_denied);
            return false;
        }
        std::filesystem::rename(from, to, error);
        if (!error) {
            return true;
        }
        if (error != std::errc::cross_device_link) {
            return false;
        }
        error.clear();
        std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, error);
        if (error) {
            return false;
        }
        std::error_code removed;
        std::filesystem::remove_all(from, removed);
        error = removed;
        return !error;
    });
    CHECK_FALSE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    CHECK_FALSE(idsOf(host).contains(QStringLiteral("alice.glow")));
    REQUIRE(trash.count() == 1);
    const QString kept = trash.entries().front().id;
    CHECK(fs::exists(fixture.data / "trash" / kept.toStdWString() / "item/manifest.json"));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow/1.0.0"));
    CHECK(undo.count() == 0);
}

TEST_CASE("R12: an extension removed and not put back is deleted for good when the trash next clears it out")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {.user = fixture.user, .data = fixture.data});
    host.start(false);
    gs::app::UndoActions undo;
    gs::app::Trash trash(fixture.data / "trash", gs::app::Trash::kDefaultKeepDays, &undo);
    REQUIRE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    REQUIRE(trash.count() == 1);
    const QString kept = trash.entries().front().id;
    const fs::path folder = fixture.data / "trash" / kept.toStdWString();
    REQUIRE(fs::exists(folder));

    const fs::path info = folder / "trash.json";
    REQUIRE(fs::exists(info));
    QFile file(QString::fromStdWString(info.wstring()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    QJsonObject note = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    note.insert(QStringLiteral("deletedAt"),
                QDateTime::currentDateTimeUtc().addDays(-40).toString(Qt::ISODate));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(note).toJson());
    file.close();
    trash.reload();

    CHECK(trash.purge() == 1);
    CHECK(trash.count() == 0);
    CHECK_FALSE(fs::exists(folder));

    writeFile(fixture.data / "fresh/profile.json", "{}");
    REQUIRE(trash.keep(QString::fromStdWString((fixture.data / "fresh").wstring()),
                       QStringLiteral("task"), QStringLiteral("Fresh"), QString())
                .ok());
    REQUIRE(trash.count() == 1);
    CHECK(trash.purge() == 0);
    CHECK(trash.count() == 1);
}

TEST_CASE("R12: a kept-out item that is older than the keep days leaves when the keep days are set, and the note and "
          "the folder go with it")
{
    const Fixture fixture;
    const fs::path folder = fixture.data / "stale";
    writeFile(folder / "profile.json", "{}");
    gs::app::UndoActions undo;
    gs::app::Trash trash(fixture.data / "trash", 0, &undo);
    const gs::app::TrashPut put = trash.keep(QString::fromStdWString(folder.wstring()), QStringLiteral("profile"),
                                             QStringLiteral("Stale"), QString());
    REQUIRE(put.ok());
    REQUIRE(trash.count() == 1);
    const fs::path stored = fixture.data / "trash" / put.id.toStdWString();
    REQUIRE(fs::exists(stored / "trash.json"));

    QFile file(QString::fromStdWString((stored / "trash.json").wstring()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    QJsonObject note = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    note.insert(QStringLiteral("deletedAt"), QDateTime::currentDateTimeUtc().addDays(-40).toString(Qt::ISODate));
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(QJsonDocument(note).toJson());
    file.close();
    trash.reload();
    REQUIRE(trash.count() == 1);

    trash.setKeepDays(30);
    CHECK(trash.count() == 0);
    CHECK_FALSE(fs::exists(stored));
}

TEST_CASE("ADR-0112: removing the last installed version of an extension forgets its AppContainer, and a version that stays keeps it")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    fixture.add(fixture.user, "alice.glow", "2.0.0");
    fixture.add(fixture.builtin, "gamescrcpy.glow", "1.0.0");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, fixture.builtin});
    host.start(false);
    std::vector<std::string> forgotten;
    host.setContainerForgetter([&forgotten](std::string_view id) {
        forgotten.emplace_back(id);
        return true;
    });

    REQUIRE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("2.0.0")));
    CHECK(forgotten.empty());
    REQUIRE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    CHECK(forgotten == std::vector<std::string>{"alice.glow"});

    CHECK_FALSE(host.remove(QStringLiteral("gamescrcpy.glow"), QStringLiteral("1.0.0")));
    CHECK(forgotten.size() == 1);
}

TEST_CASE("ADR-0112: an unusable folder that shares its id with an installed version keeps the AppContainer until the last one goes")
{
    const Fixture fixture;
    writeFile(fixture.user / "alice.broken/1.0.0/shaders/glow.hlsl", kShader);
    fixture.add(fixture.user, "alice.broken", "2.0.0");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);
    std::vector<std::string> forgotten;
    host.setContainerForgetter([&forgotten](std::string_view id) {
        forgotten.emplace_back(id);
        return true;
    });

    REQUIRE(host.removeFolder(QStringLiteral("alice.broken/1.0.0")));
    CHECK(forgotten.empty());
    REQUIRE(host.remove(QStringLiteral("alice.broken"), QStringLiteral("2.0.0")));
    CHECK(forgotten == std::vector<std::string>{"alice.broken"});
}

TEST_CASE("an installed extension is exported to a path or a file URL as a package that passes the package check")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "2.0.0");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const fs::path exported = fixture.scratch / "alice.glow-2.0.0.gsext";
    REQUIRE(host.exportTo(QStringLiteral("alice.glow"), QStringLiteral("2.0.0"), textOf(exported)));
    const gs::ext::PackageCheck check = gs::ext::checkPackage(exported);
    INFO(listed(check.diagnostics));
    REQUIRE(check.ok());
    CHECK(check.manifest->id == "alice.glow");
    CHECK(check.manifest->version.text() == "2.0.0");
    CHECK(gs::ext::readArchiveFile(exported, "shaders/glow.hlsl", std::uint64_t{1} << 20) == std::string(kShader));

    const fs::path copy = fixture.scratch / "copy.gsext";
    CHECK(host.exportTo(QStringLiteral("alice.glow"), QStringLiteral("2.0.0"), urlOf(copy)));
    CHECK(gs::ext::checkPackage(copy).ok());

    const fs::path none = fixture.scratch / "none.gsext";
    CHECK_FALSE(host.exportTo(QStringLiteral("alice.glow"), QStringLiteral("9.0.0"), textOf(none)));
    CHECK_FALSE(host.exportTo(QStringLiteral("nobody.here"), QStringLiteral("1.0.0"), textOf(none)));
    CHECK_FALSE(fs::exists(none));
}

TEST_CASE("only files on this computer are opened: file URLs with a host, UNC paths and other schemes are refused")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "2.0.0");
    const fs::path archive = fixture.pack("alice.glow", "1.0.0", {});
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    CHECK(host.isLocalFile(textOf(archive)));
    CHECK(host.isLocalFile(urlOf(archive)));
    CHECK(host.inspect(textOf(archive)).value(QStringLiteral("ok")).toBool());
    CHECK(host.inspect(urlOf(archive)).value(QStringLiteral("ok")).toBool());
    CHECK(host.exportTo(QStringLiteral("alice.glow"), QStringLiteral("2.0.0"), urlOf(fixture.scratch / "copy.gsext")));
    CHECK(fs::exists(fixture.scratch / "copy.gsext"));

    const QStringList remote{QStringLiteral("file://gs-test.invalid/share/alice.glow-1.0.0.gsext"),
                             QStringLiteral("file:////gs-test.invalid/share/alice.glow-1.0.0.gsext"),
                             QStringLiteral("\\\\gs-test.invalid\\share\\alice.glow-1.0.0.gsext"),
                             QStringLiteral("//gs-test.invalid/share/alice.glow-1.0.0.gsext"),
                             QStringLiteral("http://gs-test.invalid/alice.glow-1.0.0.gsext")};
    for (const QString& where : remote) {
        INFO(where.toStdString());
        CHECK_FALSE(host.isLocalFile(where));
        const QVariantMap info = host.inspect(where);
        CHECK_FALSE(info.value(QStringLiteral("ok")).toBool());
        CHECK(info.value(QStringLiteral("id")).toString().isEmpty());
        const QVariantList problems = info.value(QStringLiteral("problems")).toList();
        REQUIRE(problems.size() == 1);
        const QVariantMap problem = problems.first().toMap();
        CHECK(problem.value(QStringLiteral("code")).toString() == "not-local-file");
        CHECK(problem.value(QStringLiteral("severity")).toString() == "error");
        CHECK(problem.value(QStringLiteral("detail")).toString() == where);
        CHECK_FALSE(problem.value(QStringLiteral("hint")).toString().isEmpty());

        const QVariantMap bundle = host.inspectBundle(where);
        CHECK_FALSE(bundle.value(QStringLiteral("ok")).toBool());
        CHECK(itemWith(bundle.value(QStringLiteral("problems")).toList(), QStringLiteral("code"),
                       QStringLiteral("not-local-file"))
                  .value(QStringLiteral("severity"))
                  .toString() == "error");
        CHECK_FALSE(host.exportTo(QStringLiteral("alice.glow"), QStringLiteral("2.0.0"), where));
        CHECK_FALSE(host.exportBundle({QStringLiteral("alice.glow")}, QStringLiteral("Glow"), where));
    }
}

TEST_CASE("a user copy of a built-in version is listed as not used and can be removed while the built-in one stays")
{
    const Fixture fixture;
    fixture.add(fixture.builtin, "alice.glow", "1.0.0");
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, fixture.builtin});
    host.start(false);
    REQUIRE(host.enable(QStringLiteral("alice.glow"), true));

    const QVariantList entries = host.entries();
    REQUIRE(entries.size() == 2);
    const QVariantMap builtin = entries.at(0).toMap();
    CHECK(builtin.value(QStringLiteral("builtin")).toBool());
    CHECK(builtin.value(QStringLiteral("usable")).toBool());
    CHECK(builtin.value(QStringLiteral("active")).toBool());
    CHECK_FALSE(builtin.value(QStringLiteral("superseded")).toBool());
    CHECK(builtin.value(QStringLiteral("folder")).toString().isEmpty());
    const QVariantMap copy = entries.at(1).toMap();
    CHECK(copy.value(QStringLiteral("id")).toString() == "alice.glow");
    CHECK(copy.value(QStringLiteral("version")).toString() == "1.0.0");
    CHECK_FALSE(copy.value(QStringLiteral("builtin")).toBool());
    CHECK_FALSE(copy.value(QStringLiteral("usable")).toBool());
    CHECK_FALSE(copy.value(QStringLiteral("enabled")).toBool());
    CHECK_FALSE(copy.value(QStringLiteral("active")).toBool());
    CHECK(copy.value(QStringLiteral("superseded")).toBool());
    CHECK(copy.value(QStringLiteral("folder")).toString() == "alice.glow/1.0.0");
    CHECK(copy.value(QStringLiteral("key")).toString() != builtin.value(QStringLiteral("key")).toString());
    const QVariantMap problem = itemWith(copy.value(QStringLiteral("problems")).toList(), QStringLiteral("code"),
                                         QStringLiteral("superseded-by-builtin"));
    CHECK(problem.value(QStringLiteral("severity")).toString() == "warning");
    CHECK_FALSE(problem.value(QStringLiteral("hint")).toString().isEmpty());
    CHECK(host.filters("").size() == 1);

    CHECK_FALSE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    CHECK(host.removeFolder(copy.value(QStringLiteral("folder")).toString()));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow"));
    CHECK(fs::exists(fixture.builtin / "alice.glow/1.0.0/manifest.json"));
    REQUIRE(host.entries().size() == 1);
    CHECK(host.entries().first().toMap().value(QStringLiteral("builtin")).toBool());
    CHECK(settings.extensions().at("alice.glow").enabled);
    CHECK(host.filters("").size() == 1);
}

TEST_CASE("an unusable folder is removed by its folder, exactly that one, and folders that leave the user root are refused")
{
    const Fixture fixture;
    writeFile(fixture.user / "alice.glow/1.0.0/manifest.json", manifest("alice.glow", "1.0.0", "Glow", ""));
    writeExtension(fixture.user / "alice.glow/9.9.9", manifest("alice.glow", "1.0.0", "Glow", ""));
    writeExtension(fixture.scratch / "outside/1.0.0", manifest("bob.glow", "1.0.0", "Glow", ""));
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const QVariantList entries = host.entries();
    REQUIRE(entries.size() == 2);
    QStringList folders;
    for (const QVariant& entry : entries) {
        const QVariantMap row = entry.toMap();
        CHECK_FALSE(row.value(QStringLiteral("usable")).toBool());
        CHECK(row.value(QStringLiteral("id")).toString() == "alice.glow");
        CHECK(row.value(QStringLiteral("version")).toString() == "1.0.0");
        folders.append(row.value(QStringLiteral("folder")).toString());
    }
    folders.sort();
    CHECK(folders == QStringList{QStringLiteral("alice.glow/1.0.0"), QStringLiteral("alice.glow/9.9.9")});

    const QStringList refused{QString(),
                              QStringLiteral("alice.glow"),
                              QStringLiteral("alice.glow/9.9.9/shaders"),
                              QStringLiteral("alice.glow/.."),
                              QStringLiteral("../outside"),
                              QStringLiteral("..\\outside"),
                              QStringLiteral("alice.glow/../../outside/1.0.0"),
                              QStringLiteral("/alice.glow/9.9.9"),
                              QStringLiteral("C:alice.glow/9.9.9"),
                              textOf(fixture.user / "alice.glow/9.9.9"),
                              textOf(fixture.scratch / "outside/1.0.0")};
    for (const QString& folder : refused) {
        INFO(folder.toStdString());
        CHECK_FALSE(host.removeFolder(folder));
    }
    CHECK_FALSE(host.remove(QStringLiteral("alice.glow"), QStringLiteral("1.0.0")));
    CHECK(fs::exists(fixture.user / "alice.glow/1.0.0/manifest.json"));
    CHECK(fs::exists(fixture.user / "alice.glow/9.9.9/manifest.json"));
    CHECK(fs::exists(fixture.scratch / "outside/1.0.0/manifest.json"));
    CHECK(host.entries().size() == 2);

    CHECK(host.removeFolder(QStringLiteral("alice.glow/9.9.9")));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow/9.9.9"));
    CHECK(fs::exists(fixture.user / "alice.glow/1.0.0/manifest.json"));
    REQUIRE(host.entries().size() == 1);
    CHECK(host.entries().first().toMap().value(QStringLiteral("folder")).toString() == "alice.glow/1.0.0");
    CHECK_FALSE(host.removeFolder(QStringLiteral("alice.glow/9.9.9")));

    CHECK(host.removeFolder(QStringLiteral("alice.glow\\1.0.0")));
    CHECK_FALSE(fs::exists(fixture.user / "alice.glow"));
    CHECK(host.entries().isEmpty());
    CHECK(fs::exists(fixture.scratch / "outside/1.0.0/manifest.json"));
}

TEST_CASE("the mode name says whether extensions run normally, safe mode was asked for, or the last run ended with them loaded")
{
    const Fixture fixture;
    fixture.add(fixture.user, "alice.glow", "1.0.0");
    const fs::path marker = fixture.data / "extensions.running";
    AppSettings settings(fixture.data);
    {
        ExtensionHost host(settings, {fixture.user, {}});
        host.start(false, marker);
        CHECK(host.modeName() == "normal");
        CHECK(host.property("mode").toString() == "normal");
        host.start(true, marker);
        CHECK(host.modeName() == "safeRequested");
        CHECK(host.property("mode").toString() == "safeRequested");
        host.start(false, marker);
        REQUIRE(host.enable(QStringLiteral("alice.glow"), true));
        CHECK(fs::exists(marker));
    }
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false, marker);
    CHECK(host.modeName() == "safeAfterCrash");
    CHECK(host.property("mode").toString() == "safeAfterCrash");
}

TEST_CASE("ADR-0112: the extension list says which panels have the wrong kind of script and draws their own icons")
{
    const Fixture fixture;
    const fs::path folder = fixture.user / "alice.places/1.0.0";
    writeFile(folder / "manifest.json", R"({"schemaVersion": 1, "id": "alice.places", "version": "1.0.0",
        "name": "Places", "license": "MIT", "requires": {"panel": "^1.0", "script": "^1.0"},
        "contributes": {
            "scripts": [{"name": "app", "entry": "app.js", "run": "app"},
                        {"name": "session", "entry": "session.js", "run": "session"}],
            "panels": [
                {"name": "options", "title": "Options", "icon": "svg:icons/board.svg", "where": "settings",
                 "script": "app"},
                {"name": "late", "title": "Late", "where": "extension", "script": "session"},
                {"name": "quick", "title": "Quick", "icon": "zap", "where": "toolbar", "script": "app"},
                {"name": "more", "title": "More", "where": "contextMenu", "script": "app", "on": ["device"]}]}})");
    writeFile(folder / "app.js", "export {};\n");
    writeFile(folder / "session.js", "export {};\n");
    writeFile(folder / "icons/board.svg", R"(<svg viewBox="0 0 24 24"><path d="M2 2 L22 22"/></svg>)");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const QVariantMap entry = entryOf(host, QStringLiteral("alice.places"));
    INFO(entry.value(QStringLiteral("problems")).toList().size());
    REQUIRE(entry.value(QStringLiteral("usable")).toBool());
    const QVariantList panels = entry.value(QStringLiteral("panels")).toList();
    REQUIRE(panels.size() == 4);
    const QVariantMap options = panels[0].toMap();
    CHECK(options.value(QStringLiteral("where")).toString() == "settings");
    CHECK(options.value(QStringLiteral("problem")).toString().isEmpty());
    CHECK(options.value(QStringLiteral("iconPath")).toString() == "M2 2 L22 22");
    CHECK(panels[1].toMap().value(QStringLiteral("problem")).toString() ==
          "This place needs a script that runs once for the app, and session runs for each phone");
    CHECK(panels[2].toMap().value(QStringLiteral("problem")).toString() ==
          "This place needs a script that runs for each phone, and app runs once for the app");
    CHECK_FALSE(panels[2].toMap().contains(QStringLiteral("iconPath")));
    CHECK(panels[3].toMap().value(QStringLiteral("where")).toString() == "contextMenu");
    CHECK(panels[3].toMap().value(QStringLiteral("problem")).toString().isEmpty());
}

TEST_CASE("ADR-0112: the help of an extension that is on is read from its own folder, in each language it has")
{
    const Fixture fixture;
    const fs::path folder = fixture.user / "alice.helpful/1.0.0";
    writeFile(folder / "manifest.json", R"({"schemaVersion": 1, "id": "alice.helpful", "version": "1.0.0",
        "name": "Helpful", "license": "MIT", "requires": {"help": "^1.0"},
        "contributes": {"help": [
            {"id": "setup", "title": "Setting up", "file": "help/setup.md",
             "locales": {"zh_CN": "help/setup.zh_CN.md"}, "icon": "svg:icons/board.svg"},
            {"id": "gone", "title": "Gone", "file": "help/missing.md"},
            {"id": "plain", "title": "Plain", "file": "help/plain.md", "icon": "zap"}]},
        "l10n": {"zh_CN": {"name": "有用", "help.setup.title": "设置"}}})");
    writeFile(folder / "help/setup.md", "Plug it in.\r\nThen wait.\r\n");
    writeFile(folder / "help/setup.zh_CN.md", "\xEF\xBB\xBF插上它。\n");
    writeFile(folder / "help/plain.md", "Plain words.\n");
    writeFile(folder / "icons/board.svg", R"(<svg viewBox="0 0 24 24"><path d="M2 2 L22 22"/></svg>)");
    AppSettings settings(fixture.data);
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);
    CHECK(gs::app::extensionHelp(host, QStringLiteral("en")).empty());

    REQUIRE(host.enable(QStringLiteral("alice.helpful"), true));
    const std::vector<gs::app::ExtensionHelp> topics = gs::app::extensionHelp(host, QStringLiteral("zh_CN"));
    REQUIRE(topics.size() == 2);
    const gs::app::ExtensionHelp& setup = topics[0];
    CHECK(setup.extension == "alice.helpful");
    CHECK(setup.extensionName == QStringLiteral("有用"));
    CHECK(setup.id == "setup");
    CHECK(setup.titles.at(QStringLiteral("en")) == "Setting up");
    CHECK(setup.titles.at(QStringLiteral("zh_CN")) == QStringLiteral("设置"));
    CHECK(setup.texts.at(QStringLiteral("en")) == "Plug it in.\nThen wait.\n");
    CHECK(setup.texts.at(QStringLiteral("zh_CN")) == QStringLiteral("插上它。\n"));
    CHECK(setup.iconPath == "M2 2 L22 22");
    CHECK(setup.icon.isEmpty());
    CHECK(setup.base.isLocalFile());
    CHECK(setup.base.toString().endsWith(QStringLiteral("alice.helpful/1.0.0/")));
    CHECK(topics[1].id == "plain");
    CHECK(topics[1].icon == "zap");
    CHECK(topics[1].texts.size() == 1);
    CHECK(gs::app::extensionHelp(host, QStringLiteral("en"))[0].extensionName == "Helpful");
}

TEST_CASE("ADR-0112: the extension list names the services an extension offers, with their titles and descriptions "
          "in the interface language and the name to call them by")
{
    const Fixture fixture;
    const fs::path folder = fixture.user / "alice.tools/1.0.0";
    writeFile(folder / "manifest.json", R"({"schemaVersion": 1, "id": "alice.tools", "version": "1.0.0",
        "name": "Tools", "license": "MIT", "requires": {"script": "^1.0"},
        "contributes": {
            "scripts": [{"name": "app", "entry": "app.js", "run": "app"}],
            "services": [
                {"name": "add", "title": "Add", "description": "Adds two numbers.", "script": "app",
                 "input": {"type": "object", "required": ["a", "b"]}, "output": {"type": "number"}},
                {"name": "clear", "description": "Clears the list.", "script": "app"}]},
        "l10n": {"zh_CN": {"services.add.title": "加法", "services.add.description": "把两个数加起来。"}}})");
    writeFile(folder / "app.js", "export {};\n");
    AppSettings settings(fixture.data);
    REQUIRE(settings.setValue(QStringLiteral("general.language"), QVariant(QStringLiteral("en"))));
    ExtensionHost host(settings, {fixture.user, {}});
    host.start(false);

    const QVariantMap entry = entryOf(host, QStringLiteral("alice.tools"));
    REQUIRE(entry.value(QStringLiteral("usable")).toBool());
    const QVariantList services = entry.value(QStringLiteral("services")).toList();
    REQUIRE(services.size() == 2);
    const QVariantMap add = services[0].toMap();
    CHECK(add.value(QStringLiteral("name")).toString() == "add");
    CHECK(add.value(QStringLiteral("title")).toString() == "Add");
    CHECK(add.value(QStringLiteral("description")).toString() == "Adds two numbers.");
    CHECK(add.value(QStringLiteral("call")).toString() == "alice.tools/add");
    CHECK(services[1].toMap().value(QStringLiteral("title")).toString() == "clear");

    REQUIRE(settings.setValue(QStringLiteral("general.language"), QVariant(QStringLiteral("zh_CN"))));
    const QVariantMap translated =
        entryOf(host, QStringLiteral("alice.tools")).value(QStringLiteral("services")).toList()[0].toMap();
    CHECK(translated.value(QStringLiteral("title")).toString() == QStringLiteral("加法"));
    CHECK(translated.value(QStringLiteral("description")).toString() == QStringLiteral("把两个数加起来。"));
    CHECK(entryOf(host, QStringLiteral("alice.tools")).value(QStringLiteral("services")).toList()[1].toMap()
              .value(QStringLiteral("description"))
              .toString() == "Clears the list.");
}
