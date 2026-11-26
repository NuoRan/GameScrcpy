#include "AppSettings.h"
#include "McpDrafts.h"
#include "McpServer.h"
#include "McpTestSupport.h"
#include "ProfileLibrary.h"
#include "Settings.h"

#include <gs/input/Profile.h>

#include <doctest/doctest.h>

#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <filesystem>
#include <fstream>
#include <string>

using gs::app::AppSettings;
using gs::app::McpCall;
using gs::app::McpDraftResult;
using gs::app::McpDrafts;
using gs::app::McpOutcome;
using gs::app::McpServer;
using gs::test::hello;
using gs::test::McpClient;
using gs::test::rpc;

namespace {

class FakeTools final : public gs::app::McpToolHost
{
public:
    [[nodiscard]] QJsonArray tools() const override
    {
        return {QJsonObject{{QStringLiteral("name"), QStringLiteral("echo")},
                            {QStringLiteral("kind"), QStringLiteral("read")},
                            {QStringLiteral("description"), QStringLiteral("Echoes the text")},
                            {QStringLiteral("inputSchema"),
                             QJsonObject{{QStringLiteral("type"), QStringLiteral("object")}}}}};
    }

    void call(const McpCall& call, Reply reply) override
    {
        static_cast<void>(call);
        reply(McpOutcome{});
    }
    void cancel(quint64) override {}
};

struct Setup {
    gs::test::McpApplication application;
    gs::test::McpFolder folder;
    AppSettings settings{folder.path()};
    FakeTools tools;
    gs::ManualClock clock;
    McpDrafts drafts{{.root = folder.path() / "drafts"}};
    QString pipe = gs::test::uniquePipe();
    McpServer server{settings, tools, drafts, clock, pipe};

    void turn(bool on) { REQUIRE(settings.setValue(QStringLiteral("mcp.enabled"), on)); }
};

constexpr const char* kLive = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.example.shooter"},
    "controls":[{"id":"fire","name":"Fire","type":"hold","anchor":"right","offset":[-0.3,0.1],
                 "inputs":{"press":"Mouse.Left"}},
                {"id":"move","name":"Move","type":"wasd","anchor":"bottomLeft","offset":[0.3,-0.3],
                 "inputs":{"up":"KeyW","down":"KeyS","left":"KeyA","right":"KeyD"}}]})";

constexpr const char* kDrafted = R"({"format":"gamescrcpy.profile","version":3,
    "meta":{"name":"Shooter","app":"com.example.shooter"},
    "controls":[{"id":"fire","name":"Fire","type":"hold","anchor":"right","offset":[-0.3,0.1],
                 "inputs":{"press":"Mouse.Left"}},
                {"id":"move","name":"Move","type":"wasd","anchor":"bottomLeft","offset":[0.2,-0.3],
                 "inputs":{"up":"KeyW","down":"KeyS","left":"KeyA","right":"KeyD"}},
                {"id":"reload","name":"Reload","type":"tap","anchor":"bottomRight","offset":[-0.2,-0.1],
                 "inputs":{"press":"KeyR"}}]})";

}

TEST_CASE("R12: a client allowed until GameScrcpy closes connects again without asking")
{
    Setup setup;
    setup.turn(true);
    McpClient first(setup.pipe);
    REQUIRE(first.connected());
    CHECK(first.ask(hello(1, QStringLiteral("Claude Desktop"))).contains(QStringLiteral("result")));
    CHECK(setup.server.approval() == u"Claude Desktop");
    CHECK(setup.server.clients().isEmpty());
    setup.server.approveForRun(QStringLiteral("Claude Desktop"));
    CHECK(setup.server.approval().isEmpty());
    CHECK(setup.server.approvedClients().size() == 1);
    const QVariantMap approved = setup.server.approvedClients().front().toMap();
    CHECK(approved.value(QStringLiteral("client")).toString() == u"Claude Desktop");
    CHECK_FALSE(approved.value(QStringLiteral("since")).toString().isEmpty());
    CHECK(approved.value(QStringLiteral("milliseconds")).toLongLong() > 0);

    McpClient again(setup.pipe);
    REQUIRE(again.connected());
    CHECK(again.ask(hello(1, QStringLiteral("Claude Desktop"))).contains(QStringLiteral("result")));
    CHECK(setup.server.approval().isEmpty());
    CHECK(again.ask(rpc(2, QStringLiteral("tools/list"))).contains(QStringLiteral("result")));
}

