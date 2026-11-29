#pragma once

#include "ExtensionProfile.h"
#include "FolderWatcher.h"
#include "ProfileApply.h"

#include <gs/input/Profile.h>

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

struct ProfileEntry {
    QString id;
    std::filesystem::path path;
    QString name;
    QString app;
    bool portrait = false;
    int controls = 0;
    int warnings = 0;
    QString error;
    QString errorDetail;
    QVariantList markers;
    QDateTime modified;
    QString extensionId;
    QString extensionName;
    QString version;
    QStringList patchedBy;
    QVariantList patchCounts;
    QVariantList conflicts;
    bool userPatch = false;
    int userEdits = 0;
    QString userPatchProblem;
    std::shared_ptr<const input::Profile> profile;
    std::filesystem::path folder;
    bool logic = false;
    std::filesystem::path extensionFolder;
    QString displayName;

    [[nodiscard]] bool readOnly() const noexcept { return !extensionId.isEmpty(); }
};

class ProfileLibrary : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged FINAL)
    Q_PROPERTY(QVariantMap usage READ usage NOTIFY entriesChanged FINAL)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY statsChanged FINAL)
    Q_PROPERTY(QString folder READ folder CONSTANT FINAL)
    Q_PROPERTY(int nameLimit READ nameLimit CONSTANT FINAL)
    Q_PROPERTY(QString scanProblem READ scanProblem NOTIFY scanProblemChanged FINAL)

public:
    using Discard = std::function<bool(const QString& path)>;
    using Keep = std::function<QString(const QString& path, const QString& name, const QString& owner)>;
    using Applier = std::function<ProfileApplyResult(const QString& serial, const QString& id)>;
    using Fill = std::function<bool(const std::filesystem::path& folder, bool& busy)>;

    explicit ProfileLibrary(std::filesystem::path directory, Discard discard = {}, QObject* parent = nullptr);
    ~ProfileLibrary() override;

    static ProfileLibrary* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static ProfileLibrary* instance() noexcept { return s_instance; }

    [[nodiscard]] QVariantList entries() const;
    [[nodiscard]] QVariantMap usage() const;
    [[nodiscard]] QVariantMap stats() const { return m_stats; }
    [[nodiscard]] QString folder() const;
    [[nodiscard]] int nameLimit() const noexcept;
    [[nodiscard]] QString scanProblem() const { return m_scanProblem; }
    [[nodiscard]] const std::vector<ProfileEntry>& all() const noexcept { return m_entries; }
    [[nodiscard]] const ProfileEntry* find(const QString& id) const;
    [[nodiscard]] std::shared_ptr<const input::Profile> profile(const QString& id) const;
    [[nodiscard]] QString neighbour(const QString& id, int step) const;
    [[nodiscard]] const ProfileEntry* linkedTo(const QString& package) const;
    Q_INVOKABLE QVariantList profilesForGame(const QString& package) const;
    [[nodiscard]] int usableCount() const;

    Q_INVOKABLE bool isProfileFile(const QUrl& url) const;
    Q_INVOKABLE QVariantMap importFiles(const QList<QUrl>& files, bool allowLogic = false);
    Q_INVOKABLE QVariantMap importKeysOnly(const QList<QUrl>& files);
    Q_INVOKABLE QVariantList templates() const;
    Q_INVOKABLE QString createFromTemplate(const QString& templateId, const QString& name, const QString& app,
                                           bool portrait);
    Q_INVOKABLE QVariantMap createAndApply(const QString& templateId, const QString& name, const QString& app,
                                           bool portrait, const QString& serial);
    Q_INVOKABLE QString copyName(const QString& name) const;
    QString add(const input::Profile& profile);
    Q_INVOKABLE QString duplicate(const QString& id);
    Q_INVOKABLE QString duplicate(const QString& id, const QString& name);
    QString writeCopy(const ProfileEntry& source, const input::Profile& profile, const QString& name,
                      const QString& stem = {}, const Fill& fill = {}, bool asFolder = false);
    Q_INVOKABLE QString ensureFolder(const QString& id);
    Q_INVOKABLE bool setApp(const QString& id, const QString& package);
    Q_INVOKABLE bool rename(const QString& id, const QString& name);
    bool save(const QString& id, const input::Profile& profile);
    Q_INVOKABLE bool restore(const QString& id);
    Q_INVOKABLE bool remove(const QString& id);
    void setKeep(Keep keep);
    Q_INVOKABLE bool exportTo(const QString& id, const QUrl& target) const;
    Q_INVOKABLE bool exportPackage(const QString& id, const QString& fileOrUrl) const;
    Q_INVOKABLE QVariantList exportChoices(const QString& id) const;
    Q_INVOKABLE QVariantMap exportWith(const QString& id, const QString& format, const QUrl& target, bool withLogic,
                                       bool withVision);
    Q_INVOKABLE QVariantList usersOf(const QString& ref) const;
    Q_INVOKABLE QString exportName(const QString& id) const;
    Q_INVOKABLE QString nameOf(const QString& id) const;
    Q_INVOKABLE void reveal(const QString& id) const;
    Q_INVOKABLE QString openFolder() const;
    Q_INVOKABLE bool lastWriteBusy() const { return m_busy; }
    Q_INVOKABLE QString lastRenameProblem() const { return m_renameProblem; }
    Q_INVOKABLE QVariantMap migrationState(const QString& id) const;
    Q_INVOKABLE QVariantMap migrate(const QString& id);
    Q_INVOKABLE QVariantMap undoMigration(const QString& id);
    void setExtensionProfiles(std::vector<ExtensionProfile> profiles);
    void reload();
    [[nodiscard]] QByteArray contents(const QString& id) const;
    QString importConverted(const QString& file, const QByteArray& bytes, QString& name, QString& reason);

    void setApplier(Applier applier) { m_applier = std::move(applier); }
    Q_INVOKABLE QString applyAfterCreate(const QString& serial, const QString& id);
    Q_INVOKABLE bool undoApply(const QString& serial, const QString& applied, const QString& previous);

