#include "AppSettings.h"

#include "AppEvents.h"
#include "QtConversions.h"
#include "SettingVariant.h"
#include "SponsorPrompt.h"
#include "WindowFit.h"

#include <gs/base/Log.h>
#include <gs/platform/Accessibility.h>
#include <gs/platform/Autostart.h>

#include <QDesktopServices>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJSEngine>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QLocale>
#include <QMetaObject>
#include <QRect>
#include <QScreen>
#include <QWindow>

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace gs::app {

namespace {

constexpr std::chrono::milliseconds kSettle{300};
constexpr std::string_view kWelcomeTourKey = "welcome";

QString chapterKey(const QString& tour, const QString& chapter)
{
    return tour + u'/' + chapter;
}

template <typename E, std::size_t N>
QString nameOf(E value, const std::array<std::string_view, N>& names)
{
    const std::string_view name = names[static_cast<std::size_t>(value)];
    return QString::fromLatin1(name.data(), static_cast<qsizetype>(name.size()));
}

template <typename E, std::size_t N>
std::optional<E> valueOf(const QString& name, const std::array<std::string_view, N>& names)
{
    for (std::size_t i = 0; i < N; ++i) {
        if (name == QLatin1StringView(names[i].data(), static_cast<qsizetype>(names[i].size()))) {
            return static_cast<E>(i);
        }
    }
    return std::nullopt;
}

bool usableTourKey(const QString& key)
{
    const std::string text = key.toStdString();
    return !text.empty() && text.size() <= settings::Hints::kMaxTourNameLength && key.trimmed() == key;
}

QJsonValue settingJson(const settings::Value& value)
{
    if (const auto* flag = std::get_if<bool>(&value)) {
        return *flag;
    }
    if (const auto* whole = std::get_if<std::int64_t>(&value)) {
        return static_cast<qint64>(*whole);
    }
    return QString::fromStdString(std::get<std::string>(value));
}

std::pair<QStringList, QJsonObject> changesOf(const settings::Settings& before, const settings::Settings& after)
{
    std::pair<QStringList, QJsonObject> changes;
    if (AppEvents::instance() == nullptr) {
        return changes;
    }
    for (const settings::Entry& entry : settings::catalog()) {
        const std::optional<settings::Value> was = settings::valueOf(before, entry.path);
        const std::optional<settings::Value> now = settings::valueOf(after, entry.path);
        if (was == now) {
            continue;
        }
        const QString key = QString::fromStdString(entry.path);
        changes.first.append(key);
        if (now && publicSetting(key)) {
            changes.second.insert(key, settingJson(*now));
        }
    }
    return changes;
}

bool settingsFileThere(const std::filesystem::path& directory)
{
    std::error_code error;
    return std::filesystem::exists(directory / "settings.json", error);
}

std::string_view rejectedName(settings::RejectedOverride::Why why)
{
    switch (why) {
    case settings::RejectedOverride::Why::Unknown:
        return "there is no such setting";
    case settings::RejectedOverride::Why::NotForDevice:
        return "it applies to the whole app, not to one phone";
    case settings::RejectedOverride::Why::BadValue:
        break;
    }
    return "the saved value is not allowed";
}

QString rejectedText(settings::RejectedOverride::Why why)
{
    switch (why) {
    case settings::RejectedOverride::Why::Unknown:
        return QCoreApplication::translate("AppSettings", "This setting no longer exists");
    case settings::RejectedOverride::Why::NotForDevice:
        return QCoreApplication::translate("AppSettings", "This setting applies to the whole app, not to one phone");
    case settings::RejectedOverride::Why::BadValue:
        break;
    }
    return QCoreApplication::translate("AppSettings", "The saved value is not allowed");
}

QString diagnosticText(settings::Problem problem)
{
    switch (problem) {
    case settings::Problem::UnknownField:
        return QCoreApplication::translate("AppSettings", "This setting no longer exists");
    case settings::Problem::WrongType:
    case settings::Problem::OutOfRange:
    case settings::Problem::UnknownName:
        return QCoreApplication::translate("AppSettings", "The saved value is not allowed");
    default:
        break;
    }
    return QCoreApplication::translate("AppSettings", "This saved override could not be read");
}

std::optional<std::pair<std::string, std::string>> overrideOf(const std::string& path)
{
    constexpr std::string_view kHead = "$.devices[\"";
    constexpr std::string_view kMiddle = "\"].overrides[\"";
    if (!path.starts_with(kHead)) {
        return std::nullopt;
    }
    const std::size_t middle = path.find(kMiddle, kHead.size());
    if (middle == std::string::npos || path.size() < middle + kMiddle.size() + 2) {
        return std::nullopt;
    }
    const std::size_t tail = path.size() - 2;
    if (path.compare(tail, 2, "\"]") != 0 || tail <= middle + kMiddle.size()) {
        return std::nullopt;
    }
    return std::pair{path.substr(kHead.size(), middle - kHead.size()),
                     path.substr(middle + kMiddle.size(), tail - middle - kMiddle.size())};
}

bool forgetLoadProblems(JsonFile<settings::Devices>& devices, const std::string& id, const QStringList& paths)
{
    return devices.forgetDiagnostics([&id, &paths](const settings::Diagnostic& diagnostic) {
        const std::optional<std::pair<std::string, std::string>> where = overrideOf(diagnostic.path);
        return where && where->first == id && paths.contains(QString::fromStdString(where->second));
    });
}

}

std::filesystem::path dataDirectory()
{
    const QString overridden = qEnvironmentVariable("GS_DATA_DIR");
    if (!overridden.isEmpty()) {
        return overridden.toStdWString();
    }
    const QString programDirectory = QCoreApplication::applicationDirPath();
    if (QFileInfo::exists(programDirectory + QStringLiteral("/portable.flag"))) {
        return (programDirectory + QStringLiteral("/data")).toStdWString();
    }
    return (qEnvironmentVariable("APPDATA") + QStringLiteral("/GameScrcpy")).toStdWString();
}

AutostartAccess systemAutostart()
{
    return AutostartAccess{
        .program = [] { return QCoreApplication::applicationFilePath(); },
        .read = [](std::wstring& command) { return platform::autostartValue(command); },
        .approved = [] { return platform::startupApproved(); },
        .write = [](const std::wstring& command) { return platform::writeAutostart(command); },
        .remove = [] { return platform::removeAutostart(); },
    };
}

AppSettings::AppSettings(const std::filesystem::path& directory, QObject* parent)
    : QObject(parent),
      m_settingsExisted(settingsFileThere(directory)),
      m_file(directory / "settings.json", std::chrono::milliseconds(500), [this] { reportBusy(); },
             [this] { reportSaveProblem(); }),
      m_devices(directory / "devices.json", std::chrono::milliseconds(500), [this] { reportBusy(); },
                [this] { reportSaveProblem(); })
{
    Q_ASSERT(s_instance == nullptr);
    s_instance = this;
    setStateFileListener([this] { reportSaveProblem(); });
    m_systemReducedMotion = !platform::systemAnimationsOn();
    m_systemReducedTransparency = !platform::systemTransparencyOn();
    if (auto* application = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        connect(application, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive) {
                refreshSystem();
            }
        });
    }
}