TEST_CASE("R12: an approval lasts for this run of GameScrcpy, and the next run asks again")
{
    Setup setup;
    setup.turn(true);
    {
        McpClient client(setup.pipe);
        REQUIRE(client.connected());
        CHECK(client.ask(hello(1, QStringLiteral("Cursor"))).contains(QStringLiteral("result")));
        setup.server.approveForRun(QStringLiteral("Cursor"));
        REQUIRE(setup.server.approvedClients().size() == 1);
    }
    setup.turn(false);

    McpServer nextRun{setup.settings, setup.tools, setup.drafts, setup.clock, gs::test::uniquePipe()};
    CHECK(nextRun.clients().isEmpty());
    CHECK(nextRun.approvedClients().isEmpty());
    setup.turn(true);
    REQUIRE(nextRun.listening());
    McpClient client(nextRun.pipe());
    REQUIRE(client.connected());
    CHECK(client.ask(hello(1, QStringLiteral("Cursor"))).contains(QStringLiteral("result")));
    CHECK(nextRun.approval() == u"Cursor");
    CHECK(client.ask(rpc(2, QStringLiteral("tools/list"))).value(QStringLiteral("error")).isObject());
}

TEST_CASE("R12: a client allowed once asks again when it connects again")
{
    Setup setup;
    setup.turn(true);
    {
        McpClient first(setup.pipe);
        REQUIRE(first.connected());
        CHECK(first.ask(hello(1, QStringLiteral("Cursor"))).contains(QStringLiteral("result")));
        setup.server.approveOnce(QStringLiteral("Cursor"));
        CHECK(setup.server.approval().isEmpty());
        CHECK(setup.server.approvedClients().isEmpty());
        CHECK(first.receive().value(QStringLiteral("method")).toString() == u"notifications/tools/list_changed");
        CHECK(first.ask(rpc(2, QStringLiteral("tools/list"))).contains(QStringLiteral("result")));
    }
    McpClient again(setup.pipe);
    REQUIRE(again.connected());
    CHECK(again.ask(hello(1, QStringLiteral("Cursor"))).contains(QStringLiteral("result")));
    CHECK(setup.server.approval() == u"Cursor");
    CHECK(again.ask(rpc(2, QStringLiteral("tools/list"))).value(QStringLiteral("error")).isObject());
}

TEST_CASE("R12: a client whose approval was taken back asks again, and every approval asks when the setting says so")
{
    Setup setup;
    setup.turn(true);
    McpClient first(setup.pipe);
    REQUIRE(first.connected());
    CHECK(first.ask(hello(1, QStringLiteral("Claude Desktop"))).contains(QStringLiteral("result")));
    setup.server.approveForRun(QStringLiteral("Claude Desktop"));
    REQUIRE(setup.server.approvedClients().size() == 1);
    setup.server.revoke(QStringLiteral("Claude Desktop"));
    CHECK(setup.server.approvedClients().isEmpty());
    CHECK(first.dropped());

    McpClient again(setup.pipe);
    REQUIRE(again.connected());
    CHECK(again.ask(hello(1, QStringLiteral("Claude Desktop"))).contains(QStringLiteral("result")));
    CHECK(setup.server.approval() == u"Claude Desktop");

    REQUIRE(setup.settings.setValue(QStringLiteral("mcp.approval"), QStringLiteral("ask")));
    CHECK_FALSE(setup.server.approvalLastsRun());
    setup.server.approveForRun(QStringLiteral("Claude Desktop"));
    CHECK(setup.server.approvedClients().isEmpty());
    McpClient third(setup.pipe);
    REQUIRE(third.connected());
    CHECK(third.ask(hello(1, QStringLiteral("Claude Desktop"))).contains(QStringLiteral("result")));
    CHECK(setup.server.approval() == u"Claude Desktop");

    REQUIRE(setup.settings.setValue(QStringLiteral("mcp.approval"), QStringLiteral("run")));
    CHECK(setup.server.approvalLastsRun());
    setup.server.approveForRun(QStringLiteral("Claude Desktop"));
    CHECK(setup.server.approvedClients().size() == 1);
}

