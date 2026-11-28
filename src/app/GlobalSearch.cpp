#include "GlobalSearch.h"

#include "Commands.h"
#include "ExtensionHost.h"
#include "HelpLibrary.h"
#include "ProfileLibrary.h"
#include "SettingsCatalog.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QModelIndex>
#include <QStringView>
#include <QVariantMap>

#include <algorithm>
#include <map>
#include <utility>

namespace gs::app {

using namespace Qt::StringLiterals;

namespace {

constexpr int kSmallestGroupLimit = 1;
constexpr int kLargestGroupLimit = 50;

constexpr auto kRecentTitle = QT_TRANSLATE_NOOP("GlobalSearch", "Recent commands");
constexpr auto kCommandTitle = QT_TRANSLATE_NOOP("GlobalSearch", "Commands");
constexpr auto kSettingTitle = QT_TRANSLATE_NOOP("GlobalSearch", "Settings");
constexpr auto kProfileTitle = QT_TRANSLATE_NOOP("GlobalSearch", "Profiles");
constexpr auto kDeviceTitle = QT_TRANSLATE_NOOP("GlobalSearch", "Phones");
constexpr auto kHelpTitle = QT_TRANSLATE_NOOP("GlobalSearch", "Help");

QString translated(const char* context, const char* source)
{
    return source == nullptr ? QString() : QCoreApplication::translate(context, source);
}

QString pickText(const std::map<QString, QString>& texts, QStringView language)
{
    for (const QString& candidate : {language.toString(), language.toString().section(u'_', 0, 0), u"en"_s}) {
        const auto found = texts.find(candidate);
        if (found != texts.end()) {
            return found->second;
        }
    }
    return texts.empty() ? QString() : texts.begin()->second;
}

template <typename Value>
const Value* pickValue(const std::map<QString, Value>& values, QStringView language)
{
    for (const QString& candidate : {language.toString(), language.toString().section(u'_', 0, 0), u"en"_s}) {
        const auto found = values.find(candidate);
        if (found != values.end()) {
            return &found->second;
        }
    }
    return values.empty() ? nullptr : &values.begin()->second;
}

QStringList both(const char* context, const char* source)
{
    if (source == nullptr || *source == '\0') {
        return {};
    }
    return {QCoreApplication::translate(context, source), QString::fromUtf8(source)};
}

}

GlobalSearch::GlobalSearch(QObject* parent) : QAbstractListModel(parent)
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
    const auto stale = [this] {
        dropCaches();
        rebuild();
    };
    if (Commands* commands = Commands::instance()) {
        connect(commands, &Commands::stateChanged, this, stale);
        connect(commands, &Commands::shortcutsChanged, this, stale);
        connect(commands, &Commands::recentChanged, this, stale);
    }
    if (const ExtensionHost* host = ExtensionHost::instance()) {
        connect(host, &ExtensionHost::extensionsChanged, this, stale);
        connect(host, &ExtensionHost::valuesChanged, this, stale);
    }
    if (const ProfileLibrary* library = ProfileLibrary::instance()) {
        connect(library, &ProfileLibrary::entriesChanged, this, stale);
        connect(library, &ProfileLibrary::profileChanged, this, stale);
    }
    if (const HelpLibrary* help = HelpLibrary::instance()) {
        connect(help, &HelpLibrary::languageChanged, this, stale);
        connect(help, &HelpLibrary::contentsChanged, this, stale);
    }
    rebuild();
}

GlobalSearch::~GlobalSearch()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

GlobalSearch* GlobalSearch::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

