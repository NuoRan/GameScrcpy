#include "DeviceLinkFacts.h"

#include <QColor>
#include <QImage>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <doctest/doctest.h>

#include <memory>

using gs::app::DeviceBackdrop;
using gs::app::DeviceLinkFacts;
using gs::app::DevicePicture;

TEST_CASE("R11: a phone's link facts say when the picture and touch choices change")
{
    DeviceLinkFacts facts(QStringLiteral("aid:1"));
    CHECK(facts.deviceId() == QStringLiteral("aid:1"));
    CHECK(facts.pictureChoices().isEmpty());
    CHECK(facts.touchChoices().isEmpty());
    CHECK(facts.capture().isEmpty());
    CHECK(facts.note().isEmpty());

    int changed = 0;
    QObject::connect(&facts, &DeviceLinkFacts::changed, [&changed] { ++changed; });
    const QVariantList pictures{QVariantMap{{QStringLiteral("id"), QStringLiteral("phone")},
                                            {QStringLiteral("enabled"), true}}};
    const QVariantList touches{QVariantMap{{QStringLiteral("id"), QStringLiteral("aoa")},
                                           {QStringLiteral("enabled"), false},
                                           {QStringLiteral("reason"), QStringLiteral("no driver")}}};
    facts.setFacts(QVariantMap{{QStringLiteral("pictureChoices"), pictures},
                               {QStringLiteral("touchChoices"), touches},
                               {QStringLiteral("capture"),
                                QVariantMap{{QStringLiteral("serial"), QStringLiteral("card")},
                                            {QStringLiteral("name"), QStringLiteral("Card")}}},
                               {QStringLiteral("note"), QStringLiteral("next mirroring")}});
    CHECK(changed == 1);
    CHECK(facts.pictureChoices() == pictures);
    CHECK(facts.touchChoices() == touches);
    CHECK(facts.capture().value(QStringLiteral("serial")).toString() == QStringLiteral("card"));
    CHECK(facts.note() == QStringLiteral("next mirroring"));
    CHECK(facts.facts().value(QStringLiteral("note")).toString() == QStringLiteral("next mirroring"));

    facts.setFacts(facts.facts());
    CHECK(changed == 1);

    facts.setFacts(QVariantMap{});
    CHECK(changed == 2);
    CHECK(facts.touchChoices().isEmpty());
}

TEST_CASE("R11: a phone's backdrop reports its own picture and whether it can be shot, and only says so when it changes")
{
    DeviceBackdrop backdrop(QStringLiteral("serial-1"));
    CHECK(backdrop.serial() == QStringLiteral("serial-1"));
    CHECK(backdrop.url().isEmpty());
    CHECK_FALSE(backdrop.landscape());
    CHECK_FALSE(backdrop.canShoot());
    CHECK_FALSE(backdrop.shooting());

    int changed = 0;
    QObject::connect(&backdrop, &DeviceBackdrop::changed, [&changed] { ++changed; });
    const QUrl first = QUrl::fromLocalFile(QStringLiteral("/tmp/portrait.jpg"));
    backdrop.setShown(first, 1, false, true, false);
    CHECK(changed == 1);
    CHECK(backdrop.url().toString().startsWith(first.toString()));
    CHECK(backdrop.url().query() == QStringLiteral("v=1"));
    CHECK(backdrop.canShoot());

    backdrop.setShown(first, 1, false, true, false);
    CHECK(changed == 1);

    backdrop.setShown(first, 1, false, true, true);
    CHECK(changed == 2);
    CHECK(backdrop.shooting());

    const QUrl sideways = QUrl::fromLocalFile(QStringLiteral("/tmp/landscape.jpg"));
    backdrop.setShown(sideways, 2, true, false, false);
    CHECK(changed == 3);
    CHECK(backdrop.landscape());
    CHECK(backdrop.url().query() == QStringLiteral("v=2"));

    backdrop.setShown(QUrl(), 0, false, false, false);
    CHECK(changed == 4);
    CHECK(backdrop.url().isEmpty());
}

TEST_CASE("R12: a phone's picture carries its latest frame and only says so when the frame changes")
{
    DevicePicture picture(QStringLiteral("serial-1"));
    CHECK(picture.serial() == QStringLiteral("serial-1"));
    CHECK_FALSE(picture.hasImage());

    int changed = 0;
    QObject::connect(&picture, &DevicePicture::changed, [&changed] { ++changed; });
    QImage frame(16, 9, QImage::Format_RGB32);
    frame.fill(Qt::red);
    picture.setImage(frame);
    CHECK(changed == 1);
    CHECK(picture.hasImage());
    CHECK(picture.image().size() == QSize(16, 9));
    CHECK(picture.size() == QSize(16, 9));

    picture.setImage(frame);
    CHECK(changed == 1);

    QImage next(16, 9, QImage::Format_RGB32);
    next.fill(Qt::blue);
    picture.setImage(next);
    CHECK(changed == 2);
    CHECK(picture.image().pixelColor(0, 0) == QColor(Qt::blue));

    picture.setImage(QImage());
    CHECK(changed == 3);
    CHECK_FALSE(picture.hasImage());
    CHECK(picture.size().isEmpty());

    picture.setImage(QImage());
    CHECK(changed == 3);
}
