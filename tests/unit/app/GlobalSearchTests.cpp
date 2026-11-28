#include "AppSettings.h"
#include "CommandTable.h"
#include "Commands.h"
#include "DeviceCommands.h"
#include "GlobalSearch.h"
#include "HelpLibrary.h"
#include "ProfileLibrary.h"
#include "SettingsCatalog.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QFile>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using gs::app::Command;
using gs::app::Commands;
using gs::app::DeviceFacts;
using gs::app::GlobalSearch;
using gs::app::GlobalSearchDevice;

namespace {

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class FakeHost final : public gs::app::DeviceCommandHost
{
public:
    std::vector<DeviceFacts> list;
    QStringList calls;

    DeviceFacts& add(const QString& serial)
    {
        DeviceFacts facts;
        facts.serial = serial;
        facts.name = serial + QStringLiteral(" phone");
        list.push_back(facts);
        return list.back();
    }

    [[nodiscard]] std::vector<DeviceFacts> devices() const override { return list; }
    [[nodiscard]] std::optional<DeviceFacts> device(const QString& serial) const override
    {
        const auto found = std::ranges::find(list, serial, &DeviceFacts::serial);
        return found == list.end() ? std::nullopt : std::optional(*found);
    }
    [[nodiscard]] bool canRetryAdb() const override { return false; }

    void retryAdb() override {}
    void connectDevice(const QString& serial) override { calls.append(QStringLiteral("connect ") + serial); }
    void disconnectDevice(const QString& serial) override { calls.append(QStringLiteral("disconnect ") + serial); }
    void showWindow(const QString&) override {}
    void setTransport(const QString& serial, int transport) override
    {
        calls.append(QStringLiteral("transport %1 %2").arg(serial).arg(transport));
    }
    void setMuted(const QString& serial, bool muted) override
    {
        calls.append(QStringLiteral("mute %1 %2").arg(serial).arg(muted ? 1 : 0));
    }
    void setVolume(const QString&, double) override {}
    void setScreenOff(const QString&, bool) override {}
    void setOrientation(const QString&, int) override {}
    void pressKey(const QString&, int) override {}
    void setDiagnostics(const QString&, bool) override {}
    void setFullScreen(const QString&, bool) override {}
    void setMini(const QString&, bool) override {}
    void setEditing(const QString&, bool) override {}
    void editorAction(const QString&, const QString&) override {}
    void setMeasuringLatency(const QString&, bool) override {}
    void toggleToolbar(const QString&) override {}
    void setKeymap(const QString&, bool) override {}
    void setCameraLocked(const QString&, bool) override {}
    void setKeyHints(const QString&, bool) override {}
    void stepProfile(const QString&, int) override {}
    void endWireless(const QString&) override {}
};

QStringList titlesOf(const GlobalSearch& search, const QString& group)
{
    QStringList titles;
    for (int row = 0; row < search.rowCount(); ++row) {
        if (search.data(search.index(row), GlobalSearch::GroupRole).toString() == group) {
            titles.append(search.data(search.index(row), GlobalSearch::TitleRole).toString());
        }
    }
    return titles;
}

int rowOfKey(const GlobalSearch& search, const QString& key)
{
    for (int row = 0; row < search.rowCount(); ++row) {
        if (search.data(search.index(row), GlobalSearch::KeyRole).toString() == key) {
            return row;
        }
    }
    return -1;
}

int rowOfTitle(const GlobalSearch& search, const QString& title, const QString& group)
{
    for (int row = 0; row < search.rowCount(); ++row) {
        if (search.data(search.index(row), GlobalSearch::GroupRole).toString() == group &&
            search.data(search.index(row), GlobalSearch::TitleRole).toString() == title) {
            return row;
        }
    }
    return -1;
}

void write(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    CHECK(file.write(contents) == contents.size());
}

}

TEST_CASE("R12: the global search lists commands first, then settings, phones and help, each in its own group")
{
    const Application app;
    FakeHost host;
    host.add(QStringLiteral("A")).canConnect = true;
    const Commands commands(host);
    gs::app::SettingsCatalog catalog;
    GlobalSearch search;
    search.useCatalog(&catalog);
    search.setDevices([&host] {
        std::vector<GlobalSearchDevice> devices;
        for (const DeviceFacts& facts : host.devices()) {
            devices.push_back({.serial = facts.serial, .name = facts.name, .status = QStringLiteral("Online")});
        }
        return devices;
    });

    search.setQuery(QStringLiteral("a"));
    REQUIRE(search.count() > 0);
    const auto groupAt = [&search](const QString& group) {
        for (int row = 0; row < search.count(); ++row) {
            if (search.data(search.index(row), GlobalSearch::GroupRole).toString() == group) {
                return row;
            }
        }
        return -1;
    };
    const int commandRow = groupAt(QStringLiteral("command"));
    const int settingRow = groupAt(QStringLiteral("setting"));
    const int deviceRow = groupAt(QStringLiteral("device"));
    REQUIRE(commandRow == 0);
    REQUIRE(settingRow > commandRow);
    REQUIRE(deviceRow > settingRow);
    CHECK(search.data(search.index(0), GlobalSearch::GroupTitleRole).toString() == QStringLiteral("Commands"));
}

