#include "AiChange.h"
#include "AiDrafts.h"
#include "KeyLabels.h"
#include "McpTestSupport.h"

#include <doctest/doctest.h>

#include <gs/input/InputSource.h>

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

using gs::app::AiDraftFile;
using gs::app::AiDrafts;
using namespace Qt::StringLiterals;

namespace {

const QString kBefore = QStringLiteral(R"({
  "format": "gamescrcpy.profile",
  "version": 3,
  "meta": {"name": "Shooter", "app": "com.example.shooter", "orientation": "landscape", "reference": [1920, 1080]},
  "screen": {"scaleMode": "shortSide", "safeArea": "ignore"},
  "controls": [
    {"id": "fire", "name": "Fire", "type": "tap", "anchor": "center", "offset": [0.2, 0.0],
     "inputs": {"press": "Mouse.Left"}},
    {"id": "crouch", "name": "Crouch", "type": "hold", "anchor": "center", "offset": [-0.2, 0.0],
     "inputs": {"press": "KeyC"}}
  ],
  "vars": []
})");

const QString kAfter = QStringLiteral(R"({
  "format": "gamescrcpy.profile",
  "version": 3,
  "meta": {"name": "Shooter", "app": "com.example.shooter", "orientation": "landscape", "reference": [1920, 1080]},
  "screen": {"scaleMode": "shortSide", "safeArea": "ignore"},
  "controls": [
    {"id": "fire", "name": "Fire", "type": "turbo", "anchor": "center", "offset": [0.2, 0.0],
     "inputs": {"press": "Mouse.Left"}, "rateHz": 12},
    {"id": "crouch", "name": "Crouch", "type": "hold", "anchor": "center", "offset": [-0.2, 0.0],
     "inputs": {"press": "KeyC"}},
    {"id": "jump", "name": "Jump", "type": "tap", "anchor": "center", "offset": [0.0, 0.3],
     "inputs": {"press": "Space"}}
  ],
  "vars": []
})");

const QString kWalk = QStringLiteral(R"({
  "format": "gamescrcpy.profile",
  "version": 3,
  "meta": {"name": "Walk", "app": "com.example.walk", "orientation": "landscape", "reference": [1920, 1080]},
  "screen": {"scaleMode": "shortSide", "safeArea": "ignore"},
  "controls": [
    {"id": "move", "name": "Move", "type": "wasd", "anchor": "center", "offset": [0.0, 0.0], "radius": 0.1,
     "inputs": {"up": "KeyW", "down": "KeyS", "left": "KeyA", "right": "KeyD"}}
  ],
  "vars": []
})");

class PreviewStore final : public gs::app::AiDraftStore
{
public:
    [[nodiscard]] QStringList targets() const override { return {u"profile:shooter"_s}; }

    [[nodiscard]] std::vector<AiDraftFile> diff(const QString&) const override
    {
        return {AiDraftFile{.path = u"profile.json"_s, .state = u"changed"_s, .added = 12, .removed = 3}};
    }

    [[nodiscard]] QString fileDiff(const QString&, const QString& path) const override
    {
        return u"--- a/"_s + path + u"\n+++ b/"_s + path + u'\n';
    }

    bool apply(const QString& target, QString& problem) override
    {
        return apply(target, problem, nullptr);
    }

    void discard(const QString&) override {}

    [[nodiscard]] std::optional<gs::app::AiDraftSnapshot> snapshot(const QString& target) const override
    {
        return gs::app::AiDraftSnapshot{.target = target,
                                        .name = u"Shooter"_s,
                                        .beforeProfile = live,
                                        .afterProfile = after,
                                        .files = diff(target)};
    }

    bool apply(const QString&, QString& problem, gs::app::DraftUndo* undo) override
    {
        if (refuse) {
            problem = u"The disk is full"_s;
            return false;
        }
        live = after;
        ++applied;
        if (undo != nullptr) {
            *undo = gs::app::DraftUndo{.target = u"profile:shooter"_s,
                                       .files = {gs::app::DraftUndoFile{.shown = u"profile.json"_s,
                                                                        .live = {},
                                                                        .before = kBefore.toUtf8(),
                                                                        .afterHash = {},
                                                                        .existedBefore = true,
                                                                        .existsAfter = true}}};
        }
        return true;
    }

    bool restore(const gs::app::AiDraftSnapshot& snapshot, QString& problem) override
    {
        if (live != snapshot.afterProfile) {
            problem = u"The profile changed after this change."_s;
            return false;
        }
        live = snapshot.beforeProfile;
        ++undone;
        return true;
    }

