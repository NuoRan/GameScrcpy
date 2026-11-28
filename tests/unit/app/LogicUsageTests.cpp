#include "LogicUsage.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QVariantMap>

#include <doctest/doctest.h>

#include <chrono>
#include <functional>
#include <memory>
#include <vector>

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
    std::vector<char*> m_argv{const_cast<char*>("gs_app_tests"), nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

void write(const QString& path, const char* text)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(text);
}

bool spinUntil(const std::function<bool()>& done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!done() && std::chrono::steady_clock::now() < deadline) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    QCoreApplication::processEvents();
    return done();
}

}

TEST_CASE("R12: the usage index of a profile lists the blocks that call a code function")
{
    const Application app;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.filePath(QStringLiteral("library.ts")), "export function aimAssist() {}\n");
    write(dir.filePath(QStringLiteral("logic.gsbp")), R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.library", "x": 40, "y": 40,
          "data": { "file": "library.ts", "name": "aimAssist" } }
    ], "wires": [] }
  ]
})json");

    gs::app::LogicUsage usage(dir.path());
    usage.setTexts([] { return QVariantMap(); });
    usage.setCurrentFile(dir.filePath(QStringLiteral("logic.gsbp")));
    usage.refresh();
    REQUIRE(spinUntil([&usage] { return usage.ready(); }));
    CHECK(usage.indexedFiles() == 2);

    const QString key = usage.codeKey(QStringLiteral("library.ts"), QStringLiteral("aimAssist"));
    CHECK_FALSE(key.isEmpty());
    usage.find(key);
    CHECK(usage.count() == 1);
    CHECK(usage.fileCount() == 1);
    const QAbstractItemModel* rows = usage.rows();
    REQUIRE(rows->rowCount() == 1);
    const QModelIndex row = rows->index(0, 0);
    CHECK(rows->data(row, gs::app::UsageRowsModel::FileRole).toString() == QStringLiteral("logic.gsbp"));
    CHECK(rows->data(row, gs::app::UsageRowsModel::NodeRole).toString() == QStringLiteral("n1"));
    CHECK(rows->data(row, gs::app::UsageRowsModel::PageRole).toString() == QStringLiteral("g1"));
    CHECK(rows->data(row, gs::app::UsageRowsModel::HereRole).toBool());

    const QVariantList exports = usage.exportsIn(QStringLiteral("library.ts"));
    REQUIRE(exports.size() == 1);
    CHECK(exports[0].toMap().value(QStringLiteral("name")).toString() == QStringLiteral("aimAssist"));
}

TEST_CASE("R12: the usage index answers a structure key of the file it is defined in")
{
    const Application app;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.filePath(QStringLiteral("logic.gsbp")), R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "variables": [ { "id": "v1", "name": "target", "type": "struct:t1" } ],
  "structs": [ { "id": "t1", "name": "Target", "fields": [] } ],
  "graphs": []
})json");

    gs::app::LogicUsage usage(dir.path());
    usage.refresh();
    REQUIRE(spinUntil([&usage] { return usage.ready(); }));
    usage.find(usage.typeKey(QStringLiteral("logic.gsbp"), QStringLiteral("struct:t1")));
    CHECK(usage.count() == 1);
    const QModelIndex row = usage.rows()->index(0, 0);
    CHECK(usage.rows()->data(row, gs::app::UsageRowsModel::TitleRole).toString() == QStringLiteral("target"));
}

TEST_CASE("R12: a region two blocks capture is counted twice, and a region nothing uses is counted zero")
{
    const Application app;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.filePath(QStringLiteral("res/resources.json")), R"json({
  "format": "gamescrcpy.resources",
  "version": 1,
  "regions": [ { "name": "bag", "x": 0, "y": 0, "width": 1, "height": 1 },
               { "name": "map", "x": 0, "y": 0, "width": 1, "height": 1 } ]
})json");
    write(dir.filePath(QStringLiteral("logic.gsbp")), R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [
    { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 40, "data": { "member": "vision.capture" },
          "values": { "region": "bag" } },
        { "id": "n2", "type": "call.api", "x": 240, "y": 40, "data": { "member": "vision.capture" },
          "values": { "region": "bag" } }
    ], "wires": [] }
  ]
})json");

    gs::app::LogicUsage usage(dir.path());
    usage.refresh();
    REQUIRE(spinUntil([&usage] { return usage.ready(); }));

    const QString bag = usage.resourceKey(QStringLiteral("region"), QStringLiteral("bag"));
    usage.find(bag);
    CHECK(usage.key() == bag);
    CHECK(usage.count() == 2);
    CHECK(usage.fileCount() == 1);
    CHECK(usage.rows()->rowCount() == 2);

    usage.find(usage.resourceKey(QStringLiteral("region"), QStringLiteral("map")));
    CHECK(usage.count() == 0);
    CHECK(usage.fileCount() == 0);
    CHECK(usage.rows()->rowCount() == 0);
}

TEST_CASE("R12: a resource used only after the first scan is found without asking for another one")
{
    const Application app;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.filePath(QStringLiteral("res/resources.json")), R"json({
  "format": "gamescrcpy.resources",
  "version": 1,
  "regions": [ { "name": "bag", "x": 0, "y": 0, "width": 1, "height": 1 } ]
})json");
    write(dir.filePath(QStringLiteral("logic.gsbp")), R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [], "wires": [] } ]
})json");

    gs::app::LogicUsage usage(dir.path());
    usage.refresh();
    REQUIRE(spinUntil([&usage] { return usage.ready(); }));
    const QString bag = usage.resourceKey(QStringLiteral("region"), QStringLiteral("bag"));
    usage.find(bag);
    CHECK(usage.count() == 0);

    write(dir.filePath(QStringLiteral("logic.gsbp")), R"json({
  "format": "gamescrcpy.blueprint",
  "version": 2,
  "kind": "profile",
  "graphs": [ { "id": "g1", "kind": "event", "name": "", "nodes": [
        { "id": "n1", "type": "call.api", "x": 40, "y": 40, "data": { "member": "vision.capture" },
          "values": { "region": "bag" } }
  ], "wires": [] } ]
})json");
    usage.refresh();
    REQUIRE(spinUntil([&usage] { return usage.count() == 1; }));
    CHECK(usage.key() == bag);
    CHECK(usage.fileCount() == 1);
}

TEST_CASE("R12: a profile with resources and no logic files is ready after its first scan")
{
    const Application app;
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    write(dir.filePath(QStringLiteral("res/resources.json")), R"json({
  "format": "gamescrcpy.resources",
  "version": 1,
  "regions": [ { "name": "bag", "x": 0, "y": 0, "width": 1, "height": 1 } ]
})json");

    gs::app::LogicUsage usage(dir.path());
    usage.refresh();
    REQUIRE(spinUntil([&usage] { return usage.ready(); }));
    CHECK(usage.indexedFiles() == 0);

    usage.find(usage.resourceKey(QStringLiteral("region"), QStringLiteral("bag")));
    CHECK(usage.count() == 0);
    CHECK(usage.fileCount() == 0);
}