TEST_CASE("R12: a command is found by its English id as well as by the title on screen")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.connected = true;
    phone.audio = true;
    const Commands commands(host);
    GlobalSearch search;

    search.setQuery(QStringLiteral("mute"));
    CHECK(titlesOf(search, QStringLiteral("command")).contains(QStringLiteral("Mute")));
    search.setQuery(QStringLiteral("device.mute"));
    const int row = rowOfKey(search, QStringLiteral("device.mute"));
    REQUIRE(row >= 0);
    CHECK(search.data(search.index(row), GlobalSearch::TitleRole).toString() == QStringLiteral("Mute"));
}

TEST_CASE("R12: a subsequence of a title or an id finds the command")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.connected = true;
    phone.screenshot = true;
    const Commands commands(host);
    GlobalSearch search;
    search.setQuery(QStringLiteral("sshot"));
    CHECK(rowOfKey(search, QStringLiteral("device.screenshot")) >= 0);
}

TEST_CASE("R12: the interface caps each group, and a bigger cap shows more")
{
    FakeHost host;
    host.add(QStringLiteral("A")).canConnect = true;
    const Commands commands(host);
    GlobalSearch search;
    search.setGroupLimit(2);
    search.setQuery(QStringLiteral("e"));
    const QStringList capped = titlesOf(search, QStringLiteral("command"));
    CHECK(capped.size() == 2);
    search.setGroupLimit(50);
    CHECK(titlesOf(search, QStringLiteral("command")).size() > 2);
}

TEST_CASE("R12: an empty query gives the commands used most recently, newest first")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.connected = true;
    phone.audio = true;
    Commands commands(host);
    commands.applyRecentCommands({"device.mute"});
    GlobalSearch search;
    REQUIRE(search.count() == 1);
    CHECK(search.data(search.index(0), GlobalSearch::GroupRole).toString() == QStringLiteral("recent"));
    CHECK(search.data(search.index(0), GlobalSearch::GroupTitleRole).toString() ==
          QStringLiteral("Recent commands"));
    CHECK(search.data(search.index(0), GlobalSearch::KeyRole).toString() == QStringLiteral("device.mute"));
}

TEST_CASE("R12: a command with variants lists them as choices and runs the one picked")
{
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.canConnect = true;
    phone.transportChoice = true;
    Commands commands(host);
    GlobalSearch search;
    search.setQuery(QStringLiteral("connection method"));
    const int row = rowOfKey(search, QStringLiteral("device.transport"));
    REQUIRE(row >= 0);
    CHECK(search.data(search.index(row), GlobalSearch::EnabledRole).toBool());
    CHECK(search.data(search.index(row), GlobalSearch::HasChoicesRole).toBool());

    const QVariantList choices = search.choices(row);
    REQUIRE(choices.size() == 3);
    CHECK(choices.front().toMap().value(QStringLiteral("key")).toString() ==
          QStringLiteral("device.transport.adb"));

    CHECK_FALSE(search.activate(row));
    CHECK(host.calls.isEmpty());
    CHECK(search.activate(row, QStringLiteral("device.transport.wifi")));
    CHECK(host.calls == QStringList{QStringLiteral("transport A 1")});
    CHECK_FALSE(search.activate(row, QStringLiteral("device.mirror")));
}

TEST_CASE("R12: a disabled command is listed as unavailable and does nothing when run")
{
    FakeHost host;
    host.add(QStringLiteral("A"));
    const Commands commands(host);
    GlobalSearch search;
    search.setQuery(QStringLiteral("mirror"));
    const int row = rowOfKey(search, QStringLiteral("device.mirror"));
    REQUIRE(row >= 0);
    CHECK_FALSE(search.data(search.index(row), GlobalSearch::EnabledRole).toBool());
    CHECK_FALSE(search.activate(row));
    CHECK(host.calls.isEmpty());
}