void AppSettings::refreshSystem()
{
    const bool motion = !platform::systemAnimationsOn();
    const bool transparency = !platform::systemTransparencyOn();
    followAutostart();
    if (motion == m_systemReducedMotion && transparency == m_systemReducedTransparency) {
        return;
    }
    m_systemReducedMotion = motion;
    m_systemReducedTransparency = transparency;
    emit appearanceChanged();
}

AppSettings::~AppSettings()
{
    setStateFileListener({});
    s_instance = nullptr;
}

void AppSettings::reportBusy()
{
    QMetaObject::invokeMethod(
        this,
        [this] {
            const auto now = std::chrono::steady_clock::now();
            if (m_busyShown && now - *m_busyShown < std::chrono::minutes(1)) {
                return;
            }
            m_busyShown = now;
            emit saveBusy();
        },
        Qt::QueuedConnection);
}

void AppSettings::reportSaveProblem()
{
    QMetaObject::invokeMethod(this, [this] { emit saveProblemChanged(); }, Qt::QueuedConnection);
}

QString AppSettings::saveProblem() const
{
    if (const SaveProblem problem = m_file.saveProblem(); problem != SaveProblem::None) {
        return saveProblemText(problem);
    }
    if (const SaveProblem problem = m_devices.saveProblem(); problem != SaveProblem::None) {
        return saveProblemText(problem);
    }
    if (const std::optional<StateFileProblem> state = firstStateFileProblem(); state.has_value()) {
        return stateFileProblemText(state->kind, state->problem);
    }
    return {};
}

QString AppSettings::saveProblemText(SaveProblem problem) const
{
    switch (problem) {
    case SaveProblem::Unreadable:
        return tr("the file cannot be read, so it is left as it is");
    case SaveProblem::ReadOnly:
        return tr("the file comes from a newer GameScrcpy");
    case SaveProblem::Busy:
        return tr("another program is using the file");
    case SaveProblem::Failed:
        return tr("the disk may be full, or the folder cannot be written");
    case SaveProblem::None:
        break;
    }
    return {};
}

QString AppSettings::stateFileProblemText(StateFileKind kind, SaveProblem problem) const
{
    const QString what = stateFileText(kind);
    switch (problem) {
    case SaveProblem::Unreadable:
        return tr("the %1 cannot be read, so it is left as it is").arg(what);
    case SaveProblem::ReadOnly:
        return tr("the %1 comes from a newer GameScrcpy").arg(what);
    case SaveProblem::Busy:
        return tr("the %1 is in use by another program").arg(what);
    case SaveProblem::Failed:
        return tr("the %1 could not be saved").arg(what);
    case SaveProblem::None:
        break;
    }
    return {};
}

QString AppSettings::stateFileText(StateFileKind kind) const
{
    switch (kind) {
    case StateFileKind::FolderGrants:
        return tr("list of folders extensions may use");
    case StateFileKind::HardwareGrants:
        return tr("list of devices extensions may use");
    case StateFileKind::ExtensionHealth:
        return tr("record of what extensions did");
    case StateFileKind::ExtensionUpdates:
        return tr("record of extension updates");
    case StateFileKind::None:
        break;
    }
    return {};
}

void AppSettings::retrySave()
{
    m_file.retry();
    m_devices.retry();
    retryStateFiles();
}

AppSettings* AppSettings::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

QString AppSettings::theme() const
{
    return nameOf(m_file.document().appearance.theme, settings::kThemeModeNames);
}

void AppSettings::setTheme(const QString& theme)
{
    if (const auto mode = valueOf<settings::ThemeMode>(theme, settings::kThemeModeNames)) {
        settings::Appearance appearance = m_file.document().appearance;
        appearance.theme = *mode;
        changeAppearance(appearance);
    }
}

QString AppSettings::style() const
{
    return nameOf(m_file.document().appearance.style, settings::kBackdropStyleNames);
}

void AppSettings::setStyle(const QString& style)
{
    if (const auto value = valueOf<settings::BackdropStyle>(style, settings::kBackdropStyleNames)) {
        settings::Appearance appearance = m_file.document().appearance;
        appearance.style = *value;
        changeAppearance(appearance);
    }
}

