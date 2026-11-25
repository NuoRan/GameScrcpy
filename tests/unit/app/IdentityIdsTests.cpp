#include "DeviceIdentity.h"
#include "IdSpaces.h"

#include <doctest/doctest.h>

#include <QString>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

using gs::app::BulkEntry;
using gs::app::BulkIds;
using gs::app::BulkKind;
using gs::app::deviceIdFor;
using gs::app::DeviceRef;
using gs::app::RowSource;
using gs::app::rowSourceName;
using gs::app::settingsSerialOf;
using gs::app::ShownEntry;
using gs::app::ShownIds;
using gs::app::ShownKind;

namespace settings = gs::app::settings;

TEST_CASE("R12: an AOA row's identity comes from its USB serial field, not from cutting the row's key")
{
    settings::DeviceMap devices;
    devices["ab3f31256ae3d44c"].usbSerial = "R58N123ABC";

    DeviceRef aoa;
    aoa.source = RowSource::Aoa;
    aoa.serial = QStringLiteral("aoa-R58N123ABC");
    aoa.usbSerial = QStringLiteral("R58N123ABC");
    CHECK(settingsSerialOf(aoa) == QStringLiteral("R58N123ABC"));
    CHECK(deviceIdFor(devices, aoa, {}) == QStringLiteral("ab3f31256ae3d44c"));

    DeviceRef adb;
    adb.source = RowSource::Adb;
    adb.serial = QStringLiteral("R58N123ABC");
    CHECK(settingsSerialOf(adb) == QStringLiteral("R58N123ABC"));
    CHECK(deviceIdFor(devices, adb, {}) == QStringLiteral("ab3f31256ae3d44c"));

    std::map<QString, QString> known;
    known.insert_or_assign(QStringLiteral("aoa-R58N123ABC"), QStringLiteral("known-id"));
    CHECK(deviceIdFor(devices, aoa, known) == QStringLiteral("known-id"));

    DeviceRef unknown;
    unknown.serial = QStringLiteral("R58N999ZZZ");
    CHECK(deviceIdFor(devices, unknown, {}) == QStringLiteral("R58N999ZZZ"));
}

TEST_CASE("R12: a row's source names itself")
{
    CHECK(rowSourceName(RowSource::Adb) == QStringLiteral("adb"));
    CHECK(rowSourceName(RowSource::Aoa) == QStringLiteral("aoa"));
    CHECK(rowSourceName(RowSource::Capture) == QStringLiteral("capture"));
    CHECK(rowSourceName(RowSource::Provided) == QStringLiteral("touch-box"));
    CHECK(rowSourceName(RowSource::Transported) == QStringLiteral("transport"));
    CHECK(rowSourceName(RowSource::Demo) == QStringLiteral("demo"));
    CHECK(rowSourceName(RowSource::AppDisplay) == QStringLiteral("app-display"));
}

TEST_CASE("R12: a read ask answered while a task prompt waits does not take the task's answer")
{
    ShownIds shown;
    const quint64 ask = shown.add(ShownEntry{.kind = ShownKind::ReadAsk, .owner = 0, .serial = QStringLiteral("A")});
    const quint64 prompt = shown.add(ShownEntry{.kind = ShownKind::TaskPrompt,
                                                .owner = 3,
                                                .serial = QStringLiteral("A"),
                                                .request = 9});
    CHECK(ask != prompt);
    REQUIRE(shown.find(ask).has_value());
    CHECK(shown.find(ask)->kind == ShownKind::ReadAsk);
    REQUIRE(shown.find(prompt).has_value());
    CHECK(shown.find(prompt)->kind == ShownKind::TaskPrompt);
    CHECK(shown.find(prompt)->request == 9);
    CHECK_FALSE(shown.find(prompt + 1).has_value());

    const std::optional<ShownEntry> taken = shown.take(prompt);
    REQUIRE(taken.has_value());
    CHECK(taken->owner == 3);
    CHECK_FALSE(shown.find(prompt).has_value());
    CHECK(shown.find(ask).has_value());
}

TEST_CASE("R12: a task's prompt keeps its own number even when a previous run had the same request number")
{
    ShownIds shown;
    const quint64 first = shown.add(ShownEntry{.kind = ShownKind::TaskPrompt, .owner = 1, .request = 4});
    const quint64 second = shown.add(ShownEntry{.kind = ShownKind::TaskPrompt, .owner = 2, .request = 4});
    CHECK(first != second);
    REQUIRE(shown.find(first).has_value());
    CHECK(shown.find(first)->owner == 1);
    REQUIRE(shown.find(second).has_value());
    CHECK(shown.find(second)->owner == 2);

    const std::optional<quint64> ofFirst = shown.shownFor(ShownKind::TaskPrompt, 1, 4);
    REQUIRE(ofFirst.has_value());
    CHECK(*ofFirst == first);
    const std::optional<quint64> ofSecond = shown.shownFor(ShownKind::TaskPrompt, 2, 4);
    REQUIRE(ofSecond.has_value());
    CHECK(*ofSecond == second);
    CHECK_FALSE(shown.shownFor(ShownKind::TaskPrompt, 3, 4).has_value());
}

