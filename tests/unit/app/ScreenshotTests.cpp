#include "Screenshots.h"

#include <doctest/doctest.h>

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QSize>
#include <QTime>
#include <QTemporaryDir>
#include <QTimeZone>

TEST_CASE("R10: a screenshot is named after the phone and the time it was taken")
{
    const QDateTime when(QDate(2026, 11, 23), QTime(22, 10, 5), QTimeZone::UTC);
    CHECK(gs::app::screenshotFileName(QStringLiteral("Pixel 8"), when) ==
          QStringLiteral("Pixel 8 2026-11-23 22.10.05.png"));
    CHECK(gs::app::screenshotFileName(QStringLiteral("A/B:C"), when) ==
          QStringLiteral("A_B_C 2026-11-23 22.10.05.png"));
    CHECK(gs::app::screenshotFileName(QStringLiteral("  Mate  "), when) ==
          QStringLiteral("Mate 2026-11-23 22.10.05.png"));
    CHECK(gs::app::screenshotFileName(QString(), when) == QStringLiteral("Phone 2026-11-23 22.10.05.png"));
}

TEST_CASE("R10: a screenshot is saved as a PNG that is never overwritten")
{
    const QTemporaryDir temp;
    REQUIRE(temp.isValid());
    QImage image(4, 3, QImage::Format_ARGB32);
    image.fill(Qt::red);
    const QDateTime when(QDate(2026, 11, 23), QTime(22, 10, 5), QTimeZone::UTC);
    const QString first = gs::app::saveScreenshotImage(image, temp.path(), QStringLiteral("Pixel 8"), when);
    REQUIRE_FALSE(first.isEmpty());
    CHECK(QFileInfo(first).fileName() == QStringLiteral("Pixel 8 2026-11-23 22.10.05.png"));
    CHECK(QImage(first).size() == QSize(4, 3));
    const QString second = gs::app::saveScreenshotImage(image, temp.path(), QStringLiteral("Pixel 8"), when);
    CHECK(QFileInfo(second).fileName() == QStringLiteral("Pixel 8 2026-11-23 22.10.05 (2).png"));
    CHECK(gs::app::saveScreenshotImage(QImage(), temp.path(), QStringLiteral("Pixel 8"), when).isEmpty());
    CHECK(gs::app::saveScreenshotImage(image, QString(), QStringLiteral("Pixel 8"), when).isEmpty());
}

TEST_CASE("R10: screenshots go into the data folder when the tests or the smoke test ask for one")
{
    const QByteArray before = qgetenv("GS_DATA_DIR");
    const QTemporaryDir data;
    REQUIRE(data.isValid());
    qputenv("GS_DATA_DIR", data.path().toUtf8());
    CHECK(gs::app::defaultScreenshotsLocation() == data.path() + QStringLiteral("/screenshots"));
    if (before.isEmpty()) {
        qunsetenv("GS_DATA_DIR");
    } else {
        qputenv("GS_DATA_DIR", before);
    }
}