QString AppSettings::accent() const
{
    return nameOf(m_file.document().appearance.accent, settings::kAccentNames);
}

void AppSettings::setAccent(const QString& accent)
{
    if (const auto value = valueOf<settings::Accent>(accent, settings::kAccentNames)) {
        settings::Appearance appearance = m_file.document().appearance;
        appearance.accent = *value;
        changeAppearance(appearance);
    }
}

QString AppSettings::palette() const
{
    return QString::fromStdString(m_file.document().appearance.palette);
}

void AppSettings::setPalette(const QString& palette)
{
    std::string text = palette.toStdString();
    if (text.size() > settings::Appearance::kMaxPaletteLength) {
        return;
    }
    settings::Appearance appearance = m_file.document().appearance;
    appearance.palette = std::move(text);
    changeAppearance(appearance);
}

bool AppSettings::reducedMotion() const
{
    switch (m_file.document().appearance.reducedMotion) {
    case settings::SystemToggle::On:
        return true;
    case settings::SystemToggle::Off:
        return false;
    case settings::SystemToggle::System:
        break;
    }
    return m_systemReducedMotion;
}

bool AppSettings::reducedTransparency() const
{
    switch (m_file.document().appearance.reducedTransparency) {
    case settings::SystemToggle::On:
        return true;
    case settings::SystemToggle::Off:
        return false;
    case settings::SystemToggle::System:
        break;
    }
    return m_systemReducedTransparency;
}

void AppSettings::changeAppearance(const settings::Appearance& appearance)
{
    settings::Settings next = m_file.document();
    next.appearance = appearance;
    change(next);
}

QVariantMap AppSettings::values() const
{
    QVariantMap values;
    for (const settings::Entry& entry : settings::catalog()) {
        const auto value = settings::valueOf(m_file.document(), entry.path);
        values.insert(QString::fromStdString(entry.path), toVariant(value ? *value : entry.defaultValue));
    }
    return values;
}

bool AppSettings::setValue(const QString& path, const QVariant& value)
{
    return setValues(QVariantMap{{path, value}});
}

bool AppSettings::setValues(const QVariantMap& values)
{
    settings::Settings next = m_file.document();
    for (auto each = values.constBegin(); each != values.constEnd(); ++each) {
        const settings::Entry* entry = settings::findSetting(each.key().toStdString());
        const auto converted = entry != nullptr ? fromVariant(*entry, each.value()) : std::nullopt;
        if (!converted || !settings::assign(next, entry->path, *converted)) {
            return false;
        }
    }
    if (next.general.language != m_file.document().general.language && !offersLanguage(next.general.language)) {
        return false;
    }
    change(next);
    return true;
}

QVariantMap AppSettings::overrides() const
{
    QVariantMap byId;
    for (const auto& [id, device] : m_devices.document().byId) {
        if (device.overrides.empty()) {
            continue;
        }
        QVariantMap values;
        for (const auto& [path, value] : device.overrides) {
            values.insert(QString::fromStdString(path), toVariant(value));
        }
        byId.insert(QString::fromStdString(id), values);
    }
    return byId;
}

QVariantMap AppSettings::invalidOverrides() const
{
    std::map<QString, QVariantList> listed;
    std::set<std::pair<QString, QString>> seen;
    const auto add = [&listed, &seen](const QString& id, const QString& path, const QString& reason) {
        if (!seen.emplace(id, path).second) {
            return;
        }
        listed[id].append(
            QVariantMap{{QStringLiteral("path"), path}, {QStringLiteral("reason"), reason}});
    };
    for (const auto& [id, device] : m_devices.document().byId) {
        for (const settings::RejectedOverride& each : settings::rejectedOverrides(device)) {
            add(QString::fromStdString(id), QString::fromStdString(each.path), rejectedText(each.why));
        }
    }
    for (const settings::Diagnostic& diagnostic : m_devices.loadDiagnostics()) {
        const std::optional<std::pair<std::string, std::string>> where = overrideOf(diagnostic.path);
        if (!where) {
            continue;
        }
        add(QString::fromStdString(where->first), QString::fromStdString(where->second),
            diagnosticText(diagnostic.problem));
    }
    QVariantMap byId;
    for (auto& [id, rows] : listed) {
        byId.insert(id, rows);
    }
    return byId;
}

bool AppSettings::setDeviceValue(const QString& id, const QString& path, const QVariant& value)
{
    return setDeviceValues(id, QVariantMap{{path, value}});
}

bool AppSettings::setDeviceValues(const QString& id, const QVariantMap& values)
{
    settings::DeviceSettings next = device(id.toStdString());
    QStringList paths;
    for (auto each = values.constBegin(); each != values.constEnd(); ++each) {
        const settings::Entry* entry = settings::findSetting(each.key().toStdString());
        const auto converted = entry != nullptr ? fromVariant(*entry, each.value()) : std::nullopt;
        if (!converted || !settings::setOverride(next, entry->path, *converted)) {
            return false;
        }
        paths.append(QString::fromStdString(entry->path));
    }
    const bool changed = next != device(id.toStdString());
    if (!setDevice(id.toStdString(), next)) {
        return false;
    }
    if (forgetLoadProblems(m_devices, id.toStdString(), paths) && !changed) {
        emit devicesChanged();
    }
    if (changed) {
        publishSettingsChanged(paths, {}, {}, id);
    }
    return true;
}

void AppSettings::resetDeviceValue(const QString& id, const QString& path)
{
    settings::DeviceSettings next = device(id.toStdString());
    const bool forgotten = forgetLoadProblems(m_devices, id.toStdString(), {path});
    if (settings::clearOverride(next, path.toStdString())) {
        setDevice(id.toStdString(), next);
        publishSettingsChanged({path}, {}, {}, id);
        return;
    }
    if (forgotten) {
        emit devicesChanged();
    }
}