TEST_CASE("R12: connecting tells listeners the client and what it may do")
{
    Setup setup;
    setup.turn(true);
    QString who;
    QStringList abilities;
    QObject::connect(&setup.server, &McpServer::clientWanted, [&](const QString& client, const QStringList& may) {
        who = client;
        abilities = may;
    });
    McpClient client(setup.pipe);
    REQUIRE(client.connected());
    CHECK(client.ask(hello(1, QStringLiteral("Claude Desktop"))).contains(QStringLiteral("result")));
    CHECK(who == u"Claude Desktop");
    CHECK(abilities.size() >= 3);
    CHECK(abilities.front().contains(QStringLiteral("script API")));
}

TEST_CASE("R12: the mcp settings drop a stored client list without a complaint and keep the approval choice")
{
    const gs::app::settings::Loaded<gs::app::settings::Settings> loaded = gs::app::settings::load<gs::app::settings::Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "mcp": {"enabled": true,)"
        R"( "clients": ["Claude Desktop"], "approval": "ask"}})");
    CHECK(loaded.usable);
    CHECK(loaded.diagnostics.empty());
    CHECK(loaded.document.mcp.enabled);
    CHECK(loaded.document.mcp.approval == gs::app::settings::McpApproval::Ask);
    const std::string saved = gs::app::settings::save(loaded.document);
    CHECK(saved.find("clients") == std::string::npos);
    CHECK(saved.find("\"approval\": \"ask\"") != std::string::npos);

    const gs::app::settings::Loaded<gs::app::settings::Settings> plain =
        gs::app::settings::load<gs::app::settings::Settings>(R"({"format": "gamescrcpy.settings", "version": 1})");
    CHECK(plain.document.mcp.approval == gs::app::settings::McpApproval::Run);
}

