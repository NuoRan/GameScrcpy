#include "BackdropSource.h"

#include "Settings.h"

#include <QImage>

#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <vector>

using namespace gs;

namespace {

std::chrono::steady_clock::time_point at(int seconds)
{
    return std::chrono::steady_clock::time_point{} + std::chrono::seconds(seconds);
}

QImage solid(int width, int height, QRgb colour)
{
    QImage made(width, height, QImage::Format_RGB32);
    made.fill(colour);
    return made;
}

}

TEST_CASE("R12: the wallpaper covers a monitor the way each placement puts it")
{
    const QSize wallpaper(1920, 1080);
    const QSize monitor(1920, 1200);
    const QRect desktop(0, 0, 1920, 1200);
    const QPoint monitorAt(0, 0);

    const QRectF stretched = app::wallpaperPlacement(platform::WallpaperLayout::Stretch, wallpaper, monitor, desktop,
                                                     monitorAt);
    CHECK(stretched == QRectF(0.0, 0.0, 1920.0, 1200.0));

    const QRectF fitted = app::wallpaperPlacement(platform::WallpaperLayout::Fit, wallpaper, monitor, desktop,
                                                  monitorAt);
    CHECK(fitted.width() == doctest::Approx(1920.0));
    CHECK(fitted.height() == doctest::Approx(1080.0));
    CHECK(fitted.top() == doctest::Approx(60.0));

    const QRectF centred = app::wallpaperPlacement(platform::WallpaperLayout::Center, wallpaper, monitor, desktop,
                                                   monitorAt);
    CHECK(centred == QRectF(0.0, 60.0, 1920.0, 1080.0));

    const QRectF filled = app::wallpaperPlacement(platform::WallpaperLayout::Fill, QSize(1000, 1000), monitor, desktop,
                                                  monitorAt);
    CHECK(filled.width() == doctest::Approx(1920.0));
    CHECK(filled.height() == doctest::Approx(1920.0));
    CHECK(filled.top() == doctest::Approx(-360.0));

    const QRectF tiled = app::wallpaperPlacement(platform::WallpaperLayout::Tile, wallpaper, monitor, desktop,
                                                 monitorAt);
    CHECK(tiled == QRectF(0.0, 0.0, 1920.0, 1080.0));
}

TEST_CASE("R12: a wallpaper spanning two screens starts where the desktop does, not where one monitor does")
{
    const QRect desktop(0, 0, 3840, 1080);
    const QSize wallpaper(3840, 1080);
    const QSize right(1920, 1080);
    const QRectF placed = app::wallpaperPlacement(platform::WallpaperLayout::Span, wallpaper, right, desktop,
                                                 QPoint(1920, 0));
    CHECK(placed.left() == doctest::Approx(-1920.0));
    CHECK(placed.top() == doctest::Approx(0.0));
    CHECK(placed.width() == doctest::Approx(3840.0));
    CHECK(placed.height() == doctest::Approx(1080.0));
}

TEST_CASE("R12: a monitor of the span gets only its own part of the wallpaper")
{
    const QRect desktop(0, 0, 3840, 1080);
    const QImage wallpaper = [&] {
        QImage made(384, 108, QImage::Format_RGB32);
        for (int y = 0; y < made.height(); ++y) {
            for (int x = 0; x < made.width(); ++x) {
                made.setPixel(x, y, x < made.width() / 2 ? qRgb(255, 0, 0) : qRgb(0, 0, 255));
            }
        }
        return made;
    }();
    const QSize right(1920, 1080);
    const QImage shown = app::wallpaperOnMonitor(wallpaper, platform::WallpaperLayout::Span, right, desktop,
                                                 QPoint(1920, 0), qRgb(0, 0, 0), 64);
    REQUIRE(shown.size() == QSize(64, 36));
    CHECK(qBlue(shown.pixel(0, 0)) > qRed(shown.pixel(0, 0)));
    CHECK(qRed(shown.pixel(shown.width() - 1, 0)) > qBlue(shown.pixel(shown.width() - 1, 0)));
}

TEST_CASE("R12: a pure colour wallpaper fills the monitor with it")
{
    const QImage shown = app::wallpaperOnMonitor(QImage(), platform::WallpaperLayout::Fill, QSize(1920, 1080),
                                                 QRect(0, 0, 1920, 1080), QPoint(0, 0), qRgb(20, 40, 60), 32);
    REQUIRE_FALSE(shown.isNull());
    CHECK(shown.pixel(0, 0) == qRgb(20, 40, 60));
    CHECK(shown.pixel(shown.width() - 1, shown.height() - 1) == qRgb(20, 40, 60));
}

