#include "AiChats.h"

#include "AiAssistant.h"
#include "AppSettings.h"
#include "BlueprintApi.h"
#include "BlueprintLabels.h"
#include "Commands.h"
#include "HelpLibrary.h"
#include "McpGuides.h"
#include "ScriptWorkbenchApi.h"
#include "SettingsCatalog.h"

#include <gs/base/Log.h>
#include <gs/bp/Blueprint.h>
#include <gs/bp/Nodes.h>
#include <gs/input/Profile.h>
#include <gs/platform/AtomicFile.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJSEngine>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStringList>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::app {

using namespace Qt::StringLiterals;

namespace {

constexpr std::string_view kCategory = "ai";
constexpr QStringView kFormat = u"gamescrcpy.ai-chat";
constexpr QStringView kArchiveFormat = u"gamescrcpy.ai-chat-archive";
constexpr QStringView kIndexFormat = u"gamescrcpy.ai-chats";
constexpr int kVersion = 1;
constexpr std::array<QStringView, 6> kPages{u"devices", u"profiles", u"tasks", u"extensions", u"settings", u"help"};

McpOutcome said(const QString& text, bool failed = false)
{
    return McpOutcome{.content = QJsonArray{QJsonObject{{u"type"_s, u"text"_s}, {u"text"_s, text}}},
                      .failed = failed,
                      .code = {}};
}

QJsonObject stringProperty(const QString& description)
{
    return QJsonObject{{u"type"_s, u"string"_s}, {u"description"_s, description}};
}

QJsonObject toolSchema(const QString& name, const QString& description, const QJsonObject& properties,
                       const QJsonArray& required = {})
{
    QJsonObject schema{{u"type"_s, u"object"_s}, {u"properties"_s, properties}};
    if (!required.isEmpty()) {
        schema.insert(u"required"_s, required);
    }
    return QJsonObject{{u"name"_s, name},
                       {u"kind"_s, mcpToolKindName(McpToolKind::Read)},
                       {u"description"_s, description},
                       {u"inputSchema"_s, schema}};
}

QString inLanguage(const std::map<QString, QString>& texts, const QString& language)
{
    if (const auto found = texts.find(language); found != texts.end() && !found->second.isEmpty()) {
        return found->second;
    }
    if (const auto english = texts.find(u"en"_s); english != texts.end()) {
        return english->second;
    }
    return texts.empty() ? QString() : texts.begin()->second;
}

QString titleFrom(const QJsonObject& state)
{
    for (const QJsonValue& value : state.value(u"items"_s).toArray()) {
        const QJsonObject item = value.toObject();
        if (item.value(u"kind"_s).toString() == u"user") {
            const QString words = item.value(u"text"_s).toString().simplified();
            return words.size() > AiChats::kMostTitleChars ? words.left(AiChats::kMostTitleChars) + u"\u2026"_s
                                                           : words;
        }
    }
    return {};
}

bool mentions(const QString& query, std::initializer_list<QStringView> texts)
{
    const QStringList words = query.split(u' ', Qt::SkipEmptyParts);
    return std::ranges::all_of(words, [&texts](const QString& word) {
        return std::ranges::any_of(texts,
                                   [&word](QStringView text) { return text.contains(word, Qt::CaseInsensitive); });
    });
}

QString cut(const QString& text, qsizetype most)
{
    return text.size() > most ? text.left(most) + u"\u2026"_s : text;
}

QString sentenceAround(const QString& text, const QString& word)
{
    const QString flattened = text.simplified();
    const qsizetype at = flattened.indexOf(word, 0, Qt::CaseInsensitive);
    if (at < 0) {
        return cut(flattened, AiChats::kMostTitleChars * 3);
    }
    constexpr qsizetype kAround = 60;
    const qsizetype from = std::max<qsizetype>(0, at - kAround);
    const qsizetype to = std::min<qsizetype>(flattened.size(), at + word.size() + kAround);
    QString line = flattened.mid(from, to - from);
    if (from > 0) {
        line.prepend(u"\u2026"_s);
    }
    if (to < flattened.size()) {
        line.append(u"\u2026"_s);
    }
    return line;
}

class EnglishLabels final : public bp::Labels
{
public:
    explicit EnglishLabels(const BlueprintLabels& labels)
        : m_labels(labels)
    {
    }

    [[nodiscard]] std::string text(std::string_view key) const override { return m_labels.english(key); }
    [[nodiscard]] std::string english(std::string_view key) const override { return m_labels.english(key); }
    [[nodiscard]] std::string keyName(std::string_view key) const override { return m_labels.keyName(key); }

private:
    const BlueprintLabels& m_labels;
};

QString textOf(const McpOutcome& outcome)
{
    QString text;
    for (const QJsonValue& part : outcome.content) {
        const QJsonObject item = part.toObject();
        if (item.value(u"type"_s).toString() == u"text") {
            text += item.value(u"text"_s).toString();
        }
    }
    return text;
}

QString settingValue(const SettingInfo& info, const QVariant& value)
{
    if (info.kind == u"text") {
        return value.toString().isEmpty() ? u"empty"_s : u"filled in (not shown)"_s;
    }
    if (info.kind == u"boolean") {
        return value.toBool() ? u"on"_s : u"off"_s;
    }
    return value.toString();
}

QString commandText(const char* source)
{
    return source == nullptr || *source == '\0' ? QString() : QCoreApplication::translate("Commands", source);
}

QString scopeText(CommandScope scope)
{
    const std::uint8_t bits = scopeBits(scope);
    const auto has = [bits](CommandScope one) { return (bits & scopeBits(one)) != 0; };
    if (has(CommandScope::Global)) {
        return u"in every window"_s;
    }
    if (has(CommandScope::Editor) && has(CommandScope::Mirror)) {
        return u"in a key mapping editor"_s;
    }
    if (has(CommandScope::Editor)) {
        return u"in the profile editor"_s;
    }
    if (has(CommandScope::Mirror)) {
        return u"in a mirror window"_s;
    }
    return u"in the main window"_s;
}

}

