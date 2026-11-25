#include "AppSettings.h"
#include "ExtensionAdditions.h"
#include "ExtensionHost.h"

#include "unit/ext/TestFiles.h"

#include <gs/base/BuildInfo.h>
#include <gs/ext/Manifest.h>

#include <doctest/doctest.h>

#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <filesystem>
#include <string>
#include <string_view>

using gs::app::AppSettings;
using gs::app::ExtensionHost;
using gs::app::settings::ExtensionStates;
using gs::ext::LoadOptions;
using gs::ext::LoadedManifest;
using gs::ext::Manifest;
namespace fs = std::filesystem;

namespace {

Manifest parsed(const std::string& text)
{
    const LoadedManifest loaded = gs::ext::loadManifest(text, LoadOptions{.official = true});
    REQUIRE(loaded.usable);
    return loaded.manifest;
}

QVariantMap additionOf(const QVariantList& list, const QString& kind, const QString& title)
{
    for (const QVariant& value : list) {
        const QVariantMap map = value.toMap();
        if (map.value(QStringLiteral("kind")).toString() == kind &&
            map.value(QStringLiteral("title")).toString() == title) {
            return map;
        }
    }
    return {};
}

}

TEST_CASE("R12: the details of an extension list the panels, menus, themes and settings it adds, each with a place")
{
    const Manifest manifest = parsed(R"({
        "schemaVersion": 1, "id": "alice.reader", "version": "1.0.0", "name": "Reader", "license": "MIT",
        "requires": {"panel": "^1.0", "script": "^1.0", "theme": "^1.0"},
        "contributes": {
            "panels": [
                {"name": "reader", "title": "Reading panel", "where": "mirror", "script": "main"},
                {"name": "menu", "title": "Read aloud", "where": "menu", "script": "main"},
                {"name": "status", "title": "Reading", "where": "status", "script": "main"}
            ],
            "themes": [{"name": "paper", "dark": {"bg": "#101010"}}]
        },
        "settings": [{"key": "speed", "type": "number", "title": "Reading speed", "default": 1}]
    })");
    const QVariantList additions = gs::app::extensionAdditionList(manifest, QStringLiteral("en"));
    REQUIRE(additions.size() == 5);

    const QVariantMap panel = additionOf(additions, QStringLiteral("panel"), QStringLiteral("Reading panel"));
    REQUIRE_FALSE(panel.isEmpty());
    CHECK(panel.value(QStringLiteral("location")).toString() == QStringLiteral("panel.mirror"));
    CHECK(panel.value(QStringLiteral("id")).toString() == QStringLiteral("alice.reader/reader"));

    const QVariantMap menu = additionOf(additions, QStringLiteral("menu"), QStringLiteral("Read aloud"));
    REQUIRE_FALSE(menu.isEmpty());
    CHECK(menu.value(QStringLiteral("location")).toString() == QStringLiteral("menu"));

    const QVariantMap status = additionOf(additions, QStringLiteral("status"), QStringLiteral("Reading"));
    REQUIRE_FALSE(status.isEmpty());
    CHECK(status.value(QStringLiteral("location")).toString() == QStringLiteral("status"));

    const QVariantMap theme = additionOf(additions, QStringLiteral("theme"), QStringLiteral("paper"));
    REQUIRE_FALSE(theme.isEmpty());
    CHECK(theme.value(QStringLiteral("location")).toString() == QStringLiteral("appearance"));

    const QVariantMap setting = additionOf(additions, QStringLiteral("setting"), QStringLiteral("Reading speed"));
    REQUIRE_FALSE(setting.isEmpty());
    CHECK(setting.value(QStringLiteral("location")).toString() == QStringLiteral("settings"));
    CHECK(setting.value(QStringLiteral("id")).toString() == QStringLiteral("ext:alice.reader/speed"));
}

TEST_CASE("R12: the details of an extension name its blueprint blocks by their path in the block picker")
{
    const Manifest manifest = parsed(R"({
        "schemaVersion": 1, "id": "alice.speech", "version": "1.0.0", "name": "Speech", "license": "MIT",
        "requires": {"native": "^2.0"},
        "contributes": {"native": {"dll": "reader.dll", "nodes": [
            {"name": "say", "description": "Says the text out loud."}
        ]}}
    })");
    const QVariantList additions = gs::app::extensionAdditionList(manifest, QStringLiteral("en"));
    const QVariantMap block = additionOf(additions, QStringLiteral("block"), QStringLiteral("ext.alice.speech.say"));
    REQUIRE_FALSE(block.isEmpty());
    CHECK(block.value(QStringLiteral("location")).toString() == QStringLiteral("blueprint"));
    CHECK(block.value(QStringLiteral("detail")).toString() == QStringLiteral("Says the text out loud."));
}

TEST_CASE("R12: an installed extension answers what it adds, and an unknown one adds nothing")
{
    const gs::ext::test::Scratch scratch;
    const fs::path data = scratch / "data";
    const fs::path user = scratch / "user";
    const fs::path builtin = scratch / "builtin";
    const fs::path folder = user / "alice.reader" / "1.0.0";
    gs::ext::test::writeFile(folder / "manifest.json", R"({
        "schemaVersion": 1, "id": "alice.reader", "version": "1.0.0", "name": "Reader", "license": "MIT",
        "requires": {"panel": "^1.0", "script": "^1.0"},
        "contributes": {"panels": [{"name": "reader", "title": "Reading panel", "where": "mirror", "script": "main"}]}
    })");

    AppSettings settings(data);
    ExtensionStates states;
    states["alice.reader"].enabled = true;
    settings.setExtensions(states);
    ExtensionHost host(settings, {.user = user, .builtin = builtin});
    host.start(false);

    const QVariantList additions = host.additionsOf(QStringLiteral("alice.reader"));
    REQUIRE(additions.size() == 1);
    CHECK(additions.front().toMap().value(QStringLiteral("title")).toString() == QStringLiteral("Reading panel"));
    CHECK(host.additionsOf(QStringLiteral("alice.missing")).isEmpty());

    const QVariantMap row = [&host] {
        for (const QVariant& value : host.entries()) {
            const QVariantMap map = value.toMap();
            if (map.value(QStringLiteral("id")).toString() == QStringLiteral("alice.reader")) {
                return map;
            }
        }
        return QVariantMap();
    }();
    REQUIRE_FALSE(row.isEmpty());
    CHECK(row.value(QStringLiteral("additions")).toList().size() == 1);
}