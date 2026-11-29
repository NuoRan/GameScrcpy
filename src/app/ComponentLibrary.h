#pragma once

#include "Declarations.h"
#include "ExtensionContent.h"
#include "FolderWatcher.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <filesystem>
#include <functional>
#include <map>
#include <system_error>
#include <vector>

class QJSEngine;
class QQmlEngine;

namespace gs::bp {
struct Context;
}

namespace gs::app {

[[nodiscard]] std::vector<DeclaredSpec> componentPropsIn(const QString& code);

struct ComponentChild {
    QString name;
    QString type;
};

struct ComponentEntry {
    QString ref;
    QString name;
    QString description;
    QString icon;
    QString category;
    QString folder;
    bool example = false;
    bool blueprint = false;
    std::vector<DeclaredSpec> props;
    QString type;
    QString parent;
    QString className;
    QString base;
    std::vector<ComponentChild> children;
    QString extensionId;
    QString extensionName;
};

class ComponentLibrary final : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList examples READ examples NOTIFY componentsChanged FINAL)
    Q_PROPERTY(QVariantList mine READ mine NOTIFY componentsChanged FINAL)
    Q_PROPERTY(QVariantMap details READ details NOTIFY componentsChanged FINAL)
    Q_PROPERTY(int revision READ revision NOTIFY componentsChanged FINAL)
    Q_PROPERTY(QStringList icons READ icons CONSTANT FINAL)
    Q_PROPERTY(QString scanProblem READ scanProblem NOTIFY scanProblemChanged FINAL)

public:
    ComponentLibrary(std::filesystem::path examples, std::filesystem::path mine, QObject* parent = nullptr);
    ~ComponentLibrary() override;
    ComponentLibrary(const ComponentLibrary&) = delete;
    ComponentLibrary& operator=(const ComponentLibrary&) = delete;

    static ComponentLibrary* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static ComponentLibrary* instance();

    [[nodiscard]] QVariantList examples() const { return m_examples; }
    [[nodiscard]] QVariantList mine() const { return m_mine; }
    [[nodiscard]] QVariantMap details() const;
    [[nodiscard]] int revision() const noexcept { return m_revision; }
    [[nodiscard]] QString scanProblem() const { return m_scanProblem; }
    [[nodiscard]] static QStringList icons();
    [[nodiscard]] const std::vector<ComponentEntry>& entries() const noexcept { return m_entries; }
    [[nodiscard]] const ComponentEntry* find(const QString& ref) const;
    [[nodiscard]] std::filesystem::path folderOf(const QString& ref) const;
    [[nodiscard]] bool extends(const QString& ref, const QString& base) const;
    [[nodiscard]] const std::filesystem::path& mineDirectory() const noexcept { return m_mineDirectory; }
    [[nodiscard]] static QString entryName()
    {
        return QString::fromLatin1(kComponentEntry.data(), static_cast<qsizetype>(kComponentEntry.size()));
    }
    [[nodiscard]] static QString blueprintEntryName()
    {
        return QString::fromLatin1(kComponentBlueprintEntry.data(),
                                   static_cast<qsizetype>(kComponentBlueprintEntry.size()));
    }
    [[nodiscard]] static QString entryIn(const QString& folder);

    Q_INVOKABLE QVariantMap info(const QString& ref) const;
    Q_INVOKABLE QString add(const QString& name, const QString& base = {}, const QString& made = {});
    Q_INVOKABLE QString copyToMine(const QString& ref);
    Q_INVOKABLE bool setInfo(const QString& ref, const QString& key, const QString& value);
    Q_INVOKABLE bool remove(const QString& ref);
    using Keep = std::function<QString(const QString& path, const QString& name, const QString& owner)>;
    void setKeep(Keep keep);
    Q_INVOKABLE void reveal(const QString& ref) const;
    Q_INVOKABLE void reload();
    void retranslate();
    void refineComponentContext(gs::bp::Context& context) const;
    QString install(const std::filesystem::path& source);
    void setExtensionComponents(std::vector<ExtensionComponent> components);
    Q_INVOKABLE bool exportPackage(const QString& ref, const QString& fileOrUrl) const;

signals:
    void componentsChanged();
    void componentSaved(const QString& ref);
    void componentRemoved(const QString& ref);
    void scanProblemChanged();

private:
    void scan(const std::filesystem::path& directory, bool example, std::vector<ComponentEntry>& into,
              std::error_code& error) const;
    void setScanProblem(QString text);
    bool writeInfo(const std::filesystem::path& folder, const ComponentEntry& entry) const;
    bool writeBlueprintInfo(const std::filesystem::path& folder, const ComponentEntry& entry) const;
    QString freeFolder(const QString& wanted) const;
    QString freeName(const QString& wanted) const;
    void refreshLists();
    void watch();

    std::filesystem::path m_examplesDirectory;
    std::filesystem::path m_mineDirectory;
    Keep m_keep;
    std::vector<ExtensionComponent> m_extensionComponents;
    std::vector<ComponentEntry> m_entries;
    QVariantList m_examples;
    QVariantList m_mine;
    int m_revision = 0;
    std::map<QString, QByteArray> m_stamps;
    bool m_loaded = false;
    QString m_scanProblem;
    FolderWatcher m_watcher;
    QTimer m_settle;
};

}