QString aiConnectionLog(const QString& log, const QString& home, int most)
{
    static const QRegularExpression stamped(
        u"^\\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d:\\d\\d\\.\\d{3} \\w+\\s+(.*)$"_s);
    static constexpr std::array<QStringView, 6> kCategories{u"[session]", u"[server]",    u"[audio]",
                                                            u"[ffmpeg]",  u"[companion]", u"GameScrcpy "};
    static constexpr std::array<QStringView, 23> kWords{
        u"connect", u"adb",     u"usb",      u"aoa",     u"wireless", u"wifi",     u"wi-fi", u"pair",
        u"mirror",  u"picture", u"video",    u"audio",   u"decod",    u"encod",    u"codec", u"touch on",
        u"uhid",    u"capture", u"transport", u"tunnel", u"latency",  u"display", u"touch box"};
    std::vector<QString> kept;
    bool keeping = false;
    for (QString line : log.split(u'\n')) {
        if (line.endsWith(u'\r')) {
            line.chop(1);
        }
        const QRegularExpressionMatch match = stamped.match(line);
        if (!match.hasMatch()) {
            if (keeping && !line.isEmpty()) {
                kept.back() += u'\n' + line;
            }
            continue;
        }
        const QString message = match.captured(1);
        const auto starts = [&message](QStringView start) { return message.startsWith(start); };
        const auto says = [&message](QStringView word) { return message.contains(word, Qt::CaseInsensitive); };
        keeping = std::ranges::any_of(kCategories, starts) || std::ranges::any_of(kWords, says);
        if (keeping) {
            kept.push_back(line);
        }
    }
    if (kept.empty()) {
        return u"The recent log has no line about phones connecting or mirroring."_s;
    }
    const auto first = kept.size() > static_cast<std::size_t>(most)
                           ? kept.end() - static_cast<std::ptrdiff_t>(most)
                           : kept.begin();
    QStringList lines(first, kept.end());
    QString text = lines.join(u'\n');
    if (!home.isEmpty()) {
        text.replace(QDir::toNativeSeparators(home), u"~"_s, Qt::CaseInsensitive);
        text.replace(QDir::fromNativeSeparators(home), u"~"_s, Qt::CaseInsensitive);
    }
    return u"Recent lines about phones connecting and mirroring, oldest first:\n"_s + text;
}

namespace {

qsizetype compactSize(const QJsonObject& object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact).size();
}

qsizetype entrySize(const QJsonValue& entry)
{
    const QJsonArray wrapped{entry};
    return QJsonDocument(wrapped).toJson(QJsonDocument::Compact).size() - 2;
}

QJsonArray newestEntriesThatFit(const QJsonArray& entries, qsizetype& room)
{
    qsizetype used = 0;
    qsizetype first = entries.size();
    while (first > 0) {
        const qsizetype cost = entrySize(entries.at(first - 1)) + (first == entries.size() ? 0 : 1);
        if (used + cost > room) {
            break;
        }
        used += cost;
        --first;
    }
    room -= used;
    QJsonArray kept;
    for (qsizetype index = first; index < entries.size(); ++index) {
        kept.append(entries.at(index));
    }
    return kept;
}

std::error_code readWholeFile(const std::filesystem::path& file, std::string& bytes)
{
    std::error_code sized;
    const std::uintmax_t size = std::filesystem::file_size(file, sized);
    return sized ? sized : platform::readFile(file, static_cast<std::size_t>(size), bytes);
}

enum class AppendResult { Ok, OpenFailed, WriteFailed };

bool endsWithNewline(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return false;
    }
    in.seekg(-1, std::ios::end);
    char last = '\0';
    in.get(last);
    return in && last == '\n';
}

AppendResult appendLines(const std::filesystem::path& file, const QByteArray& lines, std::uintmax_t size)
{
    const bool newline = size > 0 && !endsWithNewline(file);
    std::ofstream out(file, std::ios::binary | std::ios::app);
    if (!out) {
        return AppendResult::OpenFailed;
    }
    if (newline) {
        out.put('\n');
    }
    out.write(lines.constData(), lines.size());
    out.flush();
    const bool broken = !out;
    out.close();
    if (!broken && !out.fail()) {
        return AppendResult::Ok;
    }
    std::error_code rolled;
    std::filesystem::resize_file(file, size, rolled);
    if (rolled) {
        log::warning(kCategory, "the archive of the conversation could not be cut back after a failed write: {}",
                     rolled.message());
    }
    return AppendResult::WriteFailed;
}

}

AiChatSpill aiSpillChat(const QJsonObject& document, qsizetype mostBytes)
{
    AiChatSpill spill{.kept = document};
    if (mostBytes <= 0 || compactSize(document) <= mostBytes) {
        return spill;
    }
    const QJsonArray items = document.value(u"items"_s).toArray();
    const QJsonArray turns = document.value(u"history"_s).toArray();
    QJsonObject bounded = document;
    bounded.insert(u"items"_s, QJsonArray());
    bounded.insert(u"history"_s, QJsonArray());
    qsizetype room = mostBytes - compactSize(bounded);
    const QJsonArray keptItems = newestEntriesThatFit(items, room);
    const QJsonArray keptTurns = newestEntriesThatFit(turns, room);
    qsizetype start = 0;
    while (start < keptTurns.size() && keptTurns.at(start).toObject().value(u"role"_s).toString() != u"user"_s) {
        ++start;
    }
    QJsonArray wholeTurns;
    for (qsizetype index = start; index < keptTurns.size(); ++index) {
        wholeTurns.append(keptTurns.at(index));
    }
    for (qsizetype index = 0; index < items.size() - keptItems.size(); ++index) {
        spill.items.append(items.at(index));
    }
    for (qsizetype index = 0; index < turns.size() - wholeTurns.size(); ++index) {
        spill.history.append(turns.at(index));
    }
    bounded.insert(u"items"_s, keptItems);
    bounded.insert(u"history"_s, wholeTurns);
    spill.kept = bounded;
    return spill;
}

QJsonObject aiBoundedChat(const QJsonObject& document, qsizetype mostBytes)
{
    return aiSpillChat(document, mostBytes).kept;
}

AiChatTools::AiChatTools(AiToolRunner* base, const HelpLibrary* help, Navigate navigate)
    : m_base(base)
    , m_help(help)
    , m_navigate(std::move(navigate))
{
}

