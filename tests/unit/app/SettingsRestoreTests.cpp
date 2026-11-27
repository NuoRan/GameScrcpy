#include "AppSettings.h"
#include "SettingsCatalog.h"
#include "UndoActions.h"

#include <doctest/doctest.h>

#include <QCoreApplication>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantMap>

#include <array>
#include <memory>

namespace {

using gs::app::AppSettings;
using gs::app::SettingsCatalog;
using gs::app::UndoActions;

class Application
{
public:
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            m_app = std::make_unique<QCoreApplication>(m_argc, m_argv.data());
        }
    }

private:
    int m_argc = 1;
    char m_name[5] = "test";
    std::array<char*, 2> m_argv{m_name, nullptr};
    std::unique_ptr<QCoreApplication> m_app;
};

}

TEST_CASE("R12: restoring a group of settings to their defaults can be undone")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    CHECK(settings.setValue(QStringLiteral("display.sharpness"), 40));
    CHECK(settings.setValue(QStringLiteral("keymap.hintOpacity"), 35));
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() == 40);

    CHECK(catalog.restoreGroupDefaults(QStringLiteral("video"), QStringLiteral("Mirroring & quality")));
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() != 40);
    CHECK(settings.values().value(QStringLiteral("keymap.hintOpacity")).toInt() == 35);

    REQUIRE(undo.count() == 1);
    const QVariantMap latest = undo.latest();
    CHECK(latest.value(QStringLiteral("kind")).toString() == QStringLiteral("restore-defaults"));
    CHECK(latest.value(QStringLiteral("text")).toString().contains(QStringLiteral("Mirroring & quality")));
    CHECK(undo.undo(latest.value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() == 40);
}

TEST_CASE("R12: restoring a group of a phone's own settings can be undone and leaves other groups alone")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    REQUIRE(settings.setDeviceValues(QStringLiteral("aid:1"),
                                     {{QStringLiteral("display.sharpness"), 30},
                                      {QStringLiteral("video.maxFps"), 30}}));
    catalog.enterDevice(QStringLiteral("aid:1"), QStringLiteral("Pixel 8 Pro"));
    CHECK(catalog.restoreGroupDefaults(QStringLiteral("video"), QStringLiteral("Mirroring & quality")));
    const QVariantMap own = settings.overrides().value(QStringLiteral("aid:1")).toMap();
    CHECK_FALSE(own.contains(QStringLiteral("display.sharpness")));
    CHECK_FALSE(own.contains(QStringLiteral("video.maxFps")));

    REQUIRE(undo.count() == 1);
    const QVariantMap latest = undo.latest();
    CHECK(undo.undo(latest.value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(settings.overrides()
              .value(QStringLiteral("aid:1"))
              .toMap()
              .value(QStringLiteral("display.sharpness"))
              .toInt() == 30);
}

TEST_CASE("R12: restoring a group with nothing changed does nothing and leaves no undo")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    CHECK_FALSE(catalog.restoreGroupDefaults(QStringLiteral("video"), QStringLiteral("Mirroring & quality")));
    CHECK(undo.count() == 0);
}

TEST_CASE("R12: restoring the rows of one card leaves the other rows of its page alone and can be undone")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    CHECK(settings.setValue(QStringLiteral("display.sharpness"), 40));
    CHECK(settings.setValue(QStringLiteral("video.maxFps"), 30));
    CHECK(catalog.restoreDefaults({QStringLiteral("display.sharpness")}, QStringLiteral("Picture")));
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() != 40);
    CHECK(settings.values().value(QStringLiteral("video.maxFps")).toInt() == 30);

    REQUIRE(undo.count() == 1);
    const QVariantMap latest = undo.latest();
    CHECK(latest.value(QStringLiteral("kind")).toString() == QStringLiteral("restore-defaults"));
    CHECK(latest.value(QStringLiteral("text")).toString().contains(QStringLiteral("Picture")));
    CHECK(undo.undo(latest.value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() == 40);
}

TEST_CASE("R12: restoring the rows of one card of a phone forgets only those rows of the phone")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    REQUIRE(settings.setDeviceValues(QStringLiteral("aid:1"),
                                     {{QStringLiteral("display.sharpness"), 30},
                                      {QStringLiteral("video.maxFps"), 30}}));
    catalog.enterDevice(QStringLiteral("aid:1"), QStringLiteral("Pixel 8 Pro"));
    CHECK(catalog.restoreDefaults({QStringLiteral("video.maxFps")}, QStringLiteral("Picture")));
    const QVariantMap own = settings.overrides().value(QStringLiteral("aid:1")).toMap();
    CHECK(own.contains(QStringLiteral("display.sharpness")));
    CHECK_FALSE(own.contains(QStringLiteral("video.maxFps")));
    CHECK_FALSE(catalog.restoreDefaults({QStringLiteral("video.maxFps")}, QStringLiteral("Picture")));

    REQUIRE(undo.count() == 1);
    CHECK(undo.undo(undo.latest().value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(settings.overrides().value(QStringLiteral("aid:1")).toMap().value(QStringLiteral("video.maxFps")).toInt() == 30);
}