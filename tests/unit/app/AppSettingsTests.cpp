#include "AppSettings.h"
#include "SettingsCatalog.h"
#include "SponsorPrompt.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QMetaProperty>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>

#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using gs::app::AppSettings;
using gs::app::SettingsCatalog;
using namespace gs::app::settings;

namespace {

class TemporaryDirectory
{
public:
    TemporaryDirectory()
        : m_path(std::filesystem::temp_directory_path() /
                 ("gs-app-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                  "-" + std::to_string(s_next++)))
    {
        std::filesystem::create_directories(m_path);
    }
    ~TemporaryDirectory()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

private:
    static inline std::atomic<int> s_next = 0;
    std::filesystem::path m_path;
};

Devices savedDevices(const TemporaryDirectory& directory)
{
    const auto path = directory.path() / "devices.json";
    if (!std::filesystem::exists(path)) {
        return {};
    }
    std::ifstream in(path, std::ios::binary);
    const std::string contents{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    return load<Devices>(contents).document;
}

Settings savedSettings(const TemporaryDirectory& directory)
{
    const auto path = directory.path() / "settings.json";
    if (!std::filesystem::exists(path)) {
        return {};
    }
    std::ifstream in(path, std::ios::binary);
    const std::string contents{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    return load<Settings>(contents).document;
}

class QtScope
{
public:
    QtScope()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_application = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }
    QtScope(const QtScope&) = delete;
    QtScope& operator=(const QtScope&) = delete;

private:
    int m_argc = 1;
    std::string m_name = "gs_app_tests";
    std::array<char*, 2> m_argv{m_name.data(), nullptr};
    std::unique_ptr<QCoreApplication> m_application;
};

void writeFile(const std::filesystem::path& path, const std::string& contents)
{
    std::ofstream(path, std::ios::binary) << contents;
}

void count(AppSettings& settings, void (AppSettings::*signal)(), int& counter)
{
    QObject::connect(&settings, signal, &settings, [&counter] { ++counter; });
}

const QString kDevice = QStringLiteral("aid:ab3f31256ae3d44c");
const QString kMaxFps = QStringLiteral("video.maxFps");
const QString kBitrate = QStringLiteral("video.bitrateKbps");
const QString kTheme = QStringLiteral("appearance.theme");
const QString kStatusCapsule = QStringLiteral("display.statusCapsule");

}

TEST_CASE("a device override is written, reported once, and seen in the effective settings")
{
    const TemporaryDirectory directory;
    {
        int changed = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::devicesChanged, changed);

        CHECK(settings.setDeviceValue(kDevice, kMaxFps, 30));
        CHECK(changed == 1);
        CHECK(settings.overrides().value(kDevice).toMap().value(kMaxFps).toLongLong() == 30);
        CHECK(settings.effective(kDevice.toStdString()).video.maxFps == 30);
        CHECK(settings.effective({}).video.maxFps == Video{}.maxFps);

        CHECK(settings.setDeviceValue(kDevice, kMaxFps, 30));
        CHECK(changed == 1);

        CHECK(settings.setDeviceValue(kDevice, kBitrate, 4000));
        CHECK(changed == 2);
    }
    const Devices saved = savedDevices(directory);
    REQUIRE(saved.byId.contains(kDevice.toStdString()));
    CHECK(saved.byId.at(kDevice.toStdString()).overrides.size() == 2);
}

TEST_CASE("R10: the picture priority is a device setting that survives a reload")
{
    const TemporaryDirectory directory;
    const QString kPriority = QStringLiteral("video.priority");
    {
        int changed = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::devicesChanged, changed);

        CHECK(settings.setDeviceValue(kDevice, kPriority, QStringLiteral("quality")));
        CHECK(changed == 1);
        CHECK(settings.effective(kDevice.toStdString()).video.priority == PicturePriority::Quality);
        CHECK(settings.effective({}).video.priority == PicturePriority::Balanced);

        CHECK(settings.setDeviceValue(kDevice, kPriority, QStringLiteral("latency")));
        CHECK(changed == 2);
        CHECK(settings.effective(kDevice.toStdString()).video.priority == PicturePriority::Latency);

        CHECK_FALSE(settings.setDeviceValue(kDevice, kPriority, QStringLiteral("sharp")));
        CHECK_FALSE(settings.setDeviceValue(kDevice, kPriority, 1));
        CHECK(changed == 2);
    }
    const Devices saved = savedDevices(directory);
    REQUIRE(saved.byId.contains(kDevice.toStdString()));
    CHECK(saved.byId.at(kDevice.toStdString()).overrides.at("video.priority") == Value{std::string("latency")});
}

TEST_CASE("resetting the last override of a device with default settings removes its entry")
{
    const TemporaryDirectory directory;
    {
        AppSettings settings(directory.path());
        CHECK(settings.setDeviceValue(kDevice, kMaxFps, 30));
        CHECK(settings.setDeviceValue(kDevice, kBitrate, 4000));
    }
    REQUIRE(savedDevices(directory).byId.contains(kDevice.toStdString()));
    {
        int changed = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::devicesChanged, changed);

        settings.resetDeviceValue(kDevice, kMaxFps);
        CHECK(changed == 1);
        CHECK_FALSE(settings.overrides().value(kDevice).toMap().contains(kMaxFps));
        CHECK(settings.effective(kDevice.toStdString()).video.maxFps == Video{}.maxFps);

        settings.resetDeviceValue(kDevice, kMaxFps);
        CHECK(changed == 1);

        settings.resetDeviceValue(kDevice, kBitrate);
        CHECK(changed == 2);
        CHECK_FALSE(settings.overrides().contains(kDevice));
        CHECK(settings.device(kDevice.toStdString()) == DeviceSettings{});
    }
    CHECK_FALSE(savedDevices(directory).byId.contains(kDevice.toStdString()));
}

TEST_CASE("a device with its own connection keeps its entry without overrides")
{
    const TemporaryDirectory directory;
    {
        AppSettings settings(directory.path());
        DeviceSettings device;
        device.transport = Transport::WifiDirect;
        CHECK(settings.setDevice(kDevice.toStdString(), device));
        CHECK(settings.setDeviceValue(kDevice, kMaxFps, 30));
        settings.resetDeviceValue(kDevice, kMaxFps);
        CHECK_FALSE(settings.overrides().contains(kDevice));
    }
    const Devices saved = savedDevices(directory);
    REQUIRE(saved.byId.contains(kDevice.toStdString()));
    CHECK(saved.byId.at(kDevice.toStdString()).transport == Transport::WifiDirect);
    CHECK(saved.byId.at(kDevice.toStdString()).overrides.empty());
}

