#include "AiProfileDraft.h"

#include "AiAssistant.h"
#include "AppSettings.h"
#include "DraftDiff.h"
#include "DraftPreview.h"
#include "McpTools.h"
#include "ProfileLibrary.h"

#include <gs/input/Profile.h>

#include <QCoreApplication>
#include <QJSEngine>
#include <QRegularExpression>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <optional>
#include <string>

namespace gs::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kMostDraftTokens = 8192;

QString systemText()
{
    QString text = QStringLiteral(
        "You write GameScrcpy key mapping profiles as profile.json. Answer with the profile as one JSON object in a "
        "```json code block and nothing else.\n\n");
    text += mcpProfileFormat();
    text += QStringLiteral(
        "\nRules:\n"
        "- Give every control a short English id and a clear English name.\n"
        "- Put each control where the matching button of the game is: positions are ratios of the picture, from (0, 0) "
        "at the top left to (1, 1) at the bottom right.\n"
        "- Use wasd for walking and camera for looking; every other control is a tap, hold or longPress on the button "
        "it presses.\n"
        "- Write no logic and no resources; only meta and controls.\n");
    return text;
}

QString userText(const QString& description, const QString& name, const QString& app, bool portrait)
{
    QString text = QStringLiteral("Write this profile.\n\nWhat it should do:\n") + description.trimmed();
    text += QStringLiteral("\n\nName: ") + name.trimmed();
    if (!app.trimmed().isEmpty()) {
        text += QStringLiteral("\nApp: ") + app.trimmed();
    }
    text += QStringLiteral("\nOrientation: ") + (portrait ? QStringLiteral("portrait") : QStringLiteral("landscape"));
    return text;
}

std::optional<QString> jsonBlockOf(const QString& answer)
{
    const QRegularExpression fenced(QStringLiteral("```(?:json)?\\s*\\n(.*?)```"),
                                    QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = fenced.match(answer);
    const QString text = match.hasMatch() ? match.captured(1) : answer;
    const qsizetype open = text.indexOf(u'{');
    const qsizetype close = text.lastIndexOf(u'}');
    if (open < 0 || close <= open) {
        return std::nullopt;
    }
    return text.mid(open, close - open + 1);
}

}

AiProfileDraft::AiProfileDraft(QObject* parent)
    : QObject(parent)
{
    AiAssistant* assistant = AiAssistant::instance();
    if (assistant != nullptr) {
        QPointer<AiAssistant> owner(assistant);
        m_provider = [owner](const AiChoice& choice) -> std::unique_ptr<AiProvider> {
            return owner != nullptr ? owner->provider(false, choice) : nullptr;
        };
    }
    m_library = ProfileLibrary::instance();
    if (s_instance == nullptr) {
        s_instance = this;
    }
}

AiProfileDraft::AiProfileDraft(ProviderFactory provider, ProfileLibrary& library, QObject* parent)
    : QObject(parent)
    , m_provider(std::move(provider))
    , m_library(&library)
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
}