void AppSettings::change(const settings::Settings& next)
{
    if (next == m_file.document()) {
        return;
    }
    const bool appearance = next.appearance != m_file.document().appearance;
    const bool language = next.general.language != m_file.document().general.language;
    const std::pair<QStringList, QJsonObject> changes = changesOf(m_file.document(), next);
    m_file.update(next);
    if (appearance) {
        emit appearanceChanged();
    }
    if (language) {
        emit languageChanged();
    }
    emit valuesChanged();
    publishSettingsChanged(changes.first, changes.second);
}

QString AppSettings::language() const
{
    return QString::fromStdString(m_file.document().general.language);
}

int AppSettings::trashKeepDays() const
{
    return m_file.document().trash.keepDays;
}

QString AppSettings::interfaceLanguage() const
{
    const std::string& chosen = m_file.document().general.language;
    if (chosen != settings::kLanguageNames.front() && offersLanguage(chosen)) {
        return QString::fromStdString(chosen);
    }
    for (const QString& name : QLocale::system().uiLanguages()) {
        const QLocale::Language spoken = QLocale(name).language();
        if (spoken == QLocale::Chinese) {
            return QStringLiteral("zh_CN");
        }
        if (spoken == QLocale::English) {
            return QStringLiteral("en");
        }
    }
    return QStringLiteral("en");
}

void AppSettings::setLanguagePacks(const QStringList& languages)
{
    if (languages == m_languagePacks) {
        return;
    }
    const QString before = interfaceLanguage();
    m_languagePacks = languages;
    if (interfaceLanguage() != before) {
        emit languageChanged();
    }
}

bool AppSettings::offersLanguage(const std::string& language) const
{
    return std::ranges::find(settings::kLanguageNames, language) != settings::kLanguageNames.end() ||
           m_languagePacks.contains(QString::fromStdString(language));
}

bool AppSettings::placeWindow(QWindow* window, const QString& which)
{
    if (window == nullptr) {
        return false;
    }
    Placed& placed = m_placed[which];
    if (placed.window != nullptr) {
        disconnect(placed.window, nullptr, this, nullptr);
    }
    placed.window = window;
    if (placed.settle == nullptr) {
        placed.settle = new QTimer(this);
        placed.settle->setInterval(kSettle);
        placed.settle->setSingleShot(true); // source-rule-allow R9: a debounce; the window's state settles after a maximize
        connect(placed.settle, &QTimer::timeout, this, [this, which] { capture(which); });
    }
    QTimer* settleTimer = placed.settle;

    QScreen* primary = QGuiApplication::primaryScreen();
    QList<QRect> screens;
    if (primary != nullptr) {
        screens.append(primary->availableGeometry());
    }
    for (QScreen* screen : QGuiApplication::screens()) {
        if (screen != primary) {
            screens.append(screen->availableGeometry());
        }
    }
    const settings::WindowPlacement saved =
        which == u"assistant" ? m_file.document().assistantWindow
        : which == u"adbConsole" ? m_file.document().adbConsoleWindow
                                  : m_file.document().hubWindow;
    const QSize designed = window->size();
    window->create();
    window->setGeometry(fitWindow(saved, screens, designed, window->minimumSize()));

    const auto settle = [settleTimer] { settleTimer->start(); };
    connect(window, &QWindow::xChanged, this, settle);
    connect(window, &QWindow::yChanged, this, settle);
    connect(window, &QWindow::widthChanged, this, settle);
    connect(window, &QWindow::heightChanged, this, settle);
    connect(window, &QWindow::windowStateChanged, this, settle);
    connect(window, &QWindow::visibleChanged, this, [this, which, settleTimer](bool visible) {
        if (!visible) {
            settleTimer->stop();
            capture(which);
            m_file.flush();
        }
    });
    return saved.width > 0 && saved.maximized;
}

settings::DeviceSettings AppSettings::device(const std::string& id) const
{
    const auto& byId = m_devices.document().byId;
    const auto found = byId.find(id);
    return found == byId.end() ? settings::DeviceSettings{} : found->second;
}

const std::map<std::string, settings::DeviceSettings, std::less<>>& AppSettings::devices() const
{
    return m_devices.document().byId;
}

settings::Settings AppSettings::effective(const std::string& id) const
{
    if (id.empty()) {
        return m_file.document();
    }
    std::vector<settings::RejectedOverride> rejected;
    const settings::Settings made = settings::effectiveSettings(m_file.document(), device(id), &rejected);
    for (const settings::RejectedOverride& each : rejected) {
        if (m_reportedOverrides.insert(id + '\n' + each.path).second) {
            log::warning("settings", "device {}: the override {} is ignored: {}", id, each.path,
                         rejectedName(each.why));
        }
    }
    return made;
}

bool AppSettings::setDevice(const std::string& id, const settings::DeviceSettings& device)
{
    if (id.empty() || id.size() > settings::Devices::kMaxIdLength) {
        return false;
    }
    settings::Devices next = m_devices.document();
    if (device == settings::DeviceSettings{}) {
        next.byId.erase(id);
    } else {
        next.byId.insert_or_assign(id, device);
    }
    if (next == m_devices.document()) {
        return true;
    }
    m_devices.update(next);
    emit devicesChanged();
    return true;
}

bool AppSettings::autoMirrorOnUsb() const
{
    return m_file.document().connections.autoMirrorOnUsb;
}

bool AppSettings::autoConnectLast() const
{
    return m_file.document().connections.autoConnectLast;
}

QVariantMap AppSettings::autostartState() const
{
    return m_autostartShown;
}

