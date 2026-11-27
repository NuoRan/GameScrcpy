#include "HardwareAccess.h"
#include "HardwareClaims.h"
#include "ProblemText.h"

#include "unit/ext/TestFiles.h"

#include <gs/hardware/FakeBackend.h>
#include <gs/input/InputSource.h>

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using gs::app::HardwareAccess;
using gs::app::HardwareReplies;
using gs::app::LogicCaller;
namespace hardware = gs::hardware;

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

hardware::DeviceInfo board()
{
    hardware::DeviceInfo device;
    device.id = "serial:board";
    device.kind = hardware::Kind::Serial;
    device.name = "Board";
    device.path = "\\\\.\\COM7";
    device.vendorId = 0x1A86;
    device.productId = 0x7523;
    return device;
}

hardware::DeviceInfo pad()
{
    hardware::DeviceInfo device;
    device.id = "hid:pad";
    device.kind = hardware::Kind::Hid;
    device.name = "Pad";
    device.path = "\\\\?\\hid#pad";
    device.vendorId = 0x0FD9;
    device.productId = 0x0080;
    device.usagePage = 0x000C;
    device.usage = 0x0001;
    return device;
}

hardware::DeviceInfo belt()
{
    hardware::DeviceInfo device;
    device.id = hardware::bleId(0xC0FFEE123456ull);
    device.kind = hardware::Kind::Ble;
    device.name = "Belt";
    device.path = hardware::addressText(0xC0FFEE123456ull);
    device.services = {*hardware::canonicalUuid("180d")};
    return device;
}

QString text(const char* json)
{
    return QString::fromUtf8(json);
}

bool pumpUntil(const std::function<bool()>& done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        QCoreApplication::processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

struct Told {
    QString kind;
    QString id;
    QString json;
};

struct Fed {
    QString serial;
    gs::input::DeviceEvent event;
};

const LogicCaller kOwn{.logic = 1};
const LogicCaller kDeck{.logic = 2, .extension = QStringLiteral("com.example.deck")};
const LogicCaller kOther{.logic = 3, .extension = QStringLiteral("com.example.other")};

struct Fixture {
    Application app;
    QTemporaryDir data;
    std::filesystem::path grantsFile = std::filesystem::path(data.path().toStdWString()) / "hardware-grants.json";
    hardware::FakeBackend* backend = nullptr;
    std::unique_ptr<HardwareAccess> access;
    std::vector<std::pair<quint64, QString>> answers;
    std::vector<std::pair<quint64, QString>> refusals;
    std::vector<Told> told;
    std::vector<Fed> fed;
    QStringList seen;

    Fixture()
    {
        REQUIRE(data.isValid());
        auto made = std::make_unique<hardware::FakeBackend>();
        backend = made.get();
        backend->add(board());
        backend->add(pad());
        backend->add(belt());
        access = std::make_unique<HardwareAccess>(std::move(made), grantsFile);
        access->setReplies(HardwareReplies{
            .answer = [this](std::uint64_t, quint64 request, const QString& json) { answers.emplace_back(request, json); },
            .refuse = [this](std::uint64_t, quint64 request,
                             const QString& message) { refusals.emplace_back(request, message); },
            .tell = [this](std::uint64_t, const QString& kind, const QString& id,
                           const QString& json) { told.push_back({kind, id, json}); },
        });
        access->setPermitted({QStringLiteral("com.example.deck")});
        access->setFeed([this](const QString& serial, const gs::input::DeviceEvent& event) { fed.push_back({serial, event}); },
                        [] { return QStringLiteral("PHONE-IN-FRONT"); });
        QObject::connect(access.get(), &HardwareAccess::inputSeen, [this](const QString& name) { seen.append(name); });
    }

    static void settle()
    {
        for (int round = 0; round < 4; ++round) {
            QCoreApplication::processEvents();
        }
    }

    void grant(const LogicCaller& caller, quint64 request, const char* json, const QStringList& ids)
    {
        access->request(caller, "hardware.request", request, text(json));
        REQUIRE(access->picker().value(QStringLiteral("open")).toBool());
        REQUIRE(access->allow(ids));
    }

    QString open(const LogicCaller& caller, quint64 request, const char* json)
    {
        access->request(caller, "hardware.open", request, text(json));
        settle();
        REQUIRE_FALSE(answers.empty());
        REQUIRE(answers.back().first == request);
        return answers.back().second;
    }
};

}

TEST_CASE("SCR-026: an extension without the permission hardware gets GS-API-080 from every device service")
{
    Fixture fixture;
    CHECK(fixture.access->call(kOther, "hardware.list", "{}").code == "GS-API-080");
    CHECK(fixture.access->call(kOther, "hardware.input", R"({"source":"deck","key":"k1","action":"press"})").code ==
          "GS-API-080");
    fixture.access->request(kOther, "hardware.request", 7, text(R"({"kind":"serial"})"));
    fixture.access->request(kOther, "hardware.open", 8, text(R"({"id":"serial:board"})"));
    REQUIRE(fixture.refusals.size() == 2);
    CHECK(fixture.refusals[0].first == 7);
    CHECK(fixture.refusals[0].second.startsWith(QStringLiteral("GS-API-080 ")));
    CHECK(fixture.refusals[1].first == 8);
    CHECK(fixture.refusals[1].second.startsWith(QStringLiteral("GS-API-080 ")));
    CHECK(fixture.access->picker().isEmpty());
    CHECK(fixture.answers.empty());
}

