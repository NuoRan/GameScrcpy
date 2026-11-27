#include "AppSettings.h"
#include "McpDrafts.h"
#include "McpServer.h"
#include "McpTestSupport.h"
#include "Notifications.h"
#include "Settings.h"

#include <gs/base/Clock.h>
#include <gs/base/Log.h>

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

using gs::app::AppSettings;
using gs::app::Notice;
using gs::app::NoticeKind;
using gs::app::NoticeResult;
using gs::app::Notifications;
using namespace Qt::StringLiterals;

namespace {

class QuietTools final : public gs::app::McpToolHost
{
public:
    [[nodiscard]] QJsonArray tools() const override { return {}; }
    void call(const gs::app::McpCall& call, Reply reply) override
    {
        static_cast<void>(call);
        reply(gs::app::McpOutcome{});
    }
    void cancel(quint64 call) override { static_cast<void>(call); }
};

struct LogEntry {
    gs::log::Level level = gs::log::Level::Info;
    std::string category;
    std::string message;
};

class RecordingSink final : public gs::log::Sink
{
public:
    void write(const gs::log::Record& record) noexcept override
    {
        const std::scoped_lock lock{m_mutex};
        m_entries.push_back(LogEntry{record.level, std::string(record.category), std::string(record.message)});
    }

    std::vector<LogEntry> entries() const
    {
        const std::scoped_lock lock{m_mutex};
        return m_entries;
    }

    [[nodiscard]] bool holds(gs::log::Level level, const std::string& text) const
    {
        const std::scoped_lock lock{m_mutex};
        return std::any_of(m_entries.begin(), m_entries.end(), [level, &text](const LogEntry& entry) {
            return entry.level == level && entry.message.find(text) != std::string::npos;
        });
    }

private:
    mutable std::mutex m_mutex;
    std::vector<LogEntry> m_entries;
};

class ScopedSink
{
public:
    explicit ScopedSink(gs::log::Sink& sink)
        : m_previous(gs::log::sink()), m_previousMinimum(gs::log::minimumLevel())
    {
        gs::log::setSink(&sink);
        gs::log::setMinimumLevel(gs::log::Level::Info);
    }

    ~ScopedSink()
    {
        gs::log::setSink(m_previous);
        gs::log::setMinimumLevel(m_previousMinimum);
    }

    ScopedSink(const ScopedSink&) = delete;
    ScopedSink& operator=(const ScopedSink&) = delete;

private:
    gs::log::Sink* m_previous = nullptr;
    gs::log::Level m_previousMinimum = gs::log::Level::Info;
};

class ApplicationScope
{
public:
    ApplicationScope()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_application = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }
    ApplicationScope(const ApplicationScope&) = delete;
    ApplicationScope& operator=(const ApplicationScope&) = delete;

private:
    int m_argc = 1;
    std::string m_name = "gs_app_tests";
    std::array<char*, 2> m_argv{m_name.data(), nullptr};
    std::unique_ptr<QCoreApplication> m_application;
};

struct Sent {
    Notice notice;
    QString action;
};

}

TEST_CASE("R12: each notice that goes out and each one that cannot is written to the log once")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    RecordingSink sink;
    const ScopedSink scope{sink};

    notifications.useSystem(true, [](const Notice&, std::function<void(const QString&)> chosen) {
        static_cast<void>(chosen);
        return true;
    });
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) == NoticeResult::Shown);
    CHECK(sink.holds(gs::log::Level::Info, "logic: shown by windows"));
    CHECK(sink.holds(gs::log::Level::Info, "logic"));

    REQUIRE(settings.setValue(QStringLiteral("notifications.logic"), false));
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) ==
          NoticeResult::Suppressed);
    CHECK(sink.holds(gs::log::Level::Info, "logic: turned off in settings"));
}

TEST_CASE("R12: a notice Windows will not take falls back to the notification area, and both attempts are logged")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    RecordingSink sink;
    const ScopedSink scope{sink};

    notifications.useSystem(true, [](const Notice&, std::function<void(const QString&)> chosen) {
        static_cast<void>(chosen);
        return false;
    });
    notifications.useTray([](const QString&, const QString&, const gs::app::NoticeTarget&) { return true; });
    CHECK(notifications.sendNotice(NoticeKind::Recording, u"Recording saved"_s, u"Pixel 8"_s, {}) ==
          NoticeResult::Shown);
    CHECK(sink.holds(gs::log::Level::Warning, "recording: windows did not show it"));
    CHECK(sink.holds(gs::log::Level::Info, "recording: shown as a notification area balloon"));
}

TEST_CASE("R12: a notice that neither Windows nor the notification area takes is a warning that says why")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    RecordingSink sink;
    const ScopedSink scope{sink};

    notifications.useSystem(false, {});
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) ==
          NoticeResult::Unavailable);
    CHECK(sink.holds(gs::log::Level::Warning, "logic: windows notifications are unavailable"));
}

