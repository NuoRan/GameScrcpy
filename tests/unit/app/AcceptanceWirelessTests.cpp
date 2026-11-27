#include "unit/adb/FakeAdbServer.h"

#include "AppSettings.h"
#include "LanHosts.h"
#include "NearbyPhones.h"
#include "WirelessController.h"

#include <gs/base/Reaper.h>

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QString>
#include <QtGlobal>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

using gs::adb::AdbClient;
using gs::adb::test::FakeAdbServer;
using gs::adb::test::FakeConnection;
using gs::app::AppSettings;
using gs::app::WirelessController;

namespace {

class WirelessApplication
{
public:
    WirelessApplication()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_application = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    std::string m_name = "gs_app_tests";
    std::array<char*, 2> m_argv{m_name.data(), nullptr};
    std::unique_ptr<QCoreApplication> m_application;
};

class TemporaryDirectory
{
public:
    TemporaryDirectory()
        : m_path(std::filesystem::temp_directory_path() /
                 ("gs-acceptance-wireless-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
                  std::to_string(s_next++)))
    {
        std::filesystem::create_directories(m_path);
    }
    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

private:
    static inline std::atomic<int> s_next = 0;
    std::filesystem::path m_path;
};

template <typename Predicate>
bool waitUntil(Predicate done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        std::this_thread::yield();
    }
    return true;
}

class AdbAnswers
{
public:
    void serve(FakeConnection& connection)
    {
        const std::string request = connection.readRequest();
        {
            const std::lock_guard lock(m_mutex);
            m_requests.push_back(request);
        }
        if (request == "host:pair:482913:192.168.1.20:37123") {
            connection.write("OKAY" + FakeConnection::prefixed(
                                          "Successfully paired to 192.168.1.20:37123 [guid=adb-R58M123ABC-AbCdEf]"));
        } else if (request == "host:connect:192.168.1.20:41555") {
            connection.write("OKAY" + FakeConnection::prefixed("connected to 192.168.1.20:41555"));
        } else if (request == "host:connect:192.168.1.21:5555") {
            connection.write("OKAY" + FakeConnection::prefixed(
                                          "failed to connect to '192.168.1.21:5555': Connection refused"));
        } else {
            connection.write("FAIL" + FakeConnection::prefixed("unexpected request"));
        }
    }

    [[nodiscard]] std::vector<std::string> requests() const
    {
        const std::lock_guard lock(m_mutex);
        return m_requests;
    }

private:
    mutable std::mutex m_mutex;
    std::vector<std::string> m_requests;
};

QString addressAt(const QVariantList& recent, qsizetype index)
{
    return recent.at(index).toMap().value(QStringLiteral("address")).toString();
}

QString qrField(const QString& qr, const QString& field)
{
    for (const QString& part : qr.split(u';')) {
        if (part.startsWith(field + u':')) {
            return part.mid(field.size() + 1);
        }
    }
    return {};
}

class FakeNearbyBrowser final : public gs::app::NearbyBrowser
{
public:
    void start(Sink sink) override { m_sink = std::move(sink); }
    void stop() override { m_sink = {}; }

    void found(const QString& instance, const QString& address, gs::app::NearbyKind kind)
    {
        report(Change::Found, instance, address, kind);
    }

    void lost(const QString& instance, gs::app::NearbyKind kind) { report(Change::Lost, instance, {}, kind); }

private:
    void report(Change change, const QString& instance, const QString& address, gs::app::NearbyKind kind)
    {
        if (!m_sink) {
            return;
        }
        Event event;
        event.change = change;
        event.service = gs::app::NearbyService{.instance = instance, .address = address, .kind = kind};
        m_sink(event);
    }

    Sink m_sink;
};

struct NearbyPool {
    std::mutex mutex;
    std::vector<FakeNearbyBrowser*> browsers;
};

std::unique_ptr<gs::app::NearbyBrowser> makeFakeNearby(const std::shared_ptr<NearbyPool>& pool)
{
    auto browser = std::make_unique<FakeNearbyBrowser>();
    {
        const std::lock_guard lock(pool->mutex);
        pool->browsers.push_back(browser.get());
    }
    return browser;
}

FakeNearbyBrowser* newestNearby(const std::shared_ptr<NearbyPool>& pool)
{
    const std::lock_guard lock(pool->mutex);
    return pool->browsers.empty() ? nullptr : pool->browsers.back();
}

