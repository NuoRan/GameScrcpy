#include "ExtensionAdditions.h"

#include "ExtensionHost.h"

#include <gs/script/Services.h>

#include <QStringList>

#include <cstddef>
#include <string>

namespace gs::app {

namespace {

QString placeToken(ext::PanelPlace where)
{
    const std::string_view name = ext::kPanelPlaceNames[static_cast<std::size_t>(where)];
    return QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size()));
}

bool isMenuPlace(ext::PanelPlace where) noexcept
{
    return where == ext::PanelPlace::Menu || where == ext::PanelPlace::ContextMenu || where == ext::PanelPlace::Tray;
}

}

std::vector<ExtensionAddition> extensionAdditions(const ext::Manifest& manifest, const QString& language)
{
    std::vector<ExtensionAddition> additions;
    const QString id = QString::fromStdString(manifest.id);
    for (const ext::PanelContribution& panel : manifest.contributes.panels) {
        ExtensionAddition addition{
            .kind = QStringLiteral("panel"),
            .title = extensionText(manifest, "panels." + panel.name + ".title", panel.title, language),
            .detail = {},
            .location = QStringLiteral("panel.") + placeToken(panel.where),
            .id = id + u'/' + QString::fromStdString(panel.name)};
        if (isMenuPlace(panel.where)) {
            addition.kind = QStringLiteral("menu");
            addition.location = QStringLiteral("menu");
        } else if (panel.where == ext::PanelPlace::Status) {
            addition.kind = QStringLiteral("status");
            addition.location = QStringLiteral("status");
        }
        additions.push_back(std::move(addition));
    }
    for (const ext::ThemeContribution& theme : manifest.contributes.themes) {
        additions.push_back(
            {.kind = QStringLiteral("theme"),
             .title = extensionText(manifest, "themes." + theme.name + ".name", theme.name, language),
             .detail = {},
             .location = QStringLiteral("appearance"),
             .id = id + u'/' + QString::fromStdString(theme.name)});
    }
    if (manifest.contributes.native) {
        for (const ext::NativeNode& node : manifest.contributes.native->nodes) {
            additions.push_back(
                {.kind = QStringLiteral("block"),
                 .title = QString::fromStdString(script::nodePath(manifest.id, node.name)),
                 .detail = extensionText(manifest, "nodes." + node.name + ".description", node.description, language),
                 .location = QStringLiteral("blueprint"),
                 .id = QString::fromStdString(script::nodePath(manifest.id, node.name))});
        }
    }
    for (const ext::SettingDeclaration& setting : manifest.settings) {
        additions.push_back(
            {.kind = QStringLiteral("setting"),
             .title = extensionText(manifest, "settings." + setting.key + ".title", setting.title, language),
             .detail = {},
             .location = QStringLiteral("settings"),
             .id = extensionSettingPath(manifest.id, setting.key)});
    }
    return additions;
}

QVariantList extensionAdditionList(const ext::Manifest& manifest, const QString& language)
{
    QVariantList list;
    for (const ExtensionAddition& addition : extensionAdditions(manifest, language)) {
        list.append(QVariantMap{{QStringLiteral("kind"), addition.kind},
                                {QStringLiteral("title"), addition.title},
                                {QStringLiteral("detail"), addition.detail},
                                {QStringLiteral("location"), addition.location},
                                {QStringLiteral("id"), addition.id}});
    }
    return list;
}

}