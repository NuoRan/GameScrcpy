#include "DraftDiff.h"

#include <gs/bp/Asset.h>
#include <gs/bp/Context.h>
#include <gs/input/Profile.h>

#include <doctest/doctest.h>

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <optional>
#include <string>
#include <vector>

using gs::app::DraftChange;
using gs::app::DraftGraphChanges;
using gs::app::DraftLine;
using gs::app::draftChangeName;
using gs::app::draftControlChanges;
using gs::app::draftDiffList;
using gs::app::draftLinesOf;
using gs::app::draftNodeSignature;
using gs::app::DraftTextDiff;
using gs::app::draftTextDiff;

namespace {

namespace bp = gs::bp;

QString changeOf(const gs::input::Profile& live, const gs::input::Profile& draft, const QString& id)
{
    return draftControlChanges(live, draft).value(id);
}

gs::input::Profile profileOf(const char* json)
{
    gs::input::LoadResult loaded = gs::input::loadProfile(json);
    REQUIRE(loaded.ok());
    return loaded.profile;
}

bp::Asset assetOf(const char* json)
{
    bp::ReadResult read = bp::readAsset(json);
    REQUIRE(read.asset.has_value());
    return *read.asset;
}

const char* const kLive = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":"the wait"}],
 "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json";

const char* const kWithExtra = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":"the wait"},
 {"id":"n3","type":"flow.stop","x":300,"y":200,"data":{},"values":{},"comment":""}],
 "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json";

const char* const kSwapped = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n3","type":"flow.stop","x":300,"y":60,"data":{},"values":{},"comment":""}],
 "wires":[{"from":["n1","then"],"to":["n3","exec"]}],"comments":[]}]})json";

const char* const kNewDuration = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":800},"comment":"the wait"}],
 "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json";

const char* const kMoved = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":400,"y":360,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":900,"y":700,"data":{},"values":{"duration":500},"comment":"the wait"}],
 "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json";

const char* const kWired = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":"the wait"}],
 "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]}]})json";

const char* const kUnwired = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":"the wait"}],
 "wires":[],"comments":[]}]})json";

const char* const kSecondPage = R"json({"format":"gamescrcpy.blueprint","version":1,"kind":"profile","graphs":[
{"id":"g1","kind":"event","name":"Event Graph","nodes":[
 {"id":"n1","type":"event.load","x":40,"y":60,"data":{},"values":{},"comment":""},
 {"id":"n2","type":"flow.delay","x":300,"y":60,"data":{},"values":{"duration":500},"comment":"the wait"}],
 "wires":[{"from":["n1","then"],"to":["n2","exec"]}],"comments":[]},
{"id":"g2","kind":"function","name":"Combo","public":true,"pure":false,"category":"","description":"",
 "inputs":[],"outputs":[],"locals":[],
 "nodes":[{"id":"n9","type":"function.entry","x":40,"y":60,"data":{},"values":{},"comment":""}],
 "wires":[],"comments":[]}]})json";

std::vector<DraftLine::Kind> kindsOf(const DraftTextDiff& diff)
{
    std::vector<DraftLine::Kind> kinds;
    for (const gs::app::DraftHunk& hunk : diff.hunks) {
        for (const DraftLine& line : hunk.lines) {
            kinds.push_back(line.kind);
        }
    }
    return kinds;
}

}

TEST_CASE("draft text diff: a changed line is one removed and one added, with the lines around it")
{
    const DraftTextDiff diff = draftTextDiff(QStringLiteral("a\nb\nc\nd\ne\n"), QStringLiteral("a\nb\nX\nd\ne\n"));
    CHECK(diff.added == 1);
    CHECK(diff.removed == 1);
    CHECK(diff.leftOut == 0);
    REQUIRE(diff.hunks.size() == 1);
    CHECK(diff.hunks.front().beforeStart == 1);
    CHECK(diff.hunks.front().beforeCount == 5);
    CHECK(diff.hunks.front().afterStart == 1);
    CHECK(diff.hunks.front().afterCount == 5);
    const std::vector<DraftLine::Kind> kinds = kindsOf(diff);
    const std::vector<DraftLine::Kind> wanted{DraftLine::Kind::Context, DraftLine::Kind::Context,
                                              DraftLine::Kind::Removed, DraftLine::Kind::Added,
                                              DraftLine::Kind::Context, DraftLine::Kind::Context};
    CHECK(kinds == wanted);
    REQUIRE(diff.hunks.front().lines.size() == 6);
    CHECK(diff.hunks.front().lines[2].text == QStringLiteral("c"));
    CHECK(diff.hunks.front().lines[3].text == QStringLiteral("X"));
}