void AppSettings::useAutostart(AutostartAccess access)
{
    m_autostart = std::move(access);
}

void AppSettings::startAutostart()
{
    const std::string& recorded = m_file.document().tray.autostartCommand;
    if (recorded.empty() || !m_autostart.read || !m_autostart.program) {
        followAutostart();
        return;
    }
    const std::wstring program = m_autostart.program().toStdWString();
    const std::wstring current = platform::autostartCommandLine(program);
    std::wstring stored;
    const platform::AutostartValue value = m_autostart.read(stored);
    const platform::AutostartStep step =
        platform::autostartStep(QString::fromStdString(recorded).toStdWString(), value, stored, current);
    if (step == platform::AutostartStep::Rewrite && m_autostart.write) {
        if (m_autostart.write(current)) {
            recordAutostartCommand(current);
            log::info("autostart", "the startup entry follows the program to its new folder");
        } else {
            log::warning("autostart", "the startup entry does not follow the program to its new folder");
        }
    }
    followAutostart();
}

void AppSettings::followAutostart()
{
    if (!m_autostart.read) {
        return;
    }
    const QString program = m_autostart.program ? m_autostart.program() : QString();
    std::wstring stored;
    const platform::AutostartValue value = m_autostart.read(stored);
    const platform::AutostartEntry entry = platform::autostartEntryOf(value, stored, program.toStdWString());
    const platform::StartupApproved approved =
        m_autostart.approved ? m_autostart.approved() : platform::StartupApproved::Unknown;
    QVariantMap next;
    switch (entry) {
    case platform::AutostartEntry::Missing:
        next.insert(QStringLiteral("entry"), QStringLiteral("missing"));
        break;
    case platform::AutostartEntry::ThisProgram:
        next.insert(QStringLiteral("entry"), QStringLiteral("thisProgram"));
        break;
    case platform::AutostartEntry::AnotherProgram:
        next.insert(QStringLiteral("entry"), QStringLiteral("anotherProgram"));
        next.insert(QStringLiteral("program"),
                    QString::fromStdWString(platform::programInCommand(stored)));
        break;
    case platform::AutostartEntry::Unreadable:
        next.insert(QStringLiteral("entry"), QStringLiteral("unreadable"));
        break;
    }
    switch (approved) {
    case platform::StartupApproved::Allowed:
        next.insert(QStringLiteral("windows"), QStringLiteral("allowed"));
        break;
    case platform::StartupApproved::Disabled:
        next.insert(QStringLiteral("windows"), QStringLiteral("disabled"));
        break;
    case platform::StartupApproved::Unknown:
        next.insert(QStringLiteral("windows"), QStringLiteral("unknown"));
        if (!std::exchange(m_autostartApprovalReported, true)) {
            log::warning("autostart", "Windows' startup switch for GameScrcpy holds a value this program does not know");
        }
        break;
    }
    if (next == m_autostartShown) {
        return;
    }
    m_autostartShown = std::move(next);
    emit autostartChanged();
}

bool AppSettings::setStartAtLogon(bool on)
{
    if (!m_autostart.read || !m_autostart.write || !m_autostart.remove || !m_autostart.program) {
        return false;
    }
    const std::wstring program = m_autostart.program().toStdWString();
    std::wstring stored;
    const platform::AutostartValue value = m_autostart.read(stored);
    if (value == platform::AutostartValue::Unreadable) {
        log::warning("autostart", "the Windows startup entry cannot be read, so it is left as it is");
        followAutostart();
        return false;
    }
    bool applied = true;
    switch (platform::autostartChange(on, value, stored, program)) {
    case platform::AutostartChange::Leave:
        if (on) {
            recordAutostartCommand(platform::autostartCommandLine(program));
        }
        break;
    case platform::AutostartChange::Write: {
        const std::wstring command = platform::autostartCommandLine(program);
        applied = m_autostart.write(command);
        if (applied) {
            recordAutostartCommand(command);
        }
        break;
    }
    case platform::AutostartChange::Remove:
        applied = m_autostart.remove();
        if (applied) {
            recordAutostartCommand({});
        }
        break;
    }
    if (!applied) {
        if (on) {
            log::warning("autostart", "Windows did not take the startup entry; the switch stays off");
        } else {
            log::warning("autostart", "Windows did not remove the startup entry; the switch stays on");
        }
    }
    followAutostart();
    return applied;
}

void AppSettings::recordAutostartCommand(const std::wstring& command)
{
    const std::string recorded =
        command.empty() ? std::string() : QString::fromStdWString(command).toStdString();
    if (recorded == m_file.document().tray.autostartCommand) {
        return;
    }
    settings::Settings next = m_file.document();
    next.tray.autostartCommand = recorded;
    m_file.update(next);
}

void AppSettings::openStartupSettings() const
{
    QDesktopServices::openUrl(QUrl(QStringLiteral("ms-settings:startupapps")));
}

QString AppSettings::lastPhone() const
{
    return QString::fromStdString(m_file.document().connections.lastPhone);
}

void AppSettings::setLastPhone(const QString& identity)
{
    std::string text = identity.toStdString();
    if (text.size() > settings::Connections::kMaxPhoneIdentityLength ||
        text == m_file.document().connections.lastPhone) {
        return;
    }
    settings::Settings next = m_file.document();
    next.connections.lastPhone = std::move(text);
    m_file.update(next);
}

bool AppSettings::wirelessCollapsed() const
{
    return m_file.document().wireless.collapsed;
}

