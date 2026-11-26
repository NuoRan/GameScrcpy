#include <doctest/doctest.h>

#include "TypeFace.h"

#include <QFontMetricsF>

#include <cmath>

namespace {

constexpr double kSpacingStep = 1.0 / 64;

}

TEST_CASE("a whole-pixel text style keeps its size and takes its tracking as absolute spacing")
{
    const QFont shaped = TypeFace::make(QStringLiteral("Segoe UI"), 11.0, QFont::DemiBold, 0.22, false);
    CHECK(shaped.pixelSize() == 11);
    CHECK(shaped.weight() == QFont::DemiBold);
    CHECK(shaped.letterSpacingType() == QFont::AbsoluteSpacing);
    CHECK(std::abs(shaped.letterSpacing() - 0.22) <= kSpacingStep);
    CHECK(shaped.hintingPreference() == QFont::PreferNoHinting);
}

TEST_CASE("a half-pixel text style is drawn at the next whole size with its advances scaled back to the size it asks for")
{
    const QFont asked = TypeFace::make(QStringLiteral("Segoe UI"), 12.5, QFont::Normal, 0.0, false);
    CHECK(asked.pixelSize() == 13);
    CHECK(asked.letterSpacingType() == QFont::PercentageSpacing);
    CHECK(std::abs(asked.letterSpacing() - 100.0 * 12.5 / 13.0) <= kSpacingStep);

    const QFont whole = TypeFace::make(QStringLiteral("Segoe UI"), 12.0, QFont::Normal, 0.0, false);
    const QString text = QStringLiteral("Pixel 8 Pro · 已用于全局搜索");
    const double askedWidth = QFontMetricsF(asked).horizontalAdvance(text);
    const double wholeWidth = QFontMetricsF(whole).horizontalAdvance(text);
    CHECK(askedWidth == doctest::Approx(wholeWidth * 12.5 / 12.0).epsilon(0.01));
}

TEST_CASE("tabular figures are asked for only where a style wants them")
{
    CHECK(TypeFace::make(QStringLiteral("Segoe UI"), 13.0, QFont::Normal, 0.0, true).featureTags().contains(
        QFont::Tag("tnum")));
    CHECK_FALSE(TypeFace::make(QStringLiteral("Segoe UI"), 13.0, QFont::Normal, 0.0, false).featureTags().contains(
        QFont::Tag("tnum")));
}