TEST_CASE("draft text diff: inserted lines at the end keep the lines before them as context")
{
    const DraftTextDiff diff = draftTextDiff(QStringLiteral("a\nb\nc\nd\n"), QStringLiteral("a\nb\nc\nd\ne\n"));
    CHECK(diff.added == 1);
    CHECK(diff.removed == 0);
    REQUIRE(diff.hunks.size() == 1);
    CHECK(diff.hunks.front().beforeCount == 3);
    CHECK(diff.hunks.front().afterCount == 4);
    const std::vector<DraftLine::Kind> kinds = kindsOf(diff);
    REQUIRE(kinds.size() == 4);
    CHECK(kinds.back() == DraftLine::Kind::Added);
}

TEST_CASE("draft text diff: a new file, a removed file and empty files")
{
    const DraftTextDiff fresh = draftTextDiff(std::nullopt, QStringLiteral("one\ntwo\n"));
    CHECK(fresh.added == 2);
    CHECK(fresh.removed == 0);
    REQUIRE(fresh.hunks.size() == 1);
    CHECK(fresh.hunks.front().beforeCount == 0);
    CHECK(fresh.hunks.front().afterStart == 1);

    const DraftTextDiff gone = draftTextDiff(QStringLiteral("one\ntwo\n"), std::nullopt);
    CHECK(gone.added == 0);
    CHECK(gone.removed == 2);
    REQUIRE(gone.hunks.size() == 1);
    CHECK(gone.hunks.front().afterCount == 0);

    CHECK(draftTextDiff(std::nullopt, std::nullopt).empty());
    CHECK(draftTextDiff(std::nullopt, QString()).empty());
    CHECK(draftTextDiff(QString(), QString()).empty());
    CHECK(draftTextDiff(QStringLiteral("a\n"), QStringLiteral("a\n")).empty());
}

TEST_CASE("draft text diff: CRLF and a missing final newline are not changes")
{
    CHECK(draftTextDiff(QStringLiteral("a\r\nb\r\n"), QStringLiteral("a\nb")).empty());
    CHECK(draftLinesOf(QStringLiteral("a\r\nb\r\n")) == QStringList{QStringLiteral("a"), QStringLiteral("b")});
    CHECK(draftLinesOf(QString()) == QStringList{});
}

TEST_CASE("draft text diff: two changes far apart make two hunks")
{
    QString before;
    QString after;
    for (int line = 1; line <= 20; ++line) {
        before += QStringLiteral("line %1\n").arg(line);
        after += line == 2 || line == 18 ? QStringLiteral("line %1 changed\n").arg(line)
                                        : QStringLiteral("line %1\n").arg(line);
    }
    const DraftTextDiff diff = draftTextDiff(before, after);
    CHECK(diff.added == 2);
    CHECK(diff.removed == 2);
    CHECK(diff.hunks.size() == 2);
}

TEST_CASE("draft text diff: a long change stops at the cap and says how many lines are left")
{
    QString before;
    QString after;
    for (int line = 0; line < 400; ++line) {
        before += QStringLiteral("old %1\n").arg(line);
        after += QStringLiteral("new %1\n").arg(line);
    }
    const DraftTextDiff diff = draftTextDiff(before, after, gs::app::kDraftDiffContext, 300);
    CHECK(diff.added == 400);
    CHECK(diff.removed == 400);
    CHECK(diff.leftOut > 0);
    const QVariantList rows = draftDiffList(diff);
    REQUIRE_FALSE(rows.isEmpty());
    CHECK(rows.front().toMap().value(QStringLiteral("kind")).toString() == u"header");
    CHECK(rows.back().toMap().value(QStringLiteral("kind")).toString() == u"note");
    CHECK(rows.back().toMap().value(QStringLiteral("text")).toString().startsWith(QStringLiteral("… ")));
    CHECK(rows.size() < 305);
}