void AppSettings::setWirelessCollapsed(bool collapsed)
{
    if (collapsed == wirelessCollapsed()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.wireless.collapsed = collapsed;
    m_file.update(next);
    emit wirelessChanged();
}

QVariantList AppSettings::recentConnections() const
{
    const auto& recent = m_file.document().wireless.recent;
    std::vector<std::pair<std::string, settings::RecentConnection>> newestFirst(recent.begin(), recent.end());
    std::ranges::sort(newestFirst, std::greater{}, [](const auto& entry) { return entry.second.lastUsed; });
    QVariantList list;
    for (const auto& [address, connection] : newestFirst) {
        list.append(QVariantMap{{QStringLiteral("address"), QString::fromStdString(address)},
                                {QStringLiteral("name"), QString::fromStdString(connection.name)},
                                {QStringLiteral("lastUsed"), static_cast<qint64>(connection.lastUsed)}});
    }
    return list;
}

const std::map<std::string, std::string, std::less<>>& AppSettings::shortcuts() const
{
    return m_file.document().shortcuts;
}

void AppSettings::setShortcuts(const std::map<std::string, std::string, std::less<>>& shortcuts)
{
    if (shortcuts == m_file.document().shortcuts) {
        return;
    }
    settings::Settings next = m_file.document();
    next.shortcuts = shortcuts;
    m_file.update(next);
}

const std::vector<std::string>& AppSettings::globalShortcuts() const
{
    return m_file.document().globalShortcuts;
}

void AppSettings::setGlobalShortcuts(const std::vector<std::string>& commands)
{
    if (commands == m_file.document().globalShortcuts) {
        return;
    }
    settings::Settings next = m_file.document();
    next.globalShortcuts = commands;
    m_file.update(next);
}

QString AppSettings::lastFileFolder() const
{
    return QString::fromStdString(m_file.document().fileBrowser.folder);
}

void AppSettings::setLastFileFolder(const QString& folder)
{
    if (folder.toStdString() == m_file.document().fileBrowser.folder) {
        return;
    }
    settings::Settings next = m_file.document();
    next.fileBrowser.folder = folder.toStdString();
    m_file.update(next);
}

QUrl AppSettings::dialogFolder(const QString& purpose) const
{
    const auto& folders = m_file.document().folders;
    const auto found = folders.find(purpose.toStdString());
    return found == folders.end() ? QUrl() : QUrl(QString::fromStdString(found->second));
}

void AppSettings::rememberDialogFolder(const QString& purpose, const QUrl& folder)
{
    const std::string key = purpose.toStdString();
    const std::string value = folder.toString().toStdString();
    if (key.empty() || value.empty() || key.size() > settings::kMaxFolderPurposeLength ||
        value.size() > settings::kMaxFolderLength) {
        return;
    }
    if (const auto found = m_file.document().folders.find(key);
        found != m_file.document().folders.end() && found->second == value) {
        return;
    }
    settings::Settings next = m_file.document();
    next.folders.insert_or_assign(key, value);
    m_file.update(next);
}

const std::vector<std::string>& AppSettings::recentCommands() const
{
    return m_file.document().palette.recent;
}

void AppSettings::setRecentCommands(const std::vector<std::string>& ids)
{
    if (ids == m_file.document().palette.recent) {
        return;
    }
    settings::Settings next = m_file.document();
    next.palette.recent = ids;
    m_file.update(next);
}

const settings::ExtensionStates& AppSettings::extensions() const
{
    return m_file.document().extensions;
}

void AppSettings::setExtensions(const settings::ExtensionStates& extensions)
{
    if (extensions == m_file.document().extensions) {
        return;
    }
    settings::Settings next = m_file.document();
    next.extensions = extensions;
    m_file.update(next);
}

bool AppSettings::mcpEnabled() const
{
    return m_file.document().mcp.enabled;
}

settings::McpApproval AppSettings::mcpApproval() const
{
    return m_file.document().mcp.approval;
}

bool AppSettings::mirrorToolbarHintShown() const
{
    return m_file.document().hints.mirrorToolbar;
}

void AppSettings::markMirrorToolbarHintShown()
{
    if (mirrorToolbarHintShown()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.mirrorToolbar = true;
    m_file.update(next);
    emit hintsChanged();
}

bool AppSettings::stillRunningNoticeShown() const
{
    return m_file.document().tray.stillRunningNoticeShown;
}

void AppSettings::markStillRunningNoticeShown()
{
    if (stillRunningNoticeShown()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.tray.stillRunningNoticeShown = true;
    m_file.update(next);
}

bool AppSettings::setupGuideShown() const
{
    return m_file.document().hints.setupGuide;
}

void AppSettings::markSetupGuideShown()
{
    if (setupGuideShown()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.setupGuide = true;
    m_file.update(next);
    emit hintsChanged();
}

bool AppSettings::disclaimerShown() const
{
    const settings::Hints& hints = m_file.document().hints;
    return hints.disclaimer == 1 && hints.disclaimerVersion == std::string(gs::app::kDisclaimerVersion);
}

QString AppSettings::disclaimerVersion() const
{
    return QString::fromStdString(m_file.document().hints.disclaimerVersion);
}

QString AppSettings::disclaimerCurrentVersion() const
{
    return QString::fromLatin1(gs::app::kDisclaimerVersion);
}

void AppSettings::markDisclaimerShown()
{
    const settings::Hints& hints = m_file.document().hints;
    if (hints.disclaimer == 1 && hints.disclaimerVersion == std::string(gs::app::kDisclaimerVersion)) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.disclaimer = 1;
    next.hints.disclaimerVersion = std::string(gs::app::kDisclaimerVersion);
    m_file.update(next);
    emit hintsChanged();
}

QStringList AppSettings::toursSeen() const
{
    QStringList keys;
    for (const std::string& key : m_file.document().hints.tours) {
        keys.append(QString::fromStdString(key));
    }
    return keys;
}

bool AppSettings::tourSeen(const QString& key) const
{
    if (!usableTourKey(key)) {
        return false;
    }
    const std::vector<std::string>& tours = m_file.document().hints.tours;
    const std::string text = key.toStdString();
    return std::ranges::find(tours, text) != tours.end();
}

bool AppSettings::tourChapterSeen(const QString& tour, const QString& chapter) const
{
    if (!usableTourKey(tour) || chapter.isEmpty() || chapter.contains(u'/')) {
        return false;
    }
    const std::vector<std::string>& tours = m_file.document().hints.tours;
    if (std::ranges::find(tours, tour.toStdString()) != tours.end()) {
        return true;
    }
    return std::ranges::find(tours, chapterKey(tour, chapter).toStdString()) != tours.end();
}

void AppSettings::markTourChapterSeen(const QString& tour, const QString& chapter)
{
    if (!usableTourKey(tour) || chapter.isEmpty() || chapter.contains(u'/') || tourChapterSeen(tour, chapter)) {
        return;
    }
    const QString partial = chapterKey(tour, chapter);
    if (!usableTourKey(partial)) {
        return;
    }
    settings::Settings next = m_file.document();
    std::erase(next.hints.tours, tour.toStdString());
    if (next.hints.tours.size() >= settings::Hints::kMaxTours) {
        return;
    }
    next.hints.tours.push_back(partial.toStdString());
    m_file.update(next);
    emit toursChanged();
    if (tour == QString::fromLatin1(kWelcomeTourKey)) {
        emit welcomeTourChanged();
    }
}

void AppSettings::markTourChaptersSeen(const QString& tour)
{
    if (!usableTourKey(tour)) {
        return;
    }
    settings::Settings next = m_file.document();
    const QString prefix = tour + u'/';
    const qsizetype before = static_cast<qsizetype>(next.hints.tours.size());
    std::erase_if(next.hints.tours, [&prefix](const std::string& entry) {
        return QString::fromStdString(entry).startsWith(prefix);
    });
    if (std::ranges::find(next.hints.tours, tour.toStdString()) == next.hints.tours.end()) {
        if (next.hints.tours.size() >= settings::Hints::kMaxTours) {
            return;
        }
        next.hints.tours.push_back(tour.toStdString());
    } else if (static_cast<qsizetype>(next.hints.tours.size()) == before) {
        return;
    }
    m_file.update(next);
    emit toursChanged();
    if (tour == QString::fromLatin1(kWelcomeTourKey)) {
        emit welcomeTourChanged();
    }
}

void AppSettings::resetTourChapter(const QString& tour, const QString& chapter)
{
    if (!usableTourKey(tour) || chapter.isEmpty() || chapter.contains(u'/')) {
        return;
    }
    const QString partial = chapterKey(tour, chapter);
    std::vector<std::string> kept;
    for (const std::string& entry : m_file.document().hints.tours) {
        if (entry != partial.toStdString()) {
            kept.push_back(entry);
        }
    }
    if (kept.size() == m_file.document().hints.tours.size()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.tours = std::move(kept);
    m_file.update(next);
    emit toursChanged();
    if (tour == QString::fromLatin1(kWelcomeTourKey)) {
        emit welcomeTourChanged();
    }
}

void AppSettings::markTourSeen(const QString& key)
{
    if (!usableTourKey(key) || tourSeen(key)) {
        return;
    }
    settings::Settings next = m_file.document();
    if (next.hints.tours.size() >= settings::Hints::kMaxTours) {
        return;
    }
    next.hints.tours.push_back(key.toStdString());
    m_file.update(next);
    emit toursChanged();
    if (key == QString::fromLatin1(kWelcomeTourKey)) {
        emit welcomeTourChanged();
    }
}

void AppSettings::resetTour(const QString& key)
{
    if (!usableTourKey(key)) {
        return;
    }
    const std::string text = key.toStdString();
    std::vector<std::string> kept;
    for (const std::string& entry : m_file.document().hints.tours) {
        if (entry != text) {
            kept.push_back(entry);
        }
    }
    if (kept.size() == m_file.document().hints.tours.size()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.tours = std::move(kept);
    m_file.update(next);
    emit toursChanged();
}

void AppSettings::resetTours()
{
    if (m_file.document().hints.tours.empty() && m_file.document().hints.welcomeLater == 0) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.tours.clear();
    next.hints.welcomeLater = 0;
    m_file.update(next);
    emit toursChanged();
    emit welcomeTourChanged();
}

void AppSettings::setToursQuiet(bool quiet)
{
    if (quiet == m_toursQuiet) {
        return;
    }
    m_toursQuiet = quiet;
    emit toursQuietChanged();
}

void AppSettings::holdTour(QObject* tour, bool running, bool wholeApp)
{
    if (tour == nullptr) {
        return;
    }
    const bool anyBefore = !m_toursHolding.empty();
    const bool wholeBefore = !m_wholeToursHolding.empty();
    if (running) {
        if (m_toursHolding.insert(tour).second) {
            QObject::connect(tour, &QObject::destroyed, this, [this](QObject* gone) {
                const bool anyWas = !m_toursHolding.empty();
                const bool wholeWas = !m_wholeToursHolding.empty();
                m_toursHolding.erase(gone);
                m_wholeToursHolding.erase(gone);
                if (anyWas != !m_toursHolding.empty() || wholeWas != !m_wholeToursHolding.empty()) {
                    emit toursRunningChanged();
                }
            });
        }
        if (wholeApp) {
            m_wholeToursHolding.insert(tour);
        } else {
            m_wholeToursHolding.erase(tour);
        }
    } else {
        m_toursHolding.erase(tour);
        m_wholeToursHolding.erase(tour);
    }
    if (anyBefore != !m_toursHolding.empty() || wholeBefore != !m_wholeToursHolding.empty()) {
        emit toursRunningChanged();
    }
}

bool AppSettings::welcomeTourDue() const
{
    const settings::Hints& hints = m_file.document().hints;
    return !tourSeen(QString::fromLatin1(kWelcomeTourKey)) && hints.welcomeLater < settings::Hints::kMaxWelcomeLater;
}

void AppSettings::postponeWelcomeTour()
{
    if (m_file.document().hints.welcomeLater >= settings::Hints::kMaxWelcomeLater) {
        return;
    }
    settings::Settings next = m_file.document();
    ++next.hints.welcomeLater;
    m_file.update(next);
    emit welcomeTourChanged();
}

void AppSettings::resetWelcomeTour()
{
    const bool seen = tourSeen(QString::fromLatin1(kWelcomeTourKey));
    if (!seen && m_file.document().hints.welcomeLater == 0) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.welcomeLater = 0;
    std::erase(next.hints.tours, std::string(kWelcomeTourKey));
    m_file.update(next);
    emit toursChanged();
    emit welcomeTourChanged();
}

QString AppSettings::acknowledgedCrash() const
{
    return QString::fromStdString(m_file.document().hints.crashNotice);
}

void AppSettings::acknowledgeCrash(const QString& name)
{
    const std::string text = name.toStdString();
    if (text.size() > settings::Hints::kMaxCrashLength || text == m_file.document().hints.crashNotice) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.crashNotice = text;
    m_file.update(next);
    emit hintsChanged();
}

int AppSettings::launches() const
{
    return m_file.document().hints.launches;
}

void AppSettings::countLaunch()
{
    if (launches() >= settings::Hints::kMaxLaunches) {
        return;
    }
    settings::Settings next = m_file.document();
    ++next.hints.launches;
    m_file.update(next);
    emit hintsChanged();
}

int AppSettings::sponsorMilestone() const
{
    const settings::Hints& hints = m_file.document().hints;
    return sponsorMilestoneDue(hints.launches, hints.sponsorAsked);
}

void AppSettings::markSponsorAsked(int milestone)
{
    if (milestone <= m_file.document().hints.sponsorAsked || milestone > settings::Hints::kMaxLaunches) {
        return;
    }
    settings::Settings next = m_file.document();
    next.hints.sponsorAsked = milestone;
    m_file.update(next);
    emit hintsChanged();
}

QString AppSettings::lastVersion() const
{
    return QString::fromStdString(m_file.document().general.lastVersion);
}

void AppSettings::setLastVersion(const QString& version)
{
    const std::string text = version.toStdString();
    if (text.size() > settings::General::kMaxVersionLength || text == m_file.document().general.lastVersion) {
        return;
    }
    settings::Settings next = m_file.document();
    next.general.lastVersion = text;
    m_file.update(next);
}

QString AppSettings::lastUpdateCheck() const
{
    return QString::fromStdString(m_file.document().general.lastUpdateCheck);
}

void AppSettings::setLastUpdateCheck(const QString& when)
{
    const std::string text = when.toStdString();
    if (text.size() > settings::General::kMaxVersionLength || text == m_file.document().general.lastUpdateCheck) {
        return;
    }
    settings::Settings next = m_file.document();
    next.general.lastUpdateCheck = text;
    m_file.update(next);
}

void AppSettings::flush()
{
    m_file.flush();
    m_devices.flush();
}

void AppSettings::forgetConnection(const QString& address)
{
    settings::Settings next = m_file.document();
    if (next.wireless.recent.erase(address.toStdString()) == 0) {
        return;
    }
    m_file.update(next);
    emit wirelessChanged();
}

void AppSettings::rememberConnection(const QString& address)
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    settings::Settings next = m_file.document();
    settings::rememberConnection(next.wireless, address.toStdString(),
                                 std::chrono::duration_cast<std::chrono::seconds>(now).count());
    m_file.update(next);
    emit wirelessChanged();
}

void AppSettings::nameConnection(const QString& address, const QString& name)
{
    settings::Settings next = m_file.document();
    const auto found = next.wireless.recent.find(address.toStdString());
    std::string text = name.left(settings::RecentConnection::kMaxNameLength / 4).toStdString();
    if (found == next.wireless.recent.end() || found->second.name == text) {
        return;
    }
    found->second.name = std::move(text);
    m_file.update(next);
    emit wirelessChanged();
}

bool AppSettings::otherVideoExpanded() const
{
    return m_file.document().otherVideo.expanded;
}

void AppSettings::setOtherVideoExpanded(bool expanded)
{
    if (expanded == otherVideoExpanded()) {
        return;
    }
    settings::Settings next = m_file.document();
    next.otherVideo.expanded = expanded;
    m_file.update(next);
    emit otherVideoChanged();
}

void AppSettings::capture(const QString& which)
{
    const auto found = m_placed.find(which);
    if (found == m_placed.end() || found->second.window == nullptr) {
        return;
    }
    QWindow* window = found->second.window;
    const Qt::WindowStates states = window->windowStates();
    if (states & (Qt::WindowMinimized | Qt::WindowFullScreen)) {
        return;
    }
    settings::Settings next = m_file.document();
    settings::WindowPlacement& placement = which == u"assistant" ? next.assistantWindow
                                          : which == u"adbConsole" ? next.adbConsoleWindow
                                                                   : next.hubWindow;
    if (states & Qt::WindowMaximized) {
        placement.maximized = true;
    } else {
        const QRect geometry = window->geometry();
        placement = {geometry.x(), geometry.y(), geometry.width(), geometry.height(), false};
    }
    m_file.update(next);
}

}