TEST_CASE("a global setting, a value out of range, or one of the wrong type is not a device override")
{
    const TemporaryDirectory directory;
    {
        int changed = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::devicesChanged, changed);

        CHECK_FALSE(settings.setDeviceValue(kDevice, kTheme, QStringLiteral("light")));
        CHECK_FALSE(settings.setDeviceValue(kDevice, kMaxFps, -1));
        CHECK_FALSE(settings.setDeviceValue(kDevice, kMaxFps, 241));
        CHECK_FALSE(settings.setDeviceValue(kDevice, kMaxFps, QStringLiteral("30")));
        CHECK_FALSE(settings.setDeviceValue(kDevice, kMaxFps, 30.5));
        CHECK_FALSE(settings.setDeviceValue(kDevice, QStringLiteral("video.unknown"), 30));
        CHECK(changed == 0);
        CHECK(settings.overrides().isEmpty());
    }
    CHECK_FALSE(savedDevices(directory).byId.contains(kDevice.toStdString()));
}

TEST_CASE("R10: device overrides that no longer apply are listed with a reason and left out of the effective settings")
{
    const TemporaryDirectory directory;
    {
        std::ofstream out(directory.path() / "devices.json", std::ios::binary);
        out << R"({"format":"gamescrcpy.devices","version":1,"devices":{"aid:ab3f31256ae3d44c":{"overrides":{)"
               R"("video.maxFps":999,"appearance.theme":"light","video.noSuch":true}}}})";
    }
    const AppSettings settings(directory.path());
    const QVariantMap invalid = settings.invalidOverrides();
    REQUIRE(invalid.contains(kDevice));
    const QVariantList listed = invalid.value(kDevice).toList();
    REQUIRE(listed.size() == 3);
    QStringList paths;
    for (const QVariant& each : listed) {
        paths.append(each.toMap().value(QStringLiteral("path")).toString());
        CHECK_FALSE(each.toMap().value(QStringLiteral("reason")).toString().isEmpty());
    }
    paths.sort();
    CHECK(paths == QStringList{kTheme, kMaxFps, QStringLiteral("video.noSuch")});

    const Settings made = settings.effective(kDevice.toStdString());
    const std::optional<Value> fps = valueOf(made, "video.maxFps");
    REQUIRE(fps.has_value());
    CHECK(*fps != Value{std::int64_t{999}});
}

TEST_CASE("an empty or overlong device identifier stores nothing and reports it")
{
    const TemporaryDirectory directory;
    const std::string overlong(Devices::kMaxIdLength + 1, 'a');
    const std::string longest(Devices::kMaxIdLength, 'b');
    {
        int changed = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::devicesChanged, changed);

        CHECK_FALSE(settings.setDeviceValue(QString(), kMaxFps, 30));
        CHECK_FALSE(settings.setDeviceValue(QString::fromStdString(overlong), kMaxFps, 30));
        DeviceSettings device;
        device.transport = Transport::WifiDirect;
        CHECK_FALSE(settings.setDevice({}, device));
        CHECK_FALSE(settings.setDevice(overlong, device));
        CHECK(changed == 0);
        CHECK(settings.overrides().isEmpty());

        CHECK(settings.setDeviceValue(QString::fromStdString(longest), kMaxFps, 30));
        CHECK(changed == 1);
    }
    const Devices saved = savedDevices(directory);
    CHECK(saved.byId.size() == 1);
    CHECK(saved.byId.contains(longest));
}

TEST_CASE("a language change is reported once and only for the language (UI-012)")
{
    const TemporaryDirectory directory;
    int language = 0;
    AppSettings settings(directory.path());
    count(settings, &AppSettings::languageChanged, language);
    CHECK(settings.language() == QStringLiteral("system"));

    CHECK(settings.setValue(QStringLiteral("general.language"), QStringLiteral("en")));
    CHECK(language == 1);
    CHECK(settings.language() == QStringLiteral("en"));
    CHECK(settings.setValue(QStringLiteral("general.language"), QStringLiteral("en")));
    CHECK(settings.setValue(kTheme, QStringLiteral("light")));
    CHECK(language == 1);
    CHECK_FALSE(settings.setValue(QStringLiteral("general.language"), QStringLiteral("fr")));
    CHECK(settings.setValue(QStringLiteral("general.language"), QStringLiteral("zh_CN")));
    CHECK(language == 2);
}

TEST_CASE("a global value is reported once, and appearance changes are reported as such")
{
    const TemporaryDirectory directory;
    int values = 0;
    int appearance = 0;
    AppSettings settings(directory.path());
    count(settings, &AppSettings::valuesChanged, values);
    count(settings, &AppSettings::appearanceChanged, appearance);

    CHECK(settings.setValue(kMaxFps, 30));
    CHECK(values == 1);
    CHECK(appearance == 0);
    CHECK(settings.values().value(kMaxFps).toLongLong() == 30);

    CHECK(settings.setValue(kMaxFps, 30));
    CHECK(values == 1);

    CHECK(settings.setValue(kTheme, QStringLiteral("light")));
    CHECK(values == 2);
    CHECK(appearance == 1);
    CHECK(settings.theme() == QStringLiteral("light"));

    CHECK(settings.setValue(kTheme, QStringLiteral("light")));
    CHECK(values == 2);
    CHECK(appearance == 1);

    CHECK_FALSE(settings.setValue(kTheme, QStringLiteral("sepia")));
    CHECK_FALSE(settings.setValue(kMaxFps, -1));
    CHECK(values == 2);
    CHECK(appearance == 1);
}

TEST_CASE("R10: an independent display set to the computer screen's shape is kept and read back")
{
    const TemporaryDirectory directory;
    const QString size = QStringLiteral("independentDisplay.size");
    {
        AppSettings settings(directory.path());
        CHECK(settings.values().value(size).toString() == QStringLiteral("same"));
        CHECK(settings.setValue(size, QStringLiteral("screen")));
        CHECK(settings.values().value(size).toString() == QStringLiteral("screen"));
        CHECK_FALSE(settings.setValue(size, QStringLiteral("monitor")));
    }
    {
        AppSettings settings(directory.path());
        CHECK(settings.values().value(size).toString() == QStringLiteral("screen"));
        CHECK(settings.setValue(size, QStringLiteral("same")));
    }
}