TEST_CASE("R12: a draft preview gives the keys before and after with the files that changed")
{
    Setup setup;
    const std::filesystem::path profiles = setup.folder.path() / "profiles";
    std::filesystem::create_directories(profiles);
    {
        std::ofstream out(profiles / "shooter.json");
        out << kLive;
    }
    gs::app::ProfileLibrary library(profiles.wstring());
    REQUIRE(library.find(QStringLiteral("shooter")) != nullptr);

    McpDrafts drafts({.root = setup.folder.path() / "drafts2", .profiles = &library});
    McpServer server{setup.settings, setup.tools, drafts, setup.clock, gs::test::uniquePipe()};
    QString toldClient;
    QString toldTarget;
    QObject::connect(&server, &McpServer::draftWritten, [&](const QString& client, const QString& target) {
        toldClient = client;
        toldTarget = target;
    });
    const McpDraftResult written =
        drafts.write(QStringLiteral("Claude Desktop"), QStringLiteral("profile:shooter"),
                     {{.path = QStringLiteral("profile.json"), .text = QString::fromUtf8(kDrafted)}});
    REQUIRE(written.ok());
    CHECK(toldClient == u"Claude Desktop");
    CHECK(toldTarget == u"profile:shooter");

    const QVariantMap preview = server.draftPreview(QStringLiteral("profile:shooter"));
    REQUIRE_FALSE(preview.isEmpty());
    CHECK(preview.value(QStringLiteral("client")).toString() == u"Claude Desktop");
    CHECK(preview.value(QStringLiteral("name")).toString() == u"Shooter");
    CHECK(preview.value(QStringLiteral("keymap")).toBool());

    const QVariantList before = preview.value(QStringLiteral("beforeKeys")).toList();
    const QVariantList after = preview.value(QStringLiteral("afterKeys")).toList();
    REQUIRE(before.size() == 2);
    REQUIRE(after.size() == 3);
    const auto find = [](const QVariantList& keys, const QString& id) {
        for (const QVariant& each : keys) {
            if (each.toMap().value(QStringLiteral("id")).toString() == id) {
                return each.toMap();
            }
        }
        return QVariantMap();
    };
    const QVariantMap fire = find(after, QStringLiteral("fire"));
    REQUIRE_FALSE(fire.isEmpty());
    CHECK(fire.value(QStringLiteral("name")).toString() == u"Fire");
    CHECK(fire.value(QStringLiteral("type")).toString() == u"hold");
    CHECK_FALSE(fire.value(QStringLiteral("key")).toString().isEmpty());
    const QVariantMap moveBefore = find(before, QStringLiteral("move"));
    const QVariantMap moveAfter = find(after, QStringLiteral("move"));
    REQUIRE_FALSE(moveBefore.isEmpty());
    REQUIRE_FALSE(moveAfter.isEmpty());
    CHECK(moveBefore.value(QStringLiteral("x")).toDouble() != moveAfter.value(QStringLiteral("x")).toDouble());
    CHECK(moveAfter.value(QStringLiteral("change")).toString() == u"changed");
    CHECK(find(before, QStringLiteral("fire")).value(QStringLiteral("change")).toString().isEmpty());
    const QVariantMap reload = find(after, QStringLiteral("reload"));
    REQUIRE_FALSE(reload.isEmpty());
    CHECK(reload.value(QStringLiteral("name")).toString() == u"Reload");
    CHECK(reload.value(QStringLiteral("change")).toString() == u"added");

    const QVariantList files = preview.value(QStringLiteral("files")).toList();
    REQUIRE(files.size() == 1);
    const QVariantMap profile = files.front().toMap();
    CHECK(profile.value(QStringLiteral("path")).toString() == u"profile.json");
    CHECK(profile.value(QStringLiteral("state")).toString() == u"changed");
    CHECK(profile.value(QStringLiteral("added")).toInt() + profile.value(QStringLiteral("removed")).toInt() > 0);
    CHECK(profile.value(QStringLiteral("diff")).toString().contains(QStringLiteral("+")));
    CHECK(preview.value(QStringLiteral("added")).toInt() == profile.value(QStringLiteral("added")).toInt());
    CHECK(preview.value(QStringLiteral("removed")).toInt() == profile.value(QStringLiteral("removed")).toInt());

    CHECK(server.pendingDrafts().size() == 1);
    const QVariantMap applied = server.applyDraft(QStringLiteral("profile:shooter"));
    CHECK(applied.value(QStringLiteral("ok")).toBool());
    CHECK(server.draftPreview(QStringLiteral("profile:shooter")).isEmpty());
    CHECK(library.profile(QStringLiteral("shooter")) != nullptr);
    CHECK(library.profile(QStringLiteral("shooter"))->controls.size() == 3);
}

TEST_CASE("R12: giving up a draft removes it and leaves the profile as it was")
{
    Setup setup;
    const std::filesystem::path profiles = setup.folder.path() / "profiles";
    std::filesystem::create_directories(profiles);
    {
        std::ofstream out(profiles / "shooter.json");
        out << kLive;
    }
    gs::app::ProfileLibrary library(profiles.wstring());
    McpDrafts drafts({.root = setup.folder.path() / "drafts3", .profiles = &library});
    REQUIRE(drafts.write(QStringLiteral("Cursor"), QStringLiteral("profile:shooter"),
                         {{.path = QStringLiteral("profile.json"), .text = QString::fromUtf8(kDrafted)}})
                .ok());
    McpServer server{setup.settings, setup.tools, drafts, setup.clock, gs::test::uniquePipe()};
    CHECK(server.pendingDrafts().size() == 1);
    server.discardDraft(QStringLiteral("profile:shooter"));
    CHECK(server.pendingDrafts().isEmpty());
    CHECK(drafts.targets(QStringLiteral("Cursor")).isEmpty());
    CHECK(library.profile(QStringLiteral("shooter"))->controls.size() == 2);
}