int GlobalSearch::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant GlobalSearch::data(const QModelIndex& index, int role) const
{
    const Row* row = index.isValid() ? rowAt(index.row()) : nullptr;
    if (row == nullptr) {
        return {};
    }
    switch (role) {
    case KindRole:
        return row->kind;
    case GroupRole:
        return row->group;
    case GroupTitleRole:
        return row->groupTitle;
    case TitleRole:
        return row->title;
    case SubtitleRole:
        return row->subtitle;
    case IconRole:
        return row->icon;
    case ShortcutRole:
        return row->shortcut;
    case EnabledRole:
        return row->enabled;
    case KeyRole:
        return row->key;
    case PageRole:
        return row->page;
    case AnchorRole:
        return row->anchor;
    case HasChoicesRole:
        return !row->members.isEmpty();
    case HighlightsRole: {
        QVariantList ranges;
        for (const TextRange& range : row->highlights) {
            ranges.append(QVariant(QVariantList{range.start, range.length}));
        }
        return ranges;
    }
    default:
        return {};
    }
}

QHash<int, QByteArray> GlobalSearch::roleNames() const
{
    return {{KindRole, "kind"},         {GroupRole, "group"},       {GroupTitleRole, "groupTitle"},
            {TitleRole, "title"},       {SubtitleRole, "subtitle"}, {IconRole, "icon"},
            {ShortcutRole, "shortcut"}, {EnabledRole, "enabled"},   {KeyRole, "key"},
            {PageRole, "page"},         {AnchorRole, "anchor"},     {HighlightsRole, "highlights"},
            {HasChoicesRole, "hasChoices"}};
}

void GlobalSearch::setQuery(const QString& query)
{
    if (query == m_query) {
        return;
    }
    m_query = query;
    emit queryChanged();
    rebuild();
}

void GlobalSearch::setGroupLimit(int limit)
{
    const int wanted = std::clamp(limit, kSmallestGroupLimit, kLargestGroupLimit);
    if (wanted == m_groupLimit) {
        return;
    }
    m_groupLimit = wanted;
    emit groupLimitChanged();
    rebuild();
}

void GlobalSearch::setDevices(GlobalSearchDeviceSource source)
{
    m_deviceSource = std::move(source);
    dropCaches();
    rebuild();
}

void GlobalSearch::useCatalog(SettingsCatalog* catalog)
{
    if (catalog == nullptr || catalog == m_catalog) {
        return;
    }
    m_catalog = catalog;
    connect(catalog, &SettingsCatalog::entriesChanged, this, [this] {
        dropCaches();
        rebuild();
    });
    dropCaches();
    rebuild();
}

void GlobalSearch::dropCaches()
{
    m_sources.reset();
}

const GlobalSearch::Sources& GlobalSearch::sources() const
{
    if (!m_sources) {
        m_sources.emplace(Sources{.commands = commandEntries(),
                                  .settings = settingEntries(),
                                  .profiles = profileEntries(),
                                  .help = helpEntries()});
    }
    return *m_sources;
}

void GlobalSearch::refresh()
{
    rebuild();
}

const GlobalSearch::Row* GlobalSearch::rowAt(int row) const
{
    return row >= 0 && row < count() ? &m_rows[static_cast<std::size_t>(row)] : nullptr;
}

bool GlobalSearch::activate(int row, const QString& choice)
{
    const Row* found = rowAt(row);
    if (found == nullptr || !found->enabled) {
        return false;
    }
    const Row picked = *found;
    Commands* commands = Commands::instance();
    if (picked.kind == u"command"_s) {
        if (commands == nullptr) {
            return false;
        }
        const QString id = picked.members.isEmpty() ? picked.key : choice;
        if (id.isEmpty() || (!picked.members.isEmpty() && !picked.members.contains(id)) ||
            !commands->trigger(id, picked.target)) {
            return false;
        }
        commands->remember(picked.key);
        return true;
    }
    if (picked.kind == u"setting"_s) {
        emit settingRequested(picked.page, picked.key);
        return true;
    }
    if (picked.kind == u"profile"_s) {
        emit profileRequested(picked.key);
        return true;
    }
    if (picked.kind == u"device"_s) {
        emit deviceRequested(picked.key);
        return true;
    }
    if (picked.kind == u"help"_s) {
        emit helpRequested(picked.key, picked.anchor);
        return true;
    }
    return false;
}