TEST_CASE("SCR-026: a device that was not allowed gives GS-API-081; what the picker allows is remembered for each owner")
{
    Fixture fixture;
    fixture.access->request(kDeck, "hardware.open", 1, text(R"({"id":"serial:board"})"));
    REQUIRE(fixture.refusals.size() == 1);
    CHECK(fixture.refusals[0].second.startsWith(QStringLiteral("GS-API-081 ")));

    fixture.access->request(kDeck, "hardware.request", 2, text(R"({"kind":"serial","filters":[{"vendorId":6790}]})"));
    const QVariantMap picker = fixture.access->picker();
    CHECK(picker.value(QStringLiteral("open")).toBool());
    CHECK(picker.value(QStringLiteral("requester")).toString() == QStringLiteral("com.example.deck"));
    CHECK_FALSE(picker.value(QStringLiteral("own")).toBool());
    CHECK(picker.value(QStringLiteral("kind")).toString() == QStringLiteral("serial"));
    const QVariantList offered = picker.value(QStringLiteral("devices")).toList();
    REQUIRE(offered.size() == 1);
    CHECK(offered[0].toMap().value(QStringLiteral("id")).toString() == QStringLiteral("serial:board"));
    CHECK_FALSE(offered[0].toMap().value(QStringLiteral("granted")).toBool());
    CHECK(fixture.access->allow({QStringLiteral("serial:board"), QStringLiteral("hid:pad")}));
    REQUIRE(fixture.answers.size() == 1);
    CHECK(fixture.answers[0].first == 2);
    CHECK(fixture.answers[0].second == QStringLiteral(R"([{"id":"serial:board","kind":"serial","name":"Board"}])"));
    CHECK(fixture.access->picker().isEmpty());

    const gs::script::ServiceAnswer listed = fixture.access->call(kDeck, "hardware.list", "{}");
    CHECK(listed.code.empty());
    CHECK(listed.json == R"([{"id":"serial:board","kind":"serial","name":"Board","present":true}])");
    CHECK(fixture.access->call(kOwn, "hardware.list", "{}").json == "[]");
    fixture.access->request(kOwn, "hardware.open", 3, text(R"({"id":"serial:board"})"));
    REQUIRE(fixture.refusals.size() == 2);
    CHECK(fixture.refusals[1].first == 3);
    CHECK(fixture.refusals[1].second.startsWith(QStringLiteral("GS-API-081 ")));

    fixture.access->request(kOwn, "hardware.request", 4, text(R"({"kind":"hid"})"));
    const QVariantMap own = fixture.access->picker();
    CHECK(own.value(QStringLiteral("own")).toBool());
    CHECK(own.value(QStringLiteral("devices")).toList().size() == 1);
    fixture.access->cancelPicker();
    REQUIRE(fixture.answers.size() == 2);
    CHECK(fixture.answers[1].first == 4);
    CHECK(fixture.answers[1].second == QStringLiteral("[]"));
    CHECK(fixture.access->grantsOf(QStringLiteral("mine")).empty());

    fixture.access.reset();
    const HardwareAccess again(std::make_unique<hardware::FakeBackend>(), fixture.grantsFile);
    const std::vector<gs::app::HardwareGrant> remembered = again.grantsOf(QStringLiteral("com.example.deck"));
    REQUIRE(remembered.size() == 1);
    CHECK(remembered[0].id == "serial:board");
    CHECK(remembered[0].kind == hardware::Kind::Serial);
    CHECK(remembered[0].name == "Board");
    CHECK(again.grantsOf(QStringLiteral("mine")).empty());
    const QVariantList shown = again.grantMap().value(QStringLiteral("com.example.deck")).toList();
    REQUIRE(shown.size() == 1);
    CHECK_FALSE(shown[0].toMap().value(QStringLiteral("present")).toBool());
}