class LogBook
{
public:
    LogBook()
    {
        {
            const std::lock_guard lock(m_mutex);
            m_lines.clear();
        }
        m_previous = qInstallMessageHandler(&LogBook::handle);
    }

    ~LogBook() { qInstallMessageHandler(m_previous); }

    LogBook(const LogBook&) = delete;
    LogBook& operator=(const LogBook&) = delete;

    [[nodiscard]] bool holds(std::string_view text) const
    {
        const std::lock_guard lock(m_mutex);
        return std::any_of(m_lines.begin(), m_lines.end(), [text](const std::string& line) {
            return line.find(text) != std::string::npos;
        });
    }

private:
    static void handle(QtMsgType, const QMessageLogContext&, const QString& message)
    {
        const std::lock_guard lock(m_mutex);
        m_lines.push_back(message.toStdString());
    }

    static inline std::mutex m_mutex;
    static inline std::vector<std::string> m_lines;
    QtMessageHandler m_previous = nullptr;
};

}

TEST_CASE("UI-005, ADB-007: a phone paired with its code and connected by address is remembered for a quick connect")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    AdbAnswers answers;
    FakeAdbServer adb([&answers](FakeConnection& connection) { answers.serve(connection); });
    {
        AppSettings settings(directory.path());
        WirelessController wireless(AdbClient(adb.port()), settings);

        wireless.pair(QStringLiteral(" 192.168.1.20:37123 "), QStringLiteral("482913"));
        CHECK(wireless.pairingAddress() == QStringLiteral("192.168.1.20:37123"));
        REQUIRE(waitUntil([&] { return wireless.pairingAddress().isEmpty(); }));
        CHECK(wireless.pairedAddress() == QStringLiteral("192.168.1.20:37123"));
        CHECK(wireless.pairProblem().isEmpty());

        wireless.connectTo(QStringLiteral("192.168.1.20:41555"));
        CHECK(wireless.pendingAddress() == QStringLiteral("192.168.1.20:41555"));
        REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
        CHECK(wireless.connectedAddress() == QStringLiteral("192.168.1.20:41555"));
        CHECK(wireless.problem().isEmpty());
        const QVariantList recent = settings.recentConnections();
        REQUIRE(recent.size() == 1);
        CHECK(addressAt(recent, 0) == QStringLiteral("192.168.1.20:41555"));

        wireless.connectTo(QStringLiteral("192.168.1.21:5555"));
        REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
        CHECK(wireless.connectedAddress().isEmpty());
        CHECK_FALSE(wireless.problem().isEmpty());
        CHECK_FALSE(wireless.action().isEmpty());
        CHECK(wireless.detail().contains(QStringLiteral("Connection refused")));
        CHECK(settings.recentConnections().size() == 1);
    }
    CHECK(answers.requests() == std::vector<std::string>{"host:pair:482913:192.168.1.20:37123",
                                                         "host:connect:192.168.1.20:41555",
                                                         "host:connect:192.168.1.21:5555"});

    AppSettings reopened(directory.path());
    const QVariantList recent = reopened.recentConnections();
    REQUIRE(recent.size() == 1);
    CHECK(addressAt(recent, 0) == QStringLiteral("192.168.1.20:41555"));
}