TEST_CASE("R12: a setting result names the group it sits in on the settings page")
{
    const Application app;
    gs::app::SettingsCatalog catalog;
    GlobalSearch search;
    search.useCatalog(&catalog);
    search.setQuery(QStringLiteral("maxFps"));

    const int row = rowOfKey(search, QStringLiteral("video.maxFps"));
    REQUIRE(row >= 0);
    CHECK(search.data(search.index(row), GlobalSearch::KindRole).toString() == QStringLiteral("setting"));
    CHECK(search.data(search.index(row), GlobalSearch::PageRole).toString() == QStringLiteral("video"));
    CHECK(search.data(search.index(row), GlobalSearch::SubtitleRole).toString() ==
          QStringLiteral("Mirrored picture"));
    CHECK(search.data(search.index(row), GlobalSearch::TitleRole).toString() ==
          QStringLiteral("Frame rate limit"));

    QStringList asked;
    QObject::connect(&search, &GlobalSearch::settingRequested, &search,
                     [&asked](const QString& page, const QString& key) { asked.append(page + u'/' + key); });
    CHECK(search.activate(row));
    CHECK(asked == QStringList{QStringLiteral("video/video.maxFps")});
}

TEST_CASE("R12: the settings search counts each group by the rows it finds, and the counts add up to the result count")
{
    const Application app;
    gs::app::SettingsCatalog catalog;
    for (const QString& query : {QStringLiteral("fps"), QStringLiteral("frame rate"), QStringLiteral("recording"),
                                 QStringLiteral("toolbar"), QStringLiteral("logon")}) {
        catalog.setQuery(query);
        const QVariantMap groups = catalog.groupHits();
        int counted = 0;
        for (auto each = groups.constBegin(); each != groups.constEnd(); ++each) {
            CHECK(each.value().toInt() > 0);
            counted += each.value().toInt();
        }
        CHECK(counted == catalog.hitCount());
        CHECK(counted > 0);
    }

    catalog.setQuery(QStringLiteral("fps"));
    CHECK(catalog.hitCount() == 2);
    CHECK(catalog.groupHits().value(QStringLiteral("video")).toInt() == 1);
    CHECK(catalog.groupHits().value(QStringLiteral("window")).toInt() == 1);
    CHECK_FALSE(catalog.groupHits().contains(QStringLiteral("recording")));
}

TEST_CASE("R12: the start-at-logon row is registered as a setting of its own that every search finds")
{
    const Application app;
    gs::app::SettingsCatalog catalog;

    const QVariantMap entry = catalog.entries().value(QStringLiteral("startup.startAtLogon")).toMap();
    REQUIRE_FALSE(entry.isEmpty());
    CHECK(entry.value(QStringLiteral("title")).toString() ==
          QStringLiteral("Start GameScrcpy when you sign in to Windows"));
    CHECK(entry.value(QStringLiteral("page")).toString() == QStringLiteral("general"));
    CHECK(entry.value(QStringLiteral("group")).toString() == QStringLiteral("startup"));
    CHECK_FALSE(entry.value(QStringLiteral("perDevice")).toBool());

    catalog.setQuery(QStringLiteral("logon"));
    CHECK(catalog.hits().value(QStringLiteral("startup.startAtLogon")).toBool());
    CHECK(catalog.pageHits().value(QStringLiteral("general")).toInt() >= 1);
    CHECK(catalog.groupHits().value(QStringLiteral("startup")).toInt() >= 1);

    catalog.setQuery(QStringLiteral("sign in"));
    CHECK(catalog.hits().value(QStringLiteral("startup.startAtLogon")).toBool());
    catalog.setQuery(QStringLiteral("notification area"));
    CHECK(catalog.hits().value(QStringLiteral("startup.startAtLogon")).toBool());

    catalog.enterDevice(QStringLiteral("aid:1"), QStringLiteral("Pixel 8"));
    catalog.setQuery(QStringLiteral("logon"));
    CHECK_FALSE(catalog.hits().contains(QStringLiteral("startup.startAtLogon")));
    catalog.enterGlobal();
    catalog.setQuery(QStringLiteral("logon"));
    CHECK(catalog.hits().value(QStringLiteral("startup.startAtLogon")).toBool());
}

