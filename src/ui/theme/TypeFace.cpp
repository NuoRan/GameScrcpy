#include "TypeFace.h"

#include <QtCore/QtGlobal>

#include <algorithm>
#include <cmath>

QFont TypeFace::make(const QString& family, double pixels, int weight, double tracking, bool tabular)
{
    QFont shaped(family);
    const int whole = std::max(1, qRound(pixels));
    shaped.setPixelSize(whole);
    shaped.setWeight(static_cast<QFont::Weight>(weight));
    shaped.setKerning(true);
    shaped.setHintingPreference(QFont::PreferNoHinting);
    shaped.setVariableAxis(QFont::Tag("wght"), static_cast<float>(weight));
    if (tabular) {
        shaped.setFeature(QFont::Tag("tnum"), 1);
    }
    if (std::abs(pixels - whole) < 0.001) {
        shaped.setLetterSpacing(QFont::AbsoluteSpacing, tracking);
    } else {
        shaped.setLetterSpacing(QFont::PercentageSpacing, 100.0 * pixels / whole);
    }
    return shaped;
}

QFont TypeFace::font(const QString& family, double pixels, int weight, double tracking, bool tabular) const
{
    return make(family, pixels, weight, tracking, tabular);
}
