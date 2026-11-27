#include "AppSettings.h"
#include "SettingsPerDevice.h"

#include "unit/ext/TestFiles.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using gs::app::AppSettings;
using gs::app::DeviceSettingFacts;
using gs::app::DeviceSettingRows;
using gs::app::fittedVideoSize;
using gs::app::mirrorVideoSize;
using gs::app::overrideIndex;
using gs::app::toolbarPinsItself;
using gs::app::toolbarShowsOnHover;
using namespace gs::ext::test;
namespace fs = std::filesystem;

namespace {

struct Fixture {
    Scratch scratch;
    fs::path data = scratch / "data";
};

const QString kPhone = QStringLiteral("aid:1");

QVariantMap rowOf(const DeviceSettingRows& rows, std::string_view path)
{
    const QString wanted = QString::fromStdString(std::string(path));
    for (int row = 0; row < rows.rowCount(); ++row) {
        const QModelIndex index = rows.index(row, 0);
        if (rows.data(index, DeviceSettingRows::PathRole).toString() == wanted) {
            return QVariantMap{{QStringLiteral("title"), rows.data(index, DeviceSettingRows::TitleRole)},
                               {QStringLiteral("kind"), rows.data(index, DeviceSettingRows::KindRole)},
                               {QStringLiteral("choices"), rows.data(index, DeviceSettingRows::ChoicesRole)},
                               {QStringLiteral("global"), rows.data(index, DeviceSettingRows::GlobalValueRole)},
                               {QStringLiteral("value"), rows.data(index, DeviceSettingRows::ValueRole)},
                               {QStringLiteral("own"), rows.data(index, DeviceSettingRows::OwnRole)}};
        }
    }
    return {};
}

}

TEST_CASE("R12: the size the phone sends is the picture limited on its long side and aligned to eight")
{
    CHECK(fittedVideoSize(QSize(2400, 1080), 1920) == QSize(1920, 864));
    CHECK(fittedVideoSize(QSize(1080, 2400), 1920) == QSize(864, 1920));
    CHECK(fittedVideoSize(QSize(1080, 2400), 0) == QSize(1080, 2400));
    CHECK(fittedVideoSize(QSize(1080, 2340), 0) == QSize(1080, 2344));
    CHECK(fittedVideoSize(QSize(2400, 1080), 2400) == QSize(2400, 1080));
    CHECK(fittedVideoSize(QSize(), 1920).isEmpty());
}

TEST_CASE("R12: a cropped picture is sent at its own size, turned with the phone")
{
    gs::app::settings::Video video;
    video.maxSize = 1920;
    CHECK(mirrorVideoSize(QSize(1080, 2400), 0, video) == QSize(864, 1920));
    CHECK(mirrorVideoSize(QSize(2400, 1080), 0, video) == QSize(1920, 864));

    video.cropX = 0;
    video.cropY = 0;
    video.cropWidth = 1080;
    video.cropHeight = 1600;
    CHECK(mirrorVideoSize(QSize(1080, 2400), 0, video) == QSize(1080, 1600));
    CHECK(mirrorVideoSize(QSize(1080, 2400), 1, video) == QSize(1600, 1080));

    video.maxSize = 800;
    CHECK(mirrorVideoSize(QSize(1080, 2400), 0, video) == QSize(544, 800));

    video.maxSize = 0;
    video.cropWidth = 0;
    video.cropHeight = 0;
    CHECK(mirrorVideoSize(QSize(1080, 2400), 0, video) == QSize(1080, 2400));
    CHECK(mirrorVideoSize(QSize(), 0, video).isEmpty());
}

TEST_CASE("R12: the shortcut-only toolbar mode neither pins nor answers to the pointer")
{
    CHECK(toolbarPinsItself(gs::app::settings::ToolbarMode::Pinned));
    CHECK_FALSE(toolbarPinsItself(gs::app::settings::ToolbarMode::Dwell));
    CHECK_FALSE(toolbarPinsItself(gs::app::settings::ToolbarMode::Shortcut));
    CHECK(toolbarShowsOnHover(gs::app::settings::ToolbarMode::Pinned));
    CHECK(toolbarShowsOnHover(gs::app::settings::ToolbarMode::Dwell));
    CHECK_FALSE(toolbarShowsOnHover(gs::app::settings::ToolbarMode::Shortcut));
}