TEST_CASE("draft text diff: a list for the card names every row and marks added and removed lines")
{
    const DraftTextDiff diff = draftTextDiff(QStringLiteral("a\nb\n"), QStringLiteral("a\nc\n"));
    const QVariantList rows = draftDiffList(diff);
    REQUIRE(rows.size() == 4);
    CHECK(rows.at(0).toMap().value(QStringLiteral("kind")).toString() == u"header");
    CHECK(rows.at(0).toMap().value(QStringLiteral("text")).toString() == u"@@ -1,2 +1,2 @@");
    CHECK(rows.at(1).toMap().value(QStringLiteral("kind")).toString() == u"context");
    CHECK(rows.at(2).toMap().value(QStringLiteral("kind")).toString() == u"removed");
    CHECK(rows.at(2).toMap().value(QStringLiteral("text")).toString() == u"b");
    CHECK(rows.at(3).toMap().value(QStringLiteral("kind")).toString() == u"added");
    CHECK(rows.at(3).toMap().value(QStringLiteral("text")).toString() == u"c");
}

TEST_CASE("draft component diff: keys are compared by id, so a moved or renamed key is only changed")
{
    const gs::input::Profile live = profileOf(
        R"({"format":"gamescrcpy.profile","version":3,"controls":[
        {"id":"jump","name":"Jump","type":"hold","anchor":"bottomRight","offset":[-0.2,-0.3],"inputs":{"press":"Space"}},
        {"id":"aim","name":"Aim","type":"hold","anchor":"topRight","offset":[-0.1,0.2],"inputs":{"press":"Mouse.Right"}}]})");
    const gs::input::Profile draft = profileOf(
        R"({"format":"gamescrcpy.profile","version":3,"controls":[
        {"id":"jump","name":"Jump!","type":"hold","anchor":"bottomRight","offset":[-0.2,-0.3],"inputs":{"press":"Space"}},
        {"id":"fire","name":"Fire","type":"tap","anchor":"bottomLeft","offset":[0.3,-0.2],"inputs":{"press":"Mouse.Left"}}]})");
    CHECK(changeOf(live, draft, QStringLiteral("jump")) == u"changed");
    CHECK(changeOf(live, draft, QStringLiteral("aim")) == u"removed");
    CHECK(changeOf(live, draft, QStringLiteral("fire")) == u"added");
    CHECK(draftControlChanges(live, draft).size() == 3);
    CHECK(draftChangeName(DraftChange::None).isEmpty());
}

TEST_CASE("draft component diff: the same profile has no marks, and an empty profile marks every key")
{
    const gs::input::Profile live = profileOf(
        R"({"format":"gamescrcpy.profile","version":3,"controls":[
        {"id":"jump","name":"Jump","type":"hold","anchor":"bottomRight","offset":[-0.2,-0.3],"inputs":{"press":"Space"}}]})");
    CHECK(draftControlChanges(live, live).isEmpty());
    const QHash<QString, QString> marks = draftControlChanges(live, gs::input::Profile{});
    CHECK(marks.size() == 1);
    CHECK(marks.value(QStringLiteral("jump")) == u"removed");
}

TEST_CASE("R10 draft blueprint diff: a block the draft adds is marked and the same file has no marks")
{
    const bp::Asset live = assetOf(kLive);
    const bp::Context context;
    CHECK(gs::app::draftGraphChanges(live, live, "g1", context).empty());
    CHECK(gs::app::draftGraphChanges(live, live, "nowhere", context).empty());

    const DraftGraphChanges changes = gs::app::draftGraphChanges(live, assetOf(kWithExtra), "g1", context);
    CHECK(changes.marks.value(QStringLiteral("n3")) == u"added");
    CHECK(changes.marks.value(QStringLiteral("n1")).isEmpty());
    CHECK(changes.marks.value(QStringLiteral("n2")).isEmpty());
    CHECK(changes.added == 1);
    CHECK(changes.changed == 0);
    CHECK(changes.removedCount == 0);
    CHECK(changes.removed.isEmpty());
}

