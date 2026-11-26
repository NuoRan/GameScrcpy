pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

FocusScope {
    id: panel

    readonly property int inset: Theme.size.trayMenuInset
    readonly property int lane: Theme.size.traySubmenuGap + Theme.size.traySubmenu
    property var entries: []
    property bool submenuLeft: false
    property int current: -1
    property int opened: -1
    property bool inSubmenu: false
    property int subCurrent: -1
    property point pointer: Qt.point(-1, -1)
    readonly property var openedEntry: panel.opened >= 0 && panel.opened < panel.entries.length
                                       ? panel.entries[panel.opened] : null
    readonly property var actions: panel.actionsOf(panel.openedEntry)
    readonly property int cardWidth: card.width
    readonly property int cardHeight: card.height

    signal chosen(var entry)
    signal dismissed()

    implicitWidth: 2 * panel.inset + Theme.size.trayMenu + panel.lane
    implicitHeight: 2 * panel.inset + card.height
    focus: true

    Keys.onPressed: event => {
        event.accepted = panel.press(event.key)
    }

    function reset(entries: var) {
        panel.closeSubmenu()
        panel.entries = entries
        panel.current = -1
        column.forceLayout()
    }

    function selectable(entry: var): bool {
        return entry !== null && entry !== undefined && entry.kind !== "header" && entry.kind !== "separator"
               && entry.kind !== "heading" && entry.enabled !== false
    }

    function step(list: var, from: int, delta: int): int {
        const count = list.length
        let at = from
        for (let n = 0; n < count; ++n) {
            at = at < 0 ? (delta > 0 ? 0 : count - 1) : (at + delta + count) % count
            if (panel.selectable(list[at]))
                return at
        }
        return from
    }

    function commandOf(kind: string): string {
        switch (kind) {
        case "open":
            return "app.mainWindow"
        case "tasks":
            return "hub.tasks"
        case "sponsor":
            return "app.sponsor"
        case "help":
            return "app.help"
        case "phone.mirror":
            return "device.mirror"
        case "phone.show":
            return "device.showWindow"
        case "phone.mute":
            return "device.mute"
        case "phone.disconnect":
            return "device.disconnect"
        }
        return ""
    }

    function actionsOf(entry: var): var {
        if (entry === null || entry === undefined || entry.kind !== "phone")
            return []
        const of = (kind, text, icon, enabled) => ({
            kind: kind === "phone.mirror" ? "phone.show" : kind,
            command: panel.commandOf(kind),
            text: text,
            icon: icon,
            enabled: enabled,
            serial: entry.serial,
            mirrored: entry.mirrored === true
        })
        if (entry.mirrored !== true)
            return [of("phone.mirror", qsTr("Mirror"), "play", true)]
        return [
            of("phone.show", qsTr("Show window"), "monitor", true),
            of("phone.mute", entry.muted === true ? qsTr("Unmute") : qsTr("Mute"), entry.muted === true ? "vol" : "volx",
               entry.audio === true),
            of("phone.disconnect", qsTr("Disconnect"), "unlink", true)
        ]
    }

    function closeSubmenu() {
        panel.opened = -1
        panel.inSubmenu = false
        panel.subCurrent = -1
    }

    function openSubmenu(index: int, keyboard: bool) {
        panel.current = index
        panel.opened = index
        panel.inSubmenu = keyboard
        panel.subCurrent = keyboard ? panel.step(panel.actions, -1, 1) : -1
    }

    function leaveSubmenu() {
        const at = panel.opened
        panel.closeSubmenu()
        panel.current = at
    }

    function activate(index: int, keyboard: bool) {
        const entry = index >= 0 && index < panel.entries.length ? panel.entries[index] : null
        if (!panel.selectable(entry))
            return
        if (entry.kind === "phone") {
            panel.openSubmenu(index, keyboard)
            return
        }
        panel.chosen(entry)
    }

    function chooseAction(index: int) {
        const action = index >= 0 && index < panel.actions.length ? panel.actions[index] : null
        if (panel.selectable(action))
            panel.chosen(action)
    }

    function press(key: int): bool {
        switch (key) {
        case Qt.Key_Escape:
            if (panel.opened >= 0)
                panel.leaveSubmenu()
            else
                panel.dismissed()
            return true
        case Qt.Key_Down:
        case Qt.Key_Up: {
            const delta = key === Qt.Key_Down ? 1 : -1
            if (panel.inSubmenu) {
                panel.subCurrent = panel.step(panel.actions, panel.subCurrent, delta)
            } else {
                const next = panel.step(panel.entries, panel.current, delta)
                panel.closeSubmenu()
                panel.current = next
            }
            return true
        }
        case Qt.Key_Right:
            if (!panel.inSubmenu && panel.current >= 0 && panel.entries[panel.current].kind === "phone")
                panel.openSubmenu(panel.current, true)
            return true
        case Qt.Key_Left:
            if (panel.opened >= 0)
                panel.leaveSubmenu()
            return true
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (panel.inSubmenu)
                panel.chooseAction(panel.subCurrent)
            else
                panel.activate(panel.current, true)
            return true
        }
        return false
    }

    function rowAt(rows: Repeater, y: real): int {
        for (let index = 0; index < rows.count; ++index) {
            const row = rows.itemAt(index)
            if (row !== null && y >= row.y && y < row.y + row.height)
                return index
        }
        return -1
    }

    function aiming(from: point, to: point): bool {
        if (panel.opened < 0 || from.x < 0)
            return false
        const near = (panel.submenuLeft ? submenu.x + submenu.width : submenu.x) - card.x
        const top = submenu.y - card.y
        const bottom = top + submenu.height
        const span = near - from.x
        const moved = to.x - from.x
        if (span === 0 || moved === 0 || (moved > 0) !== (span > 0) || moved / span > 1)
            return false
        const share = moved / span
        return to.y >= from.y + (top - from.y) * share && to.y <= from.y + (bottom - from.y) * share
    }

    function hoverAt(position: point) {
        const from = panel.pointer
        if (from.x === position.x && from.y === position.y)
            return
        panel.pointer = position
        const index = panel.rowAt(rows, position.y - column.y)
        if (index === panel.current || panel.aiming(from, position))
            return
        const entry = index >= 0 ? panel.entries[index] : null
        if (!panel.selectable(entry)) {
            if (panel.opened < 0)
                panel.current = -1
            return
        }
        if (entry.kind === "phone") {
            panel.openSubmenu(index, false)
        } else {
            panel.closeSubmenu()
            panel.current = index
        }
    }

    function hoverSubmenuAt(position: point) {
        const index = panel.rowAt(subRows, position.y - subColumn.y)
        if (index >= 0 && panel.selectable(panel.actions[index])) {
            panel.inSubmenu = true
            panel.subCurrent = index
        }
    }

    MouseArea {
        objectName: "trayOutside"
        anchors.fill: parent
        onPressed: panel.dismissed()
    }

    GlassPanel {
        id: card

        objectName: "trayMenuCard"
        x: panel.inset + (panel.submenuLeft ? panel.lane : 0)
        y: panel.inset
        width: Theme.size.trayMenu
        height: column.implicitHeight + 2 * Theme.size.menuPadding
        level: GlassPanel.Thick
        radius: Theme.radius.lg
        Accessible.role: Accessible.PopupMenu
        Accessible.name: "GameScrcpy"

        MouseArea {
            anchors.fill: parent
        }

        HoverHandler {
            id: cardHover

            onPointChanged: {
                if (cardHover.hovered)
                    panel.hoverAt(cardHover.point.position)
            }
            onHoveredChanged: {
                if (cardHover.hovered)
                    return
                panel.pointer = Qt.point(-1, -1)
                if (panel.opened < 0)
                    panel.current = -1
            }
        }

        Column {
            id: column

            x: Theme.size.menuPadding
            y: Theme.size.menuPadding
            width: parent.width - 2 * Theme.size.menuPadding

            Repeater {
                id: rows

                model: panel.entries

                delegate: Loader {
                    id: row

                    required property var modelData
                    required property int index

                    width: column.width
                    sourceComponent: {
                        switch (row.modelData.kind) {
                        case "header":
                            return headerRow
                        case "separator":
                            return separatorRow
                        case "heading":
                            return headingRow
                        }
                        return itemRow
                    }

                    Component {
                        id: headerRow

                        Item {
                            objectName: "trayHeader"
                            implicitHeight: Theme.space.sm + Theme.size.logo + Theme.size.trayHeaderBottom
                            Accessible.role: Accessible.StaticText
                            Accessible.name: [row.modelData.text, row.modelData.detail ?? ""].filter(part => part !== "")
                                                                                              .join(", ")

                            Logo {
                                id: logo

                                x: Theme.size.menuItemPadding
                                y: Theme.space.sm
                            }

                            Text {
                                anchors.left: logo.right
                                anchors.leftMargin: Theme.space.sm
                                anchors.right: detail.left
                                anchors.rightMargin: Theme.space.sm
                                anchors.verticalCenter: logo.verticalCenter
                                textFormat: Text.PlainText
                                text: row.modelData.text
                                elide: Text.ElideRight
                                font: Theme.type.label.font
                                color: Theme.colors.textPrimary
                            }

                            Text {
                                id: detail

                                objectName: "trayMirroring"
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.size.menuItemPadding
                                anchors.verticalCenter: logo.verticalCenter
                                textFormat: Text.PlainText
                                text: row.modelData.detail ?? ""
                                font: Theme.type.cap.font
                                color: Theme.colors.textTertiary
                            }
                        }
                    }

                    Component {
                        id: separatorRow

                        MenuSeparator {}
                    }

                    Component {
                        id: headingRow

                        MenuLabel {
                            text: row.modelData.text
                        }
                    }

                    Component {
                        id: itemRow

                        MenuItem {
                            objectName: row.modelData.kind === "phone" ? "trayPhone_" + row.modelData.serial
                                                                       : "tray_" + row.modelData.kind
                            text: row.modelData.text
                            iconName: row.modelData.icon ?? ""
                            enabled: row.modelData.enabled !== false
                            checkable: row.modelData.checkable === true
                            checked: row.modelData.checked === true
                            opensMenu: row.modelData.kind === "phone"
                            shortcut: command.shortcut
                            highlighted: row.index === panel.current
                            hoverEnabled: false
                            focusPolicy: Qt.NoFocus
                            activeFocusOnTab: false
                            onClicked: panel.activate(row.index, false)

                            CommandState {
                                id: command

                                command: panel.commandOf(row.modelData.kind)
                            }
                        }
                    }
                }
            }
        }
    }

    GlassPanel {
        id: submenu

        objectName: "traySubmenu"
        visible: panel.opened >= 0
        x: panel.submenuLeft ? panel.inset : card.x + card.width + Theme.size.traySubmenuGap
        y: {
            const row = panel.opened >= 0 ? rows.itemAt(panel.opened) : null
            const top = row !== null ? row.y : 0
            return card.y + Math.max(0, Math.min(top, card.height - submenu.height))
        }
        width: Theme.size.traySubmenu
        height: subColumn.implicitHeight + 2 * Theme.size.menuPadding
        level: GlassPanel.Thick
        radius: Theme.radius.lg
        Accessible.role: Accessible.PopupMenu
        Accessible.name: panel.openedEntry?.name ?? ""

        MouseArea {
            anchors.fill: parent
        }

        HoverHandler {
            id: subHover

            onPointChanged: {
                if (subHover.hovered)
                    panel.hoverSubmenuAt(subHover.point.position)
            }
            onHoveredChanged: {
                if (!subHover.hovered) {
                    panel.inSubmenu = false
                    panel.subCurrent = -1
                }
            }
        }

        Column {
            id: subColumn

            x: Theme.size.menuPadding
            y: Theme.size.menuPadding
            width: parent.width - 2 * Theme.size.menuPadding

            Repeater {
                id: subRows

                model: panel.actions

                delegate: MenuItem {
                    id: subItem

                    required property var modelData
                    required property int index

                    objectName: "traySub_" + subItem.modelData.kind.replace("phone.", "")
                    width: subColumn.width
                    text: subItem.modelData.text
                    iconName: subItem.modelData.icon
                    enabled: subItem.modelData.enabled
                    shortcut: actionCommand.shortcut
                    highlighted: subItem.index === panel.subCurrent
                    hoverEnabled: false
                    focusPolicy: Qt.NoFocus
                    activeFocusOnTab: false
                    onClicked: panel.chooseAction(subItem.index)

                    CommandState {
                        id: actionCommand

                        command: subItem.modelData.command
                        target: subItem.modelData.serial
                    }
                }
            }
        }
    }
}