TEST_CASE("R12: dropping a task's prompts leaves the other kinds of shown ids alone")
{
    ShownIds shown;
    const quint64 logic = shown.add(ShownEntry{.kind = ShownKind::LogicPrompt, .owner = 0, .request = 1});
    const quint64 taskPrompt = shown.add(ShownEntry{.kind = ShownKind::TaskPrompt, .owner = 5, .request = 2});
    const quint64 taskDrawing = shown.add(ShownEntry{.kind = ShownKind::TaskDrawing, .owner = 5, .request = 3});
    const quint64 otherTask = shown.add(ShownEntry{.kind = ShownKind::TaskPrompt, .owner = 6, .request = 4});
    const std::vector<quint64> dropped = shown.drop(ShownKind::TaskPrompt, 5);
    CHECK(dropped == std::vector<quint64>{taskPrompt});
    CHECK(shown.find(logic).has_value());
    CHECK_FALSE(shown.find(taskPrompt).has_value());
    CHECK(shown.find(taskDrawing).has_value());
    CHECK(shown.find(otherTask).has_value());
}

TEST_CASE("R12: two phones asking a logic prompt with the same request number keep their own shown ids")
{
    ShownIds shown;
    const quint64 onA = shown.known(ShownKind::LogicPrompt, QStringLiteral("A"), 1);
    const quint64 onB = shown.known(ShownKind::LogicPrompt, QStringLiteral("B"), 1);
    CHECK(onA != onB);
    CHECK(shown.known(ShownKind::LogicPrompt, QStringLiteral("A"), 1) == onA);
    CHECK(shown.known(ShownKind::LogicPrompt, QStringLiteral("B"), 1) == onB);
    REQUIRE(shown.find(onA).has_value());
    CHECK(shown.find(onA)->serial == QStringLiteral("A"));
    REQUIRE(shown.find(onB).has_value());
    CHECK(shown.find(onB)->serial == QStringLiteral("B"));
    const std::optional<quint64> again = shown.shownOn(ShownKind::LogicPrompt, QStringLiteral("A"), 1);
    REQUIRE(again.has_value());
    CHECK(*again == onA);
}

TEST_CASE("R12: a screenshot request and an app list request get different numbers, and a failure finds its own kind")
{
    BulkIds bulk;
    const std::uint32_t shot = bulk.reserve();
    bulk.record(shot, BulkEntry{.kind = BulkKind::Screenshot, .serial = QStringLiteral("A")});
    const std::uint32_t list = bulk.reserve();
    bulk.record(list, BulkEntry{.kind = BulkKind::AppList, .serial = QStringLiteral("A")});
    const std::uint32_t icon = bulk.reserve();
    bulk.record(icon, BulkEntry{.kind = BulkKind::AppIcon, .serial = QStringLiteral("A")});
    CHECK(shot != list);
    CHECK(list != icon);
    CHECK(shot != icon);
    REQUIRE(bulk.find(shot).has_value());
    CHECK(bulk.find(shot)->kind == BulkKind::Screenshot);
    REQUIRE(bulk.find(list).has_value());
    CHECK(bulk.find(list)->kind == BulkKind::AppList);
    REQUIRE(bulk.find(icon).has_value());
    CHECK(bulk.find(icon)->kind == BulkKind::AppIcon);

    const std::optional<BulkEntry> failed = bulk.take(shot);
    REQUIRE(failed.has_value());
    CHECK(failed->kind == BulkKind::Screenshot);
    CHECK_FALSE(bulk.find(shot).has_value());
    CHECK(bulk.find(list).has_value());
}

TEST_CASE("R12: the bulk requests of a phone that went away end with it, and the others stay")
{
    BulkIds bulk;
    const std::uint32_t shotA = bulk.reserve();
    bulk.record(shotA, BulkEntry{.kind = BulkKind::Screenshot, .serial = QStringLiteral("A")});
    const std::uint32_t iconA = bulk.reserve();
    bulk.record(iconA, BulkEntry{.kind = BulkKind::AppIcon, .serial = QStringLiteral("A")});
    const std::uint32_t shotB = bulk.reserve();
    bulk.record(shotB, BulkEntry{.kind = BulkKind::Screenshot, .serial = QStringLiteral("B")});
    bulk.forget(QStringLiteral("A"));
    CHECK_FALSE(bulk.find(shotA).has_value());
    CHECK_FALSE(bulk.find(iconA).has_value());
    CHECK(bulk.find(shotB).has_value());
    CHECK(bulk.size() == 1);
}

TEST_CASE("R12: forgetting a phone's bulk requests keeps a number another request has only reserved")
{
    BulkIds bulk;
    const std::uint32_t shotA = bulk.reserve();
    bulk.record(shotA, BulkEntry{.kind = BulkKind::Screenshot, .serial = QStringLiteral("A")});
    const std::uint32_t pending = bulk.reserve();
    bulk.forget(QStringLiteral("A"));
    CHECK_FALSE(bulk.find(shotA).has_value());
    REQUIRE(bulk.find(pending).has_value());
    CHECK(bulk.find(pending)->kind == BulkKind::Reserved);
}

TEST_CASE("R12: a reserved number that a request does not use is freed again")
{
    BulkIds bulk;
    const std::uint32_t unused = bulk.reserve();
    CHECK(bulk.find(unused).has_value());
    CHECK(bulk.find(unused)->kind == BulkKind::Reserved);
    bulk.release(unused);
    CHECK_FALSE(bulk.find(unused).has_value());
    const std::uint32_t next = bulk.reserve();
    CHECK(next != unused);
}