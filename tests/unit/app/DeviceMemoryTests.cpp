#include "DeviceMemory.h"

#include <doctest/doctest.h>

#include <QString>
#include <QStringList>

#include <vector>

using gs::app::autoConnectTarget;
using gs::app::ForgottenPhone;
using gs::app::ForgottenPhones;
using gs::app::KnownPhone;

namespace {

const QString kPixel = QStringLiteral("R58M123ABC");
const QString kMate = QStringLiteral("10.0.0.7:5555");

}

TEST_CASE("R12: the phone used last is connected at startup only when it is online and its settings say so")
{
    const std::vector<KnownPhone> phones{{.serial = kPixel, .deviceId = kPixel, .ready = true},
                                         {.serial = kMate, .deviceId = QStringLiteral("MateId"), .ready = false}};
    CHECK_FALSE(autoConnectTarget(QString(), phones).has_value());
    CHECK(autoConnectTarget(kPixel, phones) == std::optional<QString>(kPixel));
    CHECK(autoConnectTarget(QStringLiteral("MateId"), phones) == std::nullopt);
    CHECK_FALSE(autoConnectTarget(QStringLiteral("someone else"), phones).has_value());

    const std::vector<KnownPhone> offline{{.serial = kPixel, .deviceId = kPixel, .ready = false}};
    CHECK_FALSE(autoConnectTarget(kPixel, offline).has_value());
    CHECK_FALSE(autoConnectTarget(kPixel, {}).has_value());

    const std::vector<KnownPhone> named{{.serial = kMate, .deviceId = QStringLiteral("MateId"), .ready = true}};
    CHECK(autoConnectTarget(QStringLiteral("MateId"), named) == std::optional<QString>(kMate));
}

TEST_CASE("R12: a batch that puts one profile on several phones reports each phone's own result")
{
    const std::vector<gs::app::ProfileTarget> phones{{.serial = kPixel, .name = QStringLiteral("Pixel")},
                                                     {.serial = kMate, .name = QStringLiteral("Mate")},
                                                     {.serial = QStringLiteral("gone"), .name = QStringLiteral("Old")}};
    const QString missing = QStringLiteral("no longer in the list");
    const QString unknown = QStringLiteral("not in the list");

    const std::vector<gs::app::ProfileApplyStep> steps =
        gs::app::planProfileApply({kPixel, kPixel, QString(), kMate, QStringLiteral("stray")}, phones, missing, unknown);
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].serial == kPixel);
    CHECK(steps[0].name == QStringLiteral("Pixel"));
    CHECK(steps[0].problem.isEmpty());
    CHECK(steps[1].serial == kMate);
    CHECK(steps[1].problem.isEmpty());
    CHECK(steps[2].serial == QStringLiteral("stray"));
    CHECK(steps[2].name == QStringLiteral("stray"));
    CHECK(steps[2].problem == missing);

    const std::vector<gs::app::ProfileTarget> offline{{.serial = kPixel, .name = QStringLiteral("Pixel"), .inList = false}};
    const std::vector<gs::app::ProfileApplyStep> told =
        gs::app::planProfileApply({kPixel}, offline, missing, unknown);
    REQUIRE(told.size() == 1);
    CHECK(told[0].problem == unknown);
    CHECK(gs::app::planProfileApply({}, phones, missing, unknown).empty());
}

TEST_CASE("R12: a forgotten phone hands back everything it had, and its token works once")
{
    ForgottenPhones forgotten;
    ForgottenPhone phone{.deviceId = kPixel};
    phone.keys = {kPixel, QStringLiteral("RF8M123ABC")};
    phone.records.insert_or_assign(kPixel, gs::app::settings::DeviceSettings{.profile = "shooter"});
    phone.recentAddress = kMate;
    phone.recent = gs::app::settings::RecentConnection{.name = "Pad Air", .lastUsed = 42};

    const QString token = forgotten.add(phone);
    CHECK_FALSE(token.isEmpty());
    CHECK(forgotten.size() == 1);

    const std::optional<ForgottenPhone> back = forgotten.take(token);
    REQUIRE(back.has_value());
    CHECK(back->deviceId == kPixel);
    CHECK(back->keys == QStringList{kPixel, QStringLiteral("RF8M123ABC")});
    REQUIRE(back->records.contains(kPixel));
    CHECK(back->records.at(kPixel).profile == "shooter");
    REQUIRE(back->recent.has_value());
    CHECK(back->recent->name == "Pad Air");
    CHECK(back->recent->lastUsed == 42);
    CHECK_FALSE(back->empty());
    CHECK(forgotten.size() == 0);
    CHECK_FALSE(forgotten.take(token).has_value());
    CHECK_FALSE(forgotten.take(QStringLiteral("forget-999")).has_value());
}

TEST_CASE("R12: forgetting a phone keeps whether it was the last one, and a record with nothing in it says so")
{
    ForgottenPhone empty;
    CHECK(empty.empty());

    ForgottenPhone phone{.deviceId = kPixel};
    CHECK(phone.empty());
    phone.wasLastPhone = kPixel;
    CHECK_FALSE(phone.empty());

    ForgottenPhone named;
    named.recentAddress = kMate;
    named.recent = gs::app::settings::RecentConnection{.name = "Pad Air", .lastUsed = 7};
    CHECK_FALSE(named.empty());

    ForgottenPhones forgotten;
    const QString token = forgotten.add(named);
    const std::optional<ForgottenPhone> back = forgotten.take(token);
    REQUIRE(back.has_value());
    CHECK(back->recentAddress == kMate);
    REQUIRE(back->recent.has_value());
    CHECK(back->recent->lastUsed == 7);
    CHECK(back->wasLastPhone.isEmpty());
}

TEST_CASE("R12: a remembered profile is put back until the session applies one, and a mirroring card never borrows it")
{
    const QString remembered = QStringLiteral("aa");

    CHECK(gs::app::profileToRestore(QString(), remembered, true) == remembered);
    CHECK(gs::app::profileToRestore(QStringLiteral("shooter"), remembered, true).isEmpty());
    CHECK(gs::app::profileToRestore(QString(), remembered, false).isEmpty());
    CHECK(gs::app::profileToRestore(QString(), QString(), true).isEmpty());

    CHECK(gs::app::profileShown(QStringLiteral("aa"), remembered, true) == remembered);
    CHECK(gs::app::profileShown(QStringLiteral("shooter"), remembered, true) == QStringLiteral("shooter"));
    CHECK(gs::app::profileShown(QString(), remembered, true).isEmpty());
    CHECK(gs::app::profileShown(QString(), remembered, false) == remembered);
}

TEST_CASE("R12: the undo of a forgotten phone gives a new token each time and keeps the newest")
{
    ForgottenPhones forgotten;
    QStringList tokens;
    for (std::size_t i = 0; i < ForgottenPhones::kMaxKept + 2; ++i) {
        const int number = static_cast<int>(i);
        ForgottenPhone phone{.deviceId = QStringLiteral("id-%1").arg(number)};
        phone.keys = {QStringLiteral("key-%1").arg(number)};
        tokens.append(forgotten.add(phone));
    }
    CHECK(forgotten.size() == ForgottenPhones::kMaxKept);
    CHECK_FALSE(forgotten.take(tokens.front()).has_value());
    CHECK(forgotten.take(tokens.back()).has_value());
    CHECK(tokens.back() != tokens.at(tokens.size() - 2));
}