TEST_CASE("R10 draft blueprint diff: a page the live file does not have is all added, and the other way round all removed")
{
    const DraftGraphChanges added = gs::app::draftGraphChanges(assetOf(kLive), assetOf(kSecondPage), "g2",
                                                              bp::Context{});
    CHECK(added.marks.value(QStringLiteral("n9")) == u"added");
    CHECK(added.added == 1);
    CHECK(added.removedCount == 0);

    const DraftGraphChanges removed = gs::app::draftGraphChanges(assetOf(kSecondPage), assetOf(kLive), "g2",
                                                                bp::Context{});
    CHECK(removed.added == 0);
    CHECK(removed.removedCount == 1);
    REQUIRE(removed.removed.size() == 1);
    CHECK(removed.removed.front().toMap().value(QStringLiteral("key")).toString() == u"n9");
    CHECK(removed.marks.isEmpty());
}

TEST_CASE("R10 draft blueprint diff: a block the draft removes is listed with its title, and the block that fed it changes")
{
    const DraftGraphChanges changes = gs::app::draftGraphChanges(assetOf(kLive), assetOf(kSwapped), "g1", bp::Context{});
    CHECK(changes.marks.value(QStringLiteral("n3")) == u"added");
    CHECK(changes.marks.value(QStringLiteral("n1")) == u"changed");
    CHECK(changes.added == 1);
    CHECK(changes.changed == 1);
    REQUIRE(changes.removedCount == 1);
    REQUIRE(changes.removed.size() == 1);
    const QVariantMap removed = changes.removed.front().toMap();
    CHECK(removed.value(QStringLiteral("key")).toString() == u"n2");
    CHECK(removed.value(QStringLiteral("title")).toString() == u"Delay");
    CHECK(removed.value(QStringLiteral("kind")).toString() == u"flow");
    CHECK(removed.value(QStringLiteral("note")).toString() == u"the wait");
}

TEST_CASE("R10 draft blueprint diff: a changed value is a change, a block that only moved is not")
{
    const bp::Asset live = assetOf(kLive);
    const DraftGraphChanges changed = gs::app::draftGraphChanges(live, assetOf(kNewDuration), "g1", bp::Context{});
    CHECK(changed.marks.value(QStringLiteral("n2")) == u"changed");
    CHECK(changed.marks.value(QStringLiteral("n1")).isEmpty());
    CHECK(changed.changed == 1);
    CHECK(changed.added == 0);
    CHECK(changed.removedCount == 0);

    const DraftGraphChanges moved = gs::app::draftGraphChanges(live, assetOf(kMoved), "g1", bp::Context{});
    CHECK(moved.empty());

    const bp::Asset movedAsset = assetOf(kMoved);
    const bp::Asset changedAsset = assetOf(kNewDuration);
    const bp::Graph* graph = bp::findGraph(live, "g1");
    const bp::Graph* movedGraph = bp::findGraph(movedAsset, "g1");
    const bp::Graph* changedGraph = bp::findGraph(changedAsset, "g1");
    REQUIRE(graph != nullptr);
    REQUIRE(movedGraph != nullptr);
    REQUIRE(changedGraph != nullptr);
    const bp::Node* node = bp::findNode(*graph, "n2");
    const bp::Node* movedNode = bp::findNode(*movedGraph, "n2");
    const bp::Node* changedNode = bp::findNode(*changedGraph, "n2");
    REQUIRE(node != nullptr);
    REQUIRE(movedNode != nullptr);
    REQUIRE(changedNode != nullptr);
    CHECK(draftNodeSignature(*graph, *node) == draftNodeSignature(*movedGraph, *movedNode));
    CHECK(draftNodeSignature(*graph, *node) != draftNodeSignature(*changedGraph, *changedNode));
}

TEST_CASE("R10 draft blueprint diff: a new wire changes both of the blocks it joins")
{
    const DraftGraphChanges changes = gs::app::draftGraphChanges(assetOf(kUnwired), assetOf(kWired), "g1",
                                                                bp::Context{});
    CHECK(changes.marks.value(QStringLiteral("n1")) == u"changed");
    CHECK(changes.marks.value(QStringLiteral("n2")) == u"changed");
    CHECK(changes.changed == 2);
    CHECK(changes.added == 0);
    CHECK(changes.removedCount == 0);
}