TEST_CASE("SCR-026: an open serial device writes, hands over what it reads and closes when its logic ends")
{
    Fixture fixture;
    fixture.grant(kOwn, 10, R"({"kind":"serial"})", {QStringLiteral("serial:board")});
    const QString opened =
        fixture.open(kOwn, 11, R"({"id":"serial:board","options":{"baudRate":9600,"parity":"even","dtr":false}})");
    CHECK(opened == QStringLiteral(R"({"handle":"d1","id":"serial:board","kind":"serial","name":"Board","readOnly":false})"));
    const std::shared_ptr<hardware::FakeLink> link = fixture.backend->link("serial:board");
    REQUIRE(link != nullptr);
    CHECK(link->serial().baudRate == 9600);
    CHECK(link->serial().parity == hardware::Parity::Even);
    CHECK_FALSE(link->serial().dtr);
    CHECK(link->serial().rts);
    CHECK(fixture.access->openCount() == 1);

    fixture.access->request(kOwn, "hardware.write", 12, text(R"({"handle":"d1","data":"SGk="})"));
    Fixture::settle();
    CHECK(link->written() == std::vector<hardware::Bytes>{hardware::Bytes{0x48, 0x69}});
    REQUIRE(fixture.answers.back().first == 12);
    CHECK(fixture.answers.back().second == QStringLiteral("null"));

    fixture.access->request(kOwn, "hardware.write", 13, text(R"({"handle":"d1","data":"S@k="})"));
    REQUIRE_FALSE(fixture.refusals.empty());
    CHECK(fixture.refusals.back().first == 13);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-085 ")));
    fixture.access->request(LogicCaller{.logic = 9}, "hardware.write", 14, text(R"({"handle":"d1","data":"AA=="})"));
    CHECK(fixture.refusals.back().first == 14);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-084 ")));
    fixture.access->request(kOwn, "hardware.open", 15, text(R"({"id":"serial:board"})"));
    CHECK(fixture.refusals.back().first == 15);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-083 ")));

    link->sendData({1, 2, 3});
    Fixture::settle();
    REQUIRE_FALSE(fixture.told.empty());
    CHECK(fixture.told.back().kind == QStringLiteral("hardware"));
    CHECK(fixture.told.back().id == QStringLiteral("d1"));
    CHECK(fixture.told.back().json == QStringLiteral(R"({"data":"AQID","type":"data"})"));

    const std::size_t toldBefore = fixture.told.size();
    fixture.access->endLogic(kOwn.logic);
    CHECK(link->closed());
    CHECK(fixture.access->openCount() == 0);
    CHECK(fixture.told.size() == toldBefore);
}

TEST_CASE("SCR-026: a device that goes away while open closes with GS-API-082 and stays allowed as not connected")
{
    Fixture fixture;
    fixture.grant(kOwn, 20, R"({"kind":"serial"})", {QStringLiteral("serial:board")});
    static_cast<void>(fixture.open(kOwn, 21, R"({"id":"serial:board"})"));
    fixture.access->request(kOwn, "hardware.control", 22, text(R"({"handle":"d1","op":"getFeature","report":1})"));
    CHECK(fixture.refusals.back().first == 22);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-085 ")));

    fixture.backend->remove("serial:board");
    Fixture::settle();
    REQUIRE_FALSE(fixture.told.empty());
    CHECK(fixture.told.back().id == QStringLiteral("d1"));
    CHECK(fixture.told.back().json ==
          QStringLiteral(R"({"message":"GS-API-082 Board is not connected","reason":"removed","type":"closed"})"));
    CHECK(fixture.access->openCount() == 0);
    CHECK(fixture.access->call(kOwn, "hardware.list", "{}").json ==
          R"([{"id":"serial:board","kind":"serial","name":"Board","present":false}])");
    fixture.access->request(kOwn, "hardware.open", 23, text(R"({"id":"serial:board"})"));
    CHECK(fixture.refusals.back().first == 23);
    CHECK(fixture.refusals.back().second == QStringLiteral("GS-API-082 Board is not connected"));
}

TEST_CASE("SCR-026: HID and Bluetooth devices send, read and notify through hardware.write and hardware.control")
{
    Fixture fixture;
    fixture.grant(kDeck, 30, R"({"kind":"hid"})", {QStringLiteral("hid:pad")});
    fixture.grant(kDeck, 31, R"({"kind":"ble","filters":[{"services":["180d"]}]})",
                  {QString::fromStdString(belt().id)});
    static_cast<void>(fixture.open(kDeck, 32, R"({"id":"hid:pad"})"));
    const QString beltOpened = fixture.open(kDeck, 33, R"({"id":"ble:c0ffee123456"})");
    CHECK(beltOpened ==
          QStringLiteral(R"({"handle":"d2","id":"ble:c0ffee123456","kind":"ble","name":"Belt","readOnly":false})"));
    const std::shared_ptr<hardware::FakeLink> padLink = fixture.backend->link("hid:pad");
    const std::shared_ptr<hardware::FakeLink> beltLink = fixture.backend->link("ble:c0ffee123456");
    REQUIRE(padLink != nullptr);
    REQUIRE(beltLink != nullptr);

    fixture.access->request(kDeck, "hardware.write", 34, text(R"({"handle":"d1","report":2,"data":"qrs="})"));
    padLink->setFeature(3, {9, 8, 7});
    fixture.access->request(kDeck, "hardware.control", 35, text(R"({"handle":"d1","op":"getFeature","report":3})"));
    Fixture::settle();
    CHECK(padLink->reports() == std::vector<hardware::FakeReport>{hardware::FakeReport{std::uint8_t{2}, hardware::Bytes{0xAA, 0xBB}}});
    REQUIRE(fixture.answers.back().first == 35);
    CHECK(fixture.answers.back().second == QStringLiteral(R"({"data":"CQgH"})"));

    const std::string heartRate = *hardware::canonicalUuid("180d");
    const std::string measurement = *hardware::canonicalUuid("2a37");
    beltLink->setValue(heartRate, measurement, {0, 60});
    fixture.access->request(kDeck, "hardware.control", 36,
                            text(R"({"handle":"d2","op":"read","service":"180D","characteristic":"0x2a37"})"));
    fixture.access->request(kDeck, "hardware.control", 37,
                            text(R"({"handle":"d2","op":"subscribe","service":"180d","characteristic":"2a37"})"));
    fixture.access->request(kDeck, "hardware.write", 38,
                            text(R"({"handle":"d2","service":"180d","characteristic":"2a39","data":"AQ==","response":false})"));
    Fixture::settle();
    REQUIRE(fixture.answers.size() >= 3);
    CHECK(fixture.answers[fixture.answers.size() - 3].second == QStringLiteral(R"({"data":"ADw="})"));
    CHECK(beltLink->subscriptions().contains(heartRate + "/" + measurement));
    REQUIRE(beltLink->valueWrites().size() == 1);
    CHECK_FALSE(beltLink->valueWrites()[0].response);

    padLink->sendReport(1, {0, 1});
    beltLink->notify(heartRate, measurement, {0, 72});
    Fixture::settle();
    REQUIRE(fixture.told.size() >= 2);
    CHECK(fixture.told[fixture.told.size() - 2].json == QStringLiteral(R"({"data":"AAE=","report":1,"type":"report"})"));
    CHECK(fixture.told.back().id == QStringLiteral("d2"));
    CHECK(fixture.told.back().json ==
          QString::fromStdString(R"({"characteristic":")" + measurement + R"(","data":"AEg=","service":")" + heartRate +
                                 R"(","type":"notify"})"));
}