    QString live = kBefore;
    QString after = kAfter;
    int applied = 0;
    int undone = 0;
    bool refuse = false;
};

}

TEST_CASE("R12: a change preview marks the keys it adds, changes and removes, with their place and type")
{
    gs::test::McpApplication application;
    const QVariantMap shown =
        gs::app::aiChangePreview(u"profile:shooter"_s, u"Shooter"_s, kBefore, kAfter,
                                 {AiDraftFile{.path = u"profile.json"_s, .state = u"changed"_s, .added = 12,
                                              .removed = 3}});
    CHECK(shown.value(u"target"_s).toString() == u"profile:shooter");
    CHECK(shown.value(u"name"_s).toString() == u"Shooter");
    CHECK(shown.value(u"kind"_s).toString() == u"profile");
    CHECK(shown.value(u"keysAdded"_s).toInt() == 1);
    CHECK(shown.value(u"keysRemoved"_s).toInt() == 0);
    CHECK(shown.value(u"keysChanged"_s).toInt() == 1);

    const QVariantList keys = shown.value(u"keys"_s).toList();
    REQUIRE(keys.size() == 3);
    std::map<QString, QVariantMap> byId;
    for (const QVariant& entry : keys) {
        byId.insert_or_assign(entry.toMap().value(u"id"_s).toString(), entry.toMap());
    }
    CHECK(byId.at(u"fire"_s).value(u"state"_s).toString() == u"changed");
    CHECK(byId.at(u"fire"_s).value(u"type"_s).toString() == u"turbo");
    CHECK(byId.at(u"fire"_s).value(u"name"_s).toString() == u"Fire");
    CHECK(byId.at(u"fire"_s).value(u"x"_s).toDouble() > 0.6);
    CHECK(byId.at(u"fire"_s).value(u"x"_s).toDouble() < 0.63);
    CHECK(byId.at(u"fire"_s).value(u"y"_s).toDouble() > 0.49);
    CHECK(byId.at(u"crouch"_s).value(u"state"_s).toString() == u"same");
    CHECK(byId.at(u"crouch"_s).value(u"inputs"_s).toStringList() == QStringList{u"KeyC"_s});
    CHECK(byId.at(u"jump"_s).value(u"state"_s).toString() == u"added");
    CHECK(byId.at(u"jump"_s).value(u"inputs"_s).toStringList() == QStringList{u"Space"_s});
    CHECK(byId.at(u"fire"_s).value(u"inputs"_s).toStringList() == QStringList{u"Mouse.Left"_s});

    const QVariantList files = shown.value(u"files"_s).toList();
    REQUIRE(files.size() == 1);
    CHECK(files.at(0).toMap().value(u"added"_s).toInt() == 12);
    CHECK(files.at(0).toMap().value(u"removed"_s).toInt() == 3);
}

TEST_CASE("R12: a change preview labels each key the way the mirror hints do, not with the raw input code")
{
    gs::test::McpApplication application;
    const QVariantMap shown = gs::app::aiChangePreview(u"profile:shooter"_s, u"Shooter"_s, kBefore, kAfter, {});
    std::map<QString, QVariantMap> byId;
    for (const QVariant& entry : shown.value(u"keys"_s).toList()) {
        byId.insert_or_assign(entry.toMap().value(u"id"_s).toString(), entry.toMap());
    }
    CHECK(byId.at(u"fire"_s).value(u"key"_s).toString() == u"LMB"_s);
    CHECK(byId.at(u"jump"_s).value(u"key"_s).toString() == u"Space"_s);
    const auto crouch = gs::input::parseChord("KeyC");
    REQUIRE(crouch.has_value());
    CHECK(byId.at(u"crouch"_s).value(u"key"_s).toString() == gs::app::keyLabel(*crouch).text);
    CHECK(byId.at(u"crouch"_s).value(u"key"_s).toString() != u"KeyC"_s);
    CHECK(byId.at(u"crouch"_s).value(u"inputs"_s).toStringList() == QStringList{u"KeyC"_s});

    const QVariantMap walking = gs::app::aiChangePreview(u"profile:walk"_s, u"Walk"_s, kWalk, kWalk, {});
    const QVariantList walkingKeys = walking.value(u"keys"_s).toList();
    REQUIRE(walkingKeys.size() == 1);
    std::vector<std::pair<QString, QString>> expected;
    for (const std::string_view name : {"KeyA", "KeyD", "KeyS", "KeyW"}) {
        const auto chord = gs::input::parseChord(name);
        REQUIRE(chord.has_value());
        expected.emplace_back(QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size())),
                               gs::app::keyLabel(*chord).text);
    }
    std::ranges::sort(expected);
    QStringList labels;
    for (const auto& [code, label] : expected) {
        labels.append(label);
    }
    CHECK(walkingKeys.at(0).toMap().value(u"key"_s).toString() == labels.join(u' '));
    CHECK(walkingKeys.at(0).toMap().value(u"key"_s).toString().split(u' ').size() == 4);
}