TEST_CASE("R12: the overrides say which phones set a key on their own, with the name of each")
{
    gs::app::settings::DeviceMap devices;
    gs::app::settings::DeviceSettings first;
    REQUIRE(gs::app::settings::setOverride(first, "video.maxSize", gs::app::settings::Value(std::int64_t{1920})));
    gs::app::settings::DeviceSettings second;
    REQUIRE(gs::app::settings::setOverride(second, "display.screenOffWhileMirroring",
                                           gs::app::settings::Value(true)));
    devices.emplace("aid:1", first);
    devices.emplace("aid:2", second);

    const QVariantMap index = overrideIndex(devices, [](const std::string& id) {
        return id == "aid:2" ? QStringLiteral("Galaxy S24") : QString();
    });
    REQUIRE(index.contains(QStringLiteral("video.maxSize")));
    const QVariantList sizes = index.value(QStringLiteral("video.maxSize")).toList();
    REQUIRE(sizes.size() == 1);
    CHECK(sizes.constFirst().toMap().value(QStringLiteral("deviceId")).toString() == QStringLiteral("aid:1"));
    CHECK(sizes.constFirst().toMap().value(QStringLiteral("name")).toString() == QStringLiteral("aid:1"));
    CHECK(sizes.constFirst().toMap().value(QStringLiteral("value")).toInt() == 1920);

    REQUIRE(index.contains(QStringLiteral("display.screenOffWhileMirroring")));
    const QVariantList off = index.value(QStringLiteral("display.screenOffWhileMirroring")).toList();
    REQUIRE(off.size() == 1);
    CHECK(off.constFirst().toMap().value(QStringLiteral("name")).toString() == QStringLiteral("Galaxy S24"));
    CHECK(off.constFirst().toMap().value(QStringLiteral("value")).toBool());

    REQUIRE(index.contains(QStringLiteral("video.codec")));
    CHECK(index.value(QStringLiteral("video.codec")).toList().isEmpty());
    CHECK_FALSE(index.contains(QStringLiteral("appearance.theme")));
}

TEST_CASE("R12: this phone's settings say for each key whether it follows the global or stands on its own")
{
    const Fixture fixture;
    AppSettings settings(fixture.data);
    REQUIRE(settings.setValue(QStringLiteral("video.maxSize"), 1080));
    REQUIRE(settings.setDeviceValue(kPhone, QStringLiteral("video.maxSize"), 1920));

    DeviceSettingRows rows(settings, kPhone);
    CHECK(rows.deviceId() == kPhone);
    CHECK(rows.ownCount() == 1);
    CHECK(rows.rowCount() > 0);

    const QVariantMap size = rowOf(rows, "video.maxSize");
    REQUIRE_FALSE(size.isEmpty());
    CHECK(size.value(QStringLiteral("own")).toBool());
    CHECK(size.value(QStringLiteral("value")).toInt() == 1920);
    CHECK(size.value(QStringLiteral("global")).toInt() == 1080);
    CHECK(size.value(QStringLiteral("kind")).toString() == QStringLiteral("integer"));
    CHECK_FALSE(size.value(QStringLiteral("title")).toString().isEmpty());

    const QVariantMap screenOff = rowOf(rows, "display.screenOffWhileMirroring");
    REQUIRE_FALSE(screenOff.isEmpty());
    CHECK_FALSE(screenOff.value(QStringLiteral("own")).toBool());
    CHECK_FALSE(screenOff.value(QStringLiteral("value")).toBool());
    CHECK(screenOff.value(QStringLiteral("kind")).toString() == QStringLiteral("boolean"));

    const QVariantMap codec = rowOf(rows, "video.codec");
    REQUIRE_FALSE(codec.isEmpty());
    CHECK(codec.value(QStringLiteral("choices")).toStringList() ==
          QStringList{QStringLiteral("h264"), QStringLiteral("h265"), QStringLiteral("av1")});

    CHECK(rowOf(rows, "appearance.theme").isEmpty());
    CHECK(rowOf(rows, "display.toolbar").isEmpty());
    CHECK(rowOf(rows, "general.language").isEmpty());
}