TEST_CASE("R10: each file dialog purpose keeps its own last folder and that is not one of the settings")
{
    const TemporaryDirectory directory;
    {
        int values = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::valuesChanged, values);
        CHECK(settings.dialogFolder(QStringLiteral("recordings")).isEmpty());
        const QUrl recordings = QUrl::fromLocalFile(QStringLiteral("D:/Recordings"));
        const QUrl profiles = QUrl::fromLocalFile(QStringLiteral("D:/Profiles"));
        settings.rememberDialogFolder(QStringLiteral("recordings"), recordings);
        settings.rememberDialogFolder(QStringLiteral("profiles"), profiles);
        CHECK(values == 0);
        CHECK(settings.dialogFolder(QStringLiteral("recordings")) == recordings);
        CHECK(settings.dialogFolder(QStringLiteral("profiles")) == profiles);
        CHECK(settings.dialogFolder(QStringLiteral("extensions")).isEmpty());
        CHECK(settings.dialogFolder(QStringLiteral("")).isEmpty());
        settings.rememberDialogFolder(QStringLiteral("recordings"), QUrl());
        CHECK(settings.dialogFolder(QStringLiteral("recordings")) == recordings);
        for (const QString& path : settings.values().keys()) {
            CHECK_FALSE(path.startsWith(QStringLiteral("folders")));
        }
    }
    {
        const AppSettings reloaded(directory.path());
        CHECK(reloaded.dialogFolder(QStringLiteral("recordings"))
              == QUrl::fromLocalFile(QStringLiteral("D:/Recordings")));
        CHECK(reloaded.dialogFolder(QStringLiteral("profiles")) == QUrl::fromLocalFile(QStringLiteral("D:/Profiles")));
        CHECK(reloaded.dialogFolder(QStringLiteral("apps")).isEmpty());
    }
}

TEST_CASE("the status capsule is automatic by default, changed for every device at once, and stays changed (UI-007)")
{
    const TemporaryDirectory directory;
    {
        int values = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::valuesChanged, values);
        CHECK(settings.values().value(kStatusCapsule).toString() == QStringLiteral("auto"));
        CHECK(settings.effective({}).display.statusCapsule == StatusCapsule::Auto);

        CHECK_FALSE(settings.setDeviceValue(kDevice, kStatusCapsule, QStringLiteral("hidden")));
        CHECK(settings.overrides().isEmpty());

        CHECK(settings.setValue(kStatusCapsule, QStringLiteral("hidden")));
        CHECK(values == 1);
        CHECK(settings.values().value(kStatusCapsule).toString() == QStringLiteral("hidden"));
        CHECK(settings.effective(kDevice.toStdString()).display.statusCapsule == StatusCapsule::Hidden);
    }
    const AppSettings reloaded(directory.path());
    CHECK(reloaded.values().value(kStatusCapsule).toString() == QStringLiteral("hidden"));
}

TEST_CASE("the mirror toolbar hint is due until marked shown, and stays shown after a restart (UI-007)")
{
    const TemporaryDirectory directory;
    {
        int values = 0;
        int hints = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::valuesChanged, values);
        count(settings, &AppSettings::hintsChanged, hints);
        CHECK_FALSE(settings.mirrorToolbarHintShown());

        settings.markMirrorToolbarHintShown();
        CHECK(settings.mirrorToolbarHintShown());
        CHECK(hints == 1);
        settings.markMirrorToolbarHintShown();
        CHECK(settings.mirrorToolbarHintShown());
        CHECK(hints == 1);
        CHECK(values == 0);
        for (const QString& path : settings.values().keys()) {
            CHECK_FALSE(path.startsWith(QStringLiteral("hints")));
        }
    }
    const AppSettings reloaded(directory.path());
    CHECK(reloaded.mirrorToolbarHintShown());
}

TEST_CASE("R10: the disclaimer is due until it is accepted, and stays accepted after a restart")
{
    const TemporaryDirectory directory;
    {
        int hints = 0;
        int values = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::hintsChanged, hints);
        count(settings, &AppSettings::valuesChanged, values);
        CHECK_FALSE(settings.disclaimerShown());

        settings.markDisclaimerShown();
        CHECK(settings.disclaimerShown());
        CHECK(hints == 1);
        settings.markDisclaimerShown();
        CHECK(hints == 1);
        CHECK(values == 0);
    }
    const AppSettings reloaded(directory.path());
    CHECK(reloaded.disclaimerShown());
}

TEST_CASE("R12: the disclaimer is due again when its text has a new version, and the accepted version is kept")
{
    const TemporaryDirectory directory;
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.disclaimerShown());
        CHECK(settings.disclaimerVersion().isEmpty());
        settings.markDisclaimerShown();
        CHECK(settings.disclaimerVersion() == QString::fromLatin1(gs::app::kDisclaimerVersion));
        settings.flush();
    }
    {
        AppSettings settings(directory.path());
        CHECK(settings.disclaimerShown());
        CHECK(settings.disclaimerVersion() == QString::fromLatin1(gs::app::kDisclaimerVersion));
    }
    Settings older;
    older.hints.disclaimer = 1;
    older.hints.disclaimerVersion = "2026-01-01";
    {
        std::ofstream out(directory.path() / "settings.json", std::ios::binary | std::ios::trunc);
        out << gs::app::settings::save(older);
    }
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.disclaimerShown());
        CHECK(settings.disclaimerVersion() == QStringLiteral("2026-01-01"));
        settings.markDisclaimerShown();
        CHECK(settings.disclaimerShown());
        CHECK(settings.disclaimerVersion() == QString::fromLatin1(gs::app::kDisclaimerVersion));
    }
}

TEST_CASE("ADR-0166: the sponsor question is due at every 10th launch, each once")
{
    using gs::app::sponsorMilestoneDue;
    CHECK(sponsorMilestoneDue(0, 0) == 0);
    CHECK(sponsorMilestoneDue(9, 0) == 0);
    CHECK(sponsorMilestoneDue(10, 0) == 10);
    CHECK(sponsorMilestoneDue(10, 10) == 0);
    CHECK(sponsorMilestoneDue(19, 10) == 0);
    CHECK(sponsorMilestoneDue(20, 10) == 20);
    CHECK(sponsorMilestoneDue(57, 10) == 50);
    CHECK(sponsorMilestoneDue(57, 50) == 0);
    CHECK(sponsorMilestoneDue(210, 200) == 210);
    CHECK(sponsorMilestoneDue(5004, 200) == 5000);
}

