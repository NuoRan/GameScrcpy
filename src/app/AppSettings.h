#pragma once

#include "JsonFile.h"

#include <gs/platform/Autostart.h>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

class QJSEngine;
class QQmlEngine;

namespace gs::app {

[[nodiscard]] std::filesystem::path dataDirectory();

inline constexpr std::string_view kDisclaimerVersion = "2026-11-26";

struct AutostartAccess {
    std::function<QString()> program;
    std::function<platform::AutostartValue(std::wstring&)> read;
    std::function<platform::StartupApproved()> approved;
    std::function<bool(const std::wstring&)> write;
    std::function<bool()> remove;
};

[[nodiscard]] AutostartAccess systemAutostart();

class AppSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QString style READ style WRITE setStyle NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QString palette READ palette WRITE setPalette NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool reducedMotion READ reducedMotion NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool reducedTransparency READ reducedTransparency NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool systemReducedMotion READ systemReducedMotion NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(bool systemReducedTransparency READ systemReducedTransparency NOTIFY appearanceChanged FINAL)
    Q_PROPERTY(QVariantMap autostartState READ autostartState NOTIFY autostartChanged FINAL)
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged FINAL)
    Q_PROPERTY(QVariantMap overrides READ overrides NOTIFY devicesChanged FINAL)
    Q_PROPERTY(QVariantMap invalidOverrides READ invalidOverrides NOTIFY devicesChanged FINAL)
    Q_PROPERTY(bool wirelessCollapsed READ wirelessCollapsed WRITE setWirelessCollapsed NOTIFY wirelessChanged FINAL)
    Q_PROPERTY(QVariantList recentConnections READ recentConnections NOTIFY wirelessChanged FINAL)
    Q_PROPERTY(bool otherVideoExpanded READ otherVideoExpanded WRITE setOtherVideoExpanded NOTIFY otherVideoChanged FINAL)
    Q_PROPERTY(bool mirrorToolbarHintShown READ mirrorToolbarHintShown NOTIFY hintsChanged FINAL)
    Q_PROPERTY(bool setupGuideShown READ setupGuideShown NOTIFY hintsChanged FINAL)
    Q_PROPERTY(bool disclaimerShown READ disclaimerShown NOTIFY hintsChanged FINAL)
    Q_PROPERTY(QString disclaimerVersion READ disclaimerVersion NOTIFY hintsChanged FINAL)
    Q_PROPERTY(QString disclaimerCurrentVersion READ disclaimerCurrentVersion CONSTANT FINAL)
    Q_PROPERTY(bool toursQuiet READ toursQuiet WRITE setToursQuiet NOTIFY toursQuietChanged FINAL)
    Q_PROPERTY(bool toursRunning READ toursRunning NOTIFY toursRunningChanged FINAL)
    Q_PROPERTY(bool wholeTourRunning READ wholeTourRunning NOTIFY toursRunningChanged FINAL)
    Q_PROPERTY(bool welcomeTourDue READ welcomeTourDue NOTIFY welcomeTourChanged FINAL)
    Q_PROPERTY(int sponsorMilestone READ sponsorMilestone NOTIFY hintsChanged FINAL)
    Q_PROPERTY(QString saveProblem READ saveProblem NOTIFY saveProblemChanged FINAL)

