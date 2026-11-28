#pragma once

#include "Settings.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <vector>

namespace gs::app {

struct SettingInfo {
    QString path;
    QString section;
    QString group;
    QString title;
    QString description;
    QString kind;
    QStringList choices;
    QVariant defaultValue;
    qint64 minimum = 0;
    qint64 maximum = 0;
    bool perDevice = false;
};

struct SettingSearchEntry {
    QString path;
    QString page;
    settings::Group group = settings::Group::None;
    bool perDevice = false;
    QStringList texts;
};

[[nodiscard]] std::vector<SettingInfo> settingInfos();

[[nodiscard]] QString settingGroupTitle(settings::Group group);

[[nodiscard]] QVariantList settingGroups();

class SettingsCatalog : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantMap entries READ entries NOTIFY entriesChanged FINAL)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY entriesChanged FINAL)
    Q_PROPERTY(QVariantList extensionGroups READ extensionGroups NOTIFY entriesChanged FINAL)
    Q_PROPERTY(QStringList perDevicePages READ perDevicePages NOTIFY entriesChanged FINAL)
    Q_PROPERTY(QVariantList taskRecordKeepDays READ taskRecordKeepDays CONSTANT FINAL)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged FINAL)
    Q_PROPERTY(bool searching READ searching NOTIFY queryChanged FINAL)
    Q_PROPERTY(QString scopeDevice READ scopeDevice NOTIFY scopeChanged FINAL)
    Q_PROPERTY(QString scopeDeviceName READ scopeDeviceName NOTIFY scopeChanged FINAL)
    Q_PROPERTY(bool scoped READ scoped NOTIFY scopeChanged FINAL)
    Q_PROPERTY(QString device READ device NOTIFY scopeChanged FINAL)
    Q_PROPERTY(QVariantMap hits READ hits NOTIFY filterChanged FINAL)
    Q_PROPERTY(QVariantMap pageHits READ pageHits NOTIFY filterChanged FINAL)
    Q_PROPERTY(QVariantMap groupHits READ groupHits NOTIFY filterChanged FINAL)
    Q_PROPERTY(int hitCount READ hitCount NOTIFY filterChanged FINAL)
    Q_PROPERTY(QVariantMap pageOverrides READ pageOverrides NOTIFY overridesChanged FINAL)
    Q_PROPERTY(QVariantMap invalidOverrides READ invalidOverrides NOTIFY overridesChanged FINAL)

public:
    explicit SettingsCatalog(QObject* parent = nullptr);

    [[nodiscard]] QVariantMap entries() const;
    [[nodiscard]] QVariantList groups() const;
    [[nodiscard]] QVariantList extensionGroups() const;
    [[nodiscard]] QStringList perDevicePages() const;
    [[nodiscard]] QVariantList taskRecordKeepDays() const;
    [[nodiscard]] QString query() const;
    void setQuery(const QString& query);
    [[nodiscard]] bool searching() const;
    [[nodiscard]] QString scopeDevice() const;
    [[nodiscard]] QString scopeDeviceName() const;
    [[nodiscard]] bool scoped() const;
    [[nodiscard]] QString device() const;
    [[nodiscard]] QVariantMap hits() const;
    [[nodiscard]] QVariantMap pageHits() const;
    [[nodiscard]] QVariantMap groupHits() const;
    [[nodiscard]] int hitCount() const;
    [[nodiscard]] QVariantMap pageOverrides() const;
    [[nodiscard]] QVariantMap invalidOverrides() const;

    Q_INVOKABLE void enterGlobal();
    Q_INVOKABLE void enterDevice(const QString& id, const QString& name);
    Q_INVOKABLE bool restoreGroupDefaults(const QString& group, const QString& title);
    Q_INVOKABLE QVariantMap restoreDefaults(const QStringList& paths, const QString& title);
    void retranslate();
    [[nodiscard]] const std::vector<SettingSearchEntry>& searchable() const noexcept { return m_searchable; }

signals:
    void entriesChanged();
    void queryChanged();
    void scopeChanged();
    void filterChanged();
    void openRequested();
    void overridesChanged();

private:
    void rebuild();
    void addStartAtLogon();
    void addExtensionSettings();
    void refilter();
    void recount();
    void applyScope(bool scoped);

    std::vector<SettingSearchEntry> m_searchable;
    QVariantMap m_entries;
    QVariantList m_groups;
    QVariantList m_extensionGroups;
    QStringList m_perDevicePages;
    QString m_query;
    QString m_scopeDevice;
    QString m_scopeDeviceName;
    bool m_scoped = false;
    QVariantMap m_hits;
    QVariantMap m_pageHits;
    QVariantMap m_groupHits;
    QVariantMap m_pageOverrides;
    QVariantMap m_invalidOverrides;
};

}