QJsonArray AiChatTools::tools() const
{
    QJsonArray all = m_base != nullptr ? m_base->tools() : QJsonArray();
    all.append(toolSchema(u"read_help"_s,
                          u"Reads GameScrcpy's help. Without arguments it lists the articles by slug and title; with "
                          u"topic it returns that article; with query it lists the articles that mention the words."_s,
                          QJsonObject{{u"topic"_s, stringProperty(u"Slug of an article from the list."_s)},
                                      {u"query"_s, stringProperty(u"Words to look for in the help."_s)}}));
    all.append(toolSchema(u"read_guide"_s,
                          u"Reads the step-by-step guide for a job before you do it: make_keymap, vision_logic, "
                          u"make_component, make_task or make_extension. Without a name it lists the guides."_s,
                          QJsonObject{{u"name"_s, stringProperty(u"Name of the guide."_s)}}));
    QJsonArray pages;
    for (const QStringView page : kPages) {
        pages.append(page.toString());
    }
    all.append(toolSchema(
        u"open_page"_s,
        u"Shows the user a place in GameScrcpy's main window: a page, a settings section or a help article. It only "
        u"shows the place and never changes a setting."_s,
        QJsonObject{{u"page"_s, QJsonObject{{u"type"_s, u"string"_s}, {u"enum"_s, pages}}},
                    {u"section"_s, stringProperty(u"For settings, one of video, audio, input, shortcuts, general, "
                                                  u"appearance, extensions, ai, about; for help, the article slug from "
                                                  u"read_help."_s)}},
        QJsonArray{u"page"_s}));
    all.append(toolSchema(
        u"read_blocks"_s,
        u"Looks up the blocks of the logic view, the blueprint editor: each block's name as the user sees it, its "
        u"English name, its group, the API it calls and what it does. With query it lists the blocks whose names or "
        u"API mention the words; without it, the groups and the blocks in each. Use it to explain a block or to say "
        u"which block does something."_s,
        QJsonObject{{u"query"_s, stringProperty(u"Words from a block's name or the API it calls, in any language."_s)}}));
    all.append(toolSchema(
        u"read_settings"_s,
        u"Reads GameScrcpy's settings: what each one does, the section of the settings page that has it, its value now "
        u"and its default. Text such as folders and addresses is not shown. With query or section it lists the "
        u"matching settings; without them, the setting names by section. It never changes a setting; to show the user "
        u"one, call open_page with page settings and its section."_s,
        QJsonObject{{u"query"_s, stringProperty(u"Words from the setting's name or description."_s)},
                    {u"section"_s, stringProperty(u"One of video, audio, input, general, appearance, ai."_s)}}));
    all.append(toolSchema(
        u"list_commands"_s,
        u"Lists GameScrcpy's commands, the actions of the command palette and the menus, with the window each works in "
        u"and its keyboard shortcut. With query it lists the commands that mention the words and says what each does. "
        u"The user changes shortcuts in the settings, section shortcuts."_s,
        QJsonObject{{u"query"_s, stringProperty(u"Words from the command's name or description."_s)}}));
    all.append(toolSchema(
        u"read_connection_log"_s,
        u"Reads the recent lines of GameScrcpy's log about phones connecting and mirroring: adb, USB, wireless, the "
        u"picture, the sound and touch, oldest first. Use it with list_phones when a phone does not connect, drops, "
        u"or shows no picture or sound."_s,
        QJsonObject{{u"phone"_s, stringProperty(u"Name or serial of a phone, to keep only its lines."_s)}}));
    return all;
}

void AiChatTools::run(const QString& tool, const QJsonObject& arguments, McpToolHost::Reply reply)
{
    if (tool == u"read_help") {
        reply(readHelp(arguments));
        return;
    }
    if (tool == u"read_guide") {
        reply(readGuide(arguments));
        return;
    }
    if (tool == u"open_page") {
        reply(openPage(arguments));
        return;
    }
    if (tool == u"read_blocks") {
        reply(readBlocks(arguments));
        return;
    }
    if (tool == u"read_settings") {
        reply(readSettings(arguments));
        return;
    }
    if (tool == u"list_commands") {
        reply(listCommands(arguments));
        return;
    }
    if (tool == u"read_connection_log") {
        readConnectionLog(arguments, std::move(reply));
        return;
    }
    if (m_base == nullptr) {
        reply(said(u"No tools are available."_s, true));
        return;
    }
    m_base->run(tool, arguments, std::move(reply));
}