TEST_CASE("R12: one key can go back to the global value, and the old value comes back with the answer")
{
    const Fixture fixture;
    AppSettings settings(fixture.data);
    REQUIRE(settings.setDeviceValue(kPhone, QStringLiteral("video.maxSize"), 1920));
    DeviceSettingRows rows(settings, kPhone);
    REQUIRE(rows.ownCount() == 1);

    const QVariantMap undone = rows.resetToGlobal(QStringLiteral("video.maxSize"));
    CHECK(undone.value(QStringLiteral("path")).toString() == QStringLiteral("video.maxSize"));
    CHECK(undone.value(QStringLiteral("old")).toInt() == 1920);
    CHECK(rows.ownCount() == 0);
    CHECK_FALSE(rowOf(rows, "video.maxSize").value(QStringLiteral("own")).toBool());
    CHECK(settings.device(kPhone.toStdString()).overrides.empty());

    CHECK(rows.resetToGlobal(QStringLiteral("video.maxSize")).isEmpty());
    CHECK(rows.resetToGlobal(QStringLiteral("appearance.theme")).isEmpty());
}

TEST_CASE("R12: all of a phone's own values go back to the global at once, and the snapshot puts them back")
{
    const Fixture fixture;
    AppSettings settings(fixture.data);
    REQUIRE(settings.setDeviceValue(kPhone, QStringLiteral("video.maxSize"), 1920));
    REQUIRE(settings.setDeviceValue(kPhone, QStringLiteral("display.screenOffWhileMirroring"), true));
    DeviceSettingRows rows(settings, kPhone);
    REQUIRE(rows.ownCount() == 2);

    const QVariantMap snapshot = rows.resetAllToGlobal();
    CHECK(snapshot.size() == 2);
    CHECK(snapshot.value(QStringLiteral("video.maxSize")).toInt() == 1920);
    CHECK(snapshot.value(QStringLiteral("display.screenOffWhileMirroring")).toBool());
    CHECK(rows.ownCount() == 0);
    CHECK_FALSE(rowOf(rows, "display.screenOffWhileMirroring").value(QStringLiteral("value")).toBool());

    REQUIRE(rows.restoreAll(snapshot));
    CHECK(rows.ownCount() == 2);
    CHECK(rowOf(rows, "video.maxSize").value(QStringLiteral("value")).toInt() == 1920);
    CHECK(rowOf(rows, "display.screenOffWhileMirroring").value(QStringLiteral("value")).toBool());
}

TEST_CASE("R12: the settings of a phone are reported again when they change")
{
    const Fixture fixture;
    AppSettings settings(fixture.data);
    DeviceSettingRows rows(settings, kPhone);
    int changed = 0;
    QObject::connect(&rows, &DeviceSettingRows::changed, &rows, [&changed] { ++changed; });

    REQUIRE(settings.setDeviceValue(kPhone, QStringLiteral("video.maxSize"), 1440));
    CHECK(changed >= 1);
    CHECK(rows.ownCount() == 1);

    const int after = changed;
    REQUIRE(settings.setValue(QStringLiteral("video.maxSize"), 1080));
    CHECK(changed > after);
    CHECK(rowOf(rows, "video.maxSize").value(QStringLiteral("global")).toInt() == 1080);
}

TEST_CASE("R12: the live facts of a phone are given only while it is connected, and change quietly")
{
    DeviceSettingFacts facts(QStringLiteral("aid:1"));
    CHECK(facts.deviceId() == QStringLiteral("aid:1"));
    CHECK_FALSE(facts.connected());
    CHECK(facts.screenWidth() == 0);
    CHECK(facts.videoWidth() == 0);
    CHECK(facts.refreshHz() == 0.0);
    CHECK(facts.codecs().isEmpty());

    int changed = 0;
    QObject::connect(&facts, &DeviceSettingFacts::changed, &facts, [&changed] { ++changed; });
    DeviceSettingFacts::Values values;
    values.connected = true;
    values.screen = QSize(2400, 1080);
    values.video = QSize(1920, 864);
    values.refreshHz = 120.0;
    values.codecs = {QStringLiteral("H.264"), QStringLiteral("H.265"), QStringLiteral("AV1")};
    facts.setValues(values);
    CHECK(changed == 1);
    CHECK(facts.connected());
    CHECK(facts.screenWidth() == 2400);
    CHECK(facts.screenHeight() == 1080);
    CHECK(facts.videoWidth() == 1920);
    CHECK(facts.videoHeight() == 864);
    CHECK(facts.refreshHz() == 120.0);
    CHECK(facts.codecs().size() == 3);

    facts.setValues(values);
    CHECK(changed == 1);

    facts.setValues(DeviceSettingFacts::Values{});
    CHECK(changed == 2);
    CHECK_FALSE(facts.connected());
    CHECK(facts.codecs().isEmpty());
    CHECK(facts.factFor(QStringLiteral("video.maxSize")).isEmpty());

    facts.setDeviceId(QStringLiteral("aid:2"));
    CHECK(facts.deviceId() == QStringLiteral("aid:2"));
}

