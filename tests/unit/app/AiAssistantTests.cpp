#include "AiAssistant.h"
#include "AiChats.h"
#include "AiService.h"
#include "AppSettings.h"
#include "McpTestSupport.h"

#include <gs/platform/Credentials.h>
#include <gs/platform/Crypto.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QVariant>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

using gs::app::AiAssistant;
using gs::app::AppSettings;
using namespace Qt::StringLiterals;

namespace {

QString testPrefix()
{
    std::array<std::uint8_t, 6> salt{};
    gs::platform::randomBytes(salt);
    return u"GameScrcpy/test-%1/ai/"_s.arg(QString::fromStdString(gs::platform::toHex(salt)));
}

class ForgetKeys
{
public:
    explicit ForgetKeys(QString prefix)
        : m_prefix(std::move(prefix))
    {
    }
    ~ForgetKeys()
    {
        for (const char* service : {"openai", "anthropic"}) {
            static_cast<void>(gs::platform::deleteCredential((m_prefix + QString::fromLatin1(service)).toStdString()));
        }
    }
    ForgetKeys(const ForgetKeys&) = delete;
    ForgetKeys& operator=(const ForgetKeys&) = delete;

private:
    QString m_prefix;
};

struct Setup {
    gs::test::McpApplication application;
    gs::test::McpFolder folder;
    AppSettings settings{folder.path()};
    QString prefix = testPrefix();
    ForgetKeys forget{prefix};
};

class ModelList final
{
public:
    explicit ModelList(QByteArray reply)
        : m_reply(std::move(reply))
    {
        listening = m_server.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this] {
            while (QTcpSocket* socket = m_server.nextPendingConnection()) {
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket] { read(*socket); });
            }
        });
    }

    ModelList(const ModelList&) = delete;
    ModelList& operator=(const ModelList&) = delete;

    [[nodiscard]] QString address() const { return u"http://127.0.0.1:%1/v1"_s.arg(m_server.serverPort()); }

    bool listening = false;
    std::vector<QByteArray> heads;
    std::vector<QByteArray> bodies;

private:
    void read(QTcpSocket& socket)
    {
        QByteArray& buffer = m_buffers[&socket];
        buffer += socket.readAll();
        const qsizetype end = buffer.indexOf("\r\n\r\n");
        if (end < 0) {
            return;
        }
        const QByteArray header = buffer.left(end);
        qsizetype length = 0;
        for (const QByteArray& line : header.split('\n')) {
            const QByteArray field = line.trimmed();
            if (field.toLower().startsWith("content-length:")) {
                length = field.mid(15).trimmed().toLongLong();
            }
        }
        if (buffer.size() < end + 4 + length) {
            m_buffers[&socket] = buffer;
            return;
        }
        heads.push_back(header);
        bodies.push_back(buffer.mid(end + 4, length));
        m_buffers.erase(&socket);
        socket.write(m_reply);
        socket.flush();
        socket.disconnectFromHost();
    }

    QTcpServer m_server;
    QByteArray m_reply;
    std::map<QTcpSocket*, QByteArray> m_buffers;
};

}

TEST_CASE("the explanation shows before the first message once a run, and never again once remembered")
{
    Setup setup;
    {
        AiAssistant assistant(setup.settings, setup.prefix);
        CHECK(AiAssistant::instance() == &assistant);
        CHECK(assistant.explanationWanted());
        assistant.acknowledgeExplanation(false);
        CHECK_FALSE(assistant.explanationWanted());
        CHECK(setup.settings.values().value(u"assistant.explain"_s).toBool());
    }
    CHECK(AiAssistant::instance() == nullptr);
    {
        AiAssistant again(setup.settings, setup.prefix);
        CHECK(again.explanationWanted());
        again.acknowledgeExplanation(true);
        CHECK_FALSE(again.explanationWanted());
        CHECK_FALSE(setup.settings.values().value(u"assistant.explain"_s).toBool());
    }
    AiAssistant later(setup.settings, setup.prefix);
    CHECK_FALSE(later.explanationWanted());
    REQUIRE(setup.settings.setValue(u"assistant.explain"_s, true));
    CHECK(later.explanationWanted());
}

