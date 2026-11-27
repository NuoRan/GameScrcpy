#include "DraftUndo.h"
#include "McpDrafts.h"
#include "McpTestSupport.h"
#include "ProfileLibrary.h"

#include <gs/platform/AtomicFile.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QString>

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

using gs::app::DraftUndo;
using gs::app::McpDraftResult;
using gs::app::McpDrafts;
using gs::app::ProfileLibrary;
using namespace Qt::StringLiterals;

namespace {

namespace fs = std::filesystem;

const QString kClient = QStringLiteral("Test client");

constexpr const char* kProfile = R"({"format":"gamescrcpy.profile","version":3,"meta":{"name":"Shooter"},
"controls":[{"id":"fire","name":"Fire","type":"hold","anchor":"center","offset":[0.2,0.0],
"inputs":{"press":"Mouse.Left"}}],"vars":[]})";

void writeBytes(const fs::path& file, const std::string& bytes)
{
    std::error_code error;
    fs::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::string readBytes(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::map<std::string, std::string> snapshotOf(const fs::path& folder)
{
    std::map<std::string, std::string> files;
    std::error_code error;
    for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (it->is_regular_file()) {
            files.emplace(fs::relative(it->path(), folder).generic_string(), readBytes(it->path()));
        }
    }
    return files;
}

struct Setup {
    gs::test::McpApplication application;
    gs::test::McpFolder folder;
    ProfileLibrary library{folder.path() / "profiles"};
    McpDrafts drafts{{.root = folder.path() / "drafts", .profiles = &library}};

    fs::path make(const std::string& id)
    {
        const fs::path made = folder.path() / "profiles" / id;
        writeBytes(made / "profile.json", kProfile);
        writeBytes(made / "logic.ts", "controls.fire.onPress(() => {\n    log.info(\"fire\");\n});\n");
        library.reload();
        return made;
    }

    McpDraftResult write(const QString& target, const std::map<QString, QString>& files)
    {
        std::vector<gs::app::McpDraftWrite> written;
        for (const auto& [path, text] : files) {
            written.push_back({.path = path, .text = text});
        }
        return drafts.write(kClient, target, written);
    }
};

}

TEST_CASE("R12: undoing an applied draft puts a changed file back byte for byte and takes away the new one")
{
    Setup setup;
    const fs::path made = setup.make("shooter");
    const std::map<std::string, std::string> before = snapshotOf(made);

    const QString profile =
        QString::fromUtf8(kProfile).replace(QStringLiteral("\"name\":\"Shooter\""), QStringLiteral("\"name\":\"A new name\""));
    REQUIRE(setup.write(QStringLiteral("profile:shooter"),
                        {{QStringLiteral("profile.json"), profile},
                         {QStringLiteral("helper.ts"), QStringLiteral("export const two = 2;\n")}})
                .ok());

    DraftUndo undo;
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:shooter"), &undo);
    CAPTURE(applied.problem.toStdString());
    REQUIRE(applied.ok());
    CHECK(setup.drafts.has(kClient, QStringLiteral("profile:shooter")) == false);
    CHECK(fs::is_regular_file(made / "helper.ts"));
    CHECK(readBytes(made / "profile.json") != before.at("profile.json"));

    CHECK(gs::app::draftRestore(undo).isEmpty());
    CHECK(snapshotOf(made) == before);
    CHECK_FALSE(fs::exists(made / "helper.ts"));
}

TEST_CASE("R12: undoing an applied draft says nothing went back when a file changed after the change")
{
    Setup setup;
    const fs::path made = setup.make("shooter");

    REQUIRE(setup.write(QStringLiteral("profile:shooter"),
                        {{QStringLiteral("profile.json"),
                          QString::fromUtf8(kProfile).replace(QStringLiteral("\"name\":\"Shooter\""),
                                                              QStringLiteral("\"name\":\"Another name\""))}})
                .ok());
    DraftUndo undo;
    REQUIRE(setup.drafts.apply(kClient, QStringLiteral("profile:shooter"), &undo).ok());
    REQUIRE(undo.files.size() == 1);

    writeBytes(made / "profile.json", "someone else wrote this\n");
    const std::map<std::string, std::string> after = snapshotOf(made);
    const QString problem = gs::app::draftRestore(undo);
    CHECK(problem.contains(u"profile.json"_s));
    CHECK(snapshotOf(made) == after);
    CHECK(readBytes(made / "profile.json") == "someone else wrote this\n");
}

