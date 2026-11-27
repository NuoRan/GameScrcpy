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

TEST_CASE("R12: a group's restore names the rows it put back, and the undo puts each of them back")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    REQUIRE(settings.setValue(QStringLiteral("display.sharpness"), 40));
    REQUIRE(settings.setValue(QStringLiteral("keymap.hintOpacity"), 35));

    const QVariantMap restored = catalog.restoreDefaults(
        {QStringLiteral("display.sharpness"), QStringLiteral("keymap.hintOpacity")},
        QStringLiteral("Mirroring & quality"));
    CHECK(restored.value(QStringLiteral("count")).toInt() == 2);
    CHECK(restored.value(QStringLiteral("text")).toString().contains(QStringLiteral("Mirroring & quality")));
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() != 40);
    CHECK(settings.values().value(QStringLiteral("keymap.hintOpacity")).toInt() != 35);

    const QString id = restored.value(QStringLiteral("id")).toString();
    REQUIRE_FALSE(id.isEmpty());
    CHECK(undo.undo(id).isEmpty());
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() == 40);
    CHECK(settings.values().value(QStringLiteral("keymap.hintOpacity")).toInt() == 35);
}

TEST_CASE("R12: a row that was never changed stays unset when the group is restored and undone")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    REQUIRE(settings.setValue(QStringLiteral("display.sharpness"), 40));
    const int untouched = settings.values().value(QStringLiteral("video.maxFps")).toInt();

    const QVariantMap restored = catalog.restoreDefaults({QStringLiteral("display.sharpness"),
                                                          QStringLiteral("video.maxFps")},
                                                         QStringLiteral("Mirroring & quality"));
    CHECK(restored.value(QStringLiteral("count")).toInt() == 1);
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() != 40);

    REQUIRE(undo.undo(restored.value(QStringLiteral("id")).toString()).isEmpty());
    CHECK(settings.values().value(QStringLiteral("display.sharpness")).toInt() == 40);
    CHECK(settings.values().value(QStringLiteral("video.maxFps")).toInt() == untouched);

    const QVariantMap latest = undo.latest();
    CHECK(latest.isEmpty());
}

TEST_CASE("R12: restoring a phone's own settings by path can be undone and leaves rows it did not change unset")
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

    const QVariantMap restored =
        catalog.restoreDefaults({QStringLiteral("display.sharpness")}, QStringLiteral("Mirroring & quality"));
    CHECK(restored.value(QStringLiteral("count")).toInt() == 1);
    QVariantMap own = settings.overrides().value(QStringLiteral("aid:1")).toMap();
    CHECK_FALSE(own.contains(QStringLiteral("display.sharpness")));
    CHECK(own.value(QStringLiteral("video.maxFps")).toInt() == 30);

    REQUIRE(undo.undo(restored.value(QStringLiteral("id")).toString()).isEmpty());
    own = settings.overrides().value(QStringLiteral("aid:1")).toMap();
    CHECK(own.value(QStringLiteral("display.sharpness")).toInt() == 30);
    CHECK(own.value(QStringLiteral("video.maxFps")).toInt() == 30);
}

TEST_CASE("R12: restoring a group whose rows are all at their defaults does nothing and leaves no undo")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    CHECK(catalog.restoreDefaults({QStringLiteral("display.sharpness")}, QStringLiteral("Mirroring & quality"))
              .isEmpty());
    CHECK(undo.count() == 0);
}

TEST_CASE("R12: a path that is not a setting is left out of a group's restore")
{
    const Application application;
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    UndoActions undo;
    AppSettings settings({directory.path().toStdWString()});
    SettingsCatalog catalog;

    REQUIRE(settings.setValue(QStringLiteral("display.sharpness"), 40));
    const QVariantMap restored = catalog.restoreDefaults({QStringLiteral("no.such.setting"),
                                                          QStringLiteral("display.sharpness")},
                                                         QStringLiteral("Mirroring & quality"));
    CHECK(restored.value(QStringLiteral("count")).toInt() == 1);
    CHECK(settings.values().value(QStringLiteral("no.such.setting")) == QVariant());
}