TEST_CASE("the assistant is ready with a model, a web address and, for Anthropic, a key")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    CHECK(assistant.service() == u"openai");
    CHECK(assistant.keyTarget() == setup.prefix + u"openai"_s);
    CHECK_FALSE(assistant.ready());
    CHECK(assistant.missing().contains(u"model"));
    CHECK_FALSE(assistant.connection().has_value());
    CHECK(assistant.provider() == nullptr);

    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, u"gpt-test"_s));
    CHECK_FALSE(assistant.ready());
    CHECK(assistant.missing().contains(u"address"));
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"https://api.openai.com/v1"_s));
    CHECK(assistant.ready());
    const auto openAi = assistant.connection();
    REQUIRE(openAi.has_value());
    CHECK(openAi->kind == gs::app::AiKind::OpenAi);
    CHECK(openAi->url.toString() == u"https://api.openai.com/v1/chat/completions");
    CHECK(openAi->model == u"gpt-test");
    CHECK(openAi->key.isEmpty());
    CHECK(assistant.host() == u"api.openai.com");

    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"ftp://example.com"_s));
    CHECK_FALSE(assistant.ready());
    CHECK(assistant.missing().contains(u"address"));
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"http://localhost:11434/v1"_s));
    REQUIRE(assistant.ready());
    CHECK(assistant.connection()->url.toString() == u"http://localhost:11434/v1/chat/completions");

    REQUIRE(setup.settings.setValue(u"assistant.service"_s, u"anthropic"_s));
    CHECK(assistant.service() == u"anthropic");
    CHECK(assistant.keyTarget() == setup.prefix + u"anthropic"_s);
    CHECK_FALSE(assistant.ready());
    REQUIRE(setup.settings.setValue(u"assistant.anthropic.model"_s, u"claude-test"_s));
    CHECK(assistant.missing().contains(u"address"));
    REQUIRE(setup.settings.setValue(u"assistant.anthropic.address"_s, u"https://api.anthropic.com"_s));
    CHECK_FALSE(assistant.ready());
    CHECK(assistant.missing().contains(u"API key"));

    REQUIRE(assistant.saveKey(u"  sk-ant-test\n"_s));
    CHECK(assistant.hasKey());
    CHECK(assistant.ready());
    const auto anthropic = assistant.connection();
    REQUIRE(anthropic.has_value());
    CHECK(anthropic->kind == gs::app::AiKind::Anthropic);
    CHECK(anthropic->key == u"sk-ant-test");
    CHECK(anthropic->url.toString() == u"https://api.anthropic.com/v1/messages");
    CHECK(assistant.provider() != nullptr);

    REQUIRE(assistant.forgetKey());
    CHECK_FALSE(assistant.hasKey());
    CHECK_FALSE(assistant.ready());
}

TEST_CASE("each service keeps its own API key in Windows Credential Manager, under its own target name")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    CHECK_FALSE(assistant.hasKey());
    CHECK_FALSE(assistant.saveKey(u"   "_s));
    REQUIRE(assistant.saveKey(u"sk-open"_s));
    CHECK(assistant.hasKey());
    CHECK(assistant.keyProblem().isEmpty());
    const auto stored = gs::platform::readCredential((setup.prefix + u"openai"_s).toStdString());
    REQUIRE(stored.has_value());
    CHECK(*stored == "sk-open");

    REQUIRE(setup.settings.setValue(u"assistant.service"_s, u"anthropic"_s));
    CHECK_FALSE(assistant.hasKey());
    REQUIRE(setup.settings.setValue(u"assistant.service"_s, u"openai"_s));
    CHECK(assistant.hasKey());

    REQUIRE(assistant.forgetKey());
    CHECK_FALSE(assistant.hasKey());
    const auto gone = gs::platform::readCredential((setup.prefix + u"openai"_s).toStdString());
    REQUIRE_FALSE(gone.has_value());
    CHECK(gs::platform::credentialMissing(gone.error()));
    REQUIRE(assistant.forgetKey());
}

