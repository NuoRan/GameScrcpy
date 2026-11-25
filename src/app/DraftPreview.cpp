#include "DraftPreview.h"

#include "KeyHintModel.h"

#include <gs/input/Profile.h>

#include <QHash>
#include <QSizeF>
#include <QVariantMap>

#include <string>

namespace gs::app {

using namespace Qt::StringLiterals;

namespace {

constexpr double kLongSide = 16.0;
constexpr double kShortSide = 9.0;

QString textOf(const std::string& text)
{
    return QString::fromStdString(text);
}

}

std::vector<DraftKeyPlacement> draftKeyLayout(const input::Profile& profile)
{
    const bool portrait = profile.meta.orientation == input::Orientation::Portrait;
    const QSizeF picture = portrait ? QSizeF(kShortSide, kLongSide) : QSizeF(kLongSide, kShortSide);
    std::vector<DraftKeyPlacement> keys;
    for (const QVariant& item : keyHintItems(profile, picture, std::nullopt, true)) {
        const QVariantMap hint = item.toMap();
        const auto index = static_cast<std::size_t>(hint.value(u"control"_s).toInt());
        if (index >= profile.controls.size()) {
            continue;
        }
        const input::Control& control = profile.controls[index];
        QStringList parts;
        for (const QVariant& key : hint.value(u"keys"_s).toList()) {
            const QString text = key.toMap().value(u"text"_s).toString();
            if (!text.isEmpty()) {
                parts.append(text);
            }
        }
        keys.push_back(DraftKeyPlacement{.id = textOf(control.id),
                                         .name = control.name.empty() ? textOf(control.id) : textOf(control.name),
                                         .type = hint.value(u"type"_s).toString(),
                                         .key = parts.join(u' '),
                                         .x = hint.value(u"x"_s).toDouble() / picture.width(),
                                         .y = hint.value(u"y"_s).toDouble() / picture.height(),
                                         .width = hint.value(u"rx"_s).toDouble() * 2.0 / picture.width(),
                                         .height = hint.value(u"ry"_s).toDouble() * 2.0 / picture.height(),
                                         .live = hint.value(u"live"_s).toBool()});
    }
    return keys;
}

QVariantList draftKeyLayoutList(const input::Profile& profile, const QHash<QString, QString>* changes)
{
    QVariantList list;
    for (const DraftKeyPlacement& key : draftKeyLayout(profile)) {
        list.append(QVariantMap{{u"id"_s, key.id},
                                {u"name"_s, key.name},
                                {u"type"_s, key.type},
                                {u"key"_s, key.key},
                                {u"x"_s, key.x},
                                {u"y"_s, key.y},
                                {u"width"_s, key.width},
                                {u"height"_s, key.height},
                                {u"live"_s, key.live},
                                {u"change"_s, changes == nullptr ? QString() : changes->value(key.id)}});
    }
    return list;
}

QVariantList draftFileChangeList(const std::vector<DraftFileChange>& files)
{
    QVariantList list;
    for (const DraftFileChange& file : files) {
        list.append(QVariantMap{{u"path"_s, file.path},
                                {u"state"_s, file.state},
                                {u"added"_s, file.added},
                                {u"removed"_s, file.removed},
                                {u"conflict"_s, file.conflict},
                                {u"created"_s, file.state == u"added"},
                                {u"diff"_s, file.diff}});
    }
    return list;
}

QVariantMap draftPreviewMap(const DraftPreviewFacts& facts)
{
    return {{u"client"_s, facts.client},
            {u"target"_s, facts.target},
            {u"name"_s, facts.name},
            {u"kind"_s, facts.kind},
            {u"files"_s, facts.files},
            {u"beforeKeys"_s, facts.beforeKeys},
            {u"afterKeys"_s, facts.afterKeys},
            {u"added"_s, facts.added},
            {u"removed"_s, facts.removed},
            {u"conflicts"_s, facts.conflicts},
            {u"beforeCount"_s, facts.beforeKeysCount},
            {u"afterCount"_s, facts.afterKeysCount},
            {u"keymap"_s, facts.keymap},
            {u"previewable"_s, facts.previewable},
            {u"fresh"_s, facts.fresh}};
}

}