TEST_CASE("R12: a recording without a folder and an update without an address say why nothing is announced")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    RecordingSink sink;
    const ScopedSink scope{sink};

    CHECK(notifications.sendRecording({}) == NoticeResult::Unavailable);
    CHECK(sink.holds(gs::log::Level::Warning, "recording: no folder to open"));
    CHECK(notifications.offerUpdate(u"2.4.0"_s, {}, {}) == NoticeResult::Unavailable);
    CHECK(sink.holds(gs::log::Level::Warning, "update: no version or download address"));
}

TEST_CASE("R12: an empty approval list is not a warning, and a client that waits again is announced again")
{
    const ApplicationScope application;
    gs::test::McpFolder folder;
    AppSettings settings(folder.path());
    Notifications notifications(settings);
    QuietTools tools;
    gs::ManualClock clock;
    gs::app::McpDrafts drafts{{.root = folder.path() / "drafts"}};
    gs::app::McpServer server{settings, tools, drafts, clock, gs::test::uniquePipe()};
    REQUIRE(settings.setValue(QStringLiteral("mcp.enabled"), true));
    RecordingSink sink;
    const ScopedSink scope{sink};
    gs::log::setMinimumLevel(gs::log::Level::Debug);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });
    notifications.attachMcp(server);

    gs::test::McpClient first(server.pipe());
    REQUIRE(first.connected());
    CHECK(first.ask(gs::test::hello(1, u"Claude Desktop"_s)).contains(QStringLiteral("result")));
    REQUIRE(server.approval() == u"Claude Desktop");
    REQUIRE(sent.size() == 1);

    server.showApproval();
    CHECK(sent.size() == 1);
    CHECK(sink.holds(gs::log::Level::Debug, "was already announced"));
    CHECK_FALSE(sink.holds(gs::log::Level::Info, "was already announced"));

    server.approveOnce(u"Claude Desktop"_s);
    CHECK(server.approval().isEmpty());
    CHECK(sink.holds(gs::log::Level::Debug, "nobody is waiting"));
    CHECK_FALSE(sink.holds(gs::log::Level::Warning, "mcp"));

    gs::test::McpClient again(server.pipe());
    REQUIRE(again.connected());
    CHECK(again.ask(gs::test::hello(1, u"Claude Desktop"_s)).contains(QStringLiteral("result")));
    CHECK(server.approval() == u"Claude Desktop");
    CHECK(sent.size() == 2);
}

TEST_CASE("R12: a switch that is off keeps its kind of notification from being sent")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });

    CHECK(notifications.allowed(NoticeKind::Mcp));
    CHECK(notifications.sendNotice(NoticeKind::Mcp, u"Claude Desktop"_s, u"wants in"_s, {}) ==
          NoticeResult::Shown);

    REQUIRE(settings.setValue(QStringLiteral("notifications.mcp"), false));
    CHECK_FALSE(notifications.allowed(NoticeKind::Mcp));
    CHECK(notifications.sendNotice(NoticeKind::Mcp, u"Claude Desktop"_s, u"wants in"_s, {}) ==
          NoticeResult::Suppressed);
    CHECK(sent.size() == 1);

    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Done"_s, u"20 rounds"_s, {}) == NoticeResult::Shown);
    CHECK(sent.size() == 2);
}

TEST_CASE("R12: every notice switch is on until it is turned off")
{
    const gs::app::settings::NoticeSwitches defaults;
    CHECK(defaults.mcp);
    CHECK(defaults.clip);
    CHECK(defaults.logic);
    CHECK(defaults.update);
    for (const gs::app::NoticeKind kind : {NoticeKind::Mcp, NoticeKind::Recording, NoticeKind::Logic,
                                           NoticeKind::Update, NoticeKind::Tray, NoticeKind::General}) {
        CHECK(gs::app::noticeAllowed(defaults, kind));
    }
}

