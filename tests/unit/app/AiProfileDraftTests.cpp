#include "AiProfileDraft.h"
#include "McpTestSupport.h"
#include "ProfileLibrary.h"

#include <doctest/doctest.h>

#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using gs::app::AiChoice;
using gs::app::AiProfileDraft;
using gs::app::AiProvider;
using gs::app::AiReply;
using gs::app::AiRequest;
using gs::app::ProfileEntry;
using gs::app::ProfileLibrary;
using namespace Qt::StringLiterals;

namespace {

constexpr const char* kAnswer = R"(Here is the profile.
```json
{"format": "gamescrcpy.profile", "version": 3,
 "meta": {"name": "Drafted"},
 "controls": [{"id": "fire", "name": "Fire", "type": "hold", "anchor": "right", "offset": [-0.3, 0.1],
               "inputs": {"press": "Mouse.Left"}},
              {"id": "move", "name": "Move", "type": "wasd", "anchor": "bottomLeft", "offset": [0.3, -0.3],
               "inputs": {"up": "KeyW", "down": "KeyS", "left": "KeyA", "right": "KeyD"}}]}
```)";

struct Asked {
    std::vector<AiRequest> requests;
    int cancels = 0;
};

class FakeProvider final : public AiProvider
{
public:
    FakeProvider(std::shared_ptr<Asked> asked, QString answer)
        : m_asked(std::move(asked))
        , m_answer(std::move(answer))
    {
    }

    void send(const AiRequest& request, Handlers handlers) override
    {
        m_asked->requests.push_back(request);
        if (handlers.done) {
            AiReply reply;
            reply.text = m_answer;
            handlers.done(reply);
        }
    }

    void cancel() override { ++m_asked->cancels; }

private:
    std::shared_ptr<Asked> m_asked;
    QString m_answer;
};

class Fixture
{
public:
    Fixture()
        : m_library(m_folder.path() / "profiles")
    {
    }

    void answer(const QString& text) { m_answer = text; }

    [[nodiscard]] std::shared_ptr<Asked> asked() const { return std::make_shared<Asked>(); }
    [[nodiscard]] ProfileLibrary& library() noexcept { return m_library; }

    [[nodiscard]] std::unique_ptr<AiProfileDraft> make(const std::shared_ptr<Asked>& asked)
    {
        const QString answer = m_answer;
        AiProfileDraft::ProviderFactory factory = [asked, answer](const AiChoice&) -> std::unique_ptr<AiProvider> {
            return std::make_unique<FakeProvider>(asked, answer);
        };
        return std::make_unique<AiProfileDraft>(std::move(factory), m_library);
    }

private:
    gs::test::McpApplication m_application;
    gs::test::McpFolder m_folder;
    ProfileLibrary m_library;
    QString m_answer = QString::fromUtf8(kAnswer);
};

}

TEST_CASE("R12: AI drafting a new profile leaves a preview with the keys it wrote until the user adopts it")
{
    Fixture fixture;
    const std::shared_ptr<Asked> asked = fixture.asked();
    const std::unique_ptr<AiProfileDraft> draft = fixture.make(asked);
    CHECK_FALSE(draft->ready());
    REQUIRE(draft->draft(QStringLiteral("WASD walks, left button fires"), QStringLiteral("Draft two"),
                         QStringLiteral("com.example.shooter"), false));
    CHECK(draft->state() == u"ready");
    REQUIRE(asked->requests.size() == 1);
    CHECK(asked->requests.front().system.contains(QStringLiteral("profile.json")));
    CHECK(asked->requests.front().turns.front().text.contains(QStringLiteral("WASD walks")));

    const QVariantMap preview = draft->preview();
    REQUIRE_FALSE(preview.isEmpty());
    CHECK(preview.value(QStringLiteral("keymap")).toBool());
    CHECK(preview.value(QStringLiteral("beforeKeys")).toList().isEmpty());
    const QVariantList after = preview.value(QStringLiteral("afterKeys")).toList();
    REQUIRE(after.size() == 2);
    CHECK(after.front().toMap().value(QStringLiteral("id")).toString() == u"fire");
    CHECK(after.front().toMap().value(QStringLiteral("type")).toString() == u"hold");
    CHECK(fixture.library().entries().isEmpty());

    const QString id = draft->adopt();
    REQUIRE_FALSE(id.isEmpty());
    const ProfileEntry* entry = fixture.library().find(id);
    REQUIRE(entry != nullptr);
    CHECK(entry->name == u"Draft two");
    CHECK(entry->app == u"com.example.shooter");
    CHECK(entry->controls == 2);
    CHECK(draft->preview().isEmpty());
    CHECK(fixture.library().entries().size() == 1);
}

TEST_CASE("R12: an AI draft with a broken profile.json is reported and nothing is adopted")
{
    Fixture fixture;
    fixture.answer(QStringLiteral("```json\n{\"format\": \"gamescrcpy.profile\"}\n```"));
    const std::shared_ptr<Asked> asked = fixture.asked();
    const std::unique_ptr<AiProfileDraft> draft = fixture.make(asked);
    REQUIRE(draft->draft(QStringLiteral("anything"), QStringLiteral("Broken"), {}, false));
    CHECK(draft->state() == u"failed");
    CHECK(draft->problem().contains(QStringLiteral("profile.json")));
    CHECK(draft->preview().isEmpty());
    CHECK(draft->adopt().isEmpty());
    CHECK(fixture.library().entries().isEmpty());
}

TEST_CASE("R12: giving up an AI draft keeps the library as it was")
{
    Fixture fixture;
    const std::shared_ptr<Asked> asked = fixture.asked();
    const std::unique_ptr<AiProfileDraft> draft = fixture.make(asked);
    REQUIRE(draft->draft(QStringLiteral("anything"), QStringLiteral("Dropped"), {}, true));
    REQUIRE_FALSE(draft->preview().isEmpty());
    draft->discard();
    CHECK(draft->preview().isEmpty());
    CHECK(fixture.library().entries().isEmpty());
    CHECK(draft->adopt().isEmpty());
}