McpOutcome AiChatTools::readHelp(const QJsonObject& arguments) const
{
    if (m_help == nullptr) {
        return said(u"The help is not available here."_s, true);
    }
    const QString language = m_help->language();
    const QString slug = arguments.value(u"topic"_s).toString().trimmed();
    if (!slug.isEmpty()) {
        const HelpTopic* topic = m_help->find(slug);
        if (topic == nullptr) {
            return said(u"There is no help article %1; call read_help without arguments for the list."_s.arg(slug),
                        true);
        }
        QString text = inLanguage(topic->texts, language);
        if (text.size() > kMostHelpChars) {
            text = text.left(kMostHelpChars) + u"\n[Cut here.]"_s;
        }
        const QString source =
            topic->extension.isEmpty() ? QString() : u"From the extension %1.\n\n"_s.arg(topic->extensionName);
        return said(u"# %1\n\n%2%3"_s.arg(inLanguage(topic->titles, language), source, text));
    }
    const QString query = arguments.value(u"query"_s).toString().simplified();
    QStringList lines;
    for (const HelpTopic& topic : m_help->topics()) {
        const QString title = inLanguage(topic.titles, language);
        if (!query.isEmpty() && !title.contains(query, Qt::CaseInsensitive) &&
            !inLanguage(topic.texts, language).contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        lines.append(topic.extension.isEmpty() ? u"- %1: %2"_s.arg(topic.slug, title)
                                               : u"- %1: %2 (from the extension %3)"_s.arg(topic.slug, title,
                                                                                            topic.extensionName));
    }
    if (lines.isEmpty()) {
        return said(u"No help article mentions \"%1\"."_s.arg(query));
    }
    const QString heading = query.isEmpty() ? u"Help articles (slug: title):"_s
                                            : u"Help articles that mention \"%1\":"_s.arg(query);
    return said(heading + u'\n' + lines.join(u'\n'));
}

McpOutcome AiChatTools::readGuide(const QJsonObject& arguments)
{
    const QString name = arguments.value(u"name"_s).toString().trimmed();
    if (name.isEmpty()) {
        QStringList lines;
        for (const QJsonValue& value : mcpPromptList()) {
            const QJsonObject guide = value.toObject();
            lines.append(
                u"- %1: %2"_s.arg(guide.value(u"name"_s).toString(), guide.value(u"description"_s).toString()));
        }
        return said(u"Guides:\n"_s + lines.join(u'\n'));
    }
    const std::optional<QJsonObject> prompt = mcpPrompt(name, {});
    if (!prompt) {
        return said(u"There is no guide %1; call read_guide without a name for the list."_s.arg(name), true);
    }
    QStringList parts;
    for (const QJsonValue& message : prompt->value(u"messages"_s).toArray()) {
        parts.append(message.toObject().value(u"content"_s).toObject().value(u"text"_s).toString());
    }
    return said(parts.join(u"\n\n"_s));
}

McpOutcome AiChatTools::openPage(const QJsonObject& arguments) const
{
    const QString page = arguments.value(u"page"_s).toString().trimmed();
    if (std::ranges::find(kPages, QStringView(page)) == kPages.end()) {
        return said(u"There is no page %1; the pages are devices, profiles, tasks, extensions, settings and help."_s.arg(
                        page),
                    true);
    }
    const QString section = arguments.value(u"section"_s).toString().trimmed();
    if (m_navigate) {
        m_navigate(page, section);
    }
    return said(section.isEmpty() ? u"Showed the user the %1 page."_s.arg(page)
                                  : u"Showed the user the %1 page at %2."_s.arg(page, section));
}

McpOutcome AiChatTools::readBlocks(const QJsonObject& arguments)
{
    static const BlueprintLabels labels;
    static const EnglishLabels englishLabels(labels);
    auto context = std::make_shared<bp::Context>();
    context->api = blueprintApi();
    context->labels = &labels;
    context->fileName = "logic.gsbp";
    std::map<std::string, QString, std::less<>> typeTitles;
    for (const std::string_view name : input::kControlTypeNames) {
        if (name == "component" || name == "behavior") {
            continue;
        }
        std::string type(name);
        type[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(type[0])));
        const std::string title = labels.text("type:" + type);
        typeTitles.emplace(std::string(name), QString::fromStdString(title));
        context->controls.push_back({std::string(name), title, type, {}});
    }
    bp::Context english = *context;
    english.labels = &englishLabels;
    const bp::Asset asset = bp::Blueprint::starter(bp::AssetKind::Profile, *context);
    const QString query = arguments.value(u"query"_s).toString().simplified();
    std::vector<bp::CatalogEntry> entries;
    std::map<std::string, QString, std::less<>> englishTitles;
    std::set<std::string, std::less<>> aliased;
    if (!asset.graphs.empty()) {
        const bp::Graph& graph = asset.graphs.front();
        entries = bp::catalog(asset, graph, *context, {}, {}, {});
        for (const bp::CatalogEntry& entry : bp::catalog(asset, graph, english, {}, {}, {})) {
            englishTitles.emplace(entry.id, QString::fromStdString(entry.title));
        }
        if (!query.isEmpty()) {
            for (const bp::CatalogEntry& entry : bp::catalog(asset, graph, *context, {}, {}, query.toStdString())) {
                aliased.insert(entry.id);
            }
        }
    }
    const auto groupOf = [&typeTitles](const bp::CatalogEntry& entry) {
        if (entry.node.data.is_object()) {
            const auto control = entry.node.data.find("control");
            if (control != entry.node.data.end() && control->is_string()) {
                const auto owner = typeTitles.find(control->get<std::string>());
                if (owner != typeTitles.end()) {
                    return u"blocks of a %1 component"_s.arg(owner->second);
                }
            }
        }
        return QString::fromStdString(entry.groupTitle);
    };
    if (query.isEmpty()) {
        std::vector<std::pair<QString, QStringList>> groups;
        for (const bp::CatalogEntry& entry : entries) {
            const QString group = groupOf(entry);
            auto found = std::ranges::find(groups, group, &std::pair<QString, QStringList>::first);
            if (found == groups.end()) {
                found = groups.emplace(groups.end(), group, QStringList());
            }
            found->second.append(QString::fromStdString(entry.title));
        }
        QStringList lines;
        for (const auto& [group, titles] : groups) {
            lines.append(u"- %1: %2"_s.arg(group, titles.join(u", "_s)));
        }
        return said(u"Blocks by group; call read_blocks with words to see what a block does and the API it calls:\n"_s +
                    lines.join(u'\n'));
    }
    const ScriptApi& api = ScriptApi::installed();
    QStringList lines;
    int found = 0;
    for (const bp::CatalogEntry& entry : entries) {
        const QString title = QString::fromStdString(entry.title);
        const auto known = englishTitles.find(entry.id);
        const QString englishTitle = known != englishTitles.end() ? known->second : QString();
        const QString called = QString::fromStdString(entry.api);
        if ((!aliased.contains(entry.id) && !mentions(query, {title, englishTitle, called})) || ++found > kMostBlocks) {
            continue;
        }
        QString line = u"- "_s + title;
        if (!englishTitle.isEmpty() && englishTitle != title) {
            line += u" (%1)"_s.arg(englishTitle);
        }
        line += u" · "_s + groupOf(entry);
        if (!called.isEmpty()) {
            line += u" · `%1`"_s.arg(called);
        }
        const QString description = api.documentationOf(called);
        if (!description.isEmpty()) {
            line += u"\n  "_s + cut(description.simplified(), kMostBlockChars);
        }
        lines.append(line);
    }
    if (lines.isEmpty()) {
        return said(u"No block mentions \"%1\"; call read_blocks without query for all of them."_s.arg(query));
    }
    QString text =
        u"Blocks that mention \"%1\" (name, English name, group, the API it calls):\n"_s.arg(query) + lines.join(u'\n');
    if (found > kMostBlocks) {
        text += u"\n[%1 more; add words to narrow them.]"_s.arg(found - kMostBlocks);
    }
    return said(text);
}

McpOutcome AiChatTools::readSettings(const QJsonObject& arguments)
{
    const QString query = arguments.value(u"query"_s).toString().simplified();
    const QString section = arguments.value(u"section"_s).toString().trimmed();
    const std::vector<SettingInfo> infos = settingInfos();
    if (query.isEmpty() && section.isEmpty()) {
        std::vector<std::pair<QString, QStringList>> sections;
        for (const SettingInfo& info : infos) {
            auto found = std::ranges::find(sections, info.section, &std::pair<QString, QStringList>::first);
            if (found == sections.end()) {
                found = sections.emplace(sections.end(), info.section, QStringList());
            }
            found->second.append(info.title);
        }
        QStringList lines;
        for (const auto& [name, titles] : sections) {
            lines.append(u"- %1: %2"_s.arg(name, titles.join(u", "_s)));
        }
        return said(u"Settings by section; call read_settings with query or section for what they do and their "
                    u"values:\n"_s +
                    lines.join(u'\n'));
    }
    const AppSettings* settings = AppSettings::instance();
    const QVariantMap values = settings != nullptr ? settings->values() : QVariantMap();
    QStringList lines;
    int found = 0;
    for (const SettingInfo& info : infos) {
        if ((!section.isEmpty() && info.section != section) ||
            !mentions(query, {info.title, info.description, info.path}) || ++found > kMostSettings) {
            continue;
        }
        QString line = u"- %1 (`%2`, section %3): now %4, default %5"_s.arg(
            info.title, info.path, info.section, settingValue(info, values.value(info.path, info.defaultValue)),
            settingValue(info, info.defaultValue));
        if (!info.choices.isEmpty()) {
            line += u"; choices %1"_s.arg(info.choices.join(u", "_s));
        }
        if (info.kind == u"integer" && info.maximum > info.minimum) {
            line += u"; from %1 to %2"_s.arg(info.minimum).arg(info.maximum);
        }
        if (info.perDevice) {
            line += u"; each phone can have its own value"_s;
        }
        if (!info.description.isEmpty()) {
            line += u"\n  "_s + info.description;
        }
        lines.append(line);
    }
    if (lines.isEmpty()) {
        return said(u"No setting matches; call read_settings without arguments for all of them."_s);
    }
    QString text = u"Settings (name, path, section, value now, default):\n"_s + lines.join(u'\n');
    if (found > kMostSettings) {
        text += u"\n[%1 more; add words to narrow them.]"_s.arg(found - kMostSettings);
    }
    return said(text);
}