TEST_CASE("R12: the brightest part of a picture is the one nearly every pixel stays under")
{
    CHECK(app::brightestLuma(QImage()) == 0.0);
    const QImage black = solid(16, 16, qRgb(0, 0, 0));
    CHECK(app::brightestLuma(black) == doctest::Approx(0.0));

    const QImage white = solid(16, 16, qRgb(255, 255, 255));
    CHECK(app::brightestLuma(white) == doctest::Approx(1.0));

    QImage mostlyDark(100, 100, QImage::Format_RGB32);
    mostlyDark.fill(qRgb(0, 0, 0));
    for (int x = 0; x < 20; ++x) {
        mostlyDark.setPixel(x, 0, qRgb(255, 255, 255));
    }
    CHECK(app::brightestLuma(mostlyDark) == doctest::Approx(1.0));

    QImage singleBright(100, 100, QImage::Format_RGB32);
    singleBright.fill(qRgb(0, 0, 0));
    singleBright.setPixel(50, 50, qRgb(255, 255, 255));
    CHECK(app::brightestLuma(singleBright) == doctest::Approx(0.0));
}

TEST_CASE("R12: a backdrop picture is taken only when it differs from the one shown, and at most every two seconds")
{
    app::BackdropThrottle throttle;
    const QImage first = solid(32, 32, qRgb(10, 10, 10));
    const QImage next = solid(32, 32, qRgb(200, 200, 200));
    CHECK(throttle.offer(first, at(0)));
    CHECK_FALSE(throttle.offer(first, at(0)));
    CHECK_FALSE(throttle.offer(next, at(1)));
    CHECK(throttle.offer(next, at(2)));
    CHECK_FALSE(throttle.offer(next, at(5)));
    CHECK(throttle.offer(first, at(6)));
}

TEST_CASE("R12: with no picture yet a backdrop shows the first one at once")
{
    app::BackdropThrottle throttle;
    CHECK_FALSE(throttle.offer(QImage(), at(0)));
    CHECK(throttle.offer(solid(8, 8, qRgb(1, 2, 3)), at(0)));
    CHECK_FALSE(throttle.offer(solid(8, 8, qRgb(1, 2, 3)), at(0)));
}

TEST_CASE("R12: the studio light is a picture darker at the bottom than at the top")
{
    const QImage light = app::studioLight(32, 32);
    REQUIRE_FALSE(light.isNull());
    CHECK(app::relativeLuma(light.pixel(16, 1)) > app::relativeLuma(light.pixel(16, 31)));
    CHECK(app::brightestLuma(light) > 0.05);
    CHECK(app::studioLight(0, 10).isNull());
}

TEST_CASE("R12: the backdrop setting defaults to the phone picture while mirroring and the wallpaper when idle")
{
    const app::settings::Settings defaults;
    CHECK(defaults.appearance.backdropStreaming == app::settings::BackdropStreaming::Phone);
    CHECK(defaults.appearance.backdropIdle == app::settings::BackdropIdle::Wallpaper);

    const app::settings::Entry* streaming = app::settings::findSetting("appearance.backdropStreaming");
    REQUIRE(streaming != nullptr);
    CHECK(streaming->kind == app::settings::Kind::Choice);
    CHECK(streaming->page == app::settings::Page::Appearance);
    CHECK(streaming->choices == std::vector<std::string_view>{"phone", "solid"});
    CHECK(streaming->defaultValue == app::settings::Value(std::string("phone")));

    const app::settings::Entry* idle = app::settings::findSetting("appearance.backdropIdle");
    REQUIRE(idle != nullptr);
    CHECK(idle->kind == app::settings::Kind::Choice);
    CHECK(idle->page == app::settings::Page::Appearance);
    CHECK(idle->choices == std::vector<std::string_view>{"wallpaper", "studio"});
    CHECK(idle->defaultValue == app::settings::Value(std::string("wallpaper")));
}

TEST_CASE("R12: the backdrop settings take only the names they list and live in the app appearance block")
{
    app::settings::Settings settings;
    CHECK(app::settings::assign(settings, "appearance.backdropStreaming", app::settings::Value(std::string("solid"))));
    CHECK(settings.appearance.backdropStreaming == app::settings::BackdropStreaming::Solid);
    CHECK_FALSE(app::settings::assign(settings, "appearance.backdropStreaming", app::settings::Value(std::string("wallpaper"))));

    CHECK(app::settings::assign(settings, "appearance.backdropIdle", app::settings::Value(std::string("studio"))));
    CHECK(settings.appearance.backdropIdle == app::settings::BackdropIdle::Studio);
    CHECK_FALSE(app::settings::assign(settings, "appearance.backdropIdle", app::settings::Value(std::string("phone"))));
}

TEST_CASE("R12: the backdrop kinds have the names the interface reads")
{
    CHECK(app::backdropKindName(app::BackdropKind::Phone) == QStringLiteral("phone"));
    CHECK(app::backdropKindName(app::BackdropKind::Wallpaper) == QStringLiteral("wallpaper"));
    CHECK(app::backdropKindName(app::BackdropKind::Studio) == QStringLiteral("studio"));
    CHECK(app::backdropKindName(app::BackdropKind::Solid) == QStringLiteral("solid"));
}