TEST_CASE("R12: a key taken away shows as removed with the place it had")
{
    gs::test::McpApplication application;
    const QVariantMap shown = gs::app::aiChangePreview(u"profile:shooter"_s, u"Shooter"_s, kAfter, kBefore, {});
    CHECK(shown.value(u"keysAdded"_s).toInt() == 0);
    CHECK(shown.value(u"keysRemoved"_s).toInt() == 1);
    CHECK(shown.value(u"keysChanged"_s).toInt() == 1);
    bool removed = false;
    for (const QVariant& entry : shown.value(u"keys"_s).toList()) {
        const QVariantMap key = entry.toMap();
        if (key.value(u"id"_s).toString() == u"jump"_s) {
            removed = key.value(u"state"_s).toString() == u"removed";
            CHECK(key.value(u"y"_s).toDouble() > 0.6);
        }
    }
    CHECK(removed);
}

TEST_CASE("R12: applying a draft keeps the change, and it can be undone once afterwards")
{
    gs::test::McpApplication application;
    PreviewStore store;
    AiDrafts drafts(store);
    REQUIRE(drafts.count() == 1);
    const QVariantMap preview = drafts.changePreview(u"profile:shooter"_s);
    CHECK(preview.value(u"keysChanged"_s).toInt() == 1);

    CHECK(drafts.apply(u"profile:shooter"_s).isEmpty());
    CHECK(store.applied == 1);
    CHECK(store.live == kAfter);
    const QVariantMap last = drafts.lastChange();
    CHECK(last.value(u"applied"_s).toBool());
    CHECK(last.value(u"target"_s).toString() == u"profile:shooter");
    const QString undo = last.value(u"undo"_s).toString();
    REQUIRE(!undo.isEmpty());
    CHECK(drafts.canUndoChange(undo));

    CHECK(drafts.undoChange(undo).isEmpty());
    CHECK(store.undone == 1);
    CHECK(store.live == kBefore);
    CHECK_FALSE(drafts.canUndoChange(undo));
    CHECK(drafts.lastChange().isEmpty());
    CHECK_FALSE(drafts.undoChange(undo).isEmpty());
}

TEST_CASE("R12: a change made after the draft was applied is not undone over")
{
    gs::test::McpApplication application;
    PreviewStore store;
    AiDrafts drafts(store);
    CHECK(drafts.apply(u"profile:shooter"_s).isEmpty());
    const QString undo = drafts.lastChange().value(u"undo"_s).toString();
    REQUIRE(!undo.isEmpty());

    store.live = kBefore;
    const QString problem = drafts.undoChange(undo);
    CHECK(problem == u"The profile changed after this change.");
    CHECK(store.undone == 0);
}

TEST_CASE("R12: a draft that could not be applied keeps nothing to undo")
{
    gs::test::McpApplication application;
    PreviewStore store;
    store.refuse = true;
    AiDrafts drafts(store);
    CHECK_FALSE(drafts.apply(u"profile:shooter"_s).isEmpty());
    CHECK(drafts.lastChange().isEmpty());
    CHECK_FALSE(drafts.canUndoLatestChange(u"profile:shooter"_s));
}

TEST_CASE("R12: a change whose undo kept nothing is undone once as nothing, not left on offer")
{
    gs::test::McpApplication application;
    PreviewStore store;
    const QVariantMap kept =
        store.rememberChange(gs::app::AiDraftSnapshot{.target = u"profile:shooter"_s, .name = u"Shooter"_s});
    const QString undo = kept.value(u"undo"_s).toString();
    REQUIRE(!undo.isEmpty());
    CHECK(store.canUndoChange(undo));
    CHECK(store.undoChange(undo) == u"This change kept nothing to put back."_s);
    CHECK(store.undone == 0);
    CHECK_FALSE(store.canUndoChange(undo));
    CHECK(store.lastChange().isEmpty());
    CHECK_FALSE(store.undoChange(undo).isEmpty());
}