TEST_CASE("ADR-0109: launches are counted in settings.json, and the sponsor question comes once at each of its launches")
{
    const TemporaryDirectory directory;
    {
        int hints = 0;
        int values = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::hintsChanged, hints);
        count(settings, &AppSettings::valuesChanged, values);
        for (int launch = 1; launch <= 9; ++launch) {
            settings.countLaunch();
        }
        CHECK(settings.launches() == 9);
        CHECK(settings.sponsorMilestone() == 0);
        CHECK(hints == 9);
        CHECK(values == 0);
        for (const QString& path : settings.values().keys()) {
            CHECK_FALSE(path.startsWith(QStringLiteral("hints")));
        }
    }
    {
        AppSettings settings(directory.path());
        CHECK(settings.launches() == 9);
        settings.countLaunch();
        CHECK(settings.sponsorMilestone() == 10);
        settings.markSponsorAsked(10);
        CHECK(settings.sponsorMilestone() == 0);
    }
    AppSettings settings(directory.path());
    CHECK(settings.launches() == 10);
    CHECK(settings.sponsorMilestone() == 0);
    std::vector<int> asked{10};
    for (int launch = 11; launch <= 260; ++launch) {
        settings.countLaunch();
        if (const int milestone = settings.sponsorMilestone(); milestone != 0) {
            CHECK(milestone == launch);
            asked.push_back(milestone);
            settings.markSponsorAsked(milestone);
        }
    }
    std::vector<int> everyTenth;
    for (int launch = 10; launch <= 260; launch += 10) {
        everyTenth.push_back(launch);
    }
    CHECK(asked == everyTenth);
    settings.markSponsorAsked(50);
    CHECK(settings.sponsorMilestone() == 0);
    CHECK(settings.launches() == 260);
}

TEST_CASE("ADR-0107: the other video devices row starts folded, and its folding is remembered and is no setting")
{
    const TemporaryDirectory directory;
    {
        int changed = 0;
        int values = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::otherVideoChanged, changed);
        count(settings, &AppSettings::valuesChanged, values);
        CHECK_FALSE(settings.otherVideoExpanded());

        settings.setOtherVideoExpanded(true);
        CHECK(settings.otherVideoExpanded());
        CHECK(changed == 1);
        settings.setOtherVideoExpanded(true);
        CHECK(changed == 1);
        CHECK(values == 0);
        for (const QString& path : settings.values().keys()) {
            CHECK_FALSE(path.startsWith(QStringLiteral("otherVideo")));
        }
    }
    {
        AppSettings reloaded(directory.path());
        CHECK(reloaded.otherVideoExpanded());
        reloaded.setOtherVideoExpanded(false);
    }
    const AppSettings folded(directory.path());
    CHECK_FALSE(folded.otherVideoExpanded());
}

TEST_CASE("reduce motion and reduce transparency are on, off, or as Windows has them")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    CHECK(settings.reducedMotion() == settings.systemReducedMotion());
    CHECK(settings.reducedTransparency() == settings.systemReducedTransparency());
    CHECK(settings.setValue(QStringLiteral("appearance.reducedMotion"), QStringLiteral("on")));
    CHECK(settings.reducedMotion());
    CHECK(settings.setValue(QStringLiteral("appearance.reducedMotion"), QStringLiteral("off")));
    CHECK_FALSE(settings.reducedMotion());
    CHECK(settings.setValue(QStringLiteral("appearance.reducedTransparency"), QStringLiteral("on")));
    CHECK(settings.reducedTransparency());
    CHECK_FALSE(settings.setValue(QStringLiteral("appearance.reducedMotion"), QStringLiteral("sometimes")));
}

TEST_CASE("the settings catalog lists a device's own settings by page and follows their changes")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    SettingsCatalog catalog;
    int changes = 0;
    QObject::connect(&catalog, &SettingsCatalog::overridesChanged, &catalog, [&changes] { ++changes; });
    const QString sharpness = QStringLiteral("display.sharpness");
    REQUIRE(settings.setDeviceValue(kDevice, kMaxFps, 90));
    CHECK(catalog.pageOverrides().isEmpty());

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    CHECK(catalog.pageOverrides().value(QStringLiteral("video")).toStringList() == QStringList{kMaxFps});
    CHECK(changes == 1);

    REQUIRE(settings.setDeviceValue(kDevice, sharpness, 20));
    CHECK(catalog.pageOverrides().value(QStringLiteral("video")).toStringList() == QStringList{sharpness, kMaxFps});
    CHECK(changes == 2);

    catalog.enterGlobal();
    CHECK(catalog.pageOverrides().isEmpty());
    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    settings.resetDeviceValue(kDevice, kMaxFps);
    settings.resetDeviceValue(kDevice, sharpness);
    CHECK(catalog.pageOverrides().isEmpty());
}

TEST_CASE("R11: the settings catalog hands the page the device's values that no longer apply, under its id")
{
    const TemporaryDirectory directory;
    {
        std::ofstream out(directory.path() / "devices.json", std::ios::binary);
        out << R"({"format":"gamescrcpy.devices","version":1,"devices":{"aid:ab3f31256ae3d44c":{"overrides":{)"
               R"("video.maxFps":999}}}})";
    }
    AppSettings settings(directory.path());
    SettingsCatalog catalog;
    CHECK(catalog.invalidOverrides().isEmpty());

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    const QVariantList rows = catalog.invalidOverrides().value(kDevice).toList();
    REQUIRE(rows.size() == 1);
    CHECK(rows.front().toMap().value(QStringLiteral("path")).toString() == kMaxFps);
    CHECK_FALSE(rows.front().toMap().value(QStringLiteral("reason")).toString().isEmpty());

    settings.resetDeviceValue(kDevice, kMaxFps);
    CHECK(catalog.invalidOverrides().isEmpty());
    catalog.enterGlobal();
    CHECK(catalog.invalidOverrides().isEmpty());
}

TEST_CASE("a search finds the status capsule by its words, and not while scoped to a device (UI-007)")
{
    SettingsCatalog catalog;
    catalog.setQuery(QStringLiteral("statistics"));
    CHECK(catalog.hits().contains(kStatusCapsule));

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    CHECK_FALSE(catalog.hits().contains(kStatusCapsule));
}

