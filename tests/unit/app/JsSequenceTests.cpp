#include <QCoreApplication>
#include <QJSEngine>
#include <QJSValue>
#include <QMetaSequence>
#include <QMetaType>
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

QMetaSequence::Iterable sequenceOf(const QVariant& held)
{
    QMetaSequence::Iterable iterable;
    REQUIRE(QMetaType::convert(held.metaType(), held.constData(), QMetaType::fromType<QMetaSequence::Iterable>(),
                               &iterable));
    return iterable;
}

QVariantList walk(const QMetaSequence::Iterable& iterable)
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

TEST_CASE("R11: the sequence Qt gives a JavaScript object has an end, so marking a frame that holds one finishes")
{
    const Application application;
    QJSEngine engine;
    const QVariant held = objectOf(engine);
    const QMetaSequence::Iterable sequence = sequenceOf(held);
    CHECK(sequence.metaContainer().hasSize());
    CHECK(sequence.metaContainer().hasConstIterator());
    CHECK(sequence.constBegin() == sequence.constEnd());
    CHECK(walk(sequence).isEmpty());
}

TEST_CASE("R11: Qt walks a JavaScript array as its items and keeps an object or a text empty")
{
    const Application application;
    QJSEngine engine;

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
}
