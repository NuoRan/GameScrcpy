#include "AiChange.h"

#include "KeyLabels.h"

#include <gs/input/Geometry.h>
#include <gs/input/Profile.h>

#include <QStringList>
#include <QVariantMap>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace gs::app {

using namespace Qt::StringLiterals;

namespace {

std::pair<QStringList, QString> labeledInputsOf(const input::Control& control)
{
    input::Profile single;
    single.controls.push_back(control);
    std::vector<std::pair<QString, QString>> bound;
    for (const input::Chord& chord : input::boundInputs(single)) {
        bound.emplace_back(QString::fromStdString(input::chordName(chord)), keyLabel(chord).text);
    }
    std::ranges::sort(bound);
    QStringList inputs;
    QStringList labels;
    for (const auto& [code, label] : bound) {
        inputs.append(code);
        labels.append(label);
    }
    return {inputs, labels.join(u' ')};
}

QString typeOf(const input::Control& control)
{
    const auto index = static_cast<std::size_t>(control.kind.index());
    return index < input::kControlTypeNames.size()
               ? QString::fromStdString(std::string(input::kControlTypeNames[index]))
               : QString();
}

input::CoordinateMapper mapperOf(const input::Profile& profile)
{
    int width = static_cast<int>(profile.meta.reference[0]);
    int height = static_cast<int>(profile.meta.reference[1]);
    if (width <= 0 || height <= 0) {
        width = profile.meta.orientation == input::Orientation::Portrait ? 1080 : 1920;
        height = profile.meta.orientation == input::Orientation::Portrait ? 1920 : 1080;
    }
    return input::CoordinateMapper(
        input::ScreenGeometry{.width = static_cast<double>(width), .height = static_cast<double>(height)},
        profile.screen.scaleMode, profile.screen.safeArea);
}

}

std::vector<AiPreviewKey> aiKeysOf(const QString& profileJson)
{
    std::vector<AiPreviewKey> keys;
    if (profileJson.trimmed().isEmpty()) {
        return keys;
    }
    const input::LoadResult loaded = input::loadProfile(profileJson.toStdString());
    if (loaded.profile.controls.empty()) {
        return keys;
    }
    const input::CoordinateMapper map = mapperOf(loaded.profile);
    keys.reserve(loaded.profile.controls.size());
    for (const input::Control& control : loaded.profile.controls) {
        const input::Vec2 at = map.position(control.anchor, control.offset);
        const auto [inputs, key] = labeledInputsOf(control);
        keys.push_back(AiPreviewKey{.id = QString::fromStdString(control.id),
                                    .name = QString::fromStdString(control.name),
                                    .type = typeOf(control),
                                    .x = at.x,
                                    .y = at.y,
                                    .inputs = inputs,
                                    .key = key});
    }
    return keys;
}

QVariantList aiKeysMarked(const std::vector<AiPreviewKey>& before, const std::vector<AiPreviewKey>& after)
{
    QVariantList marked;
    const auto same = [](const AiPreviewKey& a, const AiPreviewKey& b) {
        return a.id == b.id && a.name == b.name && a.type == b.type && a.x == b.x && a.y == b.y &&
               a.inputs == b.inputs;
    };
    for (const AiPreviewKey& key : after) {
        const auto was = std::ranges::find(before, key.id, &AiPreviewKey::id);
        marked.append(QVariantMap{{u"id"_s, key.id},
                                  {u"name"_s, key.name},
                                  {u"type"_s, key.type},
                                  {u"x"_s, key.x},
                                  {u"y"_s, key.y},
                                  {u"inputs"_s, key.inputs},
                                  {u"key"_s, key.key},
                                  {u"state"_s, was == before.end() ? u"added"_s : same(*was, key) ? u"same"_s
                                                                                                 : u"changed"_s}});
    }
    for (const AiPreviewKey& key : before) {
        if (std::ranges::find(after, key.id, &AiPreviewKey::id) == after.end()) {
            marked.append(QVariantMap{{u"id"_s, key.id},
                                      {u"name"_s, key.name},
                                      {u"type"_s, key.type},
                                      {u"x"_s, key.x},
                                      {u"y"_s, key.y},
                                      {u"inputs"_s, key.inputs},
                                      {u"key"_s, key.key},
                                      {u"state"_s, u"removed"_s}});
        }
    }
    return marked;
}

QVariantList aiDraftFiles(const std::vector<AiDraftFile>& files)
{
    QVariantList listed;
    for (const AiDraftFile& file : files) {
        listed.append(QVariantMap{{u"path"_s, file.path},
                                  {u"state"_s, file.state},
                                  {u"added"_s, file.added},
                                  {u"removed"_s, file.removed},
                                  {u"conflict"_s, file.conflict}});
    }
    return listed;
}

QVariantMap aiChangePreview(const QString& target, const QString& name, const QString& beforeJson,
                            const QString& afterJson, const std::vector<AiDraftFile>& files)
{
    const std::vector<AiPreviewKey> before = aiKeysOf(beforeJson);
    const std::vector<AiPreviewKey> after = aiKeysOf(afterJson);
    const QVariantList keys = aiKeysMarked(before, after);
    int added = 0;
    int removed = 0;
    int changed = 0;
    for (const QVariant& entry : keys) {
        const QString state = entry.toMap().value(u"state"_s).toString();
        added += state == u"added" ? 1 : 0;
        removed += state == u"removed" ? 1 : 0;
        changed += state == u"changed" ? 1 : 0;
    }
    return QVariantMap{{u"target"_s, target},
                       {u"name"_s, name},
                       {u"kind"_s, target.section(u':', 0, 0)},
                       {u"keys"_s, keys},
                       {u"keysAdded"_s, added},
                       {u"keysRemoved"_s, removed},
                       {u"keysChanged"_s, changed},
                       {u"files"_s, aiDraftFiles(files)}};
}

}