TEST_CASE("the settings catalog narrows a search to per-device settings while scoped to a device")
{
    SettingsCatalog catalog;
    int opened = 0;
    QObject::connect(&catalog, &SettingsCatalog::openRequested, &catalog, [&opened] { ++opened; });

    catalog.setQuery(QStringLiteral("e"));
    const QVariantMap everything = catalog.hits();
    REQUIRE(everything.contains(kTheme));
    REQUIRE(everything.contains(kMaxFps));

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    CHECK(opened == 1);
    CHECK(catalog.scoped());
    CHECK(catalog.device() == kDevice);
    CHECK(catalog.scopeDevice() == kDevice);
    CHECK(catalog.scopeDeviceName() == QStringLiteral("Pixel 8"));

    const QVariantMap perDevice = catalog.hits();
    CHECK(perDevice.contains(kMaxFps));
    CHECK_FALSE(perDevice.contains(kTheme));
    CHECK(perDevice.size() < everything.size());
    for (const QString& path : perDevice.keys()) {
        const Entry* entry = findSetting(path.toStdString());
        REQUIRE(entry != nullptr);
        CHECK(entry->facets.scope == Scope::Device);
    }

    catalog.enterGlobal();
    CHECK_FALSE(catalog.scoped());
    CHECK(catalog.device().isEmpty());
    CHECK(catalog.scopeDevice() == kDevice);
    CHECK(catalog.hits() == everything);

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    CHECK(catalog.device() == kDevice);
    CHECK(catalog.hits() == perDevice);
    CHECK(opened == 2);
}

TEST_CASE("R11: the settings scope changes only by entering global or entering a device, and reading it is all the "
          "settings page can do")
{
    SettingsCatalog catalog;
    const QMetaObject* meta = catalog.metaObject();
    const QMetaProperty scoped = meta->property(meta->indexOfProperty("scoped"));
    REQUIRE(scoped.isValid());
    CHECK_FALSE(scoped.isWritable());

    int scopes = 0;
    int opened = 0;
    QObject::connect(&catalog, &SettingsCatalog::scopeChanged, &catalog, [&scopes] { ++scopes; });
    QObject::connect(&catalog, &SettingsCatalog::openRequested, &catalog, [&opened] { ++opened; });

    catalog.enterGlobal();
    CHECK_FALSE(catalog.scoped());
    CHECK(scopes == 0);
    CHECK(opened == 0);

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8"));
    CHECK(catalog.scoped());
    CHECK(catalog.device() == kDevice);
    CHECK(scopes == 1);
    CHECK(opened == 1);

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8 Pro"));
    CHECK(catalog.scoped());
    CHECK(catalog.scopeDeviceName() == QStringLiteral("Pixel 8 Pro"));
    CHECK(scopes == 2);
    CHECK(opened == 2);

    catalog.enterGlobal();
    CHECK_FALSE(catalog.scoped());
    CHECK(catalog.device().isEmpty());
    CHECK(catalog.scopeDevice() == kDevice);
    CHECK(scopes == 3);
    CHECK(opened == 2);

    catalog.enterDevice(kDevice, QStringLiteral("Pixel 8 Pro"));
    CHECK(catalog.scoped());
    CHECK(scopes == 4);
    CHECK(opened == 3);

    catalog.enterDevice(QString(), QString());
    CHECK_FALSE(catalog.scoped());
    CHECK(catalog.device().isEmpty());
    CHECK(scopes == 5);
    CHECK(opened == 4);
}

TEST_CASE("ADR-0112: the tour of an extension is remembered under its long key, next to the tours of GameScrcpy")
{
    const TemporaryDirectory directory;
    const QString key = QStringLiteral("ext/%1/intro").arg(QString(64, QLatin1Char('a')));
    {
        AppSettings settings(directory.path());
        for (int index = 0; index < 20; ++index) {
            settings.markTourSeen(QStringLiteral("tour-%1").arg(index));
        }
        settings.markTourSeen(key);
        CHECK(settings.tourSeen(key));
    }
    AppSettings settings(directory.path());
    CHECK(settings.tourSeen(key));
    CHECK(settings.toursSeen().size() == 21);
}

TEST_CASE("ADR-0110: each guided tour is remembered once it is finished or skipped, and the help can reset one")
{
    const TemporaryDirectory directory;
    {
        int tours = 0;
        int hints = 0;
        AppSettings settings(directory.path());
        count(settings, &AppSettings::toursChanged, tours);
        count(settings, &AppSettings::hintsChanged, hints);
        CHECK(settings.toursSeen().isEmpty());
        CHECK_FALSE(settings.tourSeen(QStringLiteral("devices")));

        settings.markTourSeen(QStringLiteral("devices"));
        CHECK(settings.tourSeen(QStringLiteral("devices")));
        CHECK_FALSE(settings.tourSeen(QStringLiteral("keymap")));
        CHECK(settings.toursSeen() == QStringList{QStringLiteral("devices")});
        CHECK(tours == 1);
        settings.markTourSeen(QStringLiteral("devices"));
        CHECK(tours == 1);

        settings.markTourSeen(QStringLiteral("mirror"));
        CHECK(settings.toursSeen() == QStringList{QStringLiteral("devices"), QStringLiteral("mirror")});
        CHECK(tours == 2);
        CHECK(hints == 0);

        settings.resetTour(QStringLiteral("devices"));
        CHECK_FALSE(settings.tourSeen(QStringLiteral("devices")));
        CHECK(settings.tourSeen(QStringLiteral("mirror")));
        CHECK(tours == 3);
        settings.resetTour(QStringLiteral("devices"));
        CHECK(tours == 3);

        CHECK_FALSE(settings.tourSeen(QString()));
        CHECK_FALSE(settings.tourSeen(QStringLiteral(" devices")));
        CHECK_FALSE(settings.tourSeen(QStringLiteral("devices ")));
        settings.markTourSeen(QString());
        settings.markTourSeen(QString(static_cast<int>(Hints::kMaxTourNameLength) + 1, QLatin1Char('x')));
        CHECK(settings.toursSeen() == QStringList{QStringLiteral("mirror")});
        CHECK(tours == 3);
        CHECK(hints == 0);
    }
    {
        AppSettings settings(directory.path());
        CHECK(settings.toursSeen() == QStringList{QStringLiteral("mirror")});
        CHECK(settings.tourSeen(QStringLiteral("mirror")));
        settings.resetTours();
        CHECK(settings.toursSeen().isEmpty());
        settings.resetTours();
        CHECK(settings.toursSeen().isEmpty());
    }
    {
        AppSettings settings(directory.path());
        CHECK(settings.toursSeen().isEmpty());
    }
}