TEST_CASE("SCR-026: input from logic reaches the phone of its session or the one in front, and held keys let go when "
          "the logic ends")
{
    Fixture fixture;
    REQUIRE(gs::input::parseSource("Ext.mine.deck.k1").has_value());
    REQUIRE(gs::input::parseSource("Ext.com.example.deck.deck.k2").has_value());
    REQUIRE(gs::input::parseSource("Ext.mine.deck.knob").has_value());

    CHECK(fixture.access->call(kOwn, "hardware.input", R"({"source":"deck","key":"k1","action":"press"})").code.empty());
    CHECK(fixture.access->call(kOwn, "hardware.input", R"({"source":"deck","key":"knob","action":"axis","x":0.75})")
              .code.empty());
    const LogicCaller session{.logic = 2, .extension = QStringLiteral("com.example.deck"), .device = QStringLiteral("SERIAL2")};
    CHECK(fixture.access->call(session, "hardware.input", R"({"source":"deck","key":"k2","action":"press"})").code.empty());
    CHECK(fixture.access->call(kOwn, "hardware.input", R"({"source":"deck","key":"k1","action":"jump"})").code ==
          "GS-API-085");
    CHECK(fixture.access->call(kOwn, "hardware.input", R"({"source":"deck","key":"knob","action":"axis","x":2})").code ==
          "GS-API-085");
    CHECK(fixture.access->call(kOwn, "hardware.input", R"({"source":"Deck","key":"k1","action":"press"})").code ==
          "GS-API-085");
    Fixture::settle();
    REQUIRE(fixture.fed.size() == 3);
    CHECK(fixture.fed[0].serial == QStringLiteral("PHONE-IN-FRONT"));
    CHECK(fixture.fed[0].event.source == *gs::input::knownSource("Ext.mine.deck.k1"));
    CHECK(fixture.fed[0].event.action == gs::input::DeviceAction::Down);
    CHECK(fixture.fed[1].event.action == gs::input::DeviceAction::Axis);
    CHECK(fixture.fed[1].event.value.x == doctest::Approx(0.75));
    CHECK(fixture.fed[2].serial == QStringLiteral("SERIAL2"));
    CHECK(fixture.fed[2].event.source == *gs::input::knownSource("Ext.com.example.deck.deck.k2"));
    CHECK(fixture.seen == QStringList{QStringLiteral("Ext.mine.deck.k1"), QStringLiteral("Ext.mine.deck.knob"),
                                      QStringLiteral("Ext.com.example.deck.deck.k2")});

    fixture.access->endLogic(kOwn.logic);
    REQUIRE(fixture.fed.size() == 5);
    for (std::size_t index = 3; index < 5; ++index) {
        CAPTURE(index);
        CHECK(fixture.fed[index].serial == QStringLiteral("PHONE-IN-FRONT"));
        CHECK(fixture.fed[index].event.value == gs::input::Vec2{});
    }
    CHECK(fixture.fed[3].event.action != fixture.fed[4].event.action);

    CHECK(fixture.access->call(kOwn, "hardware.input", R"({"source":"deck","key":"k1","action":"press"})").code.empty());
    Fixture::settle();
    CHECK(fixture.fed.size() == 5);
}