McpOutcome AiChatTools::listCommands(const QJsonObject& arguments)
{
    const Commands* commands = Commands::instance();
    if (commands == nullptr) {
        return said(u"The commands are not available here."_s, true);
    }
    const QString query = arguments.value(u"query"_s).toString().simplified();
    QStringList lines;
    int found = 0;
    for (const Command& command : commands->table().all()) {
        const QString title = commandText(command.title);
        const QString description = commandText(command.description);
        if (!mentions(query, {title, description, commandText(command.keywords), command.id})) {
            continue;
        }
        const QString keys = commands->shortcutCaps(command.id).join(u'+');
        const QString shortcut = keys.isEmpty() ? u"no shortcut"_s : u"shortcut %1"_s.arg(keys);
        if (query.isEmpty()) {
            lines.append(u"- %1, %2"_s.arg(title, shortcut));
            continue;
        }
        if (++found > kMostCommands) {
            continue;
        }
        QString line = u"- %1 (`%2`), %3, %4"_s.arg(title, command.id, scopeText(command.scope), shortcut);
        if (!description.isEmpty()) {
            line += u": "_s + description;
        }
        lines.append(line);
    }
    if (lines.isEmpty()) {
        return said(u"No command mentions \"%1\"."_s.arg(query));
    }
    QString text = query.isEmpty()
                       ? u"Commands and their shortcuts; call list_commands with words for what a command does:\n"_s
                       : u"Commands that mention \"%1\" (name, id, where it works, shortcut):\n"_s.arg(query);
    text += lines.join(u'\n');
    if (found > kMostCommands) {
        text += u"\n[%1 more; add words to narrow them.]"_s.arg(found - kMostCommands);
    }
    return said(text);
}

void AiChatTools::readConnectionLog(const QJsonObject& arguments, McpToolHost::Reply reply)
{
    if (m_base == nullptr) {
        reply(said(u"The log is not available here."_s, true));
        return;
    }
    QJsonObject wanted{{u"source"_s, u"program"_s}, {u"lines"_s, kReadLogLines}};
    const QString phone = arguments.value(u"phone"_s).toString().trimmed();
    if (!phone.isEmpty()) {
        wanted.insert(u"contains"_s, phone);
    }
    m_base->run(u"read_logs"_s, wanted, [answer = std::move(reply)](McpOutcome outcome) {
        if (outcome.failed) {
            answer(std::move(outcome));
            return;
        }
        answer(said(aiConnectionLog(textOf(outcome), QDir::homePath(), kMostConnectionLines)));
    });
}

AiChats::AiChats(AiConversation::ProviderFactory provider, AiToolRunner* tools, const HelpLibrary* help,
                 std::filesystem::path folder, QObject* parent)
    : QObject(parent)
    , m_folder(std::move(folder))
{
    if (s_instance == nullptr) {
        s_instance = this;
    }
    m_tools = std::make_unique<AiChatTools>(
        tools, help, [this](const QString& page, const QString& section) { emit pageWanted(page, section); });
    m_conversation = std::make_unique<AiConversation>(std::move(provider), m_tools.get());
    QJSEngine::setObjectOwnership(m_conversation.get(), QJSEngine::CppOwnership);
    if (AppSettings* settings = AppSettings::instance()) {
        const auto follow = [this, settings] {
            const settings::Assistant chosen = settings->effective({}).assistant;
            m_conversation->setScopeRead(chosen.readTools);
            m_conversation->setScopeWrite(true);
            m_conversation->setScopeAsk(chosen.askBeforeChanges);
            m_conversation->setScopePhone(chosen.phoneTools);
        };
        follow();
        connect(settings, &AppSettings::valuesChanged, this, follow);
    }
    connect(m_conversation.get(), &AiConversation::turnFinished, this, &AiChats::save);
    load();
}

AiChats::~AiChats()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

AiChats* AiChats::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QVariantList AiChats::recent() const
{
    QVariantList list;
    const QDateTime today = QDateTime::currentDateTime().date().startOfDay();
    for (const Entry& entry : m_entries) {
        const QDateTime updated = QDateTime::fromMSecsSinceEpoch(entry.updated);
        list.append(QVariantMap{{u"id"_s, entry.id},
                                {u"title"_s, entry.title},
                                {u"updated"_s, updated},
                                {u"today"_s, updated >= today}});
    }
    return list;
}

bool AiChats::send(const QString& text, const QVariantMap& context)
{
    const auto field = [&context](QStringView key) { return context.value(key.toString()).toString(); };
    m_conversation->setContext(AiContext{.serial = field(u"serial"),
                                         .phone = field(u"phone"),
                                         .app = field(u"app"),
                                         .profile = field(u"profile"),
                                         .profileName = field(u"profileName"),
                                         .window = field(u"window"),
                                         .page = field(u"page"),
                                         .selection = field(u"selection"),
                                         .blueprint = field(u"blueprint")});
    return m_conversation->send(text);
}

void AiChats::newConversation()
{
    m_conversation->stop();
    m_conversation->clear();
    m_archived = false;
    setCurrent({});
}

bool AiChats::open(const QString& id)
{
    if (std::ranges::find(m_entries, id, &Entry::id) == m_entries.end()) {
        return false;
    }
    std::string bytes;
    if (const std::error_code read = readWholeFile(fileOf(id), bytes)) {
        log::warning(kCategory, "the conversation {} could not be read: {}", id.toStdString(), read.message());
        setProblem(tr("This conversation could not be read: %1").arg(QString::fromStdString(read.message())));
        return false;
    }
    const QJsonDocument document = QJsonDocument::fromJson(QByteArray::fromStdString(bytes));
    if (!document.isObject()) {
        log::warning(kCategory, "the conversation {} is not a JSON object", id.toStdString());
        setProblem(tr("This conversation could not be read: its file is damaged"));
        return false;
    }
    m_conversation->stop();
    m_conversation->restore(document.object());
    m_archived = hasArchive(id);
    if (m_archived && !m_conversation->archiveNoted()) {
        m_conversation->noteArchived(tr("Earlier messages are archived"));
    }
    setProblem({});
    setCurrent(id);
    return true;
}

