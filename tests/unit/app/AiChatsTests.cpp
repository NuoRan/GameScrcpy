#include "AiChats.h"
#include "AiOptions.h"
#include "AppSettings.h"
#include "Commands.h"
#include "DeviceCommands.h"
#include "HelpLibrary.h"
#include "McpTestSupport.h"

#include <doctest/doctest.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantMap>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using gs::app::AiChats;
using gs::app::AiChatTools;
using gs::app::AiChoice;
using gs::app::AiConversation;
using gs::app::AiProvider;
using gs::app::AiReply;
using gs::app::AiRequest;
using gs::app::McpOutcome;
using gs::app::McpToolHost;
using namespace Qt::StringLiterals;

namespace {

struct Log {
    std::vector<AiRequest> requests;
    std::vector<AiChoice> choices;
};

class Answering final : public AiProvider
{
public:
    explicit Answering(std::shared_ptr<Log> log)
        : m_log(std::move(log))
    {
    }

    void send(const AiRequest& request, Handlers handlers) override
    {
        m_log->requests.push_back(request);
        handlers.done(AiReply{.text = u"Sure."_s, .stop = u"stop"_s});
    }

    void cancel() override {}

private:
    std::shared_ptr<Log> m_log;
};

class Runner final : public gs::app::AiToolRunner
{
public:
    [[nodiscard]] QJsonArray tools() const override
    {
        return QJsonArray{QJsonObject{{u"name"_s, u"read_profile"_s},
                                      {u"description"_s, u"Test tool"_s},
                                      {u"inputSchema"_s, QJsonObject{{u"type"_s, u"object"_s}}}}};
    }

    void run(const QString& name, const QJsonObject&, McpToolHost::Reply reply) override
    {
        ran.push_back(name);
        reply(McpOutcome{.content = QJsonArray{QJsonObject{{u"type"_s, u"text"_s}, {u"text"_s, u"done"_s}}}});
    }

    std::vector<QString> ran;
};

class LogRunner final : public gs::app::AiToolRunner
{
public:
    [[nodiscard]] QJsonArray tools() const override { return {}; }

    void run(const QString& name, const QJsonObject& arguments, McpToolHost::Reply reply) override
    {
        asked = name;
        given = arguments;
        reply(McpOutcome{.content = QJsonArray{QJsonObject{{u"type"_s, u"text"_s}, {u"text"_s, log}}}});
    }

    QString log;
    QString asked;
    QJsonObject given;
};

class NullHost final : public gs::app::DeviceCommandHost
{
public:
    [[nodiscard]] std::vector<gs::app::DeviceFacts> devices() const override { return {}; }
    [[nodiscard]] std::optional<gs::app::DeviceFacts> device(const QString&) const override { return std::nullopt; }
    [[nodiscard]] bool canRetryAdb() const override { return false; }

    void retryAdb() override {}
    void connectDevice(const QString&) override {}
    void disconnectDevice(const QString&) override {}
    void showWindow(const QString&) override {}
    void setTransport(const QString&, int) override {}
    void setMuted(const QString&, bool) override {}
    void setVolume(const QString&, double) override {}
    void setScreenOff(const QString&, bool) override {}
    void setOrientation(const QString&, int) override {}
    void pressKey(const QString&, int) override {}
    void setDiagnostics(const QString&, bool) override {}
    void setFullScreen(const QString&, bool) override {}
    void setMini(const QString&, bool) override {}
    void setEditing(const QString&, bool) override {}
    void editorAction(const QString&, const QString&) override {}
    void setMeasuringLatency(const QString&, bool) override {}
    void toggleToolbar(const QString&) override {}
    void setKeymap(const QString&, bool) override {}
    void setCameraLocked(const QString&, bool) override {}
    void setKeyHints(const QString&, bool) override {}
    void stepProfile(const QString&, int) override {}
    void endWireless(const QString&) override {}
};

struct Rig {
    explicit Rig(const QString& folder)
        : chats(
              [log = log](const AiChoice& choice) {
                  log->choices.push_back(choice);
                  return std::make_unique<Answering>(log);
              },
              &runner, nullptr, folder.toStdWString())
    {
    }

    std::shared_ptr<Log> log = std::make_shared<Log>();
    Runner runner;
    AiChats chats;
};

QString textOf(const McpOutcome& outcome)
{
    return gs::app::aiContentText(outcome.content);
}

McpOutcome ran(gs::app::AiToolRunner& tools, const QString& name, const QJsonObject& arguments)
{
    McpOutcome got;
    tools.run(name, arguments, [&got](McpOutcome outcome) { got = std::move(outcome); });
    return got;
}

int jsonFiles(const QString& folder)
{
    return static_cast<int>(QDir(folder).entryList({u"*.json"_s}, QDir::Files).size());
}

QJsonObject readJson(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool writeJson(const QString& path, const QJsonObject& object)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(QJsonDocument(object).toJson()) > 0;
}

QStringList jsonLines(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
}

QJsonObject jsonOf(const QString& line)
{
    return QJsonDocument::fromJson(line.toUtf8()).object();
}

}