TEST_CASE("R12: a folder a draft made for new files goes away when the change is undone")
{
    Setup setup;
    const fs::path made = setup.make("shooter");
    const std::map<std::string, std::string> before = snapshotOf(made);

    REQUIRE(setup.write(QStringLiteral("profile:shooter"),
                        {{QStringLiteral("scripts/parts/fire.ts"), QStringLiteral("export const fire = 1;\n")}})
                .ok());
    DraftUndo undo;
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:shooter"), &undo);
    CAPTURE(applied.problem.toStdString());
    REQUIRE(applied.ok());
    CHECK(fs::is_regular_file(made / "scripts" / "parts" / "fire.ts"));

    CHECK(gs::app::draftRestore(undo).isEmpty());
    CHECK_FALSE(fs::exists(made / "scripts"));
}

TEST_CASE("R12: the folders a draft made for files in different places all go away when the change is undone")
{
    Setup setup;
    const fs::path made = setup.make("shooter");

    REQUIRE(setup.write(QStringLiteral("profile:shooter"),
                        {{QStringLiteral("scripts/parts/fire.ts"), QStringLiteral("export const fire = 1;\n")},
                         {QStringLiteral("scripts/other/aim.ts"), QStringLiteral("export const aim = 1;\n")}})
                .ok());
    DraftUndo undo;
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:shooter"), &undo);
    CAPTURE(applied.problem.toStdString());
    REQUIRE(applied.ok());
    CHECK(fs::is_regular_file(made / "scripts" / "other" / "aim.ts"));

    const QString problem = gs::app::draftRestore(undo);
    CAPTURE(problem.toStdString());
    CHECK(problem.isEmpty());
    CHECK_FALSE(fs::exists(made / "scripts"));
}

TEST_CASE("R12: a folder a draft made keeps what the user put in it since, and the undo still goes through")
{
    Setup setup;
    const fs::path made = setup.make("shooter");

    REQUIRE(setup.write(QStringLiteral("profile:shooter"),
                        {{QStringLiteral("scripts/parts/fire.ts"), QStringLiteral("export const fire = 1;\n")}})
                .ok());
    DraftUndo undo;
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:shooter"), &undo);
    CAPTURE(applied.problem.toStdString());
    REQUIRE(applied.ok());
    writeBytes(made / "scripts" / "mine.ts", "export const mine = 1;\n");

    const QString problem = gs::app::draftRestore(undo);
    CAPTURE(problem.toStdString());
    CHECK(problem.isEmpty());
    CHECK_FALSE(fs::exists(made / "scripts" / "parts"));
    CHECK(readBytes(made / "scripts" / "mine.ts") == "export const mine = 1;\n");
}

TEST_CASE("R12: a file the draft takes away comes back byte for byte when the change is undone")
{
    Setup setup;
    const fs::path made = setup.make("shooter");
    const std::map<std::string, std::string> before = snapshotOf(made);

    McpDraftResult opened;
    const fs::path draft = setup.drafts.open(kClient, QStringLiteral("profile:shooter"), opened);
    REQUIRE(opened.ok());
    REQUIRE_FALSE(draft.empty());
    std::error_code removed;
    fs::remove(draft / "logic.ts", removed);
    REQUIRE_FALSE(removed);

    DraftUndo undo;
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:shooter"), &undo);
    CAPTURE(applied.problem.toStdString());
    REQUIRE(applied.ok());
    CHECK_FALSE(fs::exists(made / "logic.ts"));

    CHECK(gs::app::draftRestore(undo).isEmpty());
    CHECK(snapshotOf(made) == before);
    CHECK(readBytes(made / "logic.ts") == before.at("logic.ts"));
}

TEST_CASE("R12: the AI draft store keeps the undo of what it applied, and gives it back once")
{
    Setup setup;
    const fs::path made = setup.make("shooter");
    const std::map<std::string, std::string> before = snapshotOf(made);

    REQUIRE(setup.write(QStringLiteral("profile:shooter"),
                        {{QStringLiteral("notes.md"), QStringLiteral("plan\n")}})
                .ok());
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:shooter"));
    REQUIRE(applied.ok());
    const std::optional<DraftUndo> kept = setup.drafts.takeUndo(QStringLiteral("profile:shooter"));
    REQUIRE(kept.has_value());
    CHECK_FALSE(kept->empty());
    CHECK_FALSE(setup.drafts.takeUndo(QStringLiteral("profile:shooter")).has_value());
    CHECK(gs::app::draftRestore(*kept).isEmpty());
    CHECK(snapshotOf(made) == before);
}