TEST_CASE("R12: the live facts say what the phone sends, how fast it runs and which codecs it offers")
{
    DeviceSettingFacts facts(QStringLiteral("aid:1"));
    CHECK(facts.factFor(QStringLiteral("video.maxSize")).isEmpty());
    CHECK(facts.factFor(QStringLiteral("video.maxFps")).isEmpty());
    CHECK(facts.factFor(QStringLiteral("video.codec")).isEmpty());

    DeviceSettingFacts::Values values;
    values.connected = true;
    values.screen = QSize(2400, 1080);
    values.video = QSize(1920, 864);
    values.refreshHz = 120.0;
    values.codecs = {QStringLiteral("H.264"), QStringLiteral("H.265"), QStringLiteral("AV1")};
    facts.setValues(values);

    CHECK(facts.factFor(QStringLiteral("video.maxSize")) == QStringLiteral("Phone 2400 × 1080 → sends 1920 × 864"));
    CHECK(facts.factFor(QStringLiteral("video.maxFps")) == QStringLiteral("Now 120 Hz"));
    CHECK(facts.factFor(QStringLiteral("video.codec")) == QStringLiteral("Supports H.264 · H.265 · AV1"));
    CHECK(facts.factFor(QStringLiteral("display.sharpness")).isEmpty());
}

TEST_CASE("R12: a phone that is connected but has no picture gives no live facts")
{
    DeviceSettingFacts facts(QStringLiteral("aid:1"));
    DeviceSettingFacts::Values values;
    values.connected = true;
    values.refreshHz = 60.0;
    facts.setValues(values);
    CHECK(facts.factFor(QStringLiteral("video.maxSize")).isEmpty());
    CHECK(facts.factFor(QStringLiteral("video.maxFps")) == QStringLiteral("Now 60 Hz"));
    CHECK(facts.factFor(QStringLiteral("video.codec")).isEmpty());
}