TEST_CASE("ADR-0112: a native input source reaches the phone in front, is seen while recording a key, comes up on the "
          "phone it went down on and lets go when its extension stops")
{
    Fixture fixture;
    const QString deck = QStringLiteral("com.example.deck");
    const QString button = QStringLiteral("Ext.com.example.deck.pad.a");
    const QString knob = QStringLiteral("Ext.com.example.deck.pad.knob");
    REQUIRE(gs::input::parseSource(button.toStdString()).has_value());
    REQUIRE(gs::input::parseSource(knob.toStdString()).has_value());
    QString front = QStringLiteral("PHONE-1");
    fixture.access->setFeed(
        [&fixture](const QString& serial, const gs::input::DeviceEvent& event) { fixture.fed.push_back({serial, event}); },
        [&front] { return front; });

    fixture.access->provideInput(deck, button, true, 1.0, 0.0);
    fixture.access->provideInput(deck, knob, false, 0.75, -0.25);
    front = QStringLiteral("PHONE-2");
    fixture.access->provideInput(deck, knob, false, 0.25, 0.0);
    fixture.access->provideInput(deck, button, true, 0.0, 0.0);
    fixture.access->provideInput(deck, button, true, 1.0, 0.0);
    REQUIRE(fixture.fed.size() == 5);
    CHECK(fixture.fed[0].serial == QStringLiteral("PHONE-1"));
    CHECK(fixture.fed[0].event.source == *gs::input::knownSource(button.toStdString()));
    CHECK(fixture.fed[0].event.action == gs::input::DeviceAction::Down);
    CHECK(fixture.fed[1].event.action == gs::input::DeviceAction::Axis);
    CHECK(fixture.fed[1].event.value == gs::input::Vec2{0.75, -0.25});
    CHECK(fixture.fed[2].serial == QStringLiteral("PHONE-1"));
    CHECK(fixture.fed[2].event.value == gs::input::Vec2{0.25, 0.0});
    CHECK(fixture.fed[3].serial == QStringLiteral("PHONE-1"));
    CHECK(fixture.fed[3].event.action == gs::input::DeviceAction::Up);
    CHECK(fixture.fed[4].serial == QStringLiteral("PHONE-2"));
    CHECK(fixture.fed[4].event.action == gs::input::DeviceAction::Down);
    CHECK(fixture.seen == QStringList{button, knob, button});

    fixture.access->endProvidedInput(QStringLiteral("com.example.other"));
    CHECK(fixture.fed.size() == 5);
    fixture.access->endProvidedInput(deck);
    REQUIRE(fixture.fed.size() == 7);
    CHECK(fixture.fed[5].serial == QStringLiteral("PHONE-2"));
    CHECK(fixture.fed[5].event.source == *gs::input::knownSource(button.toStdString()));
    CHECK(fixture.fed[5].event.action == gs::input::DeviceAction::Up);
    CHECK(fixture.fed[6].serial == QStringLiteral("PHONE-1"));
    CHECK(fixture.fed[6].event.source == *gs::input::knownSource(knob.toStdString()));
    CHECK(fixture.fed[6].event.action == gs::input::DeviceAction::Axis);
    CHECK(fixture.fed[6].event.value == gs::input::Vec2{});
    fixture.access->endProvidedInput(deck);
    CHECK(fixture.fed.size() == 7);

    fixture.access->provideInput(deck, QStringLiteral("Ext.com.example.deck.pad.unbound"), true, 1.0, 0.0);
    CHECK(fixture.fed.size() == 7);
    CHECK(fixture.seen.back() == QStringLiteral("Ext.com.example.deck.pad.unbound"));
}

TEST_CASE("SCR-026: taking a permission or a device back closes what was open and answers what was waiting")
{
    Fixture fixture;
    fixture.grant(kDeck, 40, R"({"kind":"hid"})", {QStringLiteral("hid:pad")});
    static_cast<void>(fixture.open(kDeck, 41, R"({"id":"hid:pad"})"));
    fixture.access->request(kDeck, "hardware.request", 42, text(R"({"kind":"serial"})"));
    CHECK(fixture.access->picker().value(QStringLiteral("open")).toBool());

    fixture.access->setPermitted({});
    REQUIRE_FALSE(fixture.told.empty());
    CHECK(fixture.told.back().json.contains(QStringLiteral(R"("reason":"forgotten")")));
    CHECK(fixture.told.back().json.contains(QStringLiteral("GS-API-080")));
    CHECK(fixture.refusals.back().first == 42);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-080 ")));
    CHECK(fixture.access->picker().isEmpty());
    CHECK(fixture.access->openCount() == 0);

    fixture.grant(kOwn, 43, R"({"kind":"serial"})", {QStringLiteral("serial:board")});
    static_cast<void>(fixture.open(kOwn, 44, R"({"id":"serial:board"})"));
    CHECK(fixture.access->forget(QStringLiteral("mine"), QStringLiteral("serial:board")));
    CHECK(fixture.told.back().json.contains(QStringLiteral("GS-API-081")));
    CHECK(fixture.access->openCount() == 0);
    CHECK(fixture.access->grantsOf(QStringLiteral("mine")).empty());
    CHECK_FALSE(fixture.access->forget(QStringLiteral("mine"), QStringLiteral("serial:board")));
}