QString AiChats::remove(const QString& id)
{
    const auto found = std::ranges::find(m_entries, id, &Entry::id);
    if (found == m_entries.end()) {
        return {};
    }
    const QString problem = forget(static_cast<std::size_t>(found - m_entries.begin()));
    writeIndex();
    if (id == m_current) {
        m_conversation->clear();
        m_archived = false;
        setCurrent({});
    }
    emit recentChanged();
    return problem;
}

QString AiChats::moveToTrash(std::size_t index, const std::filesystem::path& folder, const QString& slot)
{
    const Entry entry = m_entries[index];
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        log::warning(kCategory, "the folder for deleted conversations could not be made: {}", error.message());
        return tr("Deleted conversations cannot be kept for undo");
    }
    const auto move = [&folder, &error, &slot](const std::filesystem::path& from, const QString& name) {
        const bool exists = std::filesystem::is_regular_file(from, error);
        error.clear();
        if (!exists) {
            return true;
        }
        const std::filesystem::path kept = folder / std::filesystem::path(slot.toStdWString() + name.toStdWString());
        std::error_code renamed;
        std::filesystem::rename(from, kept, renamed);
        if (!renamed) {
            return true;
        }
        std::error_code copied;
        std::filesystem::copy_file(from, kept, copied);
        if (copied) {
            return false;
        }
        return !platform::removeFile(from);
    };
    if (!move(fileOf(entry.id), u".json"_s) || !move(archiveLinesOf(entry.id), u".archive.jsonl"_s) ||
        !move(archiveOf(entry.id), u".archive.json"_s)) {
        log::warning(kCategory, "the conversation {} could not be kept for undo", entry.id.toStdString());
        return tr("The conversation could not be deleted");
    }
    const QJsonObject note{{u"id"_s, entry.id},
                           {u"title"_s, entry.title},
                           {u"updated"_s, static_cast<double>(entry.updated)}};
    const std::error_code written = platform::writeFileAtomically(
        folder / std::filesystem::path(slot.toStdWString() + L".deleted.json"),
        QJsonDocument(note).toJson(QJsonDocument::Compact).toStdString());
    if (written) {
        log::warning(kCategory, "the record of a deleted conversation could not be written: {}", written.message());
        return tr("Deleted conversations cannot be kept for undo");
    }
    m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(index));
    return {};
}

QVariantMap AiChats::clearAllWithUndo()
{
    if (m_entries.empty()) {
        return {};
    }
    const QString undoId = QStringLiteral("chats-") + QString::number(++m_trashNumber);
    QStringList restored;
    const QString problem = clearInto(trashFolderOf(undoId), restored);
    if (!problem.isEmpty()) {
        setProblem(problem);
        return {};
    }
    setProblem({});
    return QVariantMap{{u"undo"_s, undoId}, {u"count"_s, restored.size()}, {u"ids"_s, restored}};
}

QString AiChats::clearInto(const std::filesystem::path& folder, QStringList& kept)
{
    m_conversation->clear();
    QString problem;
    while (!m_entries.empty()) {
        const QString id = m_entries.back().id;
        const QString failed = moveToTrash(m_entries.size() - 1, folder, id);
        if (!failed.isEmpty()) {
            problem = failed;
            break;
        }
        kept.append(id);
    }
    writeIndex();
    m_archived = false;
    setCurrent({});
    emit recentChanged();
    return problem;
}

QString AiChats::undoClearAll(const QString& undoId)
{
    const QString problem = bringBack(trashFolderOf(undoId));
    if (!problem.isEmpty()) {
        return problem;
    }
    return {};
}

QString AiChats::bringBack(const std::filesystem::path& folder)
{
    std::error_code listed;
    std::vector<std::filesystem::path> notes;
    for (std::filesystem::directory_iterator it(folder, listed), end; !listed && it != end; it.increment(listed)) {
        if (it->path().filename().wstring().ends_with(L".deleted.json")) {
            notes.push_back(it->path());
        }
    }
    if (notes.empty()) {
        return tr("There is nothing to bring back under this name");
    }
    std::filesystem::create_directories(m_folder, listed);
    QString problem;
    for (const std::filesystem::path& note : notes) {
        std::string bytes;
        if (platform::readFile(note, 4096, bytes)) {
            continue;
        }
        const QJsonObject record = QJsonDocument::fromJson(QByteArray::fromStdString(bytes)).object();
        const QString id = record.value(u"id"_s).toString();
        if (id.isEmpty()) {
            continue;
        }
        const QString slot = QString::fromStdWString(note.filename().wstring()).chopped(int(u".deleted.json"_s.size()));
        std::error_code moved;
        std::filesystem::rename(folder / std::filesystem::path(slot.toStdWString() + L".json"), fileOf(id), moved);
        if (moved) {
            if (problem.isEmpty()) {
                problem = tr("Some conversations could not be brought back");
            }
            continue;
        }
        for (const auto& [name, suffix] : {std::pair{u".archive.jsonl"_s, kArchiveLinesSuffix},
                                           std::pair{u".archive.json"_s, kArchiveSuffix}}) {
            const std::filesystem::path kept = folder / std::filesystem::path(slot.toStdWString() + name.toStdWString());
            std::error_code there;
            if (std::filesystem::is_regular_file(kept, there)) {
                std::filesystem::rename(kept, m_folder / std::filesystem::path(id.toStdWString() + std::wstring(suffix)),
                                        there);
            }
        }
        m_entries.push_back(Entry{.id = id,
                                  .title = record.value(u"title"_s).toString(),
                                  .updated = static_cast<qint64>(record.value(u"updated"_s).toDouble())});
        static_cast<void>(platform::removeFile(note));
    }
    std::ranges::sort(m_entries, std::ranges::greater{}, &Entry::updated);
    writeIndex();
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    emit recentChanged();
    return problem;
}