QVariantList GlobalSearch::choices(int row) const
{
    const Row* picked = rowAt(row);
    const Commands* commands = Commands::instance();
    if (picked == nullptr || picked->members.isEmpty() || commands == nullptr) {
        return {};
    }
    QVariantList variants;
    for (const QString& id : picked->members) {
        variants.append(QVariantMap{{u"key"_s, id},
                                    {u"title"_s, commands->title(id, picked->target)},
                                    {u"checked"_s, commands->isChecked(id, picked->target)},
                                    {u"enabled"_s, commands->isEnabled(id, picked->target)},
                                    {u"icon"_s, commands->icon(id)},
                                    {u"shortcut"_s, commands->shortcutCaps(id)}});
    }
    return variants;
}

std::vector<GlobalSearch::Entry> GlobalSearch::commandEntries() const
{
    std::vector<Entry> entries;
    const Commands* commands = Commands::instance();
    if (commands == nullptr) {
        return entries;
    }
    const QString device = commands->currentDevice();
    const auto nameOf = [commands](const QString& serial) {
        return serial.isEmpty() ? QString() : commands->device(serial).value(u"name"_s).toString();
    };
    std::map<QString, std::size_t> groups;
    for (const Command& command : commands->table().all()) {
        const QString serial = commands->resolve(command, Commands::listedTarget(command, device));
        const QString phone = command.target == CommandTarget::Editor ? device : serial;
        const bool enabled = commands->isEnabled(command.id, serial);
        const bool checked = commands->isChecked(command.id, serial);
        const QString title = commands->title(command.id, serial);
        const char* sourceTitle = checked && command.checkedTitle != nullptr ? command.checkedTitle : command.title;
        std::vector<CommandText> texts{{.title = title,
                                       .sourceTitle = QString::fromUtf8(sourceTitle),
                                       .keywords = both("Commands", command.keywords),
                                       .id = command.id,
                                       .groupTitles = both("Commands", command.groupTitle)}};
        if (command.group.isEmpty()) {
            Entry entry{.row = {.kind = u"command"_s,
                                .title = title,
                                .subtitle = nameOf(phone),
                                .icon = command.icon,
                                .shortcut = commands->shortcutCaps(command.id),
                                .enabled = enabled,
                                .key = command.id,
                                .target = serial},
                        .texts = std::move(texts)};
            entries.push_back(std::move(entry));
            continue;
        }
        const auto found = groups.find(command.group);
        if (found == groups.end()) {
            const QString groupTitle =
                command.groupTitle == nullptr ? QString() : QString::fromUtf8(command.groupTitle);
            Entry entry{.row = {.kind = u"command"_s,
                                .title = translated("Commands", command.groupTitle),
                                .subtitle = nameOf(phone),
                                .enabled = false,
                                .key = command.group,
                                .target = serial},
                        .texts = {{.title = translated("Commands", command.groupTitle),
                                   .sourceTitle = groupTitle,
                                   .id = command.group}}};
            entries.push_back(std::move(entry));
            groups.emplace(command.group, entries.size() - 1);
        }
        Entry& group = entries[groups.at(command.group)];
        group.row.members.append(command.id);
        if (group.row.icon.isEmpty()) {
            group.row.icon = command.icon;
        }
        if (checked) {
            group.row.subtitle = title;
        }
        if (enabled) {
            group.row.enabled = true;
        }
        std::vector<CommandText>& groupTexts = group.texts;
        groupTexts.insert(groupTexts.end(), texts.begin(), texts.end());
    }
    return entries;
}