TEST_CASE("R11: hardware.forget of an id the logic never had is refused instead of answered as done")
{
    Fixture fixture;
    fixture.grant(kDeck, 20, R"({"kind":"serial"})", {QStringLiteral("serial:board")});
    REQUIRE(fixture.access->grantsOf(QStringLiteral("com.example.deck")).size() == 1);
    fixture.answers.clear();
    fixture.refusals.clear();

    fixture.access->request(kDeck, "hardware.forget", 21, text(R"({"id":"serial:absent"})"));
    REQUIRE(fixture.refusals.size() == 1);
    CHECK(fixture.refusals[0].first == 21);
    CHECK(fixture.refusals[0].second.startsWith(QStringLiteral("GS-API-085 ")));
    CHECK(fixture.refusals[0].second.contains(QStringLiteral("serial:absent")));
    CHECK(fixture.answers.empty());
    CHECK(fixture.access->grantsOf(QStringLiteral("com.example.deck")).size() == 1);

    fixture.access->request(kDeck, "hardware.forget", 22, text(R"({"id":"serial:board"})"));
    REQUIRE(fixture.answers.size() == 1);
    CHECK(fixture.answers[0].first == 22);
    CHECK(fixture.access->grantsOf(QStringLiteral("com.example.deck")).empty());

    fixture.access->request(kDeck, "hardware.forget", 23, text(R"({"id":"serial:board"})"));
    REQUIRE(fixture.refusals.size() == 2);
    CHECK(fixture.refusals[1].first == 23);
    CHECK(fixture.refusals[1].second.startsWith(QStringLiteral("GS-API-085 ")));
}

TEST_CASE("SCR-026: Bluetooth is looked for only while a Bluetooth request is shown, and a cancelled task closes the "
          "picker without an answer")
{
    Fixture fixture;
    CHECK_FALSE(fixture.backend->scanning());
    fixture.access->request(kOwn, "hardware.request", 50, text(R"({"kind":"ble"})"));
    CHECK(fixture.backend->scanning());
    CHECK(fixture.access->picker().value(QStringLiteral("kind")).toString() == QStringLiteral("ble"));
    fixture.access->drop(kOwn, 50);
    CHECK_FALSE(fixture.backend->scanning());
    CHECK(fixture.access->picker().isEmpty());
    CHECK(fixture.answers.empty());
    CHECK(fixture.refusals.empty());

    fixture.access->request(kOwn, "hardware.request", 51, text(R"({"kind":"usb"})"));
    REQUIRE(fixture.refusals.size() == 1);
    CHECK(fixture.refusals[0].second.startsWith(QStringLiteral("GS-API-085 ")));
}

TEST_CASE("R10: a Bluetooth scan that cannot start says why in the picker instead of showing an empty list")
{
    Fixture fixture;
    CHECK(fixture.access->picker().value(QStringLiteral("scanProblem")).toString().isEmpty());
    fixture.backend->failScan("the Bluetooth adapter is off (0x800710df)");
    fixture.access->request(kOwn, "hardware.request", 60, text(R"({"kind":"ble"})"));
    Fixture::settle();
    const QVariantMap picker = fixture.access->picker();
    CHECK(picker.value(QStringLiteral("open")).toBool());
    CHECK(picker.value(QStringLiteral("scanning")).toBool());
    CHECK(fixture.access->picker().value(QStringLiteral("scanProblem")).toString() ==
          gs::app::ProblemText::of("hardware.scan-failed").summary);
    CHECK(fixture.access->picker().value(QStringLiteral("scanProblemDetail")).toString() ==
          QStringLiteral("the Bluetooth adapter is off (0x800710df)"));

    fixture.access->drop(kOwn, 60);
    fixture.backend->failScan({});
    fixture.access->request(kOwn, "hardware.request", 61, text(R"({"kind":"serial"})"));
    Fixture::settle();
    CHECK_FALSE(fixture.access->picker().isEmpty());
    CHECK(fixture.access->picker().value(QStringLiteral("scanProblem")).toString().isEmpty());
    fixture.access->cancelPicker();
}

TEST_CASE("R12: an extension's device request tells the interface to show the picker with the devices it may tick")
{
    Fixture fixture;
    int attention = 0;
    int changed = 0;
    QObject::connect(fixture.access.get(), &HardwareAccess::attentionWanted, [&attention] { ++attention; });
    QObject::connect(fixture.access.get(), &HardwareAccess::pickerChanged, [&changed] { ++changed; });

    fixture.access->request(kDeck, "hardware.request", 70, text(R"({"kind":"serial"})"));
    CHECK(changed >= 1);
    CHECK(attention == 1);
    const QVariantMap picker = fixture.access->picker();
    CHECK(picker.value(QStringLiteral("open")).toBool());
    CHECK(picker.value(QStringLiteral("requester")).toString() == QStringLiteral("com.example.deck"));
    CHECK_FALSE(picker.value(QStringLiteral("own")).toBool());
    CHECK(picker.value(QStringLiteral("kind")).toString() == QStringLiteral("serial"));
    const QVariantList offered = picker.value(QStringLiteral("devices")).toList();
    REQUIRE(offered.size() == 1);
    CHECK(offered[0].toMap().value(QStringLiteral("id")).toString() == QStringLiteral("serial:board"));
    fixture.access->cancelPicker();
    CHECK(fixture.access->picker().isEmpty());

    fixture.backend->remove("serial:board");
    Fixture::settle();
    fixture.access->request(kDeck, "hardware.request", 71, text(R"({"kind":"serial"})"));
    CHECK(changed >= 2);
    CHECK(attention == 2);
    const QVariantMap empty = fixture.access->picker();
    CHECK(empty.value(QStringLiteral("open")).toBool());
    CHECK(empty.value(QStringLiteral("kind")).toString() == QStringLiteral("serial"));
    CHECK(empty.value(QStringLiteral("devices")).toList().isEmpty());
    fixture.access->cancelPicker();
}