TEST_CASE("R12: a saved recording is announced with its phone, length and size, and opening it asks for the folder")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });
    QStringList opened;
    QList<bool> revealFlags;
    QObject::connect(&notifications, &Notifications::recordingWanted, &notifications,
                     [&opened, &revealFlags](const QString& folder, bool reveal) {
                         opened.append(folder);
                         revealFlags.append(reveal);
                     });

    const QVariantMap info{{QStringLiteral("folder"), QStringLiteral("C:/Videos/GameScrcpy/Pixel 8 Pro 1")},
                           {QStringLiteral("phone"), QStringLiteral("Pixel 8 Pro")},
                           {QStringLiteral("duration"), QStringLiteral("00:42")},
                           {QStringLiteral("size"), QStringLiteral("38 MB")}};
    CHECK(notifications.sendRecording(info) == NoticeResult::Shown);
    REQUIRE(sent.size() == 1);
    CHECK(sent.front().notice.title.contains(u"00:42"_s));
    CHECK(sent.front().notice.body.contains(u"Pixel 8 Pro"_s));
    CHECK(sent.front().notice.body.contains(u"38 MB"_s));
    REQUIRE(sent.front().notice.buttons.size() == 2);

    notifications.handleAction(sent.front().notice.buttons.at(0).action);
    notifications.handleAction(sent.front().notice.buttons.at(1).action);
    CHECK(opened == QStringList{QStringLiteral("C:/Videos/GameScrcpy/Pixel 8 Pro 1"),
                                QStringLiteral("C:/Videos/GameScrcpy/Pixel 8 Pro 1")});
    CHECK(revealFlags == QList<bool>{false, true});
}

TEST_CASE("R12: a new version is only notified while a phone is mirrored, and asked about when it is not")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    int mirrors = 1;
    std::vector<Sent> sent;
    notifications.useMirrorCount([&mirrors] { return mirrors; });
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });

    CHECK(notifications.offerUpdate(u"2.3.0"_s, u"Mirroring got faster"_s, u"https://github.com/NuoRan/GameScrcpy/releases/tag/v2.3.0"_s) ==
          NoticeResult::Shown);
    CHECK(notifications.pendingUpdate().isEmpty());
    REQUIRE(sent.size() == 1);
    CHECK(sent.front().notice.title.contains(u"2.3.0"_s));
    CHECK(sent.front().notice.body == u"Mirroring got faster"_s);
    REQUIRE(sent.front().notice.buttons.size() == 1);

    mirrors = 0;
    CHECK(notifications.offerUpdate(u"2.4.0"_s, u"Measured in seconds"_s, u"https://github.com/NuoRan/GameScrcpy/releases/tag/v2.4.0"_s) ==
          NoticeResult::Shown);
    CHECK(notifications.pendingUpdate().value(QStringLiteral("version")).toString() == u"2.4.0"_s);
    notifications.dismissUpdate();
    CHECK(notifications.pendingUpdate().isEmpty());
}

TEST_CASE("R12: the first time the main window stays in the notification area it says so, and never again")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });

    CHECK(notifications.sendStillInTray() == NoticeResult::Shown);
    REQUIRE(sent.size() == 1);
    CHECK(sent.front().notice.kind == NoticeKind::Tray);
    CHECK(settings.stillRunningNoticeShown());

    CHECK(notifications.sendStillInTray() == NoticeResult::Suppressed);
    CHECK(sent.size() == 1);
}

TEST_CASE("R12: a refusal from the notification turns the connection down in one step")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    REQUIRE(settings.setValue(QStringLiteral("mcp.enabled"), true));
    Notifications notifications(settings);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });

    CHECK(notifications.announceMcp(u"Claude Desktop"_s) == NoticeResult::Shown);
    CHECK(notifications.announceMcp(u"Claude Desktop"_s) == NoticeResult::Suppressed);
    REQUIRE(sent.size() == 1);
    CHECK(sent.front().notice.title.contains(u"Claude Desktop"_s));
    REQUIRE(sent.front().notice.buttons.size() == 2);
    CHECK(sent.front().notice.buttons.at(0).action == u"mcp:open"_s);

    bool asked = false;
    QObject::connect(&notifications, &Notifications::mcpApprovalWanted, &notifications, [&asked] { asked = true; });
    notifications.handleAction(u"mcp:open"_s);
    CHECK(asked);
    notifications.handleAction(u"mcp:refuse"_s);
    CHECK(notifications.announceMcp(u"Claude Desktop"_s) == NoticeResult::Shown);
    CHECK(sent.size() == 2);
}

TEST_CASE("R12: a notification falls back to a tray balloon when the system keeps none")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    QStringList balloons;
    notifications.useSystem(false, {});
    notifications.useTray([&balloons](const QString& title, const QString& body, const gs::app::NoticeTarget&) {
        balloons.append(title + u" | "_s + body);
        return true;
    });
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) == NoticeResult::Shown);
    CHECK(balloons == QStringList{u"Boss | The boss is here"_s});
}