TEST_CASE("R12: the sound places a phone offers follow its Android version and whether it can send sound")
{
    const QString phone = QStringLiteral("Pixel 8 Pro");
    const auto placeOf = [](const std::vector<gs::app::SoundPlace>& places, const QString& id) {
        const auto found = std::ranges::find(places, id, &gs::app::SoundPlace::id);
        return found == places.end() ? gs::app::SoundPlace{} : *found;
    };

    const std::vector<gs::app::SoundPlace> old =
        gs::app::soundPlaces(10, gs::app::SoundCapture::Available, phone);
    CHECK_FALSE(placeOf(old, QStringLiteral("computer")).available);
    CHECK_FALSE(placeOf(old, QStringLiteral("both")).available);
    CHECK(placeOf(old, QStringLiteral("phone")).available);
    CHECK(placeOf(old, QStringLiteral("both")).reason.contains(QStringLiteral("13")));
    CHECK(placeOf(old, QStringLiteral("both")).reason.startsWith(phone));

    const std::vector<gs::app::SoundPlace> eleven =
        gs::app::soundPlaces(11, gs::app::SoundCapture::Available, phone);
    CHECK(placeOf(eleven, QStringLiteral("computer")).available);
    CHECK_FALSE(placeOf(eleven, QStringLiteral("both")).available);
    CHECK(placeOf(eleven, QStringLiteral("both")).reason.contains(QStringLiteral("13")));

    const std::vector<gs::app::SoundPlace> thirteen =
        gs::app::soundPlaces(13, gs::app::SoundCapture::Available, phone);
    CHECK(placeOf(thirteen, QStringLiteral("computer")).available);
    CHECK(placeOf(thirteen, QStringLiteral("both")).available);
    CHECK(placeOf(thirteen, QStringLiteral("both")).reason.isEmpty());

    const std::vector<gs::app::SoundPlace> unknown =
        gs::app::soundPlaces(0, gs::app::SoundCapture::Unknown, phone);
    CHECK_FALSE(placeOf(unknown, QStringLiteral("computer")).available);
    CHECK_FALSE(placeOf(unknown, QStringLiteral("both")).available);
    CHECK_FALSE(placeOf(unknown, QStringLiteral("both")).reason.isEmpty());
    CHECK(placeOf(unknown, QStringLiteral("phone")).available);

    const std::vector<gs::app::SoundPlace> unscoped =
        gs::app::soundPlaces(0, gs::app::SoundCapture::Available, phone);
    CHECK(placeOf(unscoped, QStringLiteral("computer")).available);
    CHECK(placeOf(unscoped, QStringLiteral("both")).available);

    const std::vector<gs::app::SoundPlace> refused =
        gs::app::soundPlaces(14, gs::app::SoundCapture::UnsupportedAndroid, phone);
    CHECK_FALSE(placeOf(refused, QStringLiteral("computer")).available);
    CHECK_FALSE(placeOf(refused, QStringLiteral("both")).available);
    CHECK(placeOf(refused, QStringLiteral("computer")).reason ==
          QCoreApplication::translate("FailureAdvice", "No sound from this phone"));
    CHECK(placeOf(refused, QStringLiteral("both")).reason ==
          QCoreApplication::translate("FailureAdvice", "No sound from this phone"));
    CHECK(placeOf(refused, QStringLiteral("phone")).available);

    const std::vector<gs::app::SoundPlace> failed =
        gs::app::soundPlaces(14, gs::app::SoundCapture::Failed, phone);
    CHECK_FALSE(placeOf(failed, QStringLiteral("both")).available);
    CHECK(placeOf(failed, QStringLiteral("both")).reason ==
          QCoreApplication::translate("FailureAdvice", "The phone's sound cannot be captured"));

    const std::vector<gs::app::SoundPlace> refusedEleven =
        gs::app::soundPlaces(11, gs::app::SoundCapture::UnsupportedAndroid, phone);
    CHECK_FALSE(placeOf(refusedEleven, QStringLiteral("both")).available);
    CHECK(placeOf(refusedEleven, QStringLiteral("both")).reason.startsWith(phone));
    CHECK(placeOf(refusedEleven, QStringLiteral("both")).reason.contains(QStringLiteral("13")));

    const QVariantList listed = gs::app::soundPlaceList(12, gs::app::SoundCapture::Available, phone);
    REQUIRE(listed.size() == 3);
    CHECK(listed.at(0).toMap().value(QStringLiteral("enabled")).toBool());
    CHECK_FALSE(listed.at(1).toMap().value(QStringLiteral("enabled")).toBool());
    CHECK(listed.at(2).toMap().value(QStringLiteral("enabled")).toBool());

    const QVariantMap facts = gs::app::soundPlaceFacts(13, gs::app::SoundCapture::Available, phone);
    CHECK(facts.value(QStringLiteral("android")).toInt() == 13);
    CHECK(facts.value(QStringLiteral("capture")).toString() == QStringLiteral("available"));
    CHECK(facts.value(QStringLiteral("places")).toList().size() == 3);
}

TEST_CASE("R12: a phone's Android SDK level names its Android version")
{
    CHECK(gs::app::androidVersionOf(0) == 0);
    CHECK(gs::app::androidVersionOf(28) == 9);
    CHECK(gs::app::androidVersionOf(30) == 11);
    CHECK(gs::app::androidVersionOf(31) == 12);
    CHECK(gs::app::androidVersionOf(32) == 12);
    CHECK(gs::app::androidVersionOf(33) == 13);
    CHECK(gs::app::androidVersionOf(34) == 14);
    CHECK(gs::app::androidVersionOf(35) == 15);
    CHECK(gs::app::androidVersionOf(36) == 16);
}