TEST_CASE("ADR-0112: a device a logic opens is claimed until it closes, and one that someone else holds does not open")
{
    gs::app::HardwareClaims claims;
    Fixture fixture;
    fixture.access->setExtensionNames({{QStringLiteral("com.example.deck"), QStringLiteral("Deck")}});
    const gs::app::ClaimHolder box{"native:box#1", QStringLiteral("Box"), {}};
    fixture.grant(kDeck, 1, R"({"kind":"serial"})", {QStringLiteral("serial:board")});
    REQUIRE(claims.claim("serial:com7", box, false) == gs::exthost::ClaimResult::Claimed);
    fixture.access->request(kDeck, "hardware.open", 2, text(R"({"id":"serial:board"})"));
    Fixture::settle();
    REQUIRE_FALSE(fixture.refusals.empty());
    CHECK(fixture.refusals.back().first == 2);
    CHECK(fixture.refusals.back().second == QStringLiteral("GS-API-083 Board is in use by Box"));
    CHECK(fixture.access->openCount() == 0);
    claims.releaseAll("native:box#1");

    static_cast<void>(fixture.open(kDeck, 3, R"({"id":"serial:board"})"));
    CHECK(claims.holderName("serial:COM7") == "Deck");
    CHECK(claims.claim("serial:COM7", box, false) == gs::exthost::ClaimResult::Busy);
    fixture.access->request(kDeck, "hardware.close", 4, text(R"({"handle":"d1"})"));
    Fixture::settle();
    CHECK(claims.holderName("serial:COM7").isEmpty());

    fixture.access->request(kDeck, "hardware.open", 5, text(R"({"id":"serial:board"})"));
    REQUIRE(claims.claim("serial:COM7", box, false) == gs::exthost::ClaimResult::Claimed);
    Fixture::settle();
    CHECK(fixture.refusals.back().first == 5);
    CHECK(fixture.refusals.back().second == QStringLiteral("GS-API-083 Board is in use by Box"));
    CHECK(fixture.access->openCount() == 0);
    CHECK(claims.holderName("serial:COM7") == "Box");
}

TEST_CASE("ADR-0112: a logic claims hardware by name, lets it go when asked if it offered to, and lets go of all of "
          "it when it ends")
{
    gs::app::HardwareClaims claims;
    Fixture fixture;
    const auto answered = [&fixture](quint64 request) {
        return std::ranges::any_of(fixture.answers, [request](const auto& entry) { return entry.first == request; });
    };
    const auto answerOf = [&fixture](quint64 request) {
        for (const auto& [id, json] : fixture.answers) {
            if (id == request) {
                return json;
            }
        }
        return QString();
    };
    fixture.access->request(kOwn, "hardware.claim", 1, text(R"({"resource":"serial:COM9"})"));
    CHECK(answerOf(1) == QStringLiteral("true"));
    CHECK(claims.holderName("serial:COM9") == "your logic");
    fixture.access->request(kDeck, "hardware.claim", 2, text(R"({"resource":"SERIAL:com9"})"));
    CHECK(answerOf(2) == QStringLiteral("false"));
    fixture.access->request(kDeck, "hardware.claim", 3, text(R"({"resource":"COM9"})"));
    REQUIRE_FALSE(fixture.refusals.empty());
    CHECK(fixture.refusals.back().first == 3);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-085 ")));
    fixture.access->request(kOther, "hardware.claim", 4, text(R"({"resource":"serial:COM3"})"));
    CHECK(fixture.refusals.back().first == 4);
    CHECK(fixture.refusals.back().second.startsWith(QStringLiteral("GS-API-080 ")));
    CHECK(fixture.access->call(kDeck, "hardware.release", R"({"resource":"serial:COM9"})").code.empty());
    CHECK(claims.holderName("serial:COM9") == "your logic");
    CHECK(fixture.access->call(kDeck, "hardware.release", R"({"resource":"COM9"})").code == "GS-API-085");
    CHECK(fixture.access->call(kOther, "hardware.release", R"({"resource":"serial:COM9"})").code == "GS-API-080");
    CHECK(fixture.access->call(kOwn, "hardware.release", R"({"resource":"serial:com9"})").code.empty());
    CHECK(claims.holderName("serial:COM9").isEmpty());

    fixture.access->request(kOwn, "hardware.claim", 5, text(R"({"resource":"serial:COM9","yields":true})"));
    CHECK(answerOf(5) == QStringLiteral("true"));
    gs::exthost::ClaimResult waited = gs::exthost::ClaimResult::Unsupported;
    std::thread box([&claims, &waited] {
        waited = claims.claim("serial:com9", gs::app::ClaimHolder{"native:box#1", QStringLiteral("Box"), {}}, true);
    });
    const bool told = pumpUntil([&fixture] {
        return std::ranges::any_of(fixture.told, [](const Told& each) {
            return each.kind == QStringLiteral("hardware") && each.id.isEmpty() &&
                   each.json == QStringLiteral(R"({"by":"Box","resource":"serial:COM9","type":"claimWanted"})");
        });
    });
    CHECK(fixture.access->call(kOwn, "hardware.release", R"({"resource":"serial:COM9"})").code.empty());
    box.join();
    REQUIRE(told);
    CHECK(waited == gs::exthost::ClaimResult::Claimed);
    CHECK(claims.holderName("serial:COM9") == "Box");

    fixture.access->request(kDeck, "hardware.claim", 6, text(R"({"resource":"serial:COM9","wait":true})"));
    REQUIRE(pumpUntil([&] { return answered(6); }));
    CHECK(answerOf(6) == QStringLiteral("false"));

    fixture.access->request(kOwn, "hardware.claim", 7, text(R"({"resource":"serial:COM3"})"));
    CHECK(answerOf(7) == QStringLiteral("true"));
    fixture.access->endLogic(kOwn.logic);
    CHECK(claims.holderName("serial:COM3").isEmpty());
    CHECK(claims.holderName("serial:COM9") == "Box");
}