TEST_CASE("R12: a notice nobody can show is logged once, and the log starts again after one is shown")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    bool shows = false;
    notifications.useSystem(false, {});
    notifications.useTray([&shows](const QString&, const QString&, const gs::app::NoticeTarget&) { return shows; });
    RecordingSink sink;
    const ScopedSink scope{sink};
    gs::log::setMinimumLevel(gs::log::Level::Debug);
    const auto lines = [&sink](gs::log::Level level) {
        const std::vector<LogEntry> entries = sink.entries();
        return std::count_if(entries.begin(), entries.end(), [level](const LogEntry& entry) {
            return entry.level == level && entry.message.find("\"Boss\"") != std::string::npos;
        });
    };

    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) ==
          NoticeResult::Unavailable);
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) ==
          NoticeResult::Unavailable);
    CHECK(lines(gs::log::Level::Warning) == 1);
    CHECK(lines(gs::log::Level::Debug) == 1);

    shows = true;
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) == NoticeResult::Shown);
    shows = false;
    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, {}) ==
          NoticeResult::Unavailable);
    CHECK(lines(gs::log::Level::Warning) == 2);
}

TEST_CASE("R12: while nothing can be shown, Windows refusing each notice is a warning only the first time")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    notifications.useSystem(true, [](const Notice&, std::function<void(const QString&)> chosen) {
        static_cast<void>(chosen);
        return false;
    });
    notifications.useTray([](const QString&, const QString&, const gs::app::NoticeTarget&) { return false; });
    RecordingSink sink;
    const ScopedSink scope{sink};
    gs::log::setMinimumLevel(gs::log::Level::Debug);
    const auto lines = [&sink](gs::log::Level level, const std::string& text) {
        const std::vector<LogEntry> entries = sink.entries();
        return std::count_if(entries.begin(), entries.end(), [level, &text](const LogEntry& entry) {
            return entry.level == level && entry.message.find(text) != std::string::npos;
        });
    };

    for (int round = 0; round < 3; ++round) {
        CHECK(notifications.sendNotice(NoticeKind::Recording, u"Recording saved"_s, u"Pixel 8"_s, {}) ==
              NoticeResult::Unavailable);
    }
    CHECK(lines(gs::log::Level::Warning, "recording: windows did not show it") == 1);
    CHECK(lines(gs::log::Level::Debug, "recording: windows did not show it") == 2);
    CHECK(lines(gs::log::Level::Warning, "recording: neither windows nor the notification area showed it") == 1);
    CHECK(lines(gs::log::Level::Debug, "recording: neither windows nor the notification area showed it") == 2);
}

TEST_CASE("R12: clicking a notification from logic opens the phone it came from, also a phone on Wi-Fi")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    Notifications notifications(settings);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });
    QList<gs::app::NoticeTarget> opened;
    notifications.useOpener([&opened](const gs::app::NoticeTarget& target) { opened.append(target); });

    for (const QString& serial : {u"R58M123ABC"_s, u"192.168.1.5:5555"_s}) {
        const gs::app::NoticeTarget phone{.kind = gs::app::NoticeTarget::Kind::Phone, .serial = serial};
        REQUIRE(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, phone) ==
                NoticeResult::Shown);
        notifications.handleAction(sent.back().notice.launch);
        REQUIRE_FALSE(opened.isEmpty());
        CHECK(opened.back() == phone);
    }
}

TEST_CASE("R12: a notice from GameScrcpy itself is sent with every switch off, and clicking it opens what it is about")
{
    const ApplicationScope application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    AppSettings settings(std::filesystem::path(directory.path().toStdWString()));
    for (const QString& key : {u"notifications.mcp"_s, u"notifications.clip"_s, u"notifications.logic"_s,
                               u"notifications.update"_s}) {
        REQUIRE(settings.setValue(key, false));
    }
    Notifications notifications(settings);
    std::vector<Sent> sent;
    notifications.useSystem(true, [&sent](const Notice& notice, std::function<void(const QString&)> chosen) {
        sent.push_back({notice, {}});
        static_cast<void>(chosen);
        return true;
    });
    QList<gs::app::NoticeTarget> opened;
    notifications.useOpener([&opened](const gs::app::NoticeTarget& target) { opened.append(target); });

    const QList<gs::app::NoticeTarget> targets{
        gs::app::NoticeTarget{.kind = gs::app::NoticeTarget::Kind::Task, .task = u"nightly"_s},
        gs::app::NoticeTarget{.kind = gs::app::NoticeTarget::Kind::Phone, .serial = u"192.168.1.5:5555"_s},
        gs::app::NoticeTarget{},
    };
    for (const gs::app::NoticeTarget& target : targets) {
        REQUIRE(notifications.sendNotice(NoticeKind::General, u"Task failed"_s, u"Nightly did not start"_s,
                                         target) == NoticeResult::Shown);
        CHECK(sent.back().notice.tag.isEmpty());
        notifications.handleAction(sent.back().notice.launch);
        REQUIRE_FALSE(opened.isEmpty());
        CHECK(opened.back() == target);
    }
    CHECK(sent.size() == 3);

    CHECK(notifications.sendNotice(NoticeKind::Logic, u"Boss"_s, u"The boss is here"_s, targets[1]) ==
          NoticeResult::Suppressed);
    CHECK(sent.size() == 3);
}