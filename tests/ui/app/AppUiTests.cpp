#include <QtCore/qabstractitemmodel.h>
#include <QtCore/qstringlist.h>
#include <QtCore/qvariant.h>
#include <QtQml/qqmlcontext.h>
#include <QtQml/qqmlengine.h>
#include <QtQml/qqmlextensionplugin.h>
#include <QtQuickTest/quicktest.h>

#include <vector>

#include "../TestLanguage.h"

Q_IMPORT_QML_PLUGIN(GameScrcpy_ThemePlugin)
Q_IMPORT_QML_PLUGIN(GameScrcpy_IconsPlugin)
Q_IMPORT_QML_PLUGIN(GameScrcpy_ControlsPlugin)

class SearchStandIn final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged FINAL)
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(QVariantList activated READ activated WRITE setActivated NOTIFY activatedChanged FINAL)

public:
    enum Role {
        KindRole = Qt::UserRole + 1,
        GroupTitleRole,
        TitleRole,
        SubtitleRole,
        IconRole,
        ShortcutRole,
        EnabledRole,
        HighlightsRole,
        HasChoicesRole,
    };

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
    }

    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() >= rowCount()) {
            return {};
        }
        const Row& row = m_rows[static_cast<std::size_t>(index.row())];
        switch (role) {
        case KindRole:
            return row.kind;
        case GroupTitleRole:
            return row.group;
        case TitleRole:
            return row.title;
        case SubtitleRole:
            return row.subtitle;
        case IconRole:
            return row.icon;
        case ShortcutRole:
            return row.shortcut;
        case EnabledRole:
            return true;
        case HighlightsRole:
            return QVariantList{};
        case HasChoicesRole:
            return false;
        default:
            return {};
        }
    }

    [[nodiscard]] QHash<int, QByteArray> roleNames() const override
    {
        return {{KindRole, "kind"},         {GroupTitleRole, "groupTitle"}, {TitleRole, "title"},
                {SubtitleRole, "subtitle"}, {IconRole, "icon"},             {ShortcutRole, "shortcut"},
                {EnabledRole, "enabled"},   {HighlightsRole, "highlights"}, {HasChoicesRole, "hasChoices"}};
    }

    [[nodiscard]] QString query() const { return m_query; }

    void setQuery(const QString& query)
    {
        if (query == m_query) {
            return;
        }
        m_query = query;
        beginResetModel();
        m_rows.clear();
        if (!m_query.isEmpty()) {
            m_rows.push_back({QStringLiteral("command"), QStringLiteral("Commands"), QStringLiteral("Save a screenshot"),
                              QString(), QStringLiteral("camera"), {QStringLiteral("Ctrl"), QStringLiteral("S")}});
            m_rows.push_back({QStringLiteral("setting"), QStringLiteral("Settings"), QStringLiteral("Screenshot folder"),
                              QStringLiteral("Recording"), QStringLiteral("folder"), {}});
        }
        endResetModel();
        emit queryChanged();
        emit countChanged();
    }

    [[nodiscard]] int count() const { return rowCount(); }
    [[nodiscard]] QVariantList activated() const { return m_activated; }

    void setActivated(const QVariantList& activated)
    {
        m_activated = activated;
        emit activatedChanged();
    }

    Q_INVOKABLE bool activate(int row, const QString& choice = {})
    {
        m_activated.append(QVariantMap{{QStringLiteral("row"), row},
                                       {QStringLiteral("choice"), choice},
                                       {QStringLiteral("query"), m_query}});
        emit activatedChanged();
        return true;
    }

    Q_INVOKABLE QVariantList choices(int) const { return {}; }

signals:
    void queryChanged();
    void countChanged();
    void activatedChanged();

private:
    struct Row {
        QString kind;
        QString group;
        QString title;
        QString subtitle;
        QString icon;
        QStringList shortcut;
    };

    QString m_query;
    std::vector<Row> m_rows;
    QVariantList m_activated;
};

class Setup final : public QObject
{
    Q_OBJECT

public slots:
    void qmlEngineAvailable(QQmlEngine* engine)
    {
        auto* search = new SearchStandIn;
        search->setParent(engine);
        engine->rootContext()->setContextProperty(QStringLiteral("GlobalSearch"), search);
        engine->rootContext()->setContextProperty(QStringLiteral("TestLanguage"), new TestLanguage(engine));
    }
};

QUICK_TEST_MAIN_WITH_SETUP(gs_app_ui, Setup)

#include "AppUiTests.moc"