TEST_CASE("R12: the start-at-logon setting is a result of the global search and opens its row in the settings page")
{
    const Application app;
    gs::app::SettingsCatalog catalog;
    GlobalSearch search;
    search.useCatalog(&catalog);
    search.setGroupLimit(50);

    search.setQuery(QStringLiteral("logon"));
    const int row = rowOfKey(search, QStringLiteral("startup.startAtLogon"));
    REQUIRE(row >= 0);
    CHECK(search.data(search.index(row), GlobalSearch::KindRole).toString() == QStringLiteral("setting"));
    CHECK(search.data(search.index(row), GlobalSearch::PageRole).toString() == QStringLiteral("general"));
    CHECK(search.data(search.index(row), GlobalSearch::SubtitleRole).toString() ==
          QStringLiteral("Startup and tray"));
    CHECK(search.data(search.index(row), GlobalSearch::TitleRole).toString() ==
          QStringLiteral("Start GameScrcpy when you sign in to Windows"));

    QStringList asked;
    QObject::connect(&search, &GlobalSearch::settingRequested, &search,
                     [&asked](const QString& page, const QString& key) { asked.append(page + u'/' + key); });
    CHECK(search.activate(row));
    CHECK(asked == QStringList{QStringLiteral("general/startup.startAtLogon")});
}

TEST_CASE("R12: every setting result names the group its row sits in, and the groups are listed once")
{
    const Application app;
    gs::app::SettingsCatalog catalog;

    const auto subtitleOf = [&catalog](const QString& query, const QString& key) {
        GlobalSearch search;
        search.useCatalog(&catalog);
        search.setQuery(query);
        const int row = rowOfKey(search, key);
        return row < 0 ? QString() : search.data(search.index(row), GlobalSearch::SubtitleRole).toString();
    };

    const auto says = [&subtitleOf](const QString& key, const QString& expected) {
        INFO(key.toStdString());
        CHECK(subtitleOf(key, key) == expected);
    };
    says(QStringLiteral("video.maxFps"), QStringLiteral("Mirrored picture"));
    says(QStringLiteral("video.maxSize"), QStringLiteral("Mirrored picture"));
    says(QStringLiteral("display.titleBar"), QStringLiteral("Mirror window"));
    says(QStringLiteral("keymap.hints"), QStringLiteral("Mirror window"));
    says(QStringLiteral("capture.folder"), QStringLiteral("Recording and screenshots"));
    says(QStringLiteral("general.language"), QStringLiteral("Appearance"));
    says(QStringLiteral("mcp.enabled"), QStringLiteral("MCP connection"));
    says(QStringLiteral("audio.bitrateKbps"), QStringLiteral("Audio"));
    says(QStringLiteral("touch.method"), QStringLiteral("Keys and controls"));
    says(QStringLiteral("connections.autoConnectLast"), QStringLiteral("Startup and tray"));

    const QVariantList groups = catalog.groups();
    REQUIRE(groups.size() == 13);
    QStringList names;
    for (const QVariant& group : groups) {
        const QVariantMap map = group.toMap();
        names.append(map.value(QStringLiteral("name")).toString());
        CHECK_FALSE(map.value(QStringLiteral("title")).toString().isEmpty());
    }
    CHECK(names == QStringList{QStringLiteral("video"), QStringLiteral("window"), QStringLiteral("audio"),
                               QStringLiteral("input"), QStringLiteral("shortcuts"), QStringLiteral("phone"),
                               QStringLiteral("recording"), QStringLiteral("ai"), QStringLiteral("mcp"),
                               QStringLiteral("appearance"), QStringLiteral("startup"), QStringLiteral("extensions"),
                               QStringLiteral("about")});
    CHECK(groups.value(0).toMap().value(QStringLiteral("title")).toString() == QStringLiteral("Mirrored picture"));
    CHECK(groups.value(10).toMap().value(QStringLiteral("title")).toString() == QStringLiteral("Startup and tray"));

    for (const auto& info : gs::app::settingInfos()) {
        INFO(info.path.toStdString());
        CHECK_FALSE(info.group.isEmpty());
    }
    for (const auto& entry : catalog.searchable()) {
        INFO(entry.path.toStdString());
        CHECK(entry.group != gs::app::settings::Group::None);
    }
}

TEST_CASE("R12: the keyboard shortcut rows of the settings page are searchable too")
{
    const Application app;
    FakeHost host;
    host.add(QStringLiteral("A")).connected = true;
    const Commands commands(host);
    gs::app::SettingsCatalog catalog;
    GlobalSearch search;
    search.useCatalog(&catalog);
    search.setQuery(QStringLiteral("screenshot"));

    const int row = rowOfKey(search, QStringLiteral("shortcuts.device.screenshot"));
    REQUIRE(row >= 0);
    CHECK(search.data(search.index(row), GlobalSearch::PageRole).toString() == QStringLiteral("shortcuts"));
}