TEST_CASE("R12: the route a phone is using comes only from what it is doing, and a row with no link says nothing")
{
    using gs::app::currentTransportRoute;
    using gs::app::RowSource;
    using gs::session::TransportKind;

    const auto direct = currentTransportRoute(TransportKind::WifiDirect, RowSource::Adb, true, true);
    REQUIRE(direct.has_value());
    CHECK(direct->id == QStringLiteral("wifi-direct"));

    const auto tunnel = currentTransportRoute(TransportKind::AdbTunnel, RowSource::Adb, true, false);
    REQUIRE(tunnel.has_value());
    CHECK(tunnel->id == QStringLiteral("adb-tunnel"));

    const auto extension = currentTransportRoute(TransportKind::Extension, RowSource::Aoa, true, false);
    REQUIRE(extension.has_value());
    CHECK(extension->id == QStringLiteral("extension"));

    const auto usb = currentTransportRoute(std::nullopt, RowSource::Adb, true, false);
    REQUIRE(usb.has_value());
    CHECK(usb->id == QStringLiteral("usb"));

    const auto wireless = currentTransportRoute(std::nullopt, RowSource::Adb, true, true);
    REQUIRE(wireless.has_value());
    CHECK(wireless->id == QStringLiteral("wireless-adb"));

    const auto aoa = currentTransportRoute(std::nullopt, RowSource::Aoa, true, false);
    REQUIRE(aoa.has_value());
    CHECK(aoa->id == QStringLiteral("usb"));

    CHECK_FALSE(currentTransportRoute(std::nullopt, RowSource::Adb, false, false).has_value());
    CHECK_FALSE(currentTransportRoute(std::nullopt, RowSource::Demo, true, false).has_value());
    CHECK_FALSE(currentTransportRoute(std::nullopt, RowSource::Capture, true, false).has_value());
    CHECK_FALSE(currentTransportRoute(std::nullopt, RowSource::Provided, true, false).has_value());
    CHECK_FALSE(currentTransportRoute(std::nullopt, RowSource::Transported, true, false).has_value());
    CHECK_FALSE(currentTransportRoute(std::nullopt, RowSource::Aoa, false, false).has_value());
}

TEST_CASE("R12: a session that starts forgets what the phone said about its sound last time")
{
    gs::app::SessionSound sound;
    sound.silenceStatus = gs::protocol::AudioStatus::UnsupportedAndroid;
    sound.soundChannelProblem = QStringLiteral("the phone said no");
    sound.bulkChannelProblem = QStringLiteral("the phone said no");
    sound.silent = true;
    sound.soundCapture = gs::app::SoundCapture::UnsupportedAndroid;

    gs::app::beginSession(sound);
    CHECK_FALSE(sound.silenceStatus.has_value());
    CHECK_FALSE(sound.soundChannelProblem.has_value());
    CHECK_FALSE(sound.bulkChannelProblem.has_value());
    CHECK_FALSE(sound.silent);
    CHECK(sound.soundCapture == gs::app::SoundCapture::Unknown);

    sound.silenceStatus = gs::protocol::AudioStatus::UnsupportedAndroid;
    sound.silent = true;
    sound.soundCapture = gs::app::SoundCapture::UnsupportedAndroid;
    gs::app::beginSession(sound);
    sound.soundCapture = gs::app::soundCaptureOf(gs::protocol::AudioStatus::Available);
    CHECK(sound.soundCapture == gs::app::SoundCapture::Available);
    CHECK(gs::app::soundCaptureOf(gs::protocol::AudioStatus::CaptureFailed) == gs::app::SoundCapture::Failed);
    CHECK(gs::app::soundCaptureOf(gs::protocol::AudioStatus::UnsupportedAndroid) ==
          gs::app::SoundCapture::UnsupportedAndroid);
}

TEST_CASE("R12: the screenshot location and copying afterwards are saved, and the defaults stay out of the file")
{
    const std::string defaults = gs::app::settings::save(gs::app::settings::Settings{});
    CHECK(defaults.find("copyToClipboard") == std::string::npos);

    gs::app::settings::Settings document;
    document.screenshots.folder = "D:/Pictures/GameScrcpy";
    document.screenshots.copyToClipboard = true;
    const std::string saved = gs::app::settings::save(document);
    CHECK(saved.find("copyToClipboard") != std::string::npos);
    CHECK(saved.find("D:/Pictures/GameScrcpy") != std::string::npos);

    const auto loaded = gs::app::settings::load<gs::app::settings::Settings>(saved);
    CHECK(loaded.usable);
    CHECK(loaded.document.screenshots.copyToClipboard);
    CHECK(loaded.document.screenshots.folder == "D:/Pictures/GameScrcpy");

    const auto old = gs::app::settings::load<gs::app::settings::Settings>(
        R"({"format": "gamescrcpy.settings", "version": 1, "screenshots": {"folder": "D:/Shots"}})");
    CHECK(old.usable);
    CHECK(old.document.screenshots.folder == "D:/Shots");
    CHECK_FALSE(old.document.screenshots.copyToClipboard);
}