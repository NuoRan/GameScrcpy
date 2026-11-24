pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: page

    property string entryId: ""
    property var opened: null

    readonly property var panel: ExtensionPanels.panels.find(each => each.where === "page"
                                                                    && each.id === page.entryId) ?? null
    readonly property var installed: ExtensionHost.entries.find(each =>
        (each.panels ?? []).some(declared => each.id + "/" + declared.name === page.entryId)) ?? null
    readonly property var entry: page.panel
    readonly property bool gone: page.entryId !== "" && page.panel === null
                                 && (page.installed === null || page.installed.enabled !== true)
    readonly property string title: page.panel !== null ? page.panel.title
                                         : page.installed !== null ? page.installed.name : ""
    readonly property string extensionName: page.panel !== null ? page.panel.extensionName
                                                : page.installed !== null ? page.installed.name : ""
    readonly property string icon: page.panel !== null ? page.panel.icon : ""

    function announce() {
        const wanted = page.visible ? page.entry : null
        const before = page.opened !== null ? page.opened.key : ""
        const after = wanted !== null ? wanted.key : ""
        if (before === after)
            return
        if (page.opened !== null)
            ExtensionPanels.send(page.opened.logic, page.opened.name, "close", "", null)
        page.opened = wanted
        if (wanted !== null)
            ExtensionPanels.send(wanted.logic, wanted.name, "open", "", null)
    }

    objectName: "extensionPage"
    onEntryChanged: page.announce()
    onVisibleChanged: page.announce()
    Component.onDestruction: {
        if (page.opened !== null)
            ExtensionPanels.send(page.opened.logic, page.opened.name, "close", "", null)
    }

    Row {
        id: header

        x: Theme.size.panelPaddingH
        y: Theme.size.panelPaddingV
        width: page.width - 2 * Theme.size.panelPaddingH
        spacing: Theme.space.md

        Tile {
            anchors.verticalCenter: parent.verticalCenter
            large: true
            iconName: page.icon !== "" ? page.icon : "puzzle"
            tone: "azure"
        }

        Column {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, header.width - Theme.size.tileLarge - header.spacing)

            Text {
                objectName: "extensionPageTitle"
                width: parent.width
                textFormat: Text.PlainText
                text: page.title
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.display.size
                font.weight: Theme.type.display.weight
                elide: Text.ElideRight
            }

            Text {
                objectName: "extensionPageExtension"
                width: parent.width
                visible: text !== ""
                textFormat: Text.PlainText
                text: page.extensionName
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.body.size
                elide: Text.ElideRight
            }
        }
    }

    UiPanelView {
        objectName: "extensionPageView"
        x: Theme.size.panelPaddingH - Theme.space.lg
        y: header.y + header.height + Theme.space.lg
        width: Math.min(page.width - 2 * x, Theme.size.readableWidth)
        height: Math.max(0, page.height - y - Theme.size.panelPaddingV)
        visible: !page.gone
        entry: page.panel
        waitingFor: page.installed !== null ? page.installed.name : ""
        onReleased: page.forceActiveFocus()
    }

    Text {
        objectName: "extensionPageGone"
        x: Theme.size.panelPaddingH
        y: header.y + header.height + Theme.space.lg
        width: Math.min(page.width - 2 * x, Theme.size.readableWidth)
        visible: page.gone
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: qsTr("This extension is turned off or was removed, so it cannot draw this page.")
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.label.size
        wrapMode: Text.Wrap
    }
}
