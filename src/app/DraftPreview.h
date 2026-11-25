#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <optional>
#include <vector>

namespace gs::input {
struct Profile;
}

namespace gs::app {

struct DraftFileChange {
    QString path;
    QString state;
    int added = 0;
    int removed = 0;
    bool conflict = false;
    QString diff;

    friend bool operator==(const DraftFileChange&, const DraftFileChange&) = default;
};

struct DraftKeyPlacement {
    QString id;
    QString name;
    QString type;
    QString key;
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
    bool live = true;
    QString change;

    friend bool operator==(const DraftKeyPlacement&, const DraftKeyPlacement&) = default;
};

struct DraftPreviewFacts {
    QString client;
    QString target;
    QString name;
    QString kind;
    QVariantList files;
    QVariantList beforeKeys;
    QVariantList afterKeys;
    int added = 0;
    int removed = 0;
    int conflicts = 0;
    int beforeKeysCount = 0;
    int afterKeysCount = 0;
    bool keymap = false;
    bool previewable = false;
    bool fresh = false;

    [[nodiscard]] bool empty() const noexcept { return target.isEmpty(); }
    friend bool operator==(const DraftPreviewFacts&, const DraftPreviewFacts&) = default;
};

[[nodiscard]] std::vector<DraftKeyPlacement> draftKeyLayout(const input::Profile& profile);
[[nodiscard]] QVariantList draftKeyLayoutList(const input::Profile& profile, const QHash<QString, QString>* changes = nullptr);
[[nodiscard]] QVariantList draftFileChangeList(const std::vector<DraftFileChange>& files);
[[nodiscard]] QVariantMap draftPreviewMap(const DraftPreviewFacts& facts);

}