TEST_CASE("R12: a tour remembers chapter by chapter, and the old whole-tour key still counts as every chapter seen")
{
    const TemporaryDirectory directory;
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started")));
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys")));

        settings.markTourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started"));
        CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started")));
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys")));
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Logic")));
        CHECK_FALSE(settings.tourSeen(QStringLiteral("welcome")));
        CHECK(settings.toursSeen() == QStringList{QStringLiteral("welcome/Getting started")});

        settings.markTourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys"));
        CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys")));
        CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started")));
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("More")));
        CHECK(settings.toursSeen()
              == QStringList{QStringLiteral("welcome/Getting started"), QStringLiteral("welcome/Keys")});

        settings.resetTourChapter(QStringLiteral("welcome"), QStringLiteral("Keys"));
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys")));
        CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started")));

        settings.markTourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started"));
        CHECK(settings.toursSeen() == QStringList{QStringLiteral("welcome/Getting started")});
    }
    {
        AppSettings settings(directory.path());
        CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started")));
        CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys")));
    }
}

TEST_CASE("R12: an old tour entry without a chapter counts as every chapter of that tour being seen")
{
    const TemporaryDirectory directory;
    {
        std::ofstream out(directory.path() / "settings.json", std::ios::binary | std::ios::trunc);
        out << R"({"format": "gamescrcpy.settings", "version": 1,
                   "hints": {"tours": ["welcome"]}})";
    }
    AppSettings settings(directory.path());
    CHECK(settings.tourSeen(QStringLiteral("welcome")));
    for (const QString& chapter :
         {QStringLiteral("Getting started"), QStringLiteral("Keys"), QStringLiteral("Logic"),
          QStringLiteral("More"), QStringLiteral("Done")}) {
        CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), chapter));
    }
    CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("devices"), QStringLiteral("Getting started")));
    CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QString()));
    CHECK_FALSE(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("a/b")));
    CHECK_FALSE(settings.tourChapterSeen(QString(), QStringLiteral("Keys")));
}

TEST_CASE("R12: a tour can be marked seen as a whole, and that clears the chapter entries of the same tour")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    settings.markTourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Getting started"));
    settings.markTourChapterSeen(QStringLiteral("welcome"), QStringLiteral("Keys"));
    CHECK(settings.toursSeen().size() == 2);
    settings.markTourChaptersSeen(QStringLiteral("welcome"));
    CHECK(settings.tourSeen(QStringLiteral("welcome")));
    CHECK(settings.tourChapterSeen(QStringLiteral("welcome"), QStringLiteral("More")));
    settings.markTourChaptersSeen(QStringLiteral("welcome"));
    CHECK(settings.toursSeen() == QStringList{QStringLiteral("welcome")});
}

TEST_CASE("R11: the whole-app tour comes back after two Later answers and stops asking after that")
{
    const TemporaryDirectory directory;
    {
        int due = 0;
        AppSettings settings(directory.path());
        QObject::connect(&settings, &AppSettings::welcomeTourChanged, &settings, [&due] { ++due; });
        CHECK(settings.welcomeTourDue());

        settings.postponeWelcomeTour();
        CHECK(settings.welcomeTourDue());
        CHECK_FALSE(settings.tourSeen(QStringLiteral("welcome")));
        CHECK(due == 1);

        settings.postponeWelcomeTour();
        CHECK_FALSE(settings.welcomeTourDue());
        CHECK(due == 2);

        settings.postponeWelcomeTour();
        CHECK_FALSE(settings.welcomeTourDue());
        CHECK(due == 2);
    }
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.welcomeTourDue());
    }
    {
        AppSettings settings(directory.path());
        settings.resetWelcomeTour();
        CHECK(settings.welcomeTourDue());
    }
}

TEST_CASE("R11: seeing the whole-app tour is remembered, and seeing it again is asked for on purpose")
{
    const TemporaryDirectory directory;
    {
        AppSettings settings(directory.path());
        settings.markTourSeen(QStringLiteral("welcome"));
        CHECK_FALSE(settings.welcomeTourDue());
        CHECK(settings.tourSeen(QStringLiteral("welcome")));
    }
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.welcomeTourDue());
        settings.resetWelcomeTour();
        CHECK(settings.welcomeTourDue());
        CHECK_FALSE(settings.tourSeen(QStringLiteral("welcome")));
    }
    {
        AppSettings settings(directory.path());
        settings.postponeWelcomeTour();
        settings.postponeWelcomeTour();
        CHECK_FALSE(settings.welcomeTourDue());
        settings.resetTours();
        CHECK(settings.welcomeTourDue());
    }
}

TEST_CASE("R11: a running whole-app tour is known so that page tours wait for it, and that is not saved")
{
    const TemporaryDirectory directory;
    {
        int changes = 0;
        AppSettings settings(directory.path());
        QObject::connect(&settings, &AppSettings::toursRunningChanged, &settings, [&changes] { ++changes; });
        QObject page;
        QObject whole;
        CHECK_FALSE(settings.toursRunning());
        CHECK_FALSE(settings.wholeTourRunning());
        settings.holdTour(&page, true);
        CHECK(settings.toursRunning());
        CHECK_FALSE(settings.wholeTourRunning());
        CHECK(changes == 1);
        settings.holdTour(&whole, true, true);
        CHECK(settings.wholeTourRunning());
        CHECK(changes == 2);
        settings.holdTour(&whole, true, true);
        CHECK(changes == 2);
        settings.holdTour(&whole, false, true);
        CHECK_FALSE(settings.wholeTourRunning());
        CHECK(settings.toursRunning());
        CHECK(changes == 3);
        settings.holdTour(&page, false);
        CHECK_FALSE(settings.toursRunning());
        CHECK(changes == 4);
    }
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.toursRunning());
        CHECK_FALSE(settings.wholeTourRunning());
    }
}

TEST_CASE("ADR-0110: tours keep quiet while the setup guide or a dialog is open, and that is not saved")
{
    const TemporaryDirectory directory;
    {
        int quietChanges = 0;
        AppSettings settings(directory.path());
        QObject::connect(&settings, &AppSettings::toursQuietChanged, &settings, [&quietChanges] { ++quietChanges; });
        CHECK_FALSE(settings.toursQuiet());
        settings.setToursQuiet(true);
        CHECK(settings.toursQuiet());
        CHECK(quietChanges == 1);
        settings.setToursQuiet(true);
        CHECK(quietChanges == 1);
    }
    {
        AppSettings settings(directory.path());
        CHECK_FALSE(settings.toursQuiet());
    }
}