TEST_CASE("ADR-0112: a task that stops while its wait for hardware is still open does not keep the claim")
{
    std::atomic<bool> asked{false};
    gs::app::HardwareClaims claims;
    Fixture fixture;
    const gs::app::ClaimHolder box{"native:box#1", QStringLiteral("Box"),
                                   [&asked](const std::string&, const QString&) {
                                       asked.store(true);
                                       return true;
                                   }};
    REQUIRE(claims.claim("serial:COM9", box, false) == gs::exthost::ClaimResult::Claimed);
    fixture.access->request(kOwn, "hardware.claim", 1, text(R"({"resource":"serial:COM9","wait":true})"));
    REQUIRE(pumpUntil([&] { return asked.load(); }));
    CHECK(fixture.access->call(kOwn, "hardware.release", R"({"resource":"serial:COM9"})").code.empty());
    claims.release("serial:COM9", "native:box#1");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    while (std::chrono::steady_clock::now() < deadline) {
        QCoreApplication::processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK_FALSE(claims.holds("serial:COM9", "logic:1"));
    CHECK(claims.claim("serial:COM9", box, false) == gs::exthost::ClaimResult::Claimed);
}

TEST_CASE("R11: closing a device that is not open answers GS-API-084 instead of success")
{
    Fixture fixture;
    fixture.access->request(kDeck, "hardware.close", 1, text(R"({"handle":"d404"})"));
    fixture.settle();
    REQUIRE(fixture.refusals.size() == 1);
    CHECK(fixture.refusals.back().first == 1);
    CHECK(fixture.refusals.back().second == QStringLiteral("GS-API-084 the device is not open"));
    CHECK(fixture.answers.empty());

    fixture.grant(kDeck, 2, R"({"kind":"serial"})", {QStringLiteral("serial:board")});
    CHECK(fixture.open(kDeck, 3, R"({"id":"serial:board"})").startsWith(QStringLiteral(R"({"handle":"d1",)")));
    fixture.access->request(kOwn, "hardware.close", 4, text(R"({"handle":"d1"})"));
    fixture.settle();
    REQUIRE(fixture.refusals.size() == 2);
    CHECK(fixture.refusals.back().second == QStringLiteral("GS-API-084 the device is not open"));
    CHECK(fixture.access->openCount() == 1);
    fixture.access->request(kDeck, "hardware.close", 5, text(R"({"handle":"d1"})"));
    fixture.settle();
    CHECK(fixture.answers.back().first == 5);
    CHECK(fixture.access->openCount() == 0);
}

TEST_CASE("R11: allowed devices that cannot be read are kept, the state says so, and no empty list is written over them")
{
    Fixture fixture;
    fixture.grant(kDeck, 1, R"({"kind":"serial","filters":[{"vendorId":6790}]})", {QStringLiteral("serial:board")});
    REQUIRE(fixture.access->grantsOf(QStringLiteral("com.example.deck")).size() == 1);
    const std::filesystem::path file = fixture.grantsFile;
    const std::string kept = gs::ext::test::readFile(file);
    fixture.access.reset();

    gs::ext::test::writeFile(file, "{ this is not the file GameScrcpy writes");
    const std::string broken = gs::ext::test::readFile(file);
    {
        auto made = std::make_unique<gs::hardware::FakeBackend>();
        HardwareAccess access(std::move(made), file);
        access.setPermitted({QStringLiteral("com.example.deck")});
        CHECK(access.grantsOf(QStringLiteral("com.example.deck")).empty());
        const std::optional<gs::app::StateFileProblem> problem = gs::app::firstStateFileProblem();
        REQUIRE(problem.has_value());
        CHECK(problem->kind == gs::app::StateFileKind::HardwareGrants);
        CHECK(problem->problem == gs::app::SaveProblem::Unreadable);
    }
    CHECK(gs::ext::test::readFile(file) == broken);
    CHECK_FALSE(kept.empty());
}