AiProfileDraft::~AiProfileDraft()
{
    if (m_running != nullptr) {
        m_running->cancel();
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

AiProfileDraft* AiProfileDraft::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

bool AiProfileDraft::ready() const
{
    const AiAssistant* assistant = AiAssistant::instance();
    return assistant != nullptr && assistant->ready();
}

QString AiProfileDraft::missing() const
{
    const AiAssistant* assistant = AiAssistant::instance();
    return assistant != nullptr ? assistant->missing() : QString();
}

bool AiProfileDraft::configure(const QString& service, const QString& address, const QString& key,
                               const QString& model)
{
    const QString chosen = service.trimmed();
    const QString wanted = model.trimmed();
    const std::string serviceName = chosen.toStdString();
    const bool known = std::ranges::any_of(settings::kAiServiceNames,
                                          [&serviceName](std::string_view name) { return name == serviceName; });
    if (!known || wanted.isEmpty()) {
        return false;
    }
    AppSettings* appSettings = AppSettings::instance();
    if (appSettings == nullptr) {
        return false;
    }
    const QString endpoint = u"assistant."_s + chosen;
    QVariantMap values{{u"assistant.service"_s, chosen}, {endpoint + u".model"_s, wanted}};
    if (!address.trimmed().isEmpty()) {
        values.insert(endpoint + u".address"_s, address.trimmed());
    }
    if (!appSettings->setValues(values)) {
        return false;
    }
    if (!key.trimmed().isEmpty()) {
        AiAssistant* assistant = AiAssistant::instance();
        if (assistant == nullptr || assistant->service() != chosen || !assistant->saveKey(key)) {
            return false;
        }
    }
    emit stateChanged();
    return true;
}

bool AiProfileDraft::draft(const QString& description, const QString& name, const QString& app, bool portrait)
{
    if (m_state == u"running") {
        return false;
    }
    m_running.reset();
    if (description.trimmed().isEmpty()) {
        setState(u"failed"_s, QCoreApplication::translate("AiProfileDraft", "Describe the key mapping first."));
        return false;
    }
    const QString wanted = name.trimmed().isEmpty()
                               ? QCoreApplication::translate("AiProfileDraft", "New profile", "name of a new profile")
                               : name.trimmed();
    std::unique_ptr<AiProvider> provider;
    if (m_provider) {
        provider = m_provider({});
    }
    if (provider == nullptr) {
        const QString why = missing();
        setState(u"failed"_s, why.isEmpty() ? QCoreApplication::translate("AiProfileDraft", "No AI model is set up.")
                                            : why);
        return false;
    }
    m_name = wanted;
    m_app = app.trimmed();
    m_portrait = portrait;
    m_preview.clear();
    emit previewChanged();
    const quint64 generation = ++m_generation;
    m_running = std::move(provider);
    setState(u"running"_s);
    QPointer<AiProfileDraft> self(this);
    const AiRequest request{.system = systemText(),
                            .turns = {AiTurn{.role = AiTurn::Role::User,
                                             .text = userText(description, wanted, app, portrait)}},
                            .stream = false,
                            .maxTokens = kMostDraftTokens};
    m_running->send(request, AiProvider::Handlers{.text = {},
                                                  .done = [self, generation](AiReply reply) {
                                                      if (self != nullptr && self->m_generation == generation) {
                                                          self->answered(reply);
                                                      }
                                                  }});
    return true;
}

void AiProfileDraft::cancel()
{
    ++m_generation;
    if (m_running != nullptr) {
        m_running->cancel();
        m_running.reset();
    }
    if (m_state == u"running") {
        setState(u"idle"_s);
    }
}

QString AiProfileDraft::adopt()
{
    if (m_preview.isEmpty() || m_library == nullptr) {
        return {};
    }
    const QString text = m_preview.value(u"profileText"_s).toString();
    const input::LoadResult loaded = input::loadProfile(text.toStdString());
    if (!loaded.ok()) {
        setState(u"failed"_s, QCoreApplication::translate("AiProfileDraft", "The draft's profile.json has problems."));
        return {};
    }
    const QString id = m_library->add(loaded.profile);
    if (id.isEmpty()) {
        setState(u"failed"_s, QCoreApplication::translate("AiProfileDraft", "The profile could not be created."));
        return {};
    }
    if (!m_app.isEmpty()) {
        static_cast<void>(m_library->setApp(id, m_app));
    }
    m_preview.clear();
    emit previewChanged();
    setState(u"idle"_s);
    emit adopted(id);
    return id;
}

void AiProfileDraft::discard()
{
    m_preview.clear();
    emit previewChanged();
    setState(u"idle"_s);
}

void AiProfileDraft::answered(const AiReply& reply)
{
    if (!reply.problem.isEmpty()) {
        setState(u"failed"_s, reply.problem);
        return;
    }
    QString problem;
    if (!parse(reply.text, problem)) {
        setState(u"failed"_s, problem);
        return;
    }
    setState(u"ready"_s);
}

bool AiProfileDraft::parse(const QString& text, QString& problem)
{
    const std::optional<QString> block = jsonBlockOf(text);
    if (!block) {
        problem = QCoreApplication::translate("AiProfileDraft", "The answer holds no profile.json.");
        return false;
    }
    QString json = *block;
    input::LoadResult loaded = input::loadProfile(json.toStdString());
    if (!loaded.ok()) {
        QStringList details;
        for (const input::Diagnostic& diagnostic : loaded.diagnostics) {
            if (diagnostic.severity == input::Severity::Error) {
                details.append(QString::fromStdString(diagnostic.path + ": " + diagnostic.detail));
            }
        }
        problem = QCoreApplication::translate("AiProfileDraft", "The profile.json it wrote has problems: %1")
                      .arg(details.join(QStringLiteral("; ")));
        return false;
    }
    input::Profile profile = loaded.profile;
    profile.meta.name = m_name.toStdString();
    if (!m_app.isEmpty()) {
        profile.meta.app = m_app.toStdString();
    }
    profile.meta.orientation = m_portrait ? input::Orientation::Portrait : input::Orientation::Landscape;
    json = QString::fromStdString(input::saveProfile(profile));
    const input::LoadResult again = input::loadProfile(json.toStdString());
    if (!again.ok()) {
        problem = QCoreApplication::translate("AiProfileDraft", "The profile.json it wrote has problems.");
        return false;
    }
    DraftPreviewFacts facts{.name = m_name, .kind = u"profile"_s, .keymap = true, .previewable = true};
    facts.afterKeys = draftKeyLayoutList(again.profile);
    facts.afterKeysCount = static_cast<int>(again.profile.controls.size());
    facts.added = static_cast<int>(draftLinesOf(json).size());
    facts.files = QVariantList{QVariantMap{{u"path"_s, u"profile.json"_s},
                                           {u"state"_s, u"added"_s},
                                           {u"added"_s, facts.added},
                                           {u"removed"_s, 0},
                                           {u"conflict"_s, false},
                                           {u"created"_s, true}}};
    QVariantMap preview = draftPreviewMap(facts);
    preview.insert(u"profileText"_s, json);
    m_preview = preview;
    emit previewChanged();
    return true;
}

void AiProfileDraft::setState(const QString& state, const QString& problem)
{
    m_state = state;
    m_problem = problem;
    emit stateChanged();
}

}