TEST_CASE("R10: an address is only paired with or connected to when it has a host and a port, and an old failure "
          "goes away when the address is edited or a new attempt starts")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    AdbAnswers answers;
    FakeAdbServer adb([&answers](FakeConnection& connection) { answers.serve(connection); });
    {
        AppSettings settings(directory.path());
        WirelessController wireless(AdbClient(adb.port()), settings);

        CHECK(wireless.looksLikeAddress(QStringLiteral("192.168.1.5:37123")));
        CHECK(wireless.looksLikeAddress(QStringLiteral(" 192.168.1.5:5555 ")));
        CHECK(wireless.looksLikeAddress(QStringLiteral("pair.phone.local:37123")));
        CHECK(wireless.looksLikeAddress(QStringLiteral("[fd00::12]:5555")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("192.168.1.5")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("abc")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral(":5555")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("192.168.1.5:")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("192.168.1.5:0")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("192.168.1.5:65536")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("192.168.1.5:+5555")));
        CHECK_FALSE(wireless.looksLikeAddress(QStringLiteral("192.168.1.5:55 55")));

        wireless.connectTo(QStringLiteral("192.168.1.21:5555"));
        REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
        REQUIRE_FALSE(wireless.problem().isEmpty());
        REQUIRE_FALSE(wireless.action().isEmpty());
        wireless.clearProblem();
        CHECK(wireless.problem().isEmpty());
        CHECK(wireless.action().isEmpty());
        CHECK(wireless.detail().isEmpty());

        wireless.connectTo(QStringLiteral("192.168.1.21:5555"));
        REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
        REQUIRE_FALSE(wireless.problem().isEmpty());
        wireless.pair(QStringLiteral("192.168.1.20:37123"), QStringLiteral("482913"));
        CHECK(wireless.problem().isEmpty());
        CHECK(wireless.action().isEmpty());
        REQUIRE(waitUntil([&] { return wireless.pairingAddress().isEmpty(); }));
        CHECK(wireless.pairedAddress() == QStringLiteral("192.168.1.20:37123"));

        wireless.pair(QStringLiteral("192.168.1.30:5555"), QStringLiteral("111111"));
        REQUIRE(waitUntil([&] { return wireless.pairingAddress().isEmpty(); }));
        REQUIRE_FALSE(wireless.pairProblem().isEmpty());
        wireless.clearPairProblem();
        CHECK(wireless.pairProblem().isEmpty());
        CHECK(wireless.pairAction().isEmpty());
        CHECK(wireless.pairDetail().isEmpty());

        wireless.pair(QStringLiteral("192.168.1.30:5555"), QStringLiteral("111111"));
        REQUIRE(waitUntil([&] { return wireless.pairingAddress().isEmpty(); }));
        REQUIRE_FALSE(wireless.pairProblem().isEmpty());
        wireless.connectTo(QStringLiteral("192.168.1.20:41555"));
        CHECK(wireless.pairProblem().isEmpty());
        CHECK(wireless.pairAction().isEmpty());
        CHECK(wireless.pairDetail().isEmpty());
        REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
        CHECK(wireless.connectedAddress() == QStringLiteral("192.168.1.20:41555"));
    }
}

TEST_CASE("2026-11-14: the phone is looked for on this computer's own networks, at most a /24 each, never on itself")
{
    using gs::app::LanAddress;
    using gs::app::lanHosts;
    constexpr auto ip = [](std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
        return (a << 24) | (b << 16) | (c << 8) | d;
    };

    const std::array home{LanAddress{.ip = ip(192, 168, 31, 68), .prefix = 24}};
    const std::vector<std::uint32_t> hosts = lanHosts(home, 1024);
    REQUIRE(hosts.size() == 253);
    CHECK(hosts.front() == ip(192, 168, 31, 1));
    CHECK(hosts.back() == ip(192, 168, 31, 254));
    CHECK(std::ranges::find(hosts, ip(192, 168, 31, 68)) == hosts.end());

    const std::array wide{LanAddress{.ip = ip(10, 1, 2, 3), .prefix = 16}};
    const std::vector<std::uint32_t> narrowed = lanHosts(wide, 1024);
    REQUIRE(narrowed.size() == 253);
    CHECK(narrowed.front() == ip(10, 1, 2, 1));

    const std::array small{LanAddress{.ip = ip(192, 168, 7, 9), .prefix = 30}};
    CHECK(lanHosts(small, 1024) == std::vector<std::uint32_t>{ip(192, 168, 7, 10)});

    const std::array skipped{LanAddress{.ip = ip(127, 0, 0, 1), .prefix = 8},
                             LanAddress{.ip = ip(169, 254, 3, 4), .prefix = 16},
                             LanAddress{.ip = ip(192, 168, 1, 5), .prefix = 32}};
    CHECK(lanHosts(skipped, 1024).empty());

    const std::array twice{LanAddress{.ip = ip(192, 168, 31, 68), .prefix = 24},
                           LanAddress{.ip = ip(192, 168, 31, 70), .prefix = 24}};
    const std::vector<std::uint32_t> shared = lanHosts(twice, 1024);
    CHECK(shared.size() == 252);
    CHECK(std::ranges::find(shared, ip(192, 168, 31, 70)) == shared.end());

    CHECK(lanHosts(home, 10).size() == 10);
}