QVariantList AiChats::search(const QString& query) const
{
    const QStringList words = query.simplified().split(u' ', Qt::SkipEmptyParts);
    QVariantList found;
    if (words.isEmpty()) {
        return found;
    }
    for (const Entry& entry : m_entries) {
        bool titleHit = true;
        for (const QString& word : words) {
            titleHit = titleHit && entry.title.contains(word, Qt::CaseInsensitive);
        }
        QString said;
        int hits = 0;
        std::string bytes;
        if (const std::error_code read = platform::readFile(fileOf(entry.id), kMostFileBytes, bytes)) {
            log::warning(kCategory, "the conversation {} could not be searched: {}", entry.id.toStdString(),
                         read.message());
        } else {
            const QJsonObject document = QJsonDocument::fromJson(QByteArray::fromStdString(bytes)).object();
            for (const QStringView field : {u"items"_s, u"history"_s}) {
                for (const QJsonValue& value : document.value(field.toString()).toArray()) {
                    const QString text = value.toObject().value(u"text"_s).toString();
                    if (text.isEmpty()) {
                        continue;
                    }
                    const bool hit = std::ranges::all_of(words, [&text](const QString& word) {
                        return text.contains(word, Qt::CaseInsensitive);
                    });
                    if (!hit) {
                        continue;
                    }
                    ++hits;
                    if (said.isEmpty()) {
                        said = sentenceAround(text, words.front());
                    }
                }
            }
        }
        if (!titleHit && hits == 0) {
            continue;
        }
        found.append(QVariantMap{{u"id"_s, entry.id},
                                 {u"title"_s, entry.title},
                                 {u"updated"_s, QDateTime::fromMSecsSinceEpoch(entry.updated)},
                                 {u"titleHit"_s, titleHit},
                                 {u"hits"_s, hits},
                                 {u"line"_s, said}});
    }
    return found;
}

bool AiChats::setConversationChoice(const QVariantMap& choice)
{
    if (aiChoiceOf(choice).model.isEmpty()) {
        return false;
    }
    m_conversation->setChoice(choice);
    return true;
}

void AiChats::useDefaultChoice()
{
    m_conversation->setChoice({});
}

bool AiChats::makeConversationDefault()
{
    const AiChoice chosen = m_conversation->chosen();
    if (chosen.model.isEmpty()) {
        return false;
    }
    AiAssistant* assistant = AiAssistant::instance();
    if (assistant == nullptr) {
        return false;
    }
    assistant->makeDefault(aiChoiceMap(chosen));
    m_conversation->setChoice({});
    return true;
}

QString AiChats::clearAll()
{
    if (m_entries.empty()) {
        return {};
    }
    QStringList kept;
    const QString problem = clearInto(trashFolderOf(QStringLiteral("chats-") + QString::number(++m_trashNumber)), kept);
    setProblem(problem);
    return problem;
}

void AiChats::toggle()
{
    if (m_windowOpen) {
        emit windowWanted();
    } else {
        emit toggleRequested();
    }
}

void AiChats::openWindow()
{
    emit windowWanted();
}

void AiChats::setWindowOpen(bool open)
{
    if (m_windowOpen == open) {
        return;
    }
    m_windowOpen = open;
    emit windowOpenChanged();
}

void AiChats::noteContext(const QVariantMap& context)
{
    if (m_lastContext == context) {
        return;
    }
    m_lastContext = context;
    emit lastContextChanged();
}

void AiChats::load()
{
    std::error_code error;
    if (!std::filesystem::is_directory(m_folder, error)) {
        return;
    }
    std::map<QString, Entry> listed;
    if (std::string index; !platform::readFile(m_folder / kIndexName, kMostFileBytes, index)) {
        const QJsonObject document = QJsonDocument::fromJson(QByteArray::fromStdString(index)).object();
        if (document.value(u"format"_s).toString() == kIndexFormat) {
            for (const QJsonValue& value : document.value(u"chats"_s).toArray()) {
                const QJsonObject chat = value.toObject();
                const QString id = chat.value(u"id"_s).toString();
                listed.insert_or_assign(
                    id, Entry{.id = id,
                              .title = chat.value(u"title"_s).toString(),
                              .updated = static_cast<qint64>(chat.value(u"updated"_s).toDouble())});
            }
        }
    }
    bool stale = false;
    std::vector<std::wstring> unreadable;
    for (const std::filesystem::directory_entry& item : std::filesystem::directory_iterator(m_folder, error)) {
        if (item.path().extension() != L".json") {
            continue;
        }
        if (item.path().filename().wstring().ends_with(kArchiveSuffix)) {
            continue;
        }
        const QString name = QString::fromStdWString(item.path().stem().wstring());
        if (const auto known = listed.find(name); known != listed.end() && fileOf(name) == item.path()) {
            m_entries.push_back(known->second);
            listed.erase(known);
            continue;
        }
        stale = true;
        std::string bytes;
        if (const std::error_code read = readWholeFile(item.path(), bytes)) {
            log::warning(kCategory, "the conversation {} could not be read: {}",
                         QString::fromStdWString(item.path().filename().wstring()).toStdString(), read.message());
            unreadable.push_back(item.path().filename().wstring());
            continue;
        }
        const QJsonObject document = QJsonDocument::fromJson(QByteArray::fromStdString(bytes)).object();
        const QString id = document.value(u"id"_s).toString();
        if (document.value(u"format"_s).toString() != kFormat || id.isEmpty() || fileOf(id) != item.path()) {
            log::warning(kCategory, "the conversation {} is not a conversation this program wrote",
                         QString::fromStdWString(item.path().filename().wstring()).toStdString());
            unreadable.push_back(item.path().filename().wstring());
            continue;
        }
        m_entries.push_back(Entry{.id = id,
                                  .title = document.value(u"title"_s).toString(),
                                  .updated = static_cast<qint64>(document.value(u"updated"_s).toDouble())});
    }
    std::ranges::sort(m_entries, std::ranges::greater{}, &Entry::updated);
    if (!unreadable.empty()) {
        QStringList names;
        for (const std::wstring& name : unreadable) {
            names.append(QString::fromStdWString(name));
        }
        setProblem(tr("These conversations could not be read: %1").arg(names.join(u", ")));
    }
    if (stale || !listed.empty()) {
        writeIndex();
    }
}