public:
    explicit AppSettings(const std::filesystem::path& directory, QObject* parent = nullptr);
    ~AppSettings() override;

    static AppSettings* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);
    [[nodiscard]] static AppSettings* instance() noexcept { return s_instance; }

    [[nodiscard]] QString theme() const;
    void setTheme(const QString& theme);
    [[nodiscard]] QString style() const;
    void setStyle(const QString& style);
    [[nodiscard]] QString accent() const;
    void setAccent(const QString& accent);
    [[nodiscard]] QString palette() const;
    void setPalette(const QString& palette);
    [[nodiscard]] bool reducedMotion() const;
    [[nodiscard]] bool reducedTransparency() const;
    [[nodiscard]] bool systemReducedMotion() const { return m_systemReducedMotion; }
    [[nodiscard]] bool systemReducedTransparency() const { return m_systemReducedTransparency; }
    void refreshSystem();

    [[nodiscard]] QVariantMap values() const;
    Q_INVOKABLE bool setValue(const QString& path, const QVariant& value);
    Q_INVOKABLE bool setValues(const QVariantMap& values);
    [[nodiscard]] QVariantMap overrides() const;
    [[nodiscard]] QVariantMap invalidOverrides() const;
    Q_INVOKABLE bool setDeviceValue(const QString& id, const QString& path, const QVariant& value);
    Q_INVOKABLE bool setDeviceValues(const QString& id, const QVariantMap& values);
    Q_INVOKABLE void resetDeviceValue(const QString& id, const QString& path);

    Q_INVOKABLE bool placeWindow(QWindow* window, const QString& which = QStringLiteral("hub"));

    [[nodiscard]] settings::DeviceSettings device(const std::string& id) const;
    [[nodiscard]] const std::map<std::string, settings::DeviceSettings, std::less<>>& devices() const;
    bool setDevice(const std::string& id, const settings::DeviceSettings& device);
    [[nodiscard]] settings::Settings effective(const std::string& id) const;
    [[nodiscard]] bool autoMirrorOnUsb() const;
    [[nodiscard]] bool autoConnectLast() const;
    [[nodiscard]] QVariantMap autostartState() const;
    Q_INVOKABLE bool setStartAtLogon(bool on);
    Q_INVOKABLE void openStartupSettings() const;
    void useAutostart(AutostartAccess access);
    void startAutostart();
    void followAutostart();
    void recordAutostartCommand(const std::wstring& command);
    [[nodiscard]] QString lastPhone() const;
    void setLastPhone(const QString& identity);

    [[nodiscard]] bool wirelessCollapsed() const;
    void setWirelessCollapsed(bool collapsed);
    [[nodiscard]] QVariantList recentConnections() const;
    Q_INVOKABLE void forgetConnection(const QString& address);
    void rememberConnection(const QString& address);
    void nameConnection(const QString& address, const QString& name);
    [[nodiscard]] bool otherVideoExpanded() const;
    void setOtherVideoExpanded(bool expanded);

    [[nodiscard]] const std::map<std::string, std::string, std::less<>>& shortcuts() const;
    void setShortcuts(const std::map<std::string, std::string, std::less<>>& shortcuts);
    [[nodiscard]] const std::vector<std::string>& globalShortcuts() const;
    void setGlobalShortcuts(const std::vector<std::string>& commands);
    [[nodiscard]] QString lastFileFolder() const;
    void setLastFileFolder(const QString& folder);
    Q_INVOKABLE QUrl dialogFolder(const QString& purpose) const;
    Q_INVOKABLE void rememberDialogFolder(const QString& purpose, const QUrl& folder);
    [[nodiscard]] const std::vector<std::string>& recentCommands() const;
    void setRecentCommands(const std::vector<std::string>& ids);
    [[nodiscard]] const settings::ExtensionStates& extensions() const;
    void setExtensions(const settings::ExtensionStates& extensions);
    [[nodiscard]] bool mcpEnabled() const;
    [[nodiscard]] settings::McpApproval mcpApproval() const;

    [[nodiscard]] bool mirrorToolbarHintShown() const;
    Q_INVOKABLE void markMirrorToolbarHintShown();
    [[nodiscard]] bool stillRunningNoticeShown() const;
    Q_INVOKABLE void markStillRunningNoticeShown();
    [[nodiscard]] bool setupGuideShown() const;
    Q_INVOKABLE void markSetupGuideShown();
    [[nodiscard]] bool disclaimerShown() const;
    [[nodiscard]] QString disclaimerVersion() const;
    [[nodiscard]] QString disclaimerCurrentVersion() const;
    Q_INVOKABLE void markDisclaimerShown();
    [[nodiscard]] QStringList toursSeen() const;
    Q_INVOKABLE bool tourSeen(const QString& key) const;
    Q_INVOKABLE bool tourChapterSeen(const QString& tour, const QString& chapter) const;
    Q_INVOKABLE void markTourChapterSeen(const QString& tour, const QString& chapter);
    Q_INVOKABLE void markTourChaptersSeen(const QString& tour);
    Q_INVOKABLE void resetTourChapter(const QString& tour, const QString& chapter);
    Q_INVOKABLE void markTourSeen(const QString& key);
    Q_INVOKABLE void resetTour(const QString& key);
    Q_INVOKABLE void resetTours();
    [[nodiscard]] bool toursQuiet() const noexcept { return m_toursQuiet; }
    void setToursQuiet(bool quiet);
    [[nodiscard]] bool toursRunning() const noexcept { return !m_toursHolding.empty(); }
    [[nodiscard]] bool wholeTourRunning() const noexcept { return !m_wholeToursHolding.empty(); }
    Q_INVOKABLE void holdTour(QObject* tour, bool running, bool wholeApp = false);
    [[nodiscard]] bool welcomeTourDue() const;
    Q_INVOKABLE void postponeWelcomeTour();
    Q_INVOKABLE void resetWelcomeTour();
    [[nodiscard]] QString acknowledgedCrash() const;
    void acknowledgeCrash(const QString& name);
    [[nodiscard]] int launches() const;
    void countLaunch();
    [[nodiscard]] int sponsorMilestone() const;
    Q_INVOKABLE void markSponsorAsked(int milestone);
    [[nodiscard]] QString lastVersion() const;
    void setLastVersion(const QString& version);
    [[nodiscard]] QString lastUpdateCheck() const;
    void setLastUpdateCheck(const QString& when);
    [[nodiscard]] bool settingsFileExisted() const noexcept { return m_settingsExisted; }
    [[nodiscard]] QString saveProblem() const;
    Q_INVOKABLE void retrySave();
    void flush();

    [[nodiscard]] QString language() const;
    [[nodiscard]] QString interfaceLanguage() const;
    [[nodiscard]] int trashKeepDays() const;
    [[nodiscard]] const QStringList& languagePacks() const noexcept { return m_languagePacks; }
    void setLanguagePacks(const QStringList& languages);