signals:
    void entriesChanged(const QStringList& changed);
    void profileChanged(const QString& id);
    void statsChanged();
    void scanProblemChanged();
    void logicConfirmed(const QStringList& ids);
    void profileDuplicated(const QString& from, const QString& to);
    void profileRemoved(const QString& id);

private:
    enum class LogicChoice : std::uint8_t { Ask, Keep, Drop };

    [[nodiscard]] ProfileEntry read(const std::filesystem::path& path, const QString& id, QByteArray& contents) const;
    void adoptComponents(const std::filesystem::path& folder);
    QVariantMap importAll(const QList<QUrl>& files, LogicChoice choice);
    [[nodiscard]] QString importFolder(const QString& source, const QStringList& reserved,
                                       const QStringList& reservedNames, bool keysOnly, QString& name,
                                       QString& reason);
    [[nodiscard]] QString importPackage(const QString& source, const QStringList& reserved,
                                        const QStringList& reservedNames, bool keysOnly, QString& name,
                                        QString& reason);
    void describe(ProfileEntry& entry, const QByteArray& contents) const;
    [[nodiscard]] std::filesystem::path patchPath(const QString& id) const;
    void applyUserPatch(ProfileEntry& entry, QByteArray& contents) const;
    bool savePatch(const ProfileEntry& entry, const input::Profile& profile);
    bool write(const std::filesystem::path& path, std::string_view contents) const;
    [[nodiscard]] QString freeId(const QString& base, const QStringList& reserved = {}) const;
    [[nodiscard]] QString uniqueName(const QString& name, const QStringList& reserved = {}) const;
    [[nodiscard]] bool nameTakenBy(const QString& name, const QString& exceptId) const;
    [[nodiscard]] QString problemText(const input::LoadResult& loaded) const;
    void setScanProblem(QString text);
    void assignDisplayNames(std::vector<ProfileEntry>& entries) const;
    void requestStats();
    void statsReady(quint64 generation, const QVariantMap& made);
    [[nodiscard]] std::filesystem::path stagingFor(const ProfileEntry& entry, const QTemporaryDir& temporary,
                                                   bool withLogic, bool withVision, bool& ok) const;

    static inline ProfileLibrary* s_instance = nullptr;

    std::filesystem::path m_directory;
    Discard m_discard;
    Keep m_keep;
    Applier m_applier;
    std::vector<ExtensionProfile> m_extensionProfiles;
    std::vector<ProfileEntry> m_entries;
    QVariantList m_list;
    QVariantMap m_stats;
    std::map<QString, QByteArray> m_contents;
    FolderWatcher m_watcher;
    quint64 m_statsGeneration = 0;
    bool m_statsBusy = false;
    bool m_statsPending = false;
    mutable bool m_busy = false;
    QString m_renameProblem;
    QString m_scanProblem;
};

struct ProfileChoice {
    bool change = false;
    QString id;
};

[[nodiscard]] std::string logicEntryOf(const std::filesystem::path& folder);

[[nodiscard]] ProfileChoice chooseForApp(const ProfileLibrary& library,
                                         const std::map<std::string, std::string, std::less<>>& remembered,
                                         const QString& package, const QString& current);

[[nodiscard]] bool offersStart(const ProfileLibrary& library,
                               const std::map<std::string, std::string, std::less<>>& remembered,
                               const std::vector<std::string>& closed, const QString& package, bool game);

}