TEST_CASE("ADR-0099 23:3x: every finished question saves the conversation, and a new one starts empty")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    CHECK(rig.chats.recent().isEmpty());

    REQUIRE(rig.chats.send(u"How do I place a key?"_s,
                           QVariantMap{{u"window"_s, u"main"_s}, {u"page"_s, u"profiles"_s},
                                       {u"selection"_s, u"the profile Racing"_s}}));
    CHECK(rig.chats.conversation()->context().window == u"main");
    CHECK(rig.chats.conversation()->context().page == u"profiles");
    REQUIRE(rig.log->requests.size() == 1);
    CHECK(rig.log->requests[0].system.contains(u"the main window, on the profiles page"));
    CHECK(rig.log->requests[0].system.contains(u"the profile Racing"));
    bool offersHelp = false;
    for (const QJsonValue& tool : rig.log->requests[0].tools) {
        offersHelp = offersHelp || tool.toObject().value(u"name"_s).toString() == u"read_help";
    }
    CHECK(offersHelp);

    REQUIRE(rig.chats.recent().size() == 1);
    const QVariantMap first = rig.chats.recent().front().toMap();
    CHECK(first.value(u"title"_s).toString() == u"How do I place a key?");
    CHECK(rig.chats.current() == first.value(u"id"_s).toString());
    CHECK(jsonFiles(folder.path()) == 1);
    const int rows = rig.chats.conversation()->count();
    CHECK(rows == 2);

    rig.chats.newConversation();
    CHECK(rig.chats.conversation()->count() == 0);
    CHECK(rig.chats.current().isEmpty());
    REQUIRE(rig.chats.send(u"And a second question that is long enough to be cut in the list of conversations"_s, {}));
    REQUIRE(rig.chats.recent().size() == 2);
    const QString title = rig.chats.recent().front().toMap().value(u"title"_s).toString();
    CHECK(title.size() == AiChats::kMostTitleChars + 1);
    CHECK(title.endsWith(u"\u2026"));

    REQUIRE(rig.chats.open(first.value(u"id"_s).toString()));
    CHECK(rig.chats.conversation()->count() == rows);
    CHECK(rig.chats.current() == first.value(u"id"_s).toString());
    CHECK_FALSE(rig.chats.open(u"../elsewhere"_s));

    Rig reopened(folder.path());
    REQUIRE(reopened.chats.recent().size() == 2);
    QStringList ids;
    for (const QVariant& entry : reopened.chats.recent()) {
        ids.append(entry.toMap().value(u"id"_s).toString());
    }
    CHECK(ids.contains(first.value(u"id"_s).toString()));
    CHECK(reopened.chats.conversation()->count() == 0);
}

TEST_CASE("ADR-0099 2026-11-10: every conversation is kept, and they can be removed one by one or all")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    constexpr int kAsked = AiChats::kMenuShown + 5;
    for (int question = 0; question < kAsked; ++question) {
        rig.chats.newConversation();
        REQUIRE(rig.chats.send(u"Question %1"_s.arg(question), {}));
    }
    REQUIRE(rig.chats.recent().size() == kAsked);
    CHECK(jsonFiles(folder.path()) == kAsked);
    CHECK(rig.chats.recent().front().toMap().value(u"title"_s).toString() == u"Question %1"_s.arg(kAsked - 1));
    CHECK(rig.chats.recent().back().toMap().value(u"title"_s).toString() == u"Question 0");

    const QString newest = rig.chats.recent().front().toMap().value(u"id"_s).toString();
    rig.chats.remove(newest);
    CHECK(rig.chats.recent().size() == kAsked - 1);
    CHECK(jsonFiles(folder.path()) == kAsked - 1);
    CHECK(rig.chats.conversation()->count() == 0);
    CHECK(rig.chats.current().isEmpty());

    {
        Rig reopened(folder.path());
        CHECK(reopened.chats.recent().size() == kAsked - 1);
    }

    rig.chats.clearAll();
    CHECK(rig.chats.recent().isEmpty());
    CHECK(jsonFiles(folder.path()) == 0);
    Rig emptied(folder.path());
    CHECK(emptied.chats.recent().isEmpty());
}

TEST_CASE("ADR-0099 2026-11-10: a conversation keeps its own model and options, and a new one follows the settings")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QVariantMap chosen{{u"model"_s, u"claude-sonnet-4-5"_s},
                             {u"think"_s, true},
                             {u"effort"_s, u"high"_s},
                             {u"longContext"_s, true}};
    rig.chats.conversation()->setChoice(chosen);
    REQUIRE(rig.chats.send(u"Which model answers?"_s, {}));
    REQUIRE(rig.log->choices.size() == 1);
    CHECK(rig.log->choices[0] == AiChoice{.model = u"claude-sonnet-4-5"_s,
                                          .think = true,
                                          .effort = u"high"_s,
                                          .longContext = true});
    const QString id = rig.chats.current();

    rig.chats.newConversation();
    CHECK(rig.chats.conversation()->choice().isEmpty());
    REQUIRE(rig.chats.send(u"And now?"_s, {}));
    REQUIRE(rig.log->choices.size() == 2);
    CHECK(rig.log->choices[1].model.isEmpty());

    Rig reopened(folder.path());
    REQUIRE(reopened.chats.open(id));
    CHECK(reopened.chats.conversation()->choice() == chosen);
    REQUIRE(reopened.chats.send(u"Still the same one?"_s, {}));
    REQUIRE(reopened.log->choices.size() == 1);
    CHECK(reopened.log->choices[0].model == u"claude-sonnet-4-5");
    CHECK(reopened.log->choices[0].effort == u"high");
}