TEST_CASE("R10: the reason a settings file is not saved reaches the window, and trying again saves the changes")
{
    const QtScope qt;
    const TemporaryDirectory directory;
    writeFile(directory.path() / "settings.json", R"({"format": "gamescrcpy.settings", "version": 2})");
    AppSettings settings(directory.path());
    QCoreApplication::processEvents();
    CHECK(settings.saveProblem() == QStringLiteral("the file comes from a newer GameScrcpy"));
    int told = 0;
    count(settings, &AppSettings::saveProblemChanged, told);
    settings.setTheme(QStringLiteral("light"));
    settings.flush();
    CHECK(settings.saveProblem() == QStringLiteral("the file comes from a newer GameScrcpy"));
    CHECK(told == 0);
    std::error_code ignored;
    std::filesystem::remove(directory.path() / "settings.json", ignored);
    settings.retrySave();
    settings.flush();
    QCoreApplication::processEvents();
    CHECK(settings.saveProblem().isEmpty());
    CHECK(told == 1);
    CHECK(savedSettings(directory).appearance.theme == ThemeMode::Light);
}

TEST_CASE("R10: every setting is readable with its default, so the pages do not repeat the defaults")
{
    const TemporaryDirectory directory;
    const AppSettings settings(directory.path());
    const QVariantMap values = settings.values();
    for (const Entry& entry : catalog()) {
        INFO(entry.path);
        REQUIRE(values.contains(QString::fromStdString(entry.path)));
    }
    CHECK(values.value(kStatusCapsule).toString() == QStringLiteral("auto"));
    CHECK(values.value(QStringLiteral("display.toolbar")).toString() == QStringLiteral("pinned"));
    CHECK(values.value(QStringLiteral("display.cameraGlow")).toBool());
    CHECK(values.value(QStringLiteral("keymap.hintOpacity")).toInt() == 70);
}

TEST_CASE("R11: two settings written together either both change or neither does")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    CHECK(settings.setValues({{QStringLiteral("touch.method"), QStringLiteral("uhid")},
                             {QStringLiteral("touch.extension"), QString()}}));
    CHECK(settings.values().value(QStringLiteral("touch.method")).toString() == QStringLiteral("uhid"));
    CHECK(settings.values().value(QStringLiteral("touch.extension")).toString().isEmpty());

    const QVariantMap before = settings.values();
    CHECK_FALSE(settings.setValues({{QStringLiteral("touch.method"), QStringLiteral("aoa")},
                                    {QStringLiteral("no.such.setting"), 1}}));
    CHECK(settings.values() == before);

    CHECK(settings.setDeviceValues(QStringLiteral("aid:1"), {{QStringLiteral("touch.method"), QStringLiteral("aoa")},
                                                             {QStringLiteral("touch.extension"), QString()}}));
    const QVariantMap own = settings.overrides().value(QStringLiteral("aid:1")).toMap();
    CHECK(own.value(QStringLiteral("touch.method")).toString() == QStringLiteral("aoa"));

    const QVariantMap overrides = settings.overrides();
    CHECK_FALSE(settings.setDeviceValues(QStringLiteral("aid:1"), {{QStringLiteral("touch.method"),
                                                                   QStringLiteral("uhid")},
                                                                  {QStringLiteral("no.such.setting"), 1}}));
    CHECK(settings.overrides() == overrides);
}

TEST_CASE("R12: the phone connected last is remembered by its Android identity, not by the adb serial")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    CHECK(settings.lastPhone().isEmpty());
    CHECK_FALSE(settings.autoConnectLast());

    settings.setLastPhone(QStringLiteral("R58M123ABC"));
    CHECK(settings.lastPhone() == QStringLiteral("R58M123ABC"));
    settings.flush();
    CHECK(savedSettings(directory).connections.lastPhone == "R58M123ABC");

    settings.setLastPhone(QString());
    CHECK(settings.lastPhone().isEmpty());

    settings.setLastPhone(QString(300, QLatin1Char('a')));
    CHECK(settings.lastPhone().isEmpty());

    CHECK(settings.setValue(QStringLiteral("connections.autoConnectLast"), true));
    CHECK(settings.autoConnectLast());
    settings.flush();
    CHECK(savedSettings(directory).connections.autoConnectLast);
}

TEST_CASE("R12: the connection method is read back and saved like every other setting")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    CHECK(settings.values().value(QStringLiteral("connections.method")).toString() == QStringLiteral("auto"));
    CHECK(settings.values().value(QStringLiteral("capture.operations")).toBool());

    CHECK(settings.setValue(QStringLiteral("connections.method"), QStringLiteral("wifiDirect")));
    CHECK(settings.setValue(QStringLiteral("capture.operations"), false));
    settings.flush();
    const Settings written = savedSettings(directory);
    CHECK(written.connections.method == ConnectionMethod::WifiDirect);
    CHECK_FALSE(written.capture.operations);

    CHECK_FALSE(settings.setValue(QStringLiteral("connections.method"), QStringLiteral("default")));
    CHECK(settings.values().value(QStringLiteral("connections.method")).toString() == QStringLiteral("wifiDirect"));
}

namespace {

class FakeStartup
{
public:
    gs::platform::AutostartValue value = gs::platform::AutostartValue::Missing;
    gs::platform::StartupApproved approved = gs::platform::StartupApproved::Allowed;
    std::wstring stored;
    QString program = QStringLiteral("D:\\Tools\\GameScrcpy\\GameScrcpy.exe");
    bool writesFail = false;
    bool removesFail = false;
    int writes = 0;
    int removals = 0;

    gs::app::AutostartAccess access()
    {
        return {
            .program = [this] { return program; },
            .read =
                [this](std::wstring& command) {
                    command = stored;
                    return value;
                },
            .approved = [this] { return approved; },
            .write =
                [this](const std::wstring& command) {
                    ++writes;
                    if (writesFail) {
                        return false;
                    }
                    stored = command;
                    value = gs::platform::AutostartValue::Present;
                    return true;
                },
            .remove =
                [this] {
                    ++removals;
                    if (removesFail) {
                        return false;
                    }
                    stored.clear();
                    value = gs::platform::AutostartValue::Missing;
                    return true;
                },
        };
    }
};

}

TEST_CASE("R12: a fresh data folder starts without touching the Windows startup entry")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    startup.value = gs::platform::AutostartValue::Present;
    startup.stored = L"\"D:\\Older\\GameScrcpy.exe\" --start-hidden";
    settings.useAutostart(startup.access());

    settings.startAutostart();
    CHECK(startup.writes == 0);
    CHECK(startup.removals == 0);
    CHECK(startup.stored == L"\"D:\\Older\\GameScrcpy.exe\" --start-hidden");
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("anotherProgram"));
    CHECK(settings.autostartState().value(QStringLiteral("windows")).toString() == QStringLiteral("allowed"));

    startup.value = gs::platform::AutostartValue::Missing;
    startup.stored.clear();
    settings.followAutostart();
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("missing"));
    CHECK(startup.writes == 0);
}

