#include "NearbyPhones.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QEventLoop>
#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

#include <array>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

using namespace gs::app;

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
    char m_name[6] = "tests";
    int m_argc = 1;
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

class FakeBrowser final : public NearbyBrowser
{
public:
    void start(Sink sink) override { m_sink = std::move(sink); }
    void stop() override { m_sink = {}; }

    void found(const QString& instance, const QString& address, NearbyKind kind)
    {
        if (!m_sink) {
            return;
        }
        Event event;
        event.change = Change::Found;
        event.service = NearbyService{.instance = instance, .address = address, .kind = kind};
        m_sink(event);
    }

    void lost(const QString& instance, NearbyKind kind)
    {
        if (!m_sink) {
            return;
        }
        Event event;
        event.change = Change::Lost;
        event.service = NearbyService{.instance = instance, .address = {}, .kind = kind};
        m_sink(event);
    }

    void unresolved(const QString& instance, NearbyKind kind, const std::string& problem)
    {
        if (!m_sink) {
            return;
        }
        Event event;
        event.change = Change::Unresolved;
        event.service = NearbyService{.instance = instance, .address = {}, .kind = kind};
        event.problem = problem;
        m_sink(event);
    }

void failed(const std::string& problem)
    {
        if (!m_sink) {
            return;
        }
        Event event;
        event.change = Change::BrowseFailed;
        event.problem = problem;
        m_sink(event);
    }

private:
    Sink m_sink;
};

struct FakePool {
    std::mutex mutex;
    std::vector<FakeBrowser*> browsers;
};

std::unique_ptr<NearbyBrowser> makeFake(std::shared_ptr<FakePool> pool)
{
    auto browser = std::make_unique<FakeBrowser>();
    {
        const std::scoped_lock lock(pool->mutex);
        pool->browsers.push_back(browser.get());
    }
    return browser;
}

FakeBrowser* newestBrowser(const std::shared_ptr<FakePool>& pool)
{
    const std::scoped_lock lock(pool->mutex);
    return pool->browsers.empty() ? nullptr : pool->browsers.back();
}

template <typename Predicate>
bool waitUntil(Predicate done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

QString nameAt(const NearbyPhones& phones, const int row)
{
    return phones.data(phones.index(row, 0), NearbyPhones::NameRole).toString();
}

QString addressAt(const NearbyPhones& phones, const int row)
{
    return phones.data(phones.index(row, 0), NearbyPhones::AddressRole).toString();
}

bool pairingAt(const NearbyPhones& phones, const int row)
{
    return phones.data(phones.index(row, 0), NearbyPhones::PairingRole).toBool();
}

}

TEST_CASE("R12: a pairing phone and a connecting phone appear as they are announced and leave when they say goodbye")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);

    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0001-AbCdEf._adb-tls-pairing._tcp.local"),
                               QStringLiteral("192.168.1.37:37123"), NearbyKind::Pairing);
    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0002-XyZ._adb-tls-connect._tcp.local"),
                               QStringLiteral("192.168.1.38:41234"), NearbyKind::Connect);
    REQUIRE(waitUntil([&phones] { return phones.count() == 2; }));
    CHECK(pairingAt(phones, 0) == false);
    CHECK(nameAt(phones, 0) == QStringLiteral("FAKE0002"));
    CHECK(addressAt(phones, 0) == QStringLiteral("192.168.1.38:41234"));
    CHECK(pairingAt(phones, 1) == true);
    CHECK(nameAt(phones, 1) == QStringLiteral("FAKE0001"));
    CHECK(addressAt(phones, 1) == QStringLiteral("192.168.1.37:37123"));

    newestBrowser(pool)->lost(QStringLiteral("adb-FAKE0002-XyZ._adb-tls-connect._tcp.local"), NearbyKind::Connect);
    REQUIRE(waitUntil([&phones] { return phones.count() == 1; }));
    CHECK(nameAt(phones, 0) == QStringLiteral("FAKE0001"));
}

TEST_CASE("R12: a phone the device list already holds in its full mDNS serial is not listed again")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setKnown({QStringLiteral("adb-FAKE0002-XyZ._adb-tls-connect._tcp")});
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);

    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0002-XyZ._adb-tls-connect._tcp.local"),
                               QStringLiteral("192.168.1.38:41234"), NearbyKind::Connect);
    QCoreApplication::processEvents();
    CHECK(phones.count() == 0);
}