TEST_CASE("ADR-0099 2026-11-10: a conversation uses its own model on the same service, and the default otherwise")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    CHECK_FALSE(assistant.chatConnection({}).has_value());
    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, u"gpt-5"_s));
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"https://api.openai.com/v1"_s));
    REQUIRE(setup.settings.setValue(u"assistant.openai.effort"_s, u"high"_s));
    REQUIRE(setup.settings.setValue(u"assistant.openai.thinking"_s, true));
    CHECK(assistant.defaults() == gs::app::AiChoice{.model = u"gpt-5"_s,
                                                    .think = true,
                                                    .effort = u"high"_s,
                                                    .service = u"openai"_s});
    CHECK(assistant.defaultChoice().value(u"effort"_s).toString() == u"high");

    const auto usual = assistant.chatConnection({});
    REQUIRE(usual.has_value());
    CHECK(usual->model == u"gpt-5");
    CHECK(usual->effort == u"high");
    CHECK_FALSE(usual->think);

    const auto own = assistant.chatConnection(
        gs::app::AiChoice{.model = u"o3"_s, .effort = u"low"_s, .longContext = true, .service = u"openai"_s});
    REQUIRE(own.has_value());
    CHECK(own->model == u"o3");
    CHECK(own->effort == u"low");
    CHECK_FALSE(own->longContext);
    CHECK(assistant.chatConnection(gs::app::AiChoice{.model = u"o4-mini"_s})->model == u"o4-mini");

    const auto foreign = assistant.chatConnection(
        gs::app::AiChoice{.model = u"claude-sonnet-4-5"_s, .think = true, .service = u"anthropic"_s});
    REQUIRE(foreign.has_value());
    CHECK(foreign->model == u"gpt-5");
    CHECK(foreign->effort == u"high");

    assistant.makeDefault(QVariantMap{{u"model"_s, u"claude-opus-4-1"_s}, {u"service"_s, u"anthropic"_s}});
    CHECK(setup.settings.values().value(u"assistant.openai.model"_s).toString() == u"gpt-5");
    assistant.makeDefault(QVariantMap{{u"model"_s, u"o3"_s}, {u"effort"_s, u"medium"_s}, {u"think"_s, false}});
    CHECK(setup.settings.values().value(u"assistant.openai.model"_s).toString() == u"o3");
    CHECK(setup.settings.values().value(u"assistant.openai.effort"_s).toString() == u"medium");
    CHECK_FALSE(setup.settings.values().value(u"assistant.openai.thinking"_s).toBool());
    CHECK(assistant.defaults().model == u"o3");
}

TEST_CASE("R12: the model options a model offers come from the service's list first, then from its name")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    REQUIRE(setup.settings.setValue(u"assistant.service"_s, u"anthropic"_s));
    const QVariantMap claude = assistant.options(u"claude-sonnet-4-5-20250929"_s);
    CHECK(claude.value(u"model"_s).toString() == u"claude-sonnet-4-5-20250929");
    CHECK(claude.value(u"think"_s).toBool());
    CHECK(claude.value(u"efforts"_s).toStringList().contains(u"high"_s));
    CHECK(claude.value(u"contexts"_s).toStringList() == QStringList{u"128K"_s, u"1M"_s});

    const QVariantMap unknown = assistant.options(u"a-model-nobody-knows"_s);
    CHECK(unknown.size() == 1);
    CHECK_FALSE(unknown.contains(u"contexts"_s));
    CHECK_FALSE(unknown.contains(u"efforts"_s));
}

TEST_CASE("R12: a conversation's model becomes the settings' default, and the conversation goes back to it")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, u"gpt-5"_s));
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    gs::app::AiChats chats(
        [](const gs::app::AiChoice&) -> std::unique_ptr<gs::app::AiProvider> { return nullptr; }, nullptr, nullptr,
        folder.path().toStdWString());

    CHECK_FALSE(chats.makeConversationDefault());
    REQUIRE(chats.setConversationChoice(QVariantMap{{u"model"_s, u"o3"_s}, {u"effort"_s, u"low"_s}}));
    CHECK(chats.makeConversationDefault());
    CHECK(setup.settings.values().value(u"assistant.openai.model"_s).toString() == u"o3");
    CHECK(setup.settings.values().value(u"assistant.openai.effort"_s).toString() == u"low");
    CHECK(chats.conversation()->choice().isEmpty());
    CHECK(assistant.defaults().model == u"o3");

    CHECK(chats.setConversationChoice(QVariantMap{{u"model"_s, u"o3"_s}}));
    chats.useDefaultChoice();
    CHECK(chats.conversation()->choice().isEmpty());
}

