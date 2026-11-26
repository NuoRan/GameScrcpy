#pragma once

#include "CommandMatcher.h"
#include "SettingsCatalog.h"

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>
#include <vector>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

struct GlobalSearchDevice {
    QString serial;
    QString name;
    QString status;

    friend bool operator==(const GlobalSearchDevice&, const GlobalSearchDevice&) = default;
};

using GlobalSearchDeviceSource = std::function<std::vector<GlobalSearchDevice>()>;

class GlobalSearch : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged FINAL)
    Q_PROPERTY(int groupLimit READ groupLimit WRITE setGroupLimit NOTIFY groupLimitChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        KindRole = Qt::UserRole + 1,
        GroupRole,
        GroupTitleRole,
        TitleRole,
        SubtitleRole,
        IconRole,
        ShortcutRole,
        EnabledRole,
        KeyRole,
        PageRole,
        AnchorRole,
        HighlightsRole,
        HasChoicesRole,
    };
    Q_ENUM(Role)

    explicit GlobalSearch(QObject* parent = nullptr);
    ~GlobalSearch() override;

    static GlobalSearch* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static GlobalSearch* instance() noexcept { return s_instance; }

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString query() const { return m_query; }
    void setQuery(const QString& query);
    [[nodiscard]] int groupLimit() const { return m_groupLimit; }
    void setGroupLimit(int limit);
    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }

    void setDevices(GlobalSearchDeviceSource source);
    void useCatalog(SettingsCatalog* catalog);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool activate(int row, const QString& choice = {});
    Q_INVOKABLE QVariantList choices(int row) const;

signals:
    void queryChanged();
    void groupLimitChanged();
    void countChanged();
    void settingRequested(const QString& page, const QString& key);
    void profileRequested(const QString& id);
    void deviceRequested(const QString& serial);
    void helpRequested(const QString& article, const QString& anchor);

private:
    struct Row {
        QString kind;
        QString group;
        QString groupTitle;
        QString title;
        QString subtitle;
        QString icon;
        QStringList shortcut;
        bool enabled = true;
        QString key;
        QString page;
        QString anchor;
        QString target;
        QStringList members;
        std::vector<TextRange> highlights;

        friend bool operator==(const Row&, const Row&) = default;
    };

    struct Entry {
        Row row;
        std::vector<CommandText> texts;
    };

    struct Sources {
        std::vector<Entry> commands;
        std::vector<Entry> settings;
        std::vector<Entry> profiles;
        std::vector<Entry> help;
    };

    [[nodiscard]] std::vector<Entry> commandEntries() const;
    [[nodiscard]] std::vector<Entry> settingEntries() const;
    [[nodiscard]] std::vector<Entry> profileEntries() const;
    [[nodiscard]] std::vector<Entry> deviceEntries() const;
    [[nodiscard]] std::vector<Entry> helpEntries() const;
    [[nodiscard]] std::vector<Entry> recentEntries() const;
    [[nodiscard]] const Sources& sources() const;
    [[nodiscard]] std::vector<Row> build() const;
    void appendGroup(std::vector<Row>& rows, const std::vector<Entry>& entries, const CommandMatcher& matcher,
                     const QString& group, const QString& groupTitle) const;
    [[nodiscard]] const Row* rowAt(int row) const;
    void rebuild();
    void dropCaches();

    static inline GlobalSearch* s_instance = nullptr;

    QString m_query;
    int m_groupLimit = 5;
    QPointer<SettingsCatalog> m_catalog;
    GlobalSearchDeviceSource m_deviceSource;
    mutable std::optional<Sources> m_sources;
    std::vector<Row> m_rows;
};

struct GlobalSearchSingleton
{
    Q_GADGET
    QML_FOREIGN(GlobalSearch)
    QML_NAMED_ELEMENT(GlobalSearch)
    QML_SINGLETON

public:
    static GlobalSearch* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine)
    {
        return GlobalSearch::create(qmlEngine, jsEngine);
    }
};

}