TEST_CASE("R12: a phone result opens that phone's settings window by its key")
{
    FakeHost host;
    host.add(QStringLiteral("A"));
    const Commands commands(host);
    GlobalSearch search;
    search.setDevices([] {
        return std::vector<GlobalSearchDevice>{
            {.serial = QStringLiteral("emulator-5554"), .name = QStringLiteral("Pixel 8"), .status = QStringLiteral("Online")}};
    });
    search.setQuery(QStringLiteral("pixel"));
    const int row = rowOfKey(search, QStringLiteral("emulator-5554"));
    REQUIRE(row >= 0);
    CHECK(search.data(search.index(row), GlobalSearch::SubtitleRole).toString() == QStringLiteral("Online"));

    QStringList asked;
    QObject::connect(&search, &GlobalSearch::deviceRequested, &search,
                     [&asked](const QString& serial) { asked.append(serial); });
    CHECK(search.activate(row));
    CHECK(asked == QStringList{QStringLiteral("emulator-5554")});
}

TEST_CASE("R12: a help result opens the article, and a section result opens it at its anchor")
{
    const Application app;
    const QTemporaryDir data;
    REQUIRE(data.isValid());
    gs::app::AppSettings settings(std::filesystem::path(data.path().toStdWString()));
    REQUIRE(settings.setValue(QStringLiteral("general.language"), QStringLiteral("en")));
    const gs::app::HelpLibrary help(settings);
    REQUIRE_FALSE(help.topics().empty());

    GlobalSearch search;
    QStringList asked;
    QObject::connect(&search, &GlobalSearch::helpRequested, &search,
                     [&asked](const QString& article, const QString& anchor) {
                         asked.append(anchor.isEmpty() ? article : article + u'#' + anchor);
                     });

    search.setQuery(QStringLiteral("Connecting a phone"));
    const int article = rowOfTitle(search, QStringLiteral("Connecting a phone"), QStringLiteral("help"));
    REQUIRE(article >= 0);
    CHECK(search.activate(article));

    search.setQuery(QStringLiteral("Pair over Wi"));
    int section = -1;
    for (int row = 0; row < search.count(); ++row) {
        if (search.data(search.index(row), GlobalSearch::KeyRole).toString() == QStringLiteral("connecting") &&
            !search.data(search.index(row), GlobalSearch::AnchorRole).toString().isEmpty()) {
            section = row;
            break;
        }
    }
    REQUIRE(section >= 0);
    const QString anchor = search.data(search.index(section), GlobalSearch::AnchorRole).toString();
    CHECK(search.activate(section));

    REQUIRE(asked.size() == 2);
    CHECK(asked.front() == QStringLiteral("connecting"));
    CHECK(asked.back() == QStringLiteral("connecting#") + anchor);
}

TEST_CASE("R12: a profile result names the game it is for and opens it by id")
{
    const Application app;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    write(folder.filePath(QStringLiteral("shooter.json")),
          R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"射击","app":"com.example.gunfight"},"controls":[]})");
    gs::app::ProfileLibrary library(std::filesystem::path(folder.path().toStdWString()),
                                    [](const QString&) { return false; });

    GlobalSearch search;
    QStringList asked;
    QObject::connect(&search, &GlobalSearch::profileRequested, &search,
                     [&asked](const QString& id) { asked.append(id); });

    search.setQuery(QStringLiteral("射击"));
    const int byTitle = rowOfKey(search, QStringLiteral("shooter"));
    REQUIRE(byTitle >= 0);
    CHECK(search.data(search.index(byTitle), GlobalSearch::SubtitleRole).toString() ==
          QStringLiteral("com.example.gunfight"));

    search.setQuery(QStringLiteral("gunfight"));
    CHECK(rowOfKey(search, QStringLiteral("shooter")) >= 0);

    search.setQuery(QStringLiteral("射击"));
    const int row = rowOfKey(search, QStringLiteral("shooter"));
    REQUIRE(row >= 0);
    CHECK(search.activate(row));
    CHECK(asked == QStringList{QStringLiteral("shooter")});
}

TEST_CASE("R12: the model reports a new count when the query finds nothing and again when it finds something")
{
    const Application app;
    FakeHost host;
    DeviceFacts& phone = host.add(QStringLiteral("A"));
    phone.connected = true;
    phone.audio = true;
    Commands commands(host);
    commands.applyRecentCommands({"device.mute"});
    gs::app::SettingsCatalog catalog;
    GlobalSearch search;
    search.useCatalog(&catalog);
    REQUIRE(search.count() == 1);
    int counts = 0;
    QObject::connect(&search, &GlobalSearch::countChanged, &search, [&counts] { ++counts; });

    search.setQuery(QStringLiteral("zzzz"));
    CHECK(search.count() == 0);
    CHECK(counts == 1);
    search.setQuery(QStringLiteral("mirror"));
    CHECK(search.count() > 0);
    CHECK(counts == 2);
}