std::vector<GlobalSearch::Entry> GlobalSearch::settingEntries() const
{
    std::vector<Entry> entries;
    if (m_catalog == nullptr) {
        return entries;
    }
    for (const SettingSearchEntry& entry : m_catalog->searchable()) {
        if (entry.path == entry.page) {
            continue;
        }
        const QString title = entry.texts.value(0);
        QStringList keywords = entry.texts.mid(1);
        keywords.removeAll(title);
        entries.push_back({.row = {.kind = u"setting"_s,
                                   .title = title,
                                   .subtitle = settingGroupTitle(entry.group),
                                   .icon = entry.page == u"shortcuts"_s ? u"keyboard"_s : u"settings-2"_s,
                                   .key = entry.path,
                                   .page = entry.page},
                           .texts = {{.title = title, .keywords = keywords, .id = entry.path}}});
    }
    return entries;
}

std::vector<GlobalSearch::Entry> GlobalSearch::profileEntries() const
{
    std::vector<Entry> entries;
    const ProfileLibrary* library = ProfileLibrary::instance();
    if (library == nullptr) {
        return entries;
    }
    for (const ProfileEntry& profile : library->all()) {
        entries.push_back({.row = {.kind = u"profile"_s,
                                   .title = profile.name,
                                   .subtitle = profile.app,
                                   .icon = u"gamepad-2"_s,
                                   .enabled = profile.profile != nullptr,
                                   .key = profile.id},
                           .texts = {{.title = profile.name, .keywords = {profile.app}, .id = profile.id}}});
    }
    return entries;
}

std::vector<GlobalSearch::Entry> GlobalSearch::deviceEntries() const
{
    std::vector<Entry> entries;
    if (!m_deviceSource) {
        return entries;
    }
    for (const GlobalSearchDevice& device : m_deviceSource()) {
        entries.push_back({.row = {.kind = u"device"_s,
                                   .title = device.name,
                                   .subtitle = device.status,
                                   .icon = u"smartphone"_s,
                                   .key = device.serial},
                           .texts = {{.title = device.name, .keywords = {device.status}, .id = device.serial}}});
    }
    return entries;
}

std::vector<GlobalSearch::Entry> GlobalSearch::helpEntries() const
{
    std::vector<Entry> entries;
    const HelpLibrary* help = HelpLibrary::instance();
    if (help == nullptr) {
        return entries;
    }
    const QString language = help->language();
    for (const HelpTopic& topic : help->topics()) {
        if (topic.reference) {
            continue;
        }
        const QString title = pickText(topic.titles, language);
        const QString summary = pickText(topic.summaries, language);
        entries.push_back({.row = {.kind = u"help"_s,
                                   .title = title,
                                   .subtitle = summary,
                                   .icon = topic.icon.isEmpty() ? QStringLiteral("circle-help") : topic.icon,
                                   .key = topic.slug},
                           .texts = {{.title = title, .keywords = {summary}, .id = topic.slug}}});
        const HelpDocument* document = pickValue(topic.documents, language);
        if (document == nullptr) {
            continue;
        }
        for (const HelpSection& section : document->searchable) {
            entries.push_back({.row = {.kind = u"help"_s,
                                       .title = section.title,
                                       .subtitle = title,
                                       .icon = u"circle-help"_s,
                                       .key = topic.slug,
                                       .anchor = section.anchor},
                               .texts = {{.title = section.title,
                                          .keywords = {section.text},
                                          .id = topic.slug + u'#' + section.anchor}}});
        }
    }
    return entries;
}