void AiChats::save()
{
    if (m_conversation->count() == 0) {
        return;
    }
    const QJsonObject state = m_conversation->saved();
    const QString id = m_current.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : m_current;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString title = titleFrom(state);
    QJsonObject document{{u"format"_s, kFormat.toString()},  {u"version"_s, kVersion},
                         {u"id"_s, id},                      {u"title"_s, title},
                         {u"updated"_s, static_cast<double>(now)}, {u"items"_s, state.value(u"items"_s)},
                         {u"history"_s, state.value(u"history"_s)}};
    if (state.contains(u"choice"_s)) {
        document.insert(u"choice"_s, state.value(u"choice"_s));
    }
    std::error_code made;
    std::filesystem::create_directories(m_folder, made);
    QByteArray bytes = QJsonDocument(document).toJson(QJsonDocument::Compact);
    if (bytes.size() > static_cast<qsizetype>(kMostFileBytes)) {
        const AiChatSpill spill = aiSpillChat(document, static_cast<qsizetype>(kMostFileBytes));
        if (!spill.empty()) {
            const QString problem =
                spillArchive(id, spill, m_conversation->archivedItems(), m_conversation->archivedTurns());
            if (problem.isEmpty()) {
                m_conversation->markArchived(spill.items.size(), spill.history.size());
                document = spill.kept;
                bytes = QJsonDocument(document).toJson(QJsonDocument::Compact);
                if (!m_archived) {
                    m_archived = true;
                    m_conversation->noteArchived(tr("Earlier messages are archived"));
                }
            } else {
                log::warning(kCategory, "the conversation was kept whole because its archive failed: {}",
                             problem.toStdString());
                m_conversation->noteArchiveProblem(tr("Earlier messages could not be archived: %1").arg(problem));
            }
        }
    }
    if (const std::error_code failed =
            platform::writeFileAtomically(fileOf(id), std::string_view(bytes.constData(), bytes.size()))) {
        log::warning(kCategory, "the conversation could not be saved: {}", failed.message());
        setProblem(tr("This conversation could not be saved: %1").arg(QString::fromStdString(failed.message())));
        return;
    }
    if (const auto found = std::ranges::find(m_entries, id, &Entry::id); found != m_entries.end()) {
        m_entries.erase(found);
    }
    m_entries.insert(m_entries.begin(), Entry{.id = id, .title = title, .updated = now});
    writeIndex();
    setProblem({});
    setCurrent(id);
    emit recentChanged();
}

void AiChats::writeIndex()
{
    QJsonArray chats;
    for (const Entry& entry : m_entries) {
        chats.append(QJsonObject{{u"id"_s, entry.id},
                                 {u"title"_s, entry.title},
                                 {u"updated"_s, static_cast<double>(entry.updated)}});
    }
    const QJsonObject document{
        {u"format"_s, kIndexFormat.toString()}, {u"version"_s, kVersion}, {u"chats"_s, chats}};
    const QByteArray bytes = QJsonDocument(document).toJson(QJsonDocument::Compact);
    std::error_code made;
    std::filesystem::create_directories(m_folder, made);
    if (const std::error_code failed = platform::writeFileAtomically(
            m_folder / kIndexName, std::string_view(bytes.constData(), bytes.size()))) {
        log::warning(kCategory, "the list of conversations could not be saved: {}", failed.message());
        setProblem(tr("The list of conversations could not be saved: %1").arg(QString::fromStdString(failed.message())));
    }
}

void AiChats::setProblem(const QString& problem)
{
    if (m_problem == problem) {
        return;
    }
    m_problem = problem;
    emit problemChanged();
}

void AiChats::setCurrent(const QString& id)
{
    if (m_current == id) {
        return;
    }
    m_current = id;
    emit currentChanged();
}

QString AiChats::forget(std::size_t index)
{
    const QString id = m_entries[index].id;
    QString problem;
    if (const std::error_code failed = platform::removeFile(fileOf(id))) {
        log::warning(kCategory, "the conversation {} could not be deleted: {}", id.toStdString(), failed.message());
        problem = tr("The conversation file could not be deleted");
    }
    for (const std::filesystem::path& archive : {archiveLinesOf(id), archiveOf(id)}) {
        if (const std::error_code failed = platform::removeFile(archive)) {
            log::warning(kCategory, "the archive {} could not be deleted: {}",
                         archive.filename().string(), failed.message());
            if (problem.isEmpty()) {
                problem = tr("The archive of the conversation could not be deleted");
            }
        }
    }
    m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(index));
    return problem;
}

std::filesystem::path AiChats::fileOf(const QString& id) const
{
    return m_folder / std::filesystem::path(id.toStdWString() + L".json");
}

std::filesystem::path AiChats::archiveOf(const QString& id) const
{
    return m_folder / std::filesystem::path(id.toStdWString() + std::wstring(kArchiveSuffix));
}

std::filesystem::path AiChats::archiveLinesOf(const QString& id) const
{
    return m_folder / std::filesystem::path(id.toStdWString() + std::wstring(kArchiveLinesSuffix));
}

std::filesystem::path AiChats::trashFolderOf(const QString& undoId) const
{
    return m_folder / L"deleted" / std::filesystem::path(undoId.toStdWString());
}

bool AiChats::hasArchive(const QString& id) const
{
    for (const std::filesystem::path& file : {archiveLinesOf(id), archiveOf(id)}) {
        std::error_code error;
        const auto size = std::filesystem::file_size(file, error);
        if (!error && size > 0) {
            return true;
        }
    }
    return false;
}

QString AiChats::spillArchive(const QString& id, const AiChatSpill& spill, qsizetype fromItem, qsizetype fromTurn)
{
    const std::filesystem::path file = archiveLinesOf(id);
    std::error_code made;
    std::filesystem::create_directories(m_folder, made);
    if (made) {
        log::warning(kCategory, "the archive of the conversation could not be made: {}", made.message());
        return tr("the archive file could not be made");
    }
    std::error_code measured;
    std::uintmax_t size = std::filesystem::file_size(file, measured);
    if (measured == std::errc::no_such_file_or_directory) {
        size = 0;
    } else if (measured) {
        log::warning(kCategory, "the archive of the conversation cannot be reached: {}", measured.message());
        return tr("the archive file cannot be reached");
    }
    QByteArray lines;
    qsizetype firstItem = std::max<qsizetype>(0, fromItem);
    qsizetype firstTurn = std::max<qsizetype>(0, fromTurn);
    if (size == 0) {
        const QJsonObject header{
            {u"format"_s, kArchiveFormat.toString()}, {u"version"_s, kVersion}, {u"id"_s, id}};
        lines += QJsonDocument(header).toJson(QJsonDocument::Compact);
        lines += '\n';
        firstItem = 0;
        firstTurn = 0;
    }
    const auto record = [&lines](QStringView kind, const QJsonValue& entry) {
        lines += QJsonDocument(QJsonObject{{u"kind"_s, kind.toString()}, {u"value"_s, entry}})
                     .toJson(QJsonDocument::Compact);
        lines += '\n';
    };
    for (qsizetype index = firstItem; index < spill.items.size(); ++index) {
        record(u"item"_s, spill.items.at(index));
    }
    for (qsizetype index = firstTurn; index < spill.history.size(); ++index) {
        record(u"turn"_s, spill.history.at(index));
    }
    if (lines.isEmpty()) {
        return {};
    }
    const AppendResult appended = appendLines(file, lines, size);
    if (appended == AppendResult::Ok) {
        return {};
    }
    if (appended == AppendResult::OpenFailed) {
        return tr("the archive file could not be opened");
    }
    return tr("the archive file could not be written");
}

}