TEST_CASE("R12: a model name typed by hand that the service never listed is used as it is")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"https://example.com/v1"_s));
    CHECK_FALSE(assistant.ready());

    REQUIRE(assistant.useModel(u"docker.io/library/qwen3:8b"_s));
    CHECK(assistant.ready());
    CHECK(assistant.missing().isEmpty());
    const auto target = assistant.connection();
    REQUIRE(target.has_value());
    CHECK(target->model == u"docker.io/library/qwen3:8b");
    CHECK(assistant.models().isEmpty());
    CHECK(assistant.chatConnection({})->model == u"docker.io/library/qwen3:8b");
    CHECK(assistant.defaults().model == u"docker.io/library/qwen3:8b");

    CHECK_FALSE(assistant.useModel(u"   "_s));
    CHECK(assistant.defaults().model == u"docker.io/library/qwen3:8b");
}

TEST_CASE("R12: a hand-typed model name is the one the service is asked for, though it never listed it")
{
    Setup setup;
    const QByteArray answer = R"({"id":"x","choices":[{"index":0,"message":{"role":"assistant","content":"ok"},
"finish_reason":"stop"}]})";
    ModelList service("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                      QByteArray::number(answer.size()) + "\r\nConnection: close\r\n\r\n" + answer);
    REQUIRE(service.listening);
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, service.address()));
    AiAssistant assistant(setup.settings, setup.prefix);
    REQUIRE(assistant.useModel(u"my-own-model"_s));
    REQUIRE(assistant.ready());

    const std::unique_ptr<gs::app::AiProvider> provider = assistant.provider();
    REQUIRE(provider != nullptr);
    std::optional<gs::app::AiReply> reply;
    gs::app::AiRequest request;
    request.stream = false;
    request.turns.push_back(gs::app::AiTurn{.role = gs::app::AiTurn::Role::User, .text = u"Hi"_s});
    provider->send(request, gs::app::AiProvider::Handlers{.text = {}, .done = [&reply](gs::app::AiReply done) {
                                                              reply = std::move(done);
                                                          }});
    REQUIRE(gs::test::waitUntil([&reply] { return reply.has_value(); }));
    REQUIRE(service.bodies.size() == 1);
    const QJsonObject sent = QJsonDocument::fromJson(service.bodies.front()).object();
    CHECK(sent.value(u"model"_s).toString() == u"my-own-model");
}

TEST_CASE("R12: testing the connection without a model says what is missing, and the settings can be asked for")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    assistant.testConnection();
    CHECK(assistant.testState() == u"failed");
    CHECK(assistant.testMessage() == assistant.missingHere());

    int asked = 0;
    QObject::connect(&assistant, &AiAssistant::settingsWanted, [&asked] { ++asked; });
    assistant.openSettings();
    CHECK(asked == 1);
}

TEST_CASE("R12: without an address the assistant asks for it and sends nothing")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, u"gpt-test"_s));
    CHECK_FALSE(assistant.ready());
    CHECK(assistant.missing() == u"Add the address in Settings > AI."_s);
    CHECK(assistant.missingHere() == u"Add the address."_s);
    CHECK_FALSE(assistant.connection().has_value());
    CHECK_FALSE(assistant.chatConnection({}).has_value());
    CHECK(assistant.provider() == nullptr);
    CHECK(assistant.host().isEmpty());

    assistant.testConnection();
    CHECK(assistant.testState() == u"failed");
    CHECK(assistant.testMessage() == u"Add the address."_s);

    assistant.fetchModels();
    CHECK(assistant.modelsState() == u"failed");
    CHECK(assistant.modelsProblem() == u"Add the address. Check it above."_s);
    CHECK(assistant.models().isEmpty());

    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"   "_s));
    CHECK_FALSE(assistant.ready());
    CHECK(assistant.missingHere() == u"Add the address."_s);

    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"https://example.com/v1"_s));
    CHECK(assistant.ready());
    CHECK(assistant.host() == u"example.com");
}