signals:
    void appearanceChanged();
    void autostartChanged();
    void languageChanged();
    void valuesChanged();
    void devicesChanged();
    void wirelessChanged();
    void otherVideoChanged();
    void hintsChanged();
    void toursChanged();
    void toursQuietChanged();
    void toursRunningChanged();
    void welcomeTourChanged();
    void saveBusy();
    void saveProblemChanged();

private:
    void changeAppearance(const settings::Appearance& appearance);
    void change(const settings::Settings& next);
    void capture(const QString& which);
    void reportBusy();
    void reportSaveProblem();
    [[nodiscard]] QString saveProblemText(SaveProblem problem) const;
    [[nodiscard]] QString stateFileProblemText(StateFileKind kind, SaveProblem problem) const;
    [[nodiscard]] QString stateFileText(StateFileKind kind) const;
    [[nodiscard]] bool offersLanguage(const std::string& language) const;

    struct Placed {
        QPointer<QWindow> window;
        QTimer* settle = nullptr;
    };

    static inline AppSettings* s_instance = nullptr;

    bool m_settingsExisted = false;
    JsonFile<settings::Settings> m_file;
    JsonFile<settings::Devices> m_devices;
    std::map<QString, Placed> m_placed;
    bool m_systemReducedMotion = false;
    bool m_systemReducedTransparency = false;
    AutostartAccess m_autostart;
    QVariantMap m_autostartShown;
    bool m_autostartApprovalReported = false;
    bool m_toursQuiet = false;
    std::set<QObject*> m_toursHolding;
    std::set<QObject*> m_wholeToursHolding;
    std::optional<std::chrono::steady_clock::time_point> m_busyShown;
    mutable std::set<std::string> m_reportedOverrides;
    QStringList m_languagePacks;
};

}
