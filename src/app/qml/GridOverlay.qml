pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: overlay

    property var cells: []
    readonly property var chosen: overlay.cells.find(entry => entry.target === true) ?? null
    readonly property int margin: Theme.size.gridMargin
    readonly property real topInset: titleBarItem.height + toolbar.height + Theme.size.gridToolbarGap - overlay.margin
    readonly property int headerHeight: Theme.size.gridHeader
    readonly property int gap: Theme.size.gridMargin
    readonly property int inset: 0
    readonly property bool popupOpen: cellMenu.visible || syncDialog.visible
    readonly property rect noticeArea: notice.visible ? Qt.rect(notice.x, notice.y, notice.width, notice.height)
                                                      : Qt.rect(0, 0, 0, 0)
    readonly property var takenAreas: overlay.cells.filter(entry => entry.separate === true)
                                          .map(entry => Qt.rect(entry.x, entry.y + overlay.headerHeight, entry.width,
                                                                Math.max(0, entry.height - overlay.headerHeight)))
    readonly property int syncGroups: overlay.cells.filter(entry => entry.syncRole === "master").length
    readonly property var syncHues: ["azure", "teal", "rose", "lime", "amber", "orange"].filter(
                                        hue => hue !== Theme.accentTone)

    signal releaseWanted()
    signal backWanted(string serial)

    function toast(text, icon) {
        if (notice.visible)
            notice.close()
        notice.iconName = icon ?? ""
        notice.show(text, "info")
    }

    function cellOf(serial: string): var {
        return overlay.cells.find(entry => entry.serial === serial) ?? null
    }

    function hueOf(tone: int): string {
        return tone >= 0 && overlay.syncHues.length > 0 ? overlay.syncHues[tone % overlay.syncHues.length] : ""
    }

    function openMenu(button: Item, serial: string) {
        cellMenu.serial = serial
        cellMenu.serialAway = overlay.cellOf(serial)?.separate === true
        const corner = button.mapToItem(overlay, button.width, button.height)
        cellMenu.x = corner.x - cellMenu.width
        cellMenu.y = corner.y + Theme.space.xs
        cellMenu.open()
    }

    function openSync(serial: string) {
        if (serial === "")
            return
        internal.syncSerial = serial
        syncDialog.show()
    }

    objectName: "gridOverlay"
    Window.onWindowChanged: internal.attachChrome()
    Component.onCompleted: internal.attachChrome()
    onCellsChanged: {
        if (cellMenu.visible) {
            const entry = overlay.cellOf(cellMenu.serial)
            if (entry === null || (entry.separate === true && !cellMenu.serialAway))
                cellMenu.close()
            cellMenu.serialAway = entry?.separate === true
        }
        if (syncDialog.visible && overlay.cellOf(internal.syncSerial) === null)
            syncDialog.close()
    }

    QtObject {
        id: internal

        property bool chromeAttached: false
        property string syncSerial

        function attachChrome() {
            if (chromeAttached || overlay.Window.window === null)
                return
            chrome.window = overlay.Window.window
            chromeAttached = chrome.attach()
            if (chromeAttached)
                chrome.setHitTestVisible(searchField, true)
        }
    }

    WindowChrome {
        id: chrome

        titleBar: titleBarItem
        minimizeButton: titleBarItem.minimizeButton
        maximizeButton: titleBarItem.maximizeButton
        closeButton: titleBarItem.closeButton
        darkMode: Theme.dark
    }

    Binding {
        target: overlay.Window.window
        property: "color"
        value: Theme.glass.base
        when: overlay.Window.window !== null
    }

    CommandState {
        id: muteCommand

        command: "device.mute"
        target: cellMenu.serial
    }

    AmbientBackdrop {
        objectName: "gridAmbience"
        anchors.fill: parent
        frostSource: true
    }

    TitleBar {
        id: titleBarItem

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        window: overlay.Window.window

        GlobalSearchField {
            id: searchField

            anchors.fill: parent
        }
    }

    CommandPalette {
        field: searchField
    }

    Item {
        id: toolbar

        objectName: "gridToolbar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: overlay.margin
        anchors.rightMargin: overlay.margin
        anchors.top: titleBarItem.bottom
        height: Theme.size.gridToolbar

        Row {
            id: lead

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Rectangle {
                id: who

                readonly property bool aimed: overlay.chosen !== null

                objectName: "gridTargetCapsule"
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: whoRow.implicitWidth + Theme.size.chipPaddingLarge
                               + (aimed ? Theme.space.xs : Theme.size.chipPaddingLarge)
                width: Math.max(0, Math.min(implicitWidth, actions.x - Theme.space.md - syncChip.width))
                height: Theme.size.chipLarge
                radius: height / 2
                color: aimed ? Theme.colors.accentSubtle : Theme.glass.chip
                clip: true

                Row {
                    id: whoRow

                    x: Theme.size.chipPaddingLarge
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.size.chipGap

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "keyboard"
                        size: Theme.size.iconTiny
                        color: who.aimed ? Theme.colors.accentText : Theme.colors.textSecondary
                    }

                    Text {
                        objectName: "gridTargetText"
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: who.aimed ? qsTr("Keys and mouse: %1").arg(overlay.chosen.name)
                                        : qsTr("Click a cell to give it the keys and mouse")
                        elide: Text.ElideRight
                        color: who.aimed ? Theme.colors.accentText : Theme.colors.textSecondary
                        font: Theme.type.smallMedium.font
                    }

                    Button {
                        id: release

                        objectName: "gridRelease"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: who.aimed
                        width: Theme.size.gridRelease
                        height: Theme.size.gridRelease
                        tiny: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Let go of the keys and mouse")
                        toolTip: description
                        onClicked: overlay.releaseWanted()
                    }
                }
            }

            T.AbstractButton {
                id: syncChip

                readonly property int followers: overlay.chosen?.syncCount ?? 0
                readonly property string hue: overlay.hueOf(overlay.chosen?.syncTone ?? -1)

                objectName: "gridSyncCapsule"
                anchors.verticalCenter: parent.verticalCenter
                visible: overlay.chosen?.syncRole === "master"
                implicitWidth: syncRow.implicitWidth + 2 * Theme.size.chipPaddingLarge
                implicitHeight: Theme.size.chipLarge
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                text: qsTr("Syncing · %n", "", syncChip.followers)
                Accessible.name: text
                onClicked: overlay.openSync(overlay.chosen?.serial ?? "")

                Tooltip {
                    y: syncChip.height + Theme.space.xs
                    text: qsTr("Change or stop syncing")
                    wanted: syncChip.hovered && !syncChip.down
                }

                contentItem: Item {
                    Row {
                        id: syncRow

                        anchors.centerIn: parent
                        spacing: Theme.size.chipGap

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "sync"
                            size: Theme.size.iconTiny
                            color: syncChip.hue !== "" && overlay.syncGroups > 1 ? Theme.toneInk(syncChip.hue)
                                                                                   : Theme.colors.textSecondary
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: syncChip.text
                            color: Theme.colors.textSecondary
                            font: Theme.type.smallMedium.font
                        }
                    }
                }

                background: Rectangle {
                    id: syncFace

                    radius: height / 2
                    color: Theme.glass.chip

                    StateLayer {
                        anchors.fill: parent
                        radius: syncFace.radius
                        hovered: syncChip.hovered
                        pressed: syncChip.down
                    }

                    FocusRing {
                        visible: syncChip.visualFocus
                        baseRadius: syncFace.radius
                    }
                }
            }
        }

        Row {
            id: actions

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Button {
                objectName: "gridSync"
                anchors.verticalCenter: parent.verticalCenter
                tone: "ghost"
                small: true
                iconName: "sync"
                text: qsTr("Sync…")
                enabled: overlay.chosen !== null && overlay.chosen.syncRole !== "follower"
                focusPolicy: Qt.TabFocus
                onClicked: overlay.openSync(overlay.chosen?.serial ?? "")
            }

            Button {
                objectName: "gridOwnWindow"
                anchors.verticalCenter: parent.verticalCenter
                tone: "ghost"
                small: true
                iconName: "ext"
                text: qsTr("Open in its own window")
                enabled: overlay.chosen !== null
                focusPolicy: Qt.TabFocus
                onClicked: DeviceManager.showWindow(overlay.chosen?.serial ?? "")
            }
        }
    }

    Repeater {
        model: overlay.cells.length

        delegate: Item {
            id: cell

            required property int index
            readonly property var entry: overlay.cells[index] ?? ({})
            readonly property bool chosen: entry.target === true
            readonly property bool away: entry.separate === true
            readonly property real rate: entry.rate ?? -1

            objectName: "gridCell"
            x: entry.x ?? 0
            y: entry.y ?? 0
            width: entry.width ?? 0
            height: entry.height ?? 0

            Shadows {
                anchors.fill: parent
                radius: Theme.radius.lg
                specs: cell.chosen ? Theme.glass.gridChosenGlow : Theme.glass.cardShadow
            }

            Rectangle {
                objectName: "gridFrame"
                anchors.fill: parent
                radius: Theme.radius.lg
                color: Theme.glass.island
            }

            Rectangle {
                objectName: "gridChosenRing"
                anchors.fill: parent
                anchors.margins: -Theme.size.focusRing
                visible: cell.chosen
                radius: Theme.radius.lg + Theme.size.focusRing
                color: "transparent"
                border.width: Theme.size.focusRing
                border.color: Theme.colors.accent
            }

            Rectangle {
                objectName: "gridPicture"
                x: overlay.inset
                y: overlay.headerHeight
                width: Math.max(0, parent.width - 2 * overlay.inset)
                height: Math.max(0, parent.height - overlay.headerHeight - overlay.inset)
                bottomLeftRadius: Theme.radius.lg
                bottomRightRadius: Theme.radius.lg
                color: cell.away ? Theme.glass.well : Theme.colors.videoBackdrop
            }

            Item {
                objectName: "gridHeader"
                width: parent.width
                height: overlay.headerHeight

                Row {
                    x: Theme.size.gridHeaderPadding
                    anchors.verticalCenter: parent.verticalCenter
                    width: moreButton.x - x - Theme.space.sm
                    spacing: Theme.space.sm

                    StatusPill {
                        objectName: "gridStatusDot"
                        anchors.verticalCenter: parent.verticalCenter
                        tone: cell.entry.tone === "warn" ? "warn" : cell.entry.tone === "ok" ? "ok" : "off"
                    }

                    Text {
                        id: nameText

                        objectName: "gridName"
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width - rateText.implicitWidth - statusText.implicitWidth
                                                       - 3 * parent.spacing - Theme.size.pill)
                        textFormat: Text.PlainText
                        text: cell.entry.name ?? ""
                        elide: Text.ElideRight
                        color: cell.chosen ? Theme.colors.accentText : Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }

                    Text {
                        id: rateText

                        objectName: "gridRate"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: text !== ""
                        textFormat: Text.PlainText
                        text: cell.away ? "—" : cell.rate >= 0 ? qsTr("%1 fps").arg(cell.rate) : "—"
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.figures
                    }

                    Text {
                        id: statusText

                        objectName: "gridStatus"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: text !== ""
                        textFormat: Text.PlainText
                        text: cell.entry.status ?? ""
                        elide: Text.ElideRight
                        color: Theme.colors.warningText
                        font: Theme.type.cap.font
                    }
                }

                ToolbarButton {
                    id: moreButton

                    objectName: "gridMore"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.xs
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.gridMore
                    height: Theme.size.gridMore
                    iconName: "dots"
                    text: qsTr("More")
                    onClicked: overlay.openMenu(moreButton, cell.entry.serial ?? "")
                }
            }

            TapHandler {
                enabled: cell.away
                onDoubleTapped: overlay.backWanted(cell.entry.serial ?? "")
            }

            Column {
                objectName: "gridSeparate"
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: overlay.headerHeight / 2
                visible: cell.away
                spacing: Theme.space.sm

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: qsTr("In its own window")
                    color: Theme.colors.textSecondary
                    font: Theme.type.small.font
                }

                Button {
                    objectName: "gridBringBack"
                    anchors.horizontalCenter: parent.horizontalCenter
                    tiny: true
                    tone: "ghost"
                    iconName: "min2"
                    text: qsTr("Back to the grid")
                    onClicked: overlay.backWanted(cell.entry.serial ?? "")
                }
            }
        }
    }

    Column {
        objectName: "gridEmpty"
        anchors.centerIn: parent
        anchors.verticalCenterOffset: overlay.topInset / 2
        visible: overlay.cells.length === 0
        spacing: Theme.space.lg

        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: "grid"
            size: Theme.size.iconHero
            color: Theme.colors.textTertiary
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            textFormat: Text.PlainText
            text: qsTr("No phone is mirroring")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }
    }

    Menu {
        id: cellMenu

        property string serial
        property bool serialAway: false
        readonly property var entry: overlay.cellOf(cellMenu.serial)
        readonly property string syncRole: cellMenu.entry?.syncRole ?? ""
        readonly property int followers: cellMenu.entry?.syncCount ?? 0

        objectName: "gridCellMenu"
        modal: true
        dim: false

        MenuItem {
            objectName: "gridMenuOwnWindow"
            iconName: "ext"
            text: qsTr("Open in its own window")
            onTriggered: DeviceManager.showWindow(cellMenu.serial)
        }

        CommandMenuItem {
            objectName: "gridMenuMute"
            iconName: "volx"
            commandState: muteCommand
        }

        MenuItem {
            objectName: "gridMenuSync"
            iconName: "sync"
            text: qsTr("Sync…")
            enabled: cellMenu.syncRole !== "follower"
            shortcut: cellMenu.syncRole === "follower" ? qsTr("Following %1").arg(cellMenu.entry?.syncLeader ?? "")
                    : cellMenu.syncRole === "master" ? qsTr("%n phone(s)", "", cellMenu.followers) : ""
            onTriggered: overlay.openSync(cellMenu.serial)
        }

        MenuSeparator {}

        MenuItem {
            objectName: "gridFitMenu"
            iconName: "full"
            text: qsTr("Fit the grid to its cells")
            onTriggered: DeviceManager.fitGrid()
        }
    }

    SyncDialog {
        id: syncDialog

        serial: internal.syncSerial
        onNotified: message => overlay.toast(message, "alert")
    }

    Toast {
        id: notice

        capsule: true
        y: overlay.topInset + overlay.margin + Theme.space.sm
    }
}