TEST_CASE("R12: a wireless connect that fails names the reason by code and writes it to the log, and a QR code "
          "pairing stops when the panel closes")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    AdbAnswers answers;
    FakeAdbServer adb([&answers](FakeConnection& connection) { answers.serve(connection); });
    AppSettings settings(directory.path());
    WirelessController wireless(AdbClient(adb.port()), settings);

    LogBook log;
    wireless.connectTo(QStringLiteral("192.168.1.21:5555"));
    REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
    CHECK(wireless.problemCode() == QStringLiteral("wireless.refused"));
    CHECK_FALSE(wireless.problem().isEmpty());
    CHECK_FALSE(wireless.detail().isEmpty());
    CHECK(log.holds("the phone at 192.168.1.21:5555 was not reached"));

    wireless.showQrCode();
    CHECK_FALSE(wireless.qrText().isEmpty());
    CHECK(log.holds("pairing by QR code as gamescrcpy-"));
    wireless.cancelQrPairing();
    CHECK(log.holds("stopped listening"));
    wireless.hideQrCode();
    CHECK(wireless.qrText().isEmpty());
    CHECK(wireless.pairingAddress().isEmpty());
}

TEST_CASE("R12: clearing a failed wireless connect clears its code too, and a working address leaves no code behind")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    AdbAnswers answers;
    FakeAdbServer adb([&answers](FakeConnection& connection) { answers.serve(connection); });
    AppSettings settings(directory.path());
    WirelessController wireless(AdbClient(adb.port()), settings);

    wireless.connectTo(QStringLiteral("192.168.1.21:5555"));
    REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
    CHECK(wireless.problemCode() == QStringLiteral("wireless.refused"));

    wireless.clearProblem();
    CHECK(wireless.problemCode().isEmpty());
    wireless.connectTo(QStringLiteral("192.168.1.20:41555"));
    REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
    CHECK(wireless.problemCode().isEmpty());
    CHECK(wireless.connectedAddress() == QStringLiteral("192.168.1.20:41555"));
}

TEST_CASE("R12: connecting again after a failure leaves neither the old problem nor its code behind")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    AdbAnswers answers;
    FakeAdbServer adb([&answers](FakeConnection& connection) { answers.serve(connection); });
    AppSettings settings(directory.path());
    WirelessController wireless(AdbClient(adb.port()), settings);

    wireless.connectTo(QStringLiteral("192.168.1.21:5555"));
    REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
    REQUIRE(wireless.problemCode() == QStringLiteral("wireless.refused"));
    REQUIRE_FALSE(wireless.problem().isEmpty());

    wireless.connectTo(QStringLiteral("192.168.1.20:41555"));
    CHECK(wireless.problem().isEmpty());
    CHECK(wireless.problemCode().isEmpty());
    CHECK(wireless.action().isEmpty());
    CHECK(wireless.detail().isEmpty());
    REQUIRE(waitUntil([&] { return wireless.pendingAddress().isEmpty(); }));
    CHECK(wireless.connectedAddress() == QStringLiteral("192.168.1.20:41555"));
    CHECK(wireless.problemCode().isEmpty());
}

TEST_CASE("R12: opening the QR code a second time replaces the first pairing instead of leaving it listening")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    AdbAnswers answers;
    FakeAdbServer adb([&answers](FakeConnection& connection) { answers.serve(connection); });
    AppSettings settings(directory.path());
    WirelessController wireless(AdbClient(adb.port()), settings);

    wireless.showQrCode();
    const QString first = wireless.qrText();
    REQUIRE_FALSE(first.isEmpty());
    wireless.showQrCode();
    CHECK(wireless.qrText() != first);
    wireless.hideQrCode();
    CHECK(wireless.qrText().isEmpty());
    CHECK(wireless.qrProblem().isEmpty());
}

