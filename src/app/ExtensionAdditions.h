#pragma once

#include <gs/ext/Manifest.h>

#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <vector>

namespace gs::app {

struct ExtensionAddition {
    QString kind;
    QString title;
    QString detail;
    QString location;
    QString id;
};

[[nodiscard]] std::vector<ExtensionAddition> extensionAdditions(const ext::Manifest& manifest, const QString& language);
[[nodiscard]] QVariantList extensionAdditionList(const ext::Manifest& manifest, const QString& language);

}