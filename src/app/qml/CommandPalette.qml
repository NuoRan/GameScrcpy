pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

T.Popup {
    id: commandPalette

    required property GlobalSearchField field
    property bool choosing: false
    property var options: []
    property int optionsRow: -1
    property string optionsTitle
    property point pointer
    property bool pointerKnown: false
    readonly property real room: Math.max(Theme.size.menuItem + 2 * Theme.size.menuPadding,
                                          (parent ? parent.height : 0) - y - Theme.space.xxl)

    function escaped(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;")
    }

    function marked(title: string, ranges: var): string {
        let text = ""
        let at = 0
        for (const range of ranges) {
            const start = range[0]
            const end = start + range[1]
            text += escaped(title.slice(at, start)) + "<font color=\"" + Theme.colors.accentText + "\">"
                    + escaped(title.slice(start, end)) + "</font>"
            at = end
        }
        return text + escaped(title.slice(at))
    }

    function restart() {
        choosing = false
        list.currentIndex = 0
    }

    function finish() {
        commandPalette.close()
        commandPalette.field.text = ""
        commandPalette.field.input.focus = false
    }

    function place() {
        if (parent === null)
            return
        const at = field.mapToItem(parent, 0, field.height)
        x = Math.round(at.x) - Theme.size.menuPadding - Theme.size.stroke
        y = Math.round(at.y) + Theme.space.xxs + Theme.size.stroke
        const guardAt = field.mapToItem(fieldGuard.parent, 0, 0)
        fieldGuard.x = Math.round(guardAt.x)
        fieldGuard.y = Math.round(guardAt.y)
    }

    function closeIfLeft() {
        if (!commandPalette.field.searching && !hover.hovered && commandPalette.field.Window.active)
            commandPalette.close()
    }

    function page(): int {
        const view = choosing ? optionList : list
        return Math.max(1, Math.floor(view.height / Theme.size.menuItem))
    }

    function nextOption(from: int, delta: int): int {
        const last = options.length - 1
        const step = delta > 0 ? 1 : -1
        const wanted = Math.max(0, Math.min(last, from + delta))
        for (let index = wanted; index >= 0 && index <= last; index += step) {
            if (options[index].enabled)
                return index
        }
        for (let index = wanted - step; index !== from && index >= 0 && index <= last; index -= step) {
            if (options[index].enabled)
                return index
        }
        return from
    }

    function move(delta: int) {
        if (choosing)
            optionList.currentIndex = nextOption(optionList.currentIndex, delta)
        else if (GlobalSearch.count > 0)
            list.currentIndex = Math.max(0, Math.min(GlobalSearch.count - 1, list.currentIndex + delta))
    }

    function openChoices(): bool {
        const row = list.currentIndex
        const item = list.currentItem as T.AbstractButton
        if (choosing || row < 0 || row >= GlobalSearch.count || item === null)
            return false
        const offered = GlobalSearch.choices(row)
        if (offered.length === 0)
            return false
        options = offered
        optionsRow = row
        optionsTitle = item.text
        let first = options.findIndex(option => option.checked && option.enabled)
        if (first < 0)
            first = options.findIndex(option => option.enabled)
        choosing = true
        optionList.currentIndex = Math.max(0, first)
        return true
    }

    function closeChoices() {
        choosing = false
    }

    function activate() {
        if (choosing) {
            const option = options[optionList.currentIndex]
            if (option === undefined || !option.enabled)
                return
            const row = optionsRow
            GlobalSearch.activate(row, option.key)
            finish()
            return
        }
        const row = list.currentIndex
        if (row < 0 || row >= GlobalSearch.count || openChoices())
            return
        GlobalSearch.activate(row)
        finish()
    }

    function pick(index: int) {
        list.currentIndex = index
        activate()
    }

    function choose(index: int) {
        optionList.currentIndex = index
        activate()
    }

    function pointed(at: point) {
        const moved = pointerKnown && (at.x !== pointer.x || at.y !== pointer.y)
        pointer = at
        pointerKnown = true
        if (!moved)
            return
        const view = choosing ? optionList : list
        const local = view.contentItem.mapFromItem(null, at.x, at.y)
        const index = view.indexAt(local.x, local.y)
        if (index < 0)
            return
        if (!choosing)
            list.currentIndex = index
        else if (options[index].enabled)
            optionList.currentIndex = index
    }

    function press(event: KeyEvent) {
        const plain = (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.ShiftModifier)) === 0
        switch (event.key) {
        case Qt.Key_Up:
            move(-1)
            break
        case Qt.Key_Down:
            move(1)
            break
        case Qt.Key_PageUp:
            move(-page())
            break
        case Qt.Key_PageDown:
            move(page())
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
            activate()
            break
        case Qt.Key_Escape:
            if (choosing)
                closeChoices()
            else
                finish()
            break
        case Qt.Key_Tab:
            if (!plain) {
                event.accepted = false
                return
            }
            if (!choosing)
                openChoices()
            break
        case Qt.Key_Right:
            if (choosing || !plain || field.input.cursorPosition < field.input.length || !openChoices()) {
                event.accepted = false
                return
            }
            break
        case Qt.Key_Left:
            if (!choosing || !plain) {
                event.accepted = false
                return
            }
            closeChoices()
            break
        default:
            event.accepted = false
            return
        }
        event.accepted = true
    }

    objectName: "globalSearch"
    parent: T.Overlay.overlay
    width: Math.max(field.width, Theme.size.searchMax)
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    padding: Theme.size.menuPadding
    modal: false
    focus: false
    closePolicy: T.Popup.CloseOnPressOutsideParent
    readonly property PopupFollower follower: PopupFollower {
        target: commandPalette
        dismissible: true
        holdsInput: true
    }
    onVisibleChanged: {
        if (commandPalette.visible)
            ModalStack.hold(commandPalette)
        else
            ModalStack.release(commandPalette)
    }

    onAboutToShow: {
        place()
        pointerKnown = false
        restart()
        list.positionViewAtBeginning()
    }
    onClosed: {
        if (commandPalette.field.searching)
            commandPalette.field.input.focus = false
    }

    Connections {
        target: commandPalette.parent
        enabled: commandPalette.visible

        function onWidthChanged() {
            commandPalette.place()
        }

        function onHeightChanged() {
            commandPalette.place()
        }
    }

    Connections {
        target: commandPalette.field.parent
        enabled: commandPalette.visible

        function onXChanged() {
            commandPalette.place()
        }

        function onYChanged() {
            commandPalette.place()
        }
    }

    Connections {
        target: commandPalette.field

        function onOpened() {
            GlobalSearch.query = commandPalette.field.text.trim()
            if (!commandPalette.opened)
                commandPalette.open()
        }

        function onKeyPressed(event: KeyEvent) {
            commandPalette.press(event)
        }

        function onTextChanged() {
            GlobalSearch.query = commandPalette.field.text.trim()
            commandPalette.restart()
            if (commandPalette.field.searching && !commandPalette.opened)
                commandPalette.open()
        }

        function onWidthChanged() {
            if (commandPalette.visible)
                commandPalette.place()
        }

        function onSearchingChanged() {
            if (!commandPalette.field.searching)
                Qt.callLater(commandPalette.closeIfLeft)
        }
    }

    Connections {
        target: GlobalSearch

        function onCountChanged() {
            if (list.currentIndex >= GlobalSearch.count)
                list.currentIndex = Math.max(0, GlobalSearch.count - 1)
        }
    }

    contentItem: Item {
        implicitHeight: {
            if (commandPalette.choosing)
                return Math.min(optionHeader.height + commandPalette.options.length * Theme.size.menuItem,
                                commandPalette.room)
            if (GlobalSearch.count === 0)
                return Theme.size.menuItem + 2 * Theme.space.md
            return Math.min(list.contentHeight, commandPalette.room)
        }

        HoverHandler {
            id: hover

            onPointChanged: {
                if (hovered)
                    commandPalette.pointed(point.scenePosition)
            }
        }

        ListView {
            id: list

            anchors.fill: parent
            visible: !commandPalette.choosing && GlobalSearch.count > 0
            clip: true
            model: GlobalSearch
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Results")
            section.property: "groupTitle"
            section.delegate: SectionLabel {
                required property string section

                width: list.width
                leftPadding: Theme.size.menuItemPadding + Theme.space.xxs
                topPadding: Theme.space.md - Theme.space.xxs
                bottomPadding: Theme.space.xs
                text: section
            }

            T.ScrollBar.vertical: ScrollBar {}

            delegate: T.AbstractButton {
                id: row

                required property int index
                required property string kind
                required property string title
                required property string subtitle
                required property var shortcut
                required property var highlights
                required property bool hasChoices
                required property var model

                width: ListView.view.width
                implicitHeight: Theme.size.menuItem
                leftPadding: Theme.size.menuItemPadding
                rightPadding: Theme.size.menuItemPadding
                topPadding: 0
                bottomPadding: 0
                focusPolicy: Qt.NoFocus
                enabled: row.model.enabled
                opacity: row.enabled ? 1 : Theme.disabledOpacity
                text: row.title
                Accessible.name: row.title
                Accessible.description: [row.subtitle, row.shortcut.join(" ")].filter(part => part !== "").join(" · ")
                onClicked: commandPalette.pick(row.index)

                background: Rectangle {
                    radius: Theme.radius.md
                    color: row.ListView.isCurrentItem ? Theme.colors.stateSelected : "transparent"
                }

                contentItem: Item {
                    Icon {
                        id: glyph

                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        name: row.model.icon
                        color: Theme.colors.textSecondary
                    }

                    Text {
                        id: title

                        anchors.left: glyph.right
                        anchors.leftMargin: Theme.size.menuGap
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, Math.min(implicitWidth, trailing.x - x - Theme.size.menuKeyGap))
                        text: commandPalette.marked(row.subtitle !== "" ? row.title + " · " + row.subtitle : row.title,
                                                    row.highlights)
                        textFormat: Text.StyledText
                        color: Theme.colors.textPrimary
                        font: Theme.type.text13.font
                        elide: Text.ElideRight
                    }

                    Row {
                        id: trailing

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.space.md

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: row.shortcut.length > 0
                            textFormat: Text.PlainText
                            text: row.shortcut.join(" ")
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: row.hasChoices
                            name: "cr"
                            color: Theme.colors.textTertiary
                        }
                    }
                }
            }
        }

        Text {
            objectName: "searchEmpty"
            anchors.centerIn: parent
            visible: !commandPalette.choosing && GlobalSearch.count === 0
            textFormat: Text.PlainText
            text: GlobalSearch.query === "" ? qsTr("Type to search commands, settings, profiles, phones and help")
                                            : qsTr("No results")
            color: Theme.colors.textTertiary
            font: Theme.type.text13.font
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }

        Item {
            anchors.fill: parent
            visible: commandPalette.choosing

            T.AbstractButton {
                id: optionHeader

                width: parent.width
                implicitHeight: implicitContentHeight + topPadding + bottomPadding
                topPadding: Theme.space.md - Theme.space.xxs
                bottomPadding: Theme.space.xs
                leftPadding: Theme.size.menuItemPadding + Theme.space.xxs
                rightPadding: Theme.size.menuItemPadding
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                text: commandPalette.optionsTitle
                Accessible.name: qsTr("Back to all results")
                onClicked: commandPalette.closeChoices()

                contentItem: Row {
                    spacing: Theme.space.xs + Theme.space.xxs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "cl"
                        size: Theme.size.iconSmall
                        color: optionHeader.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: optionHeader.text
                        color: optionHeader.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
                        font: Theme.type.micro.font
                    }
                }
            }

            ListView {
                id: optionList

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: optionHeader.bottom
                anchors.bottom: parent.bottom
                clip: true
                model: commandPalette.options
                boundsBehavior: Flickable.StopAtBounds
                Accessible.role: Accessible.List
                Accessible.name: commandPalette.optionsTitle

                T.ScrollBar.vertical: ScrollBar {}

                delegate: T.AbstractButton {
                    id: option

                    required property var modelData
                    required property int index

                    width: ListView.view.width
                    implicitHeight: Theme.size.menuItem
                    leftPadding: Theme.size.menuItemPadding
                    rightPadding: Theme.size.menuItemPadding
                    topPadding: 0
                    bottomPadding: 0
                    enabled: modelData.enabled
                    opacity: enabled ? 1 : Theme.disabledOpacity
                    focusPolicy: Qt.NoFocus
                    text: modelData.title
                    Accessible.checkable: true
                    Accessible.checked: modelData.checked
                    onClicked: commandPalette.choose(index)

                    background: Rectangle {
                        radius: Theme.radius.md
                        color: option.ListView.isCurrentItem && option.enabled ? Theme.colors.stateSelected
                                                                               : "transparent"
                    }

                    contentItem: Item {
                        Item {
                            id: mark

                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.size.menuCheck
                            height: Theme.size.icon

                            Icon {
                                anchors.centerIn: parent
                                visible: option.modelData.checked
                                name: "check"
                                color: Theme.colors.accentText
                            }
                        }

                        Text {
                            anchors.left: mark.right
                            anchors.right: keys.left
                            anchors.leftMargin: Theme.size.menuGap
                            anchors.rightMargin: Theme.size.menuKeyGap
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: option.text
                            color: Theme.colors.textPrimary
                            font: Theme.type.text13.font
                            elide: Text.ElideRight
                        }

                        Text {
                            id: keys

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: (option.modelData.shortcut ?? []).join(" ")
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }
                    }
                }
            }
        }
    }

    background: PopupSurface {}

    Item {
        id: fieldGuard

        parent: T.Overlay.overlay ?? commandPalette
        objectName: "commandPaletteFieldGuard"
        visible: commandPalette.visible
        enabled: false
        width: commandPalette.field.width
        height: commandPalette.field.height
        z: (commandPalette.contentItem?.parentItem?.z ?? 0) + 1
    }

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.motion.fadeIn
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: Theme.motion.fast
        }
    }
}