TEST_CASE("R12: another copy's startup entry is left alone both at startup and when the switch is turned off")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    startup.value = gs::platform::AutostartValue::Present;
    startup.stored = L"\"C:\\Elsewhere\\GameScrcpy.exe\" --start-hidden";
    settings.useAutostart(startup.access());

    settings.startAutostart();
    CHECK(startup.writes == 0);
    CHECK(startup.removals == 0);
    CHECK(startup.stored == L"\"C:\\Elsewhere\\GameScrcpy.exe\" --start-hidden");
    const QVariantMap state = settings.autostartState();
    CHECK(state.value(QStringLiteral("entry")).toString() == QStringLiteral("anotherProgram"));
    CHECK(state.value(QStringLiteral("program")).toString() == QStringLiteral("C:\\Elsewhere\\GameScrcpy.exe"));

    CHECK(settings.setStartAtLogon(false));
    CHECK(startup.removals == 0);
    CHECK(startup.stored == L"\"C:\\Elsewhere\\GameScrcpy.exe\" --start-hidden");

    startup.value = gs::platform::AutostartValue::Unreadable;
    startup.stored.clear();
    settings.startAutostart();
    CHECK(startup.writes == 0);
    CHECK(startup.removals == 0);
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("unreadable"));
    CHECK_FALSE(settings.setStartAtLogon(false));
    CHECK_FALSE(settings.setStartAtLogon(true));
    CHECK(startup.removals == 0);
    CHECK(startup.writes == 0);
}

TEST_CASE("R12: the startup entry follows this program to its new folder, and only then")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    settings.useAutostart(startup.access());

    CHECK(settings.setStartAtLogon(true));
    CHECK(startup.writes == 1);
    CHECK(startup.stored == L"\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden");
    settings.flush();
    CHECK(savedSettings(directory).tray.autostartCommand ==
          "\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden");
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("thisProgram"));

    startup.program = QStringLiteral("E:\\Portable\\GameScrcpy.exe");
    settings.startAutostart();
    CHECK(startup.writes == 2);
    CHECK(startup.stored == L"\"E:\\Portable\\GameScrcpy.exe\" --start-hidden");
    settings.flush();
    CHECK(savedSettings(directory).tray.autostartCommand == "\"E:\\Portable\\GameScrcpy.exe\" --start-hidden");

    settings.startAutostart();
    CHECK(startup.writes == 2);
}

TEST_CASE("R12: turning the switch on writes the command and records it, and turning it off takes it back")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    settings.useAutostart(startup.access());

    CHECK(settings.setStartAtLogon(true));
    CHECK(startup.value == gs::platform::AutostartValue::Present);
    CHECK(startup.writes == 1);
    settings.flush();
    CHECK_FALSE(savedSettings(directory).tray.autostartCommand.empty());

    CHECK(settings.setStartAtLogon(true));
    CHECK(startup.writes == 1);

    CHECK(settings.setStartAtLogon(false));
    CHECK(startup.removals == 1);
    CHECK(startup.value == gs::platform::AutostartValue::Missing);
    settings.flush();
    CHECK(savedSettings(directory).tray.autostartCommand.empty());
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("missing"));
}

TEST_CASE("R12: turning the switch on over this program's own entry records it, so the entry follows a later move")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    startup.value = gs::platform::AutostartValue::Present;
    startup.stored = L"\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden";
    settings.useAutostart(startup.access());

    CHECK(settings.setStartAtLogon(true));
    CHECK(startup.writes == 0);
    settings.flush();
    CHECK(savedSettings(directory).tray.autostartCommand ==
          "\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden");

    startup.program = QStringLiteral("E:\\Portable\\GameScrcpy.exe");
    settings.startAutostart();
    CHECK(startup.writes == 1);
    CHECK(startup.stored == L"\"E:\\Portable\\GameScrcpy.exe\" --start-hidden");
}

TEST_CASE("R12: a startup entry that cannot be written or taken away says so and keeps no record")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    settings.useAutostart(startup.access());

    startup.writesFail = true;
    CHECK_FALSE(settings.setStartAtLogon(true));
    CHECK(startup.writes == 1);
    settings.flush();
    CHECK(savedSettings(directory).tray.autostartCommand.empty());
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("missing"));

    startup.writesFail = false;
    CHECK(settings.setStartAtLogon(true));
    startup.removesFail = true;
    CHECK_FALSE(settings.setStartAtLogon(false));
    CHECK(startup.removals == 1);
    settings.flush();
    CHECK_FALSE(savedSettings(directory).tray.autostartCommand.empty());
    CHECK(settings.autostartState().value(QStringLiteral("entry")).toString() == QStringLiteral("thisProgram"));
}

TEST_CASE("R12: the startup state carries what Windows' own startup switch says about it")
{
    const TemporaryDirectory directory;
    AppSettings settings(directory.path());
    FakeStartup startup;
    startup.value = gs::platform::AutostartValue::Present;
    startup.stored = L"\"D:\\Tools\\GameScrcpy\\GameScrcpy.exe\" --start-hidden";
    settings.useAutostart(startup.access());

    settings.followAutostart();
    CHECK(settings.autostartState().value(QStringLiteral("windows")).toString() == QStringLiteral("allowed"));

    startup.approved = gs::platform::StartupApproved::Disabled;
    settings.followAutostart();
    CHECK(settings.autostartState().value(QStringLiteral("windows")).toString() == QStringLiteral("disabled"));

    startup.approved = gs::platform::StartupApproved::Unknown;
    settings.followAutostart();
    CHECK(settings.autostartState().value(QStringLiteral("windows")).toString() == QStringLiteral("unknown"));
}

TEST_CASE("R12: a settings file from a newer GameScrcpy keeps the startup record of this data folder")
{
    const TemporaryDirectory directory;
    writeFile(directory.path() / "settings.json", R"({"format": "gamescrcpy.settings", "version": 2})");
    AppSettings settings(directory.path());
    FakeStartup startup;
    startup.value = gs::platform::AutostartValue::Present;
    startup.stored = L"\"C:\\Elsewhere\\GameScrcpy.exe\" --start-hidden";
    settings.useAutostart(startup.access());
    settings.startAutostart();
    CHECK(startup.writes == 0);
    CHECK(startup.removals == 0);
}