TEST_CASE("R12: a phone that is already in the device list is not listed again next to it")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setKnown({QStringLiteral("FAKE0002")});
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);

    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0002-XyZ._adb-tls-connect._tcp.local"),
                               QStringLiteral("192.168.1.38:41234"), NearbyKind::Connect);
    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0003-Ab._adb-tls-connect._tcp.local"),
                               QStringLiteral("192.168.1.39:41235"), NearbyKind::Connect);
    REQUIRE(waitUntil([&phones] { return phones.count() == 1; }));
    CHECK(nameAt(phones, 0) == QStringLiteral("FAKE0003"));

    phones.setKnown({QStringLiteral("FAKE0002"), QStringLiteral("FAKE0003")});
    CHECK(phones.count() == 0);

    phones.setKnown({});
    CHECK(phones.count() == 2);
}

TEST_CASE("R12: a pairing dialog has no serial yet, so it is listed even when the phone behind it is known")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setKnown({QStringLiteral("FAKE0002")});
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);

    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0002-Qq._adb-tls-pairing._tcp.local"),
                               QStringLiteral("192.168.1.38:37123"), NearbyKind::Pairing);
    REQUIRE(waitUntil([&phones] { return phones.count() == 1; }));
    CHECK(pairingAt(phones, 0));
}

TEST_CASE("R12: a service that cannot be resolved is not listed and does not take the others with it")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);

    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0001-Ab._adb-tls-connect._tcp.local"),
                               QStringLiteral("192.168.1.37:41234"), NearbyKind::Connect);
    REQUIRE(waitUntil([&phones] { return phones.count() == 1; }));
    newestBrowser(pool)->unresolved(QStringLiteral("adb-FAKE0009-Zz._adb-tls-connect._tcp.local"), NearbyKind::Connect,
                                   "the service answered without an IPv4 address");
    QCoreApplication::processEvents();
    CHECK(phones.count() == 1);
    CHECK(nameAt(phones, 0) == QStringLiteral("FAKE0001"));
}

TEST_CASE("R12: the same announcement twice is one phone, and a phone that disappears twice is gone once")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);

    const QString name = QStringLiteral("adb-FAKE0001-AbCdEf._adb-tls-pairing._tcp.local");
    newestBrowser(pool)->found(name, QStringLiteral("192.168.1.37:37123"), NearbyKind::Pairing);
    newestBrowser(pool)->found(name, QStringLiteral("192.168.1.37:37123"), NearbyKind::Pairing);
    REQUIRE(waitUntil([&phones] { return phones.count() == 1; }));
    QCoreApplication::processEvents();
    CHECK(phones.count() == 1);

    newestBrowser(pool)->lost(name, NearbyKind::Pairing);
    newestBrowser(pool)->lost(name, NearbyKind::Pairing);
    REQUIRE(waitUntil([&phones] { return phones.count() == 0; }));
    QCoreApplication::processEvents();
    CHECK(phones.count() == 0);
}