TEST_CASE("R12: the reasons shown inside the setup card do not point at the settings page")
{
    Setup setup;
    AiAssistant assistant(setup.settings, setup.prefix);
    CHECK(assistant.missing() == u"Choose the model in Settings > AI."_s);
    CHECK(assistant.missingHere() == u"Choose the model."_s);
    assistant.testConnection();
    CHECK(assistant.testMessage() == u"Choose the model."_s);

    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, u"gpt-test"_s));
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, u"ftp://example.com"_s));
    CHECK(assistant.missing() == u"The address in Settings > AI is not a web address."_s);
    CHECK(assistant.missingHere() == u"The address is not a web address."_s);

    REQUIRE(setup.settings.setValue(u"assistant.service"_s, u"anthropic"_s));
    REQUIRE(setup.settings.setValue(u"assistant.anthropic.model"_s, u"claude-test"_s));
    CHECK(assistant.missing() == u"Add the address in Settings > AI."_s);
    CHECK(assistant.missingHere() == u"Add the address."_s);
    REQUIRE(setup.settings.setValue(u"assistant.anthropic.address"_s, u"https://api.anthropic.com"_s));
    CHECK(assistant.missing() == u"Add the API key in Settings > AI."_s);
    CHECK(assistant.missingHere() == u"Add the API key."_s);
    CHECK_FALSE(assistant.ready());
}

TEST_CASE("R10: restoring the AI settings to their defaults clears the failed test and the model list error")
{
    Setup setup;
    const QByteArray refused = R"({"error": {"message": "Incorrect API key"}})";
    ModelList service("HTTP/1.1 401 Unauthorized\r\nContent-Type: application/json\r\nContent-Length: " +
                      QByteArray::number(refused.size()) + "\r\nConnection: close\r\n\r\n" + refused);
    REQUIRE(service.listening);
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, service.address()));
    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, u"gpt-test"_s));
    REQUIRE(setup.settings.setValue(u"assistant.explain"_s, false));
    AiAssistant assistant(setup.settings, setup.prefix);

    assistant.fetchModels();
    REQUIRE(gs::test::waitUntil([&assistant] { return assistant.modelsState() != u"running"; }));
    CHECK(assistant.modelsState() == u"failed");
    CHECK_FALSE(assistant.modelsProblem().isEmpty());
    assistant.testConnection();
    REQUIRE(gs::test::waitUntil([&assistant] { return assistant.testState() != u"running"; }));
    CHECK(assistant.testState() == u"failed");

    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, QString()));
    REQUIRE(setup.settings.setValue(u"assistant.openai.model"_s, QString()));
    CHECK(assistant.testState().isEmpty());
    CHECK(assistant.modelsState().isEmpty());
    CHECK(assistant.modelsProblem().isEmpty());

    assistant.testConnection();
    CHECK(assistant.testState() == u"failed");
    CHECK_FALSE(assistant.testMessage().isEmpty());
    REQUIRE(setup.settings.setValue(u"assistant.explain"_s, true));
    CHECK(assistant.testState().isEmpty());
    CHECK(assistant.testMessage().isEmpty());
}

TEST_CASE("ADR-0112: fetching the model list never follows a redirect, so the API key only goes to the address in the "
          "settings")
{
    Setup setup;
    const QByteArray listed = R"({"data": [{"id": "gpt-elsewhere"}]})";
    ModelList elsewhere("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                        QByteArray::number(listed.size()) + "\r\nConnection: close\r\n\r\n" + listed);
    REQUIRE(elsewhere.listening);
    ModelList configured("HTTP/1.1 302 Found\r\nLocation: " + elsewhere.address().toUtf8() +
                         "/models\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    REQUIRE(configured.listening);
    REQUIRE(setup.settings.setValue(u"assistant.openai.address"_s, configured.address()));
    AiAssistant assistant(setup.settings, setup.prefix);
    REQUIRE(assistant.saveKey(u"sk-stays-here"_s));

    assistant.fetchModels();
    REQUIRE(gs::test::waitUntil([&assistant] { return assistant.modelsState() != u"running"; }));
    REQUIRE(configured.heads.size() == 1);
    CHECK(configured.heads.front().contains("Bearer sk-stays-here"));
    CHECK(elsewhere.heads.empty());
    CHECK(assistant.modelsState() == u"failed");
    CHECK(assistant.models().isEmpty());
}