std::vector<GlobalSearch::Entry> GlobalSearch::recentEntries() const
{
    std::vector<Entry> entries;
    const Commands* commands = Commands::instance();
    if (commands == nullptr) {
        return entries;
    }
    std::map<QString, std::size_t> groups;
    const QString device = commands->currentDevice();
    for (const QString& id : commands->recentCommands()) {
        const Command* command = commands->table().find(id);
        if (command == nullptr) {
            continue;
        }
        const QString listed = Commands::listedTarget(*command, device);
        const QString serial = commands->resolve(*command, listed);
        const QString phone = command->target == CommandTarget::Editor ? device : serial;
        if (command->group.isEmpty()) {
            entries.push_back({.row = {.kind = u"command"_s,
                                       .title = commands->title(id, serial),
                                       .subtitle = commands->device(phone).value(u"name"_s).toString(),
                                       .icon = command->icon,
                                       .shortcut = commands->shortcutCaps(id),
                                       .enabled = commands->isEnabled(id, serial),
                                       .key = id,
                                       .target = commands->resolve(*command, serial)},
                               .texts = {{.title = commands->title(id, serial), .id = id}}});
            continue;
        }
        const auto found = groups.find(command->group);
        if (found == groups.end()) {
            entries.push_back({.row = {.kind = u"command"_s,
                                       .title = translated("Commands", command->groupTitle),
                                       .subtitle = commands->device(phone).value(u"name"_s).toString(),
                                       .enabled = commands->isEnabled(id, serial),
                                       .key = command->group,
                                       .target = commands->resolve(*command, serial)},
                               .texts = {{.title = translated("Commands", command->groupTitle),
                                          .id = command->group}}});
            groups.emplace(command->group, entries.size() - 1);
        }
        Entry& group = entries[groups.at(command->group)];
        group.row.members.append(id);
        if (group.row.icon.isEmpty()) {
            group.row.icon = command->icon;
        }
        if (commands->isChecked(id, serial)) {
            group.row.subtitle = commands->title(id, serial);
        }
    }
    return entries;
}

void GlobalSearch::appendGroup(std::vector<Row>& rows, const std::vector<Entry>& entries,
                               const CommandMatcher& matcher, const QString& group,
                               const QString& groupTitle) const
{
    struct Matched {
        const Entry* entry = nullptr;
        CommandMatch match;
    };
    std::vector<Matched> matched;
    for (const Entry& entry : entries) {
        CommandMatch match = matcher.match(entry.texts);
        if (!match.matched) {
            continue;
        }
        matched.push_back({&entry, std::move(match)});
    }
    if (matched.empty()) {
        return;
    }
    if (!matcher.isEmpty()) {
        std::ranges::stable_sort(matched, [](const Matched& first, const Matched& second) {
            return CommandMatcher::ranksBefore(first.match, first.entry->texts.front(), second.match,
                                               second.entry->texts.front());
        });
    }
    const int limit = m_groupLimit;
    int taken = 0;
    for (const Matched& each : matched) {
        if (taken >= limit) {
            break;
        }
        ++taken;
        Row row = each.entry->row;
        row.group = group;
        row.groupTitle = groupTitle;
        row.highlights = matcher.isEmpty() ? std::vector<TextRange>() : each.match.highlights;
        rows.push_back(std::move(row));
    }
}

std::vector<GlobalSearch::Row> GlobalSearch::build() const
{
    std::vector<Row> rows;
    const CommandMatcher matcher(m_query);
    if (matcher.isEmpty()) {
        appendGroup(rows, recentEntries(), matcher, u"recent"_s, translated("GlobalSearch", kRecentTitle));
        return rows;
    }
    const Sources& all = sources();
    appendGroup(rows, all.commands, matcher, u"command"_s, translated("GlobalSearch", kCommandTitle));
    appendGroup(rows, all.settings, matcher, u"setting"_s, translated("GlobalSearch", kSettingTitle));
    appendGroup(rows, all.profiles, matcher, u"profile"_s, translated("GlobalSearch", kProfileTitle));
    appendGroup(rows, deviceEntries(), matcher, u"device"_s, translated("GlobalSearch", kDeviceTitle));
    appendGroup(rows, all.help, matcher, u"help"_s, translated("GlobalSearch", kHelpTitle));
    return rows;
}

void GlobalSearch::rebuild()
{
    std::vector<Row> rows = build();
    if (rows == m_rows) {
        return;
    }
    const int before = count();
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
    if (count() != before) {
        emit countChanged();
    }
}

}