TEST_CASE("R12: closing the QR code stops a pairing the phone has not answered, and a late answer changes nothing")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    std::mutex mutex;
    std::condition_variable asked;
    bool requestSeen = false;
    std::vector<std::string> requests;
    FakeAdbServer adb([&](FakeConnection& connection) {
        const std::string request = connection.readRequest();
        {
            const std::lock_guard lock(mutex);
            requests.push_back(request);
            requestSeen = true;
        }
        asked.notify_all();
        static_cast<void>(connection.waitForClientClose());
        connection.write("OKAY" + FakeConnection::prefixed(
                                      "Successfully paired to 192.168.1.37:37123 [guid=adb-R58M123ABC-AbCdEf]"));
    });
    const auto pool = std::make_shared<NearbyPool>();
    AppSettings settings(directory.path());
    {
        WirelessController wireless(AdbClient(adb.port()), settings, [pool] { return makeFakeNearby(pool); });
        wireless.setDiscovering(true);
        REQUIRE(newestNearby(pool) != nullptr);

        wireless.showQrCode();
        const QString qr = wireless.qrText();
        REQUIRE_FALSE(qr.isEmpty());
        const QString name = qrField(qr, QStringLiteral("S"));
        const QString code = qrField(qr, QStringLiteral("P"));
        REQUIRE(name.startsWith(QStringLiteral("gamescrcpy-")));
        REQUIRE_FALSE(code.isEmpty());

        newestNearby(pool)->found(name + QStringLiteral("._adb-tls-pairing._tcp.local"),
                                  QStringLiteral("192.168.1.37:37123"), gs::app::NearbyKind::Pairing);
        REQUIRE(waitUntil([&wireless] { return !wireless.pairingAddress().isEmpty(); }));
        CHECK(wireless.pairingAddress() == QStringLiteral("192.168.1.37:37123"));
        {
            std::unique_lock lock(mutex);
            REQUIRE(asked.wait_for(lock, std::chrono::seconds(15), [&requestSeen] { return requestSeen; }));
            CHECK(requests.front() == "host:pair:" + code.toStdString() + ":192.168.1.37:37123");
        }

        const auto before = std::chrono::steady_clock::now();
        wireless.hideQrCode();
        CHECK(wireless.qrText().isEmpty());
        CHECK(wireless.pairingAddress().isEmpty());
        CHECK(wireless.pairProblem().isEmpty());
        CHECK(wireless.pairedAddress().isEmpty());

        REQUIRE(adb.waitForHandled(1, std::chrono::seconds(8)));
        CHECK(std::chrono::steady_clock::now() - before < std::chrono::seconds(3));
        CHECK(wireless.pairedAddress().isEmpty());
        QCoreApplication::processEvents(QEventLoop::AllEvents);
        CHECK(wireless.pairingAddress().isEmpty());
        CHECK(wireless.pairProblem().isEmpty());
        CHECK(wireless.pairedAddress().isEmpty());

        newestNearby(pool)->lost(name + QStringLiteral("._adb-tls-pairing._tcp.local"),
                                 gs::app::NearbyKind::Pairing);
        REQUIRE(waitUntil([&wireless] { return wireless.nearby().isEmpty(); }));
        newestNearby(pool)->found(name + QStringLiteral("._adb-tls-pairing._tcp.local"),
                                  QStringLiteral("192.168.1.37:37123"), gs::app::NearbyKind::Pairing);
        REQUIRE(waitUntil([&wireless] { return wireless.nearby().size() == 1; }));
        QCoreApplication::processEvents(QEventLoop::AllEvents);
        CHECK(wireless.pairingAddress().isEmpty());
        {
            const std::lock_guard lock(mutex);
            CHECK(requests.size() == 1);
        }
    }
}

TEST_CASE("R10: a wireless connect asked for while another one is running does not wait for it")
{
    const WirelessApplication application;
    const TemporaryDirectory directory;
    std::mutex mutex;
    std::condition_variable going;
    bool release = false;
    FakeAdbServer adb([&](FakeConnection& connection) {
        const std::string request = connection.readRequest();
        if (request == "host:connect:192.168.1.20:41555") {
            std::unique_lock lock(mutex);
            going.wait(lock, [&release] { return release; });
            connection.write("OKAY" + FakeConnection::prefixed("connected to 192.168.1.20:41555"));
        } else if (request == "host:connect:192.168.1.30:5555") {
            connection.write("OKAY" + FakeConnection::prefixed("connected to 192.168.1.30:5555"));
        } else {
            connection.write("FAIL" + FakeConnection::prefixed("unexpected request"));
        }
    });
    {
        AppSettings settings(directory.path());
        WirelessController wireless(AdbClient(adb.port()), settings);
        wireless.connectTo(QStringLiteral("192.168.1.20:41555"));
        REQUIRE(adb.waitForConnections(1));

        const auto before = std::chrono::steady_clock::now();
        wireless.connectTo(QStringLiteral("192.168.1.30:5555"));
        const auto spent = std::chrono::steady_clock::now() - before;
        CHECK(spent < std::chrono::seconds(1));
        CHECK(wireless.pendingAddress() == QStringLiteral("192.168.1.30:5555"));

        {
            const std::lock_guard lock(mutex);
            release = true;
        }
        going.notify_all();
        REQUIRE(waitUntil([&wireless] { return wireless.pendingAddress().isEmpty(); }));
        CHECK(wireless.connectedAddress() == QStringLiteral("192.168.1.30:5555"));
    }
    CHECK_FALSE(gs::base::Reaper::shared().drain(std::chrono::seconds(20)).has_value());
}