TEST_CASE("R12: a profile that was one file before the draft became a folder goes back to that one file")
{
    Setup setup;
    const fs::path file = setup.folder.path() / "profiles" / "plain.json";
    writeBytes(file, kProfile);
    setup.library.reload();
    REQUIRE(setup.library.find(u"plain"_s) != nullptr);

    REQUIRE(setup.write(QStringLiteral("profile:plain"),
                        {{QStringLiteral("logic.ts"), QStringLiteral("log.info(1);\n")}})
                .ok());
    DraftUndo undo;
    const McpDraftResult applied = setup.drafts.apply(kClient, QStringLiteral("profile:plain"), &undo);
    CAPTURE(applied.problem.toStdString());
    REQUIRE(applied.ok());
    CHECK(fs::is_directory(setup.folder.path() / "profiles" / "plain"));
    CHECK_FALSE(fs::is_regular_file(file));

    CHECK(gs::app::draftRestore(undo).isEmpty());
    CHECK(fs::is_regular_file(file));
    CHECK_FALSE(fs::exists(setup.folder.path() / "profiles" / "plain"));
    CHECK(readBytes(file) == kProfile);
}

TEST_CASE("R12: an undo kept for later gives way to newer ones when the count or the bytes run out")
{
    const auto drops = [](std::initializer_list<std::size_t> kept, std::size_t wanted, std::size_t mostCount,
                          std::size_t mostBytes) {
        const std::optional<std::size_t> got =
            gs::app::draftUndoDropped(std::vector<std::size_t>(kept), wanted, mostCount, mostBytes);
        return got ? static_cast<long long>(*got) : -1LL;
    };
    REQUIRE(drops({}, 10, 4, 100) == 0);
    REQUIRE(drops({10, 10, 10}, 10, 4, 100) == 0);
    REQUIRE(drops({10, 10, 10, 10}, 10, 4, 1000) == 1);
    REQUIRE(drops({10, 10, 10, 10}, 10, 16, 40) == 1);
    REQUIRE(drops({60, 60}, 60, 16, 100) == 2);
    REQUIRE(drops({10, 20}, 1, 16, 31) == 0);
    REQUIRE(drops({10, 20}, 10, 16, 30) == 1);
    REQUIRE(drops({10, 20}, 10, 16, 29) == 2);
    CHECK(drops({10}, 100, 16, 50) == -1);
}

TEST_CASE("R12: the oldest kept undo is forgotten once too many changes are applied, and it says it kept nothing")
{
    Setup setup;
    for (int at = 0; at < 17; ++at) {
        const std::string id = "p" + std::to_string(at);
        setup.make(id);
        REQUIRE(setup.write(QString::fromStdString("profile:" + id),
                            {{QStringLiteral("notes.md"), QStringLiteral("plan\n")}})
                    .ok());
        REQUIRE(setup.drafts.apply(kClient, QString::fromStdString("profile:" + id)).ok());
    }
    const std::optional<DraftUndo> oldest = setup.drafts.takeUndo(u"profile:p0"_s);
    REQUIRE(oldest.has_value());
    CHECK(oldest->empty());
    CHECK(gs::app::draftRestore(*oldest) == u"This change kept nothing to put back."_s);
    const std::optional<DraftUndo> newest = setup.drafts.takeUndo(u"profile:p16"_s);
    REQUIRE(newest.has_value());
    CHECK_FALSE(newest->empty());
    CHECK(gs::app::draftRestore(*newest).isEmpty());
}

TEST_CASE("R12: an undo that is empty says so instead of claiming the change went back")
{
    const DraftUndo undo;
    CHECK_FALSE(gs::app::draftRestore(undo).isEmpty());
}

TEST_CASE("R12: a draft that cannot be shown always has something to tell the user")
{
    CHECK(gs::app::draftProblemText(u"no mirroring phone"_s) == u"no mirroring phone"_s);
    CHECK_FALSE(gs::app::draftProblemText({}).isEmpty());
    CHECK_FALSE(gs::app::draftProblemText(QString()).isEmpty());
}