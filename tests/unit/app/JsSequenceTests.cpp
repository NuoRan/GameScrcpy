#include "JsSequence.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QJSValue>
#include <QMetaContainer>
#include <QMetaType>
#include <QSequentialIterable>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <doctest/doctest.h>

#include <memory>
#include <vector>

namespace {

struct Application {
    Application()
    {
        if (QCoreApplication::instance() == nullptr) {
            app = std::make_unique<QCoreApplication>(argc, argv.data());
        }
    }

    int argc = 1;
    std::vector<char*> argv{const_cast<char*>("gs_app_tests"), nullptr};
    std::unique_ptr<QCoreApplication> app;
};

constexpr qsizetype kMostSteps = 1000;

QSequentialIterable sequenceOf(const QVariant& held)
{
    QSequentialIterable iterable;
    REQUIRE(QMetaType::convert(held.metaType(), held.constData(), QMetaType::fromType<QSequentialIterable>(),
                               &iterable));
    return iterable;
}

QVariantList walk(const QSequentialIterable& iterable)
{
    QVariantList seen;
    for (auto it = iterable.constBegin(), end = iterable.constEnd(); it != end && seen.size() < kMostSteps; ++it) {
        seen.push_back(*it);
    }
    return seen;
}

QVariant objectOf(QJSEngine& engine)
{
    return QVariant::fromValue(engine.evaluate(QStringLiteral("({ keyword: '#fff', nested: { deeper: [1, 2] } })")));
}

}

TEST_CASE("R11: the sequence Qt registers by itself gives a JavaScript object no end, so a walk of it never stops")
{
    const Application application;
    QJSEngine engine;
    const QVariant beforeHeld = objectOf(engine);
    const QSequentialIterable before = sequenceOf(beforeHeld);
    CHECK_FALSE(before.metaContainer().hasSize());
    CHECK_FALSE(before.metaContainer().hasConstIterator());
    CHECK(before.constBegin() != before.constEnd());

    gs::app::installJsSequence();

    const QVariant afterHeld = objectOf(engine);
    const QSequentialIterable after = sequenceOf(afterHeld);
    CHECK(after.metaContainer().hasSize());
    CHECK(after.metaContainer().hasConstIterator());
    CHECK(after.constBegin() == after.constEnd());
    CHECK(walk(after).isEmpty());
}

TEST_CASE("R11: the installed sequence converter walks a JavaScript array as its items and keeps an object empty")
{
    const Application application;
    QJSEngine engine;
    gs::app::installJsSequence();

    const QVariant nothingHeld = objectOf(engine);
    CHECK(walk(sequenceOf(nothingHeld)).isEmpty());

    const QVariant textHeld = QVariant::fromValue(engine.evaluate(QStringLiteral("'text'")));
    CHECK(walk(sequenceOf(textHeld)).isEmpty());

    const QVariant emptyHeld = QVariant::fromValue(engine.evaluate(QStringLiteral("[]")));
    CHECK(walk(sequenceOf(emptyHeld)).isEmpty());

    const QVariant arrayHeld = QVariant::fromValue(engine.evaluate(QStringLiteral("[1, 'two', { three: 3 }]")));
    const QVariantList array = walk(sequenceOf(arrayHeld));
    REQUIRE(array.size() == 3);
    CHECK(array.at(0).toInt() == 1);
    CHECK(array.at(1).toString() == QStringLiteral("two"));
    CHECK(array.at(2).toMap().value(QStringLiteral("three")).toInt() == 3);

    gs::app::installJsSequence();
    const QVariant againHeld = objectOf(engine);
    const QSequentialIterable again = sequenceOf(againHeld);
    CHECK(again.constBegin() == again.constEnd());
}