TEST_CASE("ADR-0099 2026-11-13: a conversation too large for the reader is saved without its oldest turns, starting at "
          "a question")
{
    const QString padding(400, u'x');
    QJsonArray turns;
    for (int round = 0; round < 6; ++round) {
        turns.append(QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, padding}});
        turns.append(QJsonObject{{u"role"_s, u"assistant"_s}, {u"text"_s, padding}});
    }
    const QJsonArray items{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}};
    const QJsonObject document{{u"format"_s, u"gamescrcpy.ai-chat"_s}, {u"items"_s, items}, {u"history"_s, turns}};
    CHECK(gs::app::aiBoundedChat(document, 1'000'000) == document);

    const QJsonObject bounded = gs::app::aiBoundedChat(document, 1'300);
    CHECK(QJsonDocument(bounded).toJson(QJsonDocument::Compact).size() <= 1'300);
    const QJsonArray kept = bounded.value(u"history"_s).toArray();
    CHECK(kept.size() < turns.size());
    REQUIRE(kept.size() >= 2);
    CHECK(kept.at(0).toObject().value(u"role"_s).toString() == u"user");
    CHECK(kept.at(kept.size() - 1).toObject() == turns.at(turns.size() - 1).toObject());
    CHECK(bounded.value(u"items"_s).toArray() == items);
}

TEST_CASE("ADR-0099 2026-11-13: a conversation that outgrows the file limit still opens, with every row it shows")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QString huge(17'000'000, u'x');
    const QJsonObject saved{
        {u"items"_s,
         QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}},
                    QJsonObject{{u"kind"_s, u"assistant"_s}, {u"text"_s, u"Hi there"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    rig.chats.conversation()->restore(saved);
    REQUIRE(rig.chats.send(u"One more question"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());
    const QString path = QDir(folder.path()).filePath(id + u".json"_s);
    CHECK(QFileInfo(path).size() <= static_cast<qint64>(AiChats::kMostFileBytes));
    CHECK(readJson(path).value(u"history"_s).toArray().size() == 2);

    REQUIRE(rig.chats.open(id));
    CHECK(rig.chats.conversation()->count() == 5);
    CHECK(rig.chats.conversation()->archiveNoted());
}

TEST_CASE("R10: a conversation over the file limit keeps its oldest turns in an archive file next to it and says so")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QString huge(17'000'000, u'x');
    const QJsonObject saved{
        {u"items"_s,
         QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}},
                    QJsonObject{{u"kind"_s, u"assistant"_s}, {u"text"_s, u"Hi there"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    rig.chats.conversation()->restore(saved);
    REQUIRE(rig.chats.send(u"One more question"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());
    const QString archivePath = QDir(folder.path()).filePath(id + u".archive.jsonl"_s);
    REQUIRE(QFile::exists(archivePath));
    const QStringList lines = jsonLines(archivePath);
    REQUIRE(lines.size() == 2);
    const QJsonObject header = jsonOf(lines.at(0));
    CHECK(header.value(u"format"_s).toString() == u"gamescrcpy.ai-chat-archive");
    CHECK(header.value(u"id"_s).toString() == id);
    const QJsonObject entry = jsonOf(lines.at(1));
    CHECK(entry.value(u"kind"_s).toString() == u"turn");
    CHECK(entry.value(u"value"_s).toObject().value(u"text"_s).toString() == huge);

    const QJsonObject chat = readJson(QDir(folder.path()).filePath(id + u".json"_s));
    for (const QJsonValue& each : chat.value(u"history"_s).toArray()) {
        CHECK(each.toObject().value(u"text"_s).toString() != huge);
    }

    rig.chats.newConversation();
    REQUIRE(rig.chats.open(id));
    CHECK(rig.chats.conversation()->archiveNoted());
    const QModelIndex last = rig.chats.conversation()->index(rig.chats.conversation()->count() - 1);
    CHECK(last.data(AiConversation::KindRole).toString() == u"notice");
    CHECK(last.data(AiConversation::TextRole).toString() == u"Earlier messages are archived");

    rig.chats.remove(id);
    CHECK_FALSE(QFile::exists(archivePath));
}

TEST_CASE("R11: spills add to the archive line by line, with both batches in the order they were taken out")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QString huge(17'000'000, u'x');
    const QJsonObject first{
        {u"items"_s, QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    rig.chats.conversation()->restore(first);
    REQUIRE(rig.chats.send(u"First question"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());
    const QString archivePath = QDir(folder.path()).filePath(id + u".archive.jsonl"_s);
    REQUIRE(QFile::exists(archivePath));

    const QJsonObject second{
        {u"items"_s, QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, u"An earlier question"_s}},
                                   QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    rig.chats.conversation()->restore(second);
    REQUIRE(rig.chats.send(u"Second question"_s, {}));

    const QStringList lines = jsonLines(archivePath);
    REQUIRE(lines.size() == 4);
    const QJsonObject header = jsonOf(lines.at(0));
    CHECK(header.value(u"format"_s).toString() == u"gamescrcpy.ai-chat-archive");
    CHECK(header.value(u"version"_s).toInt() == 1);
    CHECK(header.value(u"id"_s).toString() == id);
    CHECK(jsonOf(lines.at(1)).value(u"kind"_s).toString() == u"turn");
    CHECK(jsonOf(lines.at(1)).value(u"value"_s).toObject().value(u"text"_s).toString() == huge);
    CHECK(jsonOf(lines.at(2)).value(u"kind"_s).toString() == u"turn");
    CHECK(jsonOf(lines.at(2)).value(u"value"_s).toObject().value(u"text"_s).toString() ==
          u"An earlier question");
    CHECK(jsonOf(lines.at(3)).value(u"kind"_s).toString() == u"turn");
    CHECK(jsonOf(lines.at(3)).value(u"value"_s).toObject().value(u"text"_s).toString() == huge);
}

TEST_CASE("R11: a conversation that keeps growing archives each turn once, however often it saves")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QString huge(17'000'000, u'x');
    const QJsonObject saved{
        {u"items"_s, QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    rig.chats.conversation()->restore(saved);
    REQUIRE(rig.chats.send(u"First question"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());

    REQUIRE(rig.chats.send(u"Second question"_s, {}));
    REQUIRE(rig.chats.send(u"Third question"_s, {}));

    const QString archivePath = QDir(folder.path()).filePath(id + u".archive.jsonl"_s);
    const QStringList lines = jsonLines(archivePath);
    REQUIRE(lines.size() == 2);
    CHECK(jsonOf(lines.at(0)).value(u"id"_s).toString() == id);
    CHECK(jsonOf(lines.at(1)).value(u"kind"_s).toString() == u"turn");
    CHECK(jsonOf(lines.at(1)).value(u"value"_s).toObject().value(u"text"_s).toString() == huge);

    const QString chatPath = QDir(folder.path()).filePath(id + u".json"_s);
    CHECK(QFileInfo(chatPath).size() <= static_cast<qint64>(AiChats::kMostFileBytes));
    for (const QJsonValue& each : readJson(chatPath).value(u"history"_s).toArray()) {
        CHECK(each.toObject().value(u"text"_s).toString() != huge);
    }
}

TEST_CASE("R11: an archive with damaged lines still takes the next spill as a complete line of its own")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QString huge(17'000'000, u'x');
    const QJsonObject saved{
        {u"items"_s, QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    rig.chats.conversation()->restore(saved);
    REQUIRE(rig.chats.send(u"First question"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());
    const QString archivePath = QDir(folder.path()).filePath(id + u".archive.jsonl"_s);
    REQUIRE(QFile::exists(archivePath));

    QFile damaged(archivePath);
    REQUIRE(damaged.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(damaged.write(QByteArrayLiteral("not an archive")) > 0);
    damaged.close();

    rig.chats.conversation()->restore(saved);
    REQUIRE(rig.chats.send(u"Second question"_s, {}));

    const QStringList lines = jsonLines(archivePath);
    REQUIRE(lines.size() == 2);
    CHECK(lines.at(0) == u"not an archive");
    CHECK(jsonOf(lines.at(1)).value(u"kind"_s).toString() == u"turn");
    CHECK(jsonOf(lines.at(1)).value(u"value"_s).toObject().value(u"text"_s).toString() == huge);
}

TEST_CASE("R11: a spill whose archive cannot be written keeps its turns in the conversation file and says so")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString huge(17'000'000, u'x');
    const QJsonObject saved{
        {u"items"_s, QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}}},
        {u"history"_s, QJsonArray{QJsonObject{{u"role"_s, u"user"_s}, {u"text"_s, huge}}}}};
    QString id;
    {
        Rig rig(folder.path());
        rig.chats.conversation()->restore(saved);
        REQUIRE(rig.chats.send(u"First question"_s, {}));
        id = rig.chats.current();
        REQUIRE(!id.isEmpty());
        const QString archivePath = QDir(folder.path()).filePath(id + u".archive.jsonl"_s);
        REQUIRE(QFile::exists(archivePath));
        REQUIRE(QFile::remove(archivePath));
        REQUIRE(QDir(folder.path()).mkpath(id + u".archive.jsonl"_s));

        rig.chats.conversation()->restore(saved);
        REQUIRE(rig.chats.send(u"Second question"_s, {}));

        const QModelIndex last = rig.chats.conversation()->index(rig.chats.conversation()->count() - 1);
        CHECK(last.data(AiConversation::KindRole).toString() == u"notice");
        CHECK(last.data(AiConversation::TextRole).toString().startsWith(u"Earlier messages could not be archived"));
    }

    const QString chatPath = QDir(folder.path()).filePath(id + u".json"_s);
    CHECK(QFileInfo(chatPath).size() > static_cast<qint64>(AiChats::kMostFileBytes));
    bool kept = false;
    for (const QJsonValue& each : readJson(chatPath).value(u"history"_s).toArray()) {
        kept = kept || each.toObject().value(u"text"_s).toString() == huge;
    }
    CHECK(kept);

    Rig reopened(folder.path());
    REQUIRE(reopened.chats.open(id));
    bool readable = false;
    for (const gs::app::AiTurn& turn : reopened.chats.conversation()->history()) {
        readable = readable || turn.text == huge;
    }
    CHECK(readable);
}

TEST_CASE("R11: an archive in the old single-file form is still found, and deleting the conversation deletes it")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString id = QStringLiteral("legacy-chat");
    const QString chatPath = QDir(folder.path()).filePath(id + u".json"_s);
    REQUIRE(writeJson(chatPath, QJsonObject{
                                    {u"format"_s, u"gamescrcpy.ai-chat"_s},
                                    {u"version"_s, 1},
                                    {u"id"_s, id},
                                    {u"title"_s, u"Old"_s},
                                    {u"updated"_s, 1.0},
                                    {u"items"_s,
                                     QJsonArray{QJsonObject{{u"kind"_s, u"user"_s}, {u"text"_s, u"Hello"_s}}}},
                                    {u"history"_s, QJsonArray{}}}));
    const QString legacyPath = QDir(folder.path()).filePath(id + u".archive.json"_s);
    REQUIRE(writeJson(legacyPath, QJsonObject{{u"format"_s, u"gamescrcpy.ai-chat-archive"_s},
                                              {u"version"_s, 1},
                                              {u"id"_s, id},
                                              {u"items"_s, QJsonArray{}},
                                              {u"history"_s, QJsonArray{}}}));

    Rig rig(folder.path());
    REQUIRE(rig.chats.open(id));
    CHECK(rig.chats.conversation()->archiveNoted());
    CHECK(rig.chats.remove(id).isEmpty());
    CHECK_FALSE(QFile::exists(chatPath));
    CHECK_FALSE(QFile::exists(legacyPath));
}

TEST_CASE("R11: deleting a conversation reports an archive that could not be deleted")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    REQUIRE(rig.chats.send(u"Hello"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());
    REQUIRE(QDir(folder.path()).mkpath(id + u".archive.json"_s));
    CHECK(rig.chats.remove(id) == QStringLiteral("The archive of the conversation could not be deleted"));
    CHECK_FALSE(QFile::exists(QDir(folder.path()).filePath(id + u".json"_s)));
}

TEST_CASE("R11: a conversation file that cannot be read is named in the list instead of disappearing")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    QString broken;
    {
        Rig rig(folder.path());
        REQUIRE(rig.chats.send(u"Will be damaged"_s, {}));
        broken = rig.chats.current();
    }
    REQUIRE(!broken.isEmpty());
    REQUIRE(QFile::remove(QDir(folder.path()).filePath(QString::fromStdWString(std::wstring(AiChats::kIndexName)))));
    const QString path = QDir(folder.path()).filePath(broken + u".json"_s);
    REQUIRE(QFile::remove(path));
    REQUIRE(QDir(folder.path()).mkpath(path));

    const Rig reopened(folder.path());
    CHECK(reopened.chats.recent().isEmpty());
    CHECK(reopened.chats.problem().contains(broken + u".json"_s));
}

TEST_CASE("R11: a conversation that cannot be opened says why, instead of doing nothing")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    REQUIRE(rig.chats.send(u"Will be damaged"_s, {}));
    const QString id = rig.chats.current();
    REQUIRE(!id.isEmpty());
    const QString path = QDir(folder.path()).filePath(id + u".json"_s);
    REQUIRE(QFile::remove(path));
    REQUIRE(QDir(folder.path()).mkpath(path));

    CHECK_FALSE(rig.chats.open(id));
    CHECK(rig.chats.problem().contains(QStringLiteral("could not be read")));
    CHECK(rig.chats.current() == id);
}

TEST_CASE("ADR-0099 2026-11-10: the list of conversations comes from a small index that mends itself")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString index = QDir(folder.path()).filePath(QString::fromStdWString(std::wstring(AiChats::kIndexName)));
    QString first;
    QString second;
    {
        Rig rig(folder.path());
        REQUIRE(rig.chats.send(u"First"_s, {}));
        first = rig.chats.current();
        rig.chats.newConversation();
        REQUIRE(rig.chats.send(u"Second"_s, {}));
        second = rig.chats.current();
    }
    QJsonObject listed = readJson(index);
    REQUIRE(listed.value(u"chats"_s).toArray().size() == 2);

    QJsonArray renamed;
    for (const QJsonValue& value : listed.value(u"chats"_s).toArray()) {
        QJsonObject chat = value.toObject();
        if (chat.value(u"id"_s).toString() == first) {
            chat.insert(u"title"_s, u"From the index"_s);
            renamed.append(chat);
        }
    }
    listed.insert(u"chats"_s, renamed);
    REQUIRE(writeJson(index, listed));
    {
        Rig reopened(folder.path());
        QStringList titles;
        for (const QVariant& entry : reopened.chats.recent()) {
            titles.append(entry.toMap().value(u"title"_s).toString());
        }
        titles.sort();
        CHECK(titles == QStringList{u"From the index"_s, u"Second"_s});
    }
    CHECK(readJson(index).value(u"chats"_s).toArray().size() == 2);

    REQUIRE(QFile::remove(QDir(folder.path()).filePath(second + u".json"_s)));
    {
        Rig reopened(folder.path());
        REQUIRE(reopened.chats.recent().size() == 1);
        CHECK(reopened.chats.recent().front().toMap().value(u"id"_s).toString() == first);
    }
    CHECK(readJson(index).value(u"chats"_s).toArray().size() == 1);

    REQUIRE(QFile::remove(index));
    {
        Rig reopened(folder.path());
        REQUIRE(reopened.chats.recent().size() == 1);
        CHECK(reopened.chats.recent().front().toMap().value(u"title"_s).toString() == u"First");
    }
    CHECK(QFile::exists(index));
}

TEST_CASE("ADR-0099 23:3x: the assistant reads the guides, reads the help and only shows pages, never changes them")
{
    gs::test::McpApplication application;
    const QTemporaryDir data;
    REQUIRE(data.isValid());
    const gs::app::AppSettings settings(data.path().toStdWString());
    const gs::app::HelpLibrary help(settings);
    Runner base;
    QString shownPage;
    QString shownSection;
    AiChatTools tools(&base, &help, [&](const QString& page, const QString& section) {
        shownPage = page;
        shownSection = section;
    });
    CHECK(tools.tools().size() == base.tools().size() + 7);

    const QString guides = textOf(ran(tools, u"read_guide"_s, {}));
    CHECK(guides.contains(u"make_keymap"));
    CHECK(guides.contains(u"make_extension"));
    CHECK(textOf(ran(tools, u"read_guide"_s, {{u"name"_s, u"make_keymap"_s}})).contains(u"Job:"));
    CHECK(ran(tools, u"read_guide"_s, {{u"name"_s, u"nothing"_s}}).failed);

    CHECK(textOf(ran(tools, u"read_help"_s, {})).contains(u"- connecting:"));
    const McpOutcome article = ran(tools, u"read_help"_s, {{u"topic"_s, u"connecting"_s}});
    CHECK_FALSE(article.failed);
    CHECK(textOf(article).startsWith(u"# "));
    CHECK(ran(tools, u"read_help"_s, {{u"topic"_s, u"no-such-article"_s}}).failed);
    CHECK(textOf(ran(tools, u"read_help"_s, {{u"query"_s, u"zzzz-not-in-any-article"_s}})).contains(u"No help"));

    const McpOutcome shown = ran(tools, u"open_page"_s, {{u"page"_s, u"settings"_s}, {u"section"_s, u"assistant"_s}});
    CHECK_FALSE(shown.failed);
    CHECK(shownPage == u"settings");
    CHECK(shownSection == u"assistant");
    shownPage.clear();
    CHECK(ran(tools, u"open_page"_s, {{u"page"_s, u"wherever"_s}}).failed);
    CHECK(shownPage.isEmpty());

    CHECK(textOf(ran(tools, u"read_profile"_s, {})) == u"done");
    REQUIRE(base.ran.size() == 1);
    CHECK(base.ran.front() == u"read_profile");

    AiChatTools lonely(nullptr, nullptr, {});
    CHECK(ran(lonely, u"read_help"_s, {}).failed);
    CHECK(ran(lonely, u"read_profile"_s, {}).failed);
}

TEST_CASE("ADR-0112: read_help lists and reads the help of extensions and says which extension it comes from")
{
    gs::test::McpApplication application;
    const QTemporaryDir data;
    REQUIRE(data.isValid());
    const gs::app::AppSettings settings(data.path().toStdWString());
    gs::app::HelpLibrary help(settings);
    help.setExtensionTopics({{.extension = u"alice.boards"_s,
                              .extensionName = u"Alice boards"_s,
                              .id = u"setup"_s,
                              .titles = {{u"en"_s, u"Setting up"_s}},
                              .texts = {{u"en"_s, u"Plug the board in.\n"_s}}}});
    Runner base;
    AiChatTools tools(&base, &help, {});
    CHECK(textOf(ran(tools, u"read_help"_s, {}))
              .contains(u"- ext/alice.boards/setup: Setting up (from the extension Alice boards)"));
    CHECK(textOf(ran(tools, u"read_help"_s, {{u"topic"_s, u"ext/alice.boards/setup"_s}})) ==
          u"# Setting up\n\nFrom the extension Alice boards.\n\nPlug the board in.\n");
    CHECK_FALSE(textOf(ran(tools, u"read_help"_s, {{u"topic"_s, u"connecting"_s}})).contains(u"From the extension"));
}

TEST_CASE("ADR-0099 02:4x: the assistant looks up the blocks, the settings with how they are set and the commands "
          "with their shortcuts")
{
    gs::test::McpApplication application;
    const QTemporaryDir data;
    REQUIRE(data.isValid());
    gs::app::AppSettings settings(data.path().toStdWString());
    REQUIRE(settings.setValue(u"assistant.openai.address"_s, u"http://secret.example:8080"_s));
    NullHost host;
    const gs::app::Commands commands(host);
    AiChatTools tools(nullptr, nullptr, {});

    const QString groups = textOf(ran(tools, u"read_blocks"_s, {}));
    CHECK(groups.startsWith(u"Blocks by group"));
    CHECK(groups.contains(u"the API it calls"));
    CHECK(groups.contains(u"Branch"));
    CHECK(groups.contains(u"blocks of a Movement component"));
    const QString tap = textOf(ran(tools, u"read_blocks"_s, {{u"query"_s, u"tap screen"_s}}));
    CHECK(tap.contains(u"- Tap at Position"));
    CHECK(tap.contains(u"`touch.tap`"));
    CHECK(textOf(ran(tools, u"read_blocks"_s, {{u"query"_s, u"tap button"_s}}))
              .contains(u"blocks of a Tap Button component"));
    CHECK(textOf(ran(tools, u"read_blocks"_s, {{u"query"_s, u"zzzz-no-block"_s}})).startsWith(u"No block"));

    const QString sections = textOf(ran(tools, u"read_settings"_s, {}));
    CHECK(sections.contains(u"- video: "));
    CHECK(sections.contains(u"Maximum resolution"));
    const QString size = textOf(ran(tools, u"read_settings"_s, {{u"query"_s, u"maximum resolution"_s}}));
    CHECK(size.contains(u"`video.maxSize`, section video"));
    CHECK(size.contains(u"from 0 to 8192"));
    const QString address =
        textOf(ran(tools, u"read_settings"_s, {{u"query"_s, u"address"_s}, {u"section"_s, u"ai"_s}}));
    CHECK(address.contains(u"`assistant.openai.address`, section ai): now filled in (not shown)"));
    CHECK_FALSE(address.contains(u"secret.example"));
    CHECK(textOf(ran(tools, u"read_settings"_s, {{u"section"_s, u"nowhere"_s}})).startsWith(u"No setting"));

    CHECK(textOf(ran(tools, u"list_commands"_s, {})).contains(u"shortcut F1"));
    const QString assistant = textOf(ran(tools, u"list_commands"_s, {{u"query"_s, u"app.assistant"_s}}));
    CHECK(assistant.contains(u"`app.assistant`"));
    CHECK(assistant.contains(u"shortcut Ctrl+J"));
    CHECK(textOf(ran(tools, u"list_commands"_s, {{u"query"_s, u"zzzz-no-command"_s}})).startsWith(u"No command"));
}

TEST_CASE("R10 the blocks of the assistant name the API a block calls instead of the code it writes")
{
    gs::test::McpApplication application;
    AiChatTools tools(nullptr, nullptr, {});
    const QString tap = textOf(ran(tools, u"read_blocks"_s, {{u"query"_s, u"tap screen"_s}}));
    CHECK(tap.startsWith(u"Blocks that mention"));
    CHECK(tap.contains(u"the API it calls"));
    CHECK(tap.contains(u"- Tap at Position · Touch · `touch.tap`"));
    CHECK_FALSE(tap.contains(u"the code it writes"));
    const QString branch = textOf(ran(tools, u"read_blocks"_s, {{u"query"_s, u"branch"_s}}));
    CHECK(branch.contains(u"- Branch"));
}

TEST_CASE("ADR-0099 02:4x: the connection log keeps only the lines about connecting and mirroring, newest last, "
          "without the user's folder")
{
    const QString log =
        u"2026-11-10 01:00:00.000 info     GameScrcpy 2.0.0 started\n"
        u"2026-11-10 01:00:01.000 info     mcp: listening for AI clients on the pipe GameScrcpy-MCP\n"
        u"2026-11-10 01:00:02.000 info     connecting to Pixel (R58)\n"
        u"2026-11-10 01:00:03.000 warning  [session] [R58] streaming: timeout while handshaking (no answer)\n"
        u"  the next line of that warning\n"
        u"2026-11-10 01:00:03.500 warning  touch box for Desk box: it stopped answering\n"
        u"2026-11-10 01:00:04.000 info     key mapping on\n"
        u"2026-11-10 01:00:05.000 info     [server] [R58] pushed C:/Users/Someone/AppData/server.apk (2 bytes)\n"
        u"2026-11-10 01:00:06.000 info     the picture of Pixel comes from C:\\Users\\Someone\\card\r\n"_s;
    const QString kept = gs::app::aiConnectionLog(log, u"C:/Users/Someone"_s, 10);
    CHECK(kept.startsWith(u"Recent lines about phones connecting and mirroring"));
    CHECK(kept.contains(u"GameScrcpy 2.0.0 started"));
    CHECK(kept.contains(u"connecting to Pixel (R58)"));
    CHECK(kept.contains(u"[session] [R58] streaming"));
    CHECK(kept.contains(u"\n  the next line of that warning"));
    CHECK(kept.contains(u"touch box for Desk box: it stopped answering"));
    CHECK(kept.contains(u"pushed ~/AppData/server.apk"));
    CHECK(kept.contains(u"comes from ~\\card"));
    CHECK_FALSE(kept.contains(u"mcp:"));
    CHECK_FALSE(kept.contains(u"key mapping"));
    CHECK_FALSE(kept.contains(u"Someone"));
    CHECK_FALSE(kept.contains(u'\r'));

    const QString newest = gs::app::aiConnectionLog(log, {}, 2);
    CHECK(newest.contains(u"pushed"));
    CHECK(newest.contains(u"the picture of Pixel"));
    CHECK_FALSE(newest.contains(u"connecting to Pixel"));
    CHECK(gs::app::aiConnectionLog(u"2026-11-10 01:00:04.000 info     key mapping on\n"_s, {}, 10)
              .startsWith(u"The recent log has no line"));

    gs::test::McpApplication application;
    LogRunner base;
    base.log = log;
    AiChatTools tools(&base, nullptr, {});
    const QString read = textOf(ran(tools, u"read_connection_log"_s, {{u"phone"_s, u"R58"_s}}));
    CHECK(base.asked == u"read_logs");
    CHECK(base.given.value(u"source"_s).toString() == u"program");
    CHECK(base.given.value(u"contains"_s).toString() == u"R58");
    CHECK(base.given.value(u"lines"_s).toInt() == AiChatTools::kReadLogLines);
    CHECK(read.contains(u"connecting to Pixel (R58)"));
    CHECK_FALSE(read.contains(u"key mapping"));
    ran(tools, u"read_connection_log"_s, {});
    CHECK_FALSE(base.given.contains(u"contains"));
    AiChatTools lonely(nullptr, nullptr, {});
    CHECK(ran(lonely, u"read_connection_log"_s, {}).failed);
}

TEST_CASE("R12: conversations are searched by title and by what was said in them")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    REQUIRE(rig.chats.send(u"Recoil drifts while firing"_s, {}));
    rig.chats.newConversation();
    REQUIRE(rig.chats.send(u"Where is the jump button?"_s, {}));
    rig.chats.newConversation();
    REQUIRE(rig.chats.send(u"Set up wireless debugging"_s, {}));

    CHECK(rig.chats.search(u"   "_s).isEmpty());
    const QVariantList recoil = rig.chats.search(u"recoil"_s);
    REQUIRE(recoil.size() == 1);
    CHECK(recoil.front().toMap().value(u"titleHit"_s).toBool());
    CHECK(recoil.front().toMap().value(u"title"_s).toString() == u"Recoil drifts while firing");

    const QVariantList jump = rig.chats.search(u"jump"_s);
    REQUIRE(jump.size() == 1);
    CHECK(jump.front().toMap().value(u"line"_s).toString().contains(u"jump"));

    const QVariantList both = rig.chats.search(u"the"_s);
    CHECK(both.size() >= 1);
    CHECK(rig.chats.search(u"nothing-says-this"_s).isEmpty());
}

TEST_CASE("R12: deleting all conversations keeps them in a folder of their own and brings them back")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    for (int question = 0; question < 3; ++question) {
        rig.chats.newConversation();
        REQUIRE(rig.chats.send(u"Question %1"_s.arg(question), {}));
    }
    REQUIRE(rig.chats.recent().size() == 3);
    const QString newest = rig.chats.recent().front().toMap().value(u"id"_s).toString();

    const QVariantMap done = rig.chats.clearAllWithUndo();
    CHECK(done.value(u"count"_s).toInt() == 3);
    CHECK(rig.chats.recent().isEmpty());
    CHECK(jsonFiles(folder.path()) == 0);
    CHECK(rig.chats.current().isEmpty());

    const QString undo = done.value(u"undo"_s).toString();
    REQUIRE(!undo.isEmpty());
    CHECK(rig.chats.undoClearAll(undo).isEmpty());
    CHECK(rig.chats.recent().size() == 3);
    CHECK(jsonFiles(folder.path()) == 3);
    CHECK(rig.chats.recent().front().toMap().value(u"id"_s).toString() == newest);

    {
        Rig reopened(folder.path());
        CHECK(reopened.chats.recent().size() == 3);
        REQUIRE(reopened.chats.open(newest));
        CHECK(reopened.chats.conversation()->count() == 2);
    }
    CHECK_FALSE(rig.chats.undoClearAll(undo).isEmpty());
}

TEST_CASE("R12: the model a conversation uses can be changed in it and given back to the settings' default")
{
    gs::test::McpApplication application;
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    Rig rig(folder.path());
    const QVariantMap older{{u"model"_s, u"claude-opus-4-5"_s}, {u"think"_s, true}};
    CHECK(rig.chats.setConversationChoice(older));
    CHECK(rig.chats.conversation()->choice().value(u"model"_s).toString() == u"claude-opus-4-5");
    CHECK(rig.chats.conversation()->choice().value(u"think"_s).toBool());
    CHECK_FALSE(rig.chats.setConversationChoice({}));

    REQUIRE(rig.chats.send(u"Which model answers?"_s, {}));
    REQUIRE(rig.log->choices.size() == 1);
    CHECK(rig.log->choices[0].model == u"claude-opus-4-5");

    rig.chats.newConversation();
    CHECK(rig.chats.conversation()->choice().isEmpty());
    REQUIRE(rig.chats.send(u"And now?"_s, {}));
    REQUIRE(rig.log->choices.size() == 2);
    CHECK(rig.log->choices[1].model.isEmpty());

    rig.chats.useDefaultChoice();
    CHECK(rig.chats.conversation()->choice().isEmpty());
    CHECK_FALSE(rig.chats.makeConversationDefault());
}

TEST_CASE("R12: a model's options hold only what that model takes")
{
    gs::test::McpApplication application;
    CHECK(gs::app::aiModelOptions(gs::app::AiModelTraits{}, QString()).size() == 1);
    CHECK(gs::app::aiModelOptions(gs::app::AiModelTraits{}, u"plain"_s).size() == 1);
    CHECK(gs::app::aiContextName(false) == u"128K");
    CHECK(gs::app::aiContextName(true) == u"1M");

    const gs::app::AiModelTraits claude =
        gs::app::aiModelTraits(gs::app::AiKind::Anthropic, u"claude-sonnet-4-5-20250929"_s);
    const QVariantMap options = gs::app::aiModelOptions(claude, u"claude-sonnet-4-5"_s);
    CHECK(options.value(u"think"_s).toBool());
    CHECK(options.value(u"efforts"_s).toStringList().front() == u"auto");
    CHECK(options.value(u"contexts"_s).toStringList() == QStringList{u"128K"_s, u"1M"_s});

    const gs::app::AiModelTraits gpt = gs::app::aiModelTraits(gs::app::AiKind::OpenAi, u"gpt-5"_s);
    const QVariantMap gptOptions = gs::app::aiModelOptions(gpt, u"gpt-5"_s);
    CHECK_FALSE(gptOptions.contains(u"contexts"_s));
    CHECK_FALSE(gptOptions.contains(u"think"_s));
    CHECK(gptOptions.contains(u"efforts"_s));
}

TEST_CASE("R12: a model list with reasoning fields tells what the service says the model takes")
{
    gs::test::McpApplication application;
    const QByteArray listed = R"({"data": [
        {"id": "alpha-1", "display_name": "Alpha One", "capabilities": {"reasoning": true},
         "reasoning_efforts": [{"effort": "low"}, {"effort": "high"}], "context_window": 1000000},
        {"id": "beta-1"}, {"id": "alpha-1"}
    ]})";
    const std::vector<gs::app::AiListedModel> models = gs::app::aiModelListOf(gs::app::AiKind::OpenAi, listed);
    REQUIRE(models.size() == 2);
    CHECK(models[0].id == u"alpha-1");
    CHECK(models[0].name == u"Alpha One");
    CHECK(models[0].traits.think);
    CHECK(models[0].traits.efforts == QStringList{u"low"_s, u"high"_s});
    CHECK(models[0].traits.longContext);
    CHECK(models[1].id == u"beta-1");
    CHECK_FALSE(models[1].traits.think);
}