TEST_CASE("R12: a name without a model prefix is listed as it stands, and only the service suffix is taken off")
{
    CHECK(nearbyInstanceName(QStringLiteral("Mi 13._adb-tls-pairing._tcp.local")) == QStringLiteral("Mi 13"));
    CHECK(nearbyInstanceName(QStringLiteral("adb-FAKE0001-AbCdEf._adb-tls-connect._tcp.local")) ==
          QStringLiteral("adb-FAKE0001-AbCdEf"));
    CHECK(nearbyInstanceName(QStringLiteral("adb-FAKE0001-AbCdEf._adb-tls-connect._tcp.")) ==
          QStringLiteral("adb-FAKE0001-AbCdEf"));
    CHECK(nearbyInstanceName(QStringLiteral("  Pair me  ")) == QStringLiteral("Pair me"));
    CHECK(nearbyDisplayName(QStringLiteral("adb-FAKE0001-AbCdEf._adb-tls-pairing._tcp.local")) ==
          QStringLiteral("FAKE0001"));
    CHECK(nearbyDisplayName(QStringLiteral("Mi 13._adb-tls-pairing._tcp.local")) == QStringLiteral("Mi 13"));
    CHECK(nearbyServiceSerial(QStringLiteral("adb-FAKE0001-AbCdEf._adb-tls-connect._tcp.local")) ==
          QStringLiteral("FAKE0001"));
    CHECK(nearbyServiceSerial(QStringLiteral("Mi 13._adb-tls-pairing._tcp.local")).isEmpty());
    CHECK(nearbySerialKey(QStringLiteral("adb-FAKE0002-XyZ._adb-tls-connect._tcp")) == QStringLiteral("FAKE0002"));
    CHECK(nearbySerialKey(QStringLiteral("FAKE0002")) == QStringLiteral("FAKE0002"));
    CHECK(nearbySerialKey(QStringLiteral("192.168.1.5:5555")) == QStringLiteral("192.168.1.5:5555"));
    CHECK(nearbyKindName(NearbyKind::Pairing) == QStringLiteral("pairing"));
    CHECK(nearbyKindName(NearbyKind::Connect) == QStringLiteral("connect"));
    CHECK(nearbyAddressText({192, 168, 1, 37}, 37123) == QStringLiteral("192.168.1.37:37123"));
    CHECK(nearbyAddressText({10, 0, 0, 2}, 5555) == QStringLiteral("10.0.0.2:5555"));
}

TEST_CASE("R12: connecting and pairing go through the actions the controller gave the list")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    QString connected;
    QString pairedAt;
    QString pairedCode;
    phones.setConnect([&connected](const QString& address) { connected = address; });
    phones.setPair([&pairedAt, &pairedCode](const QString& address, const QString& code) {
        pairedAt = address;
        pairedCode = code;
    });
    phones.connectPhone(QStringLiteral(" 192.168.1.37:41234 "));
    CHECK(connected == QStringLiteral("192.168.1.37:41234"));
    phones.connectPhone(QStringLiteral("   "));
    CHECK(connected == QStringLiteral("192.168.1.37:41234"));
    phones.pairWithCode(QStringLiteral("192.168.1.37:37123"), QStringLiteral(" 482913 "));
    CHECK(pairedAt == QStringLiteral("192.168.1.37:37123"));
    CHECK(pairedCode == QStringLiteral("482913"));
    phones.pairWithCode(QStringLiteral("192.168.1.37:37123"), QStringLiteral("  "));
    CHECK(pairedCode == QStringLiteral("482913"));
}

TEST_CASE("R12: turning the list off stops the browser and empties it, and turning it on browses again")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setDiscovering(true);
    REQUIRE(newestBrowser(pool) != nullptr);
    newestBrowser(pool)->found(QStringLiteral("adb-FAKE0001-Ab._adb-tls-connect._tcp.local"),
                               QStringLiteral("192.168.1.37:41234"), NearbyKind::Connect);
    REQUIRE(waitUntil([&phones] { return phones.count() == 1; }));

    phones.setDiscovering(false);
    CHECK_FALSE(phones.discovering());
    CHECK(phones.count() == 0);

    phones.setDiscovering(true);
    {
        const std::scoped_lock lock(pool->mutex);
        REQUIRE(pool->browsers.size() == 2);
    }
    CHECK(phones.discovering());
}

TEST_CASE("R12: a browse that fails after it started says why and leaves the list empty")
{
    const Application application;
    const auto pool = std::make_shared<FakePool>();
    NearbyPhones phones([pool] { return makeFake(pool); });
    phones.setDiscovering(true);
    FakeBrowser* browser = newestBrowser(pool);
    REQUIRE(browser != nullptr);
    CHECK(phones.problem().isEmpty());
    browser->failed("this Windows has no DNS-SD service");
    REQUIRE(waitUntil([&phones] { return !phones.problem().isEmpty(); }));
    CHECK(phones.count() == 0);
    CHECK(phones.problemDetail().contains(QStringLiteral("DNS-SD")));
}

TEST_CASE("R12: a computer without an mDNS browser says so instead of waiting forever")
{
    const Application application;
    NearbyPhones phones([] { return std::unique_ptr<NearbyBrowser>(); });
    phones.setDiscovering(true);
    CHECK_FALSE(phones.problem().isEmpty());
    CHECK(phones.count() == 0);
    CHECK(phones.discovering());
}