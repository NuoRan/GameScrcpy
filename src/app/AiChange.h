#pragma once

#include "AiDrafts.h"

#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <vector>

namespace gs::app {

struct AiPreviewKey {
    QString id;
    QString name;
    QString type;
    double x = 0.0;
    double y = 0.0;
    QStringList inputs;
    bool changed = false;

    friend bool operator==(const AiPreviewKey&, const AiPreviewKey&) = default;
};

[[nodiscard]] std::vector<AiPreviewKey> aiKeysOf(const QString& profileJson);

[[nodiscard]] QVariantList aiKeysMarked(const std::vector<AiPreviewKey>& before,
                                        const std::vector<AiPreviewKey>& after);

[[nodiscard]] QVariantList aiDraftFiles(const std::vector<AiDraftFile>& files);

[[nodiscard]] QVariantMap aiChangePreview(const QString& target, const QString& name, const QString& beforeJson,
                                          const QString& afterJson, const std::vector<AiDraftFile>& files);

}