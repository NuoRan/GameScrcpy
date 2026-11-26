pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

T.Popup {
    id: commandPalette

    property bool choosing: false
    property var options: []
    property int optionsRow: -1
    property string optionsTitle
    property point pointer
    property bool pointerKnown: false
    readonly property real room: Math.max(Theme.size.searchRow + 2 * Theme.space.sm,
                                          Math.min(Theme.size.paletteListMax,
                                                   (parent ? parent.height : 0) - y - Theme.space.xxl
                                                   - bar.height - footer.height))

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

    function page(): int {
        const view = choosing ? optionList : list
        return Math.max(1, Math.floor(view.height / Theme.size.searchRow))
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
            close()
            GlobalSearch.activate(row, option.key)
            return
        }
        const row = list.currentIndex
        if (row < 0 || row >= GlobalSearch.count || openChoices())
            return
        close()
        GlobalSearch.activate(row)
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
                close()
            break
        case Qt.Key_Tab:
            if (!choosing && (!plain || !openChoices())) {
                event.accepted = false
                return
            }
            break
        case Qt.Key_Right:
            if (choosing || !plain || input.cursorPosition < input.length || !openChoices()) {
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
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: Math.round((Theme.size.titleBar - Theme.size.titleSearch) / 2) - Theme.space.xs
    width: Math.min(Theme.size.searchPopup, parent ? parent.width - 2 * Theme.space.lg : Theme.size.searchPopup)
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    padding: 0
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    onVisibleChanged: {
        if (commandPalette.visible)
            ModalStack.hold(commandPalette)
        else
            ModalStack.release(commandPalette)
    }

    onAboutToShow: {
        input.clear()
        GlobalSearch.query = ""
        pointerKnown = false
        restart()
        list.positionViewAtBeginning()
    }

    Connections {
        target: GlobalSearch

        function onCountChanged() {
            if (list.currentIndex >= GlobalSearch.count)
                list.currentIndex = Math.max(0, GlobalSearch.count - 1)
        }
    }

    contentItem: Column {
        Item {
            id: bar

            width: parent.width
            height: Theme.size.titleSearch + 2 * Theme.space.xs

            Icon {
                x: Theme.space.md + Theme.space.xxs
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                size: Theme.size.iconSmall
                color: Theme.colors.textTertiary
            }

            T.TextField {
                id: input

                objectName: "globalSearchInput"
                anchors.fill: parent
                leftPadding: Theme.space.md + Theme.space.xxs + Theme.size.iconSmall + Theme.space.sm
                rightPadding: Theme.space.md + escapeHint.width + Theme.space.sm
                topPadding: 0
                bottomPadding: 0
                verticalAlignment: TextInput.AlignVCenter
                focus: true
                color: Theme.colors.textPrimary
                selectionColor: Theme.colors.accentLine
                selectedTextColor: Theme.colors.textPrimary
                placeholderText: qsTr("Search commands, settings, profiles and phones")
                placeholderTextColor: Theme.colors.textTertiary
                font.pixelSize: Theme.type.label.size

                Accessible.role: Accessible.EditableText
                Accessible.name: placeholderText
                Accessible.searchEdit: true

                Keys.onPressed: event => commandPalette.press(event)
                onTextChanged: {
                    GlobalSearch.query = input.text.trim()
                    commandPalette.restart()
                }

                Text {
                    x: input.leftPadding
                    width: input.width - input.leftPadding - input.rightPadding
                    height: input.height
                    visible: input.length === 0 && input.preeditText === ""
                    textFormat: Text.PlainText
                    text: input.placeholderText
                    font: input.font
                    color: input.placeholderTextColor
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
            }

            Keycap {
                id: escapeHint

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                text: "Esc"
            }
        }

        Rectangle {
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }

        Item {
            width: parent.width
            height: {
                if (commandPalette.choosing)
                    return Math.min(optionHeader.height + commandPalette.options.length * Theme.size.searchRow
                                    + Theme.space.sm, commandPalette.room)
                if (GlobalSearch.count === 0)
                    return Theme.size.searchRow + 2 * Theme.space.lg
                return Math.min(list.contentHeight + Theme.space.xs + Theme.space.sm, commandPalette.room)
            }

            HoverHandler {
                onPointChanged: {
                    if (hovered)
                        commandPalette.pointed(point.scenePosition)
                }
            }

            ListView {
                id: list

                anchors.fill: parent
                visible: !commandPalette.choosing && GlobalSearch.count > 0
                topMargin: Theme.space.xs
                bottomMargin: Theme.space.sm
                clip: true
                model: GlobalSearch
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Results")
                section.property: "groupTitle"
                section.delegate: Text {
                    required property string section

                    width: list.width
                    height: Theme.size.paletteSection
                    leftPadding: Theme.space.md + Theme.space.xxs
                    verticalAlignment: Text.AlignBottom
                    bottomPadding: Theme.space.xs
                    textFormat: Text.PlainText
                    text: section
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Theme.type.micro.weight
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
                    implicitHeight: Theme.size.searchRow
                    leftInset: Theme.space.xs + Theme.space.xxs
                    rightInset: Theme.space.xs + Theme.space.xxs
                    leftPadding: Theme.space.md + Theme.space.xxs
                    rightPadding: Theme.space.md + Theme.space.xxs
                    topPadding: 0
                    bottomPadding: 0
                    focusPolicy: Qt.NoFocus
                    enabled: row.model.enabled
                    opacity: row.enabled ? 1 : Theme.disabledOpacity
                    text: row.title
                    Accessible.description: row.subtitle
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
                            size: Theme.size.iconSmall
                            color: Theme.colors.textSecondary
                        }

                        Text {
                            id: title

                            anchors.left: glyph.right
                            anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(0, Math.min(implicitWidth, trailing.x - x - Theme.space.md))
                            text: commandPalette.marked(row.title, row.highlights)
                            textFormat: Text.StyledText
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.label.size
                            font.weight: Theme.type.label.weight
                            elide: Text.ElideRight
                        }

                        Text {
                            anchors.left: title.right
                            anchors.leftMargin: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(0, Math.min(implicitWidth, trailing.x - x - Theme.space.md))
                            visible: text !== ""
                            textFormat: Text.PlainText
                            text: row.subtitle
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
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
                                font.pixelSize: Theme.type.caption.size
                            }

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: row.hasChoices
                                name: "chevron-right"
                                size: Theme.size.iconSmall
                                color: Theme.colors.textTertiary
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: !commandPalette.choosing && GlobalSearch.count === 0
                textFormat: Text.PlainText
                text: qsTr("No results")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.body.size
            }

            Item {
                anchors.fill: parent
                visible: commandPalette.choosing

                T.AbstractButton {
                    id: optionHeader

                    width: parent.width
                    implicitHeight: implicitContentHeight + topPadding + bottomPadding
                    topPadding: Theme.space.sm + Theme.space.xxs
                    bottomPadding: Theme.space.xs
                    leftPadding: Theme.space.md + Theme.space.xxs
                    rightPadding: Theme.space.md + Theme.space.xxs
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    text: commandPalette.optionsTitle
                    Accessible.name: qsTr("Back to all results")
                    onClicked: commandPalette.closeChoices()

                    contentItem: Row {
                        spacing: Theme.space.xs + Theme.space.xxs

                        Icon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "arrow-left"
                            size: Theme.size.iconSmall
                            color: optionHeader.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: optionHeader.text
                            color: optionHeader.hovered ? Theme.colors.textSecondary : Theme.colors.textTertiary
                            font.pixelSize: Theme.type.micro.size
                            font.weight: Theme.type.micro.weight
                        }
                    }
                }

                ListView {
                    id: optionList

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: optionHeader.bottom
                    anchors.bottom: parent.bottom
                    bottomMargin: Theme.space.sm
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
                        implicitHeight: Theme.size.searchRow
                        leftInset: Theme.space.xs + Theme.space.xxs
                        rightInset: Theme.space.xs + Theme.space.xxs
                        leftPadding: Theme.space.md + Theme.space.xxs
                        rightPadding: Theme.space.md + Theme.space.xxs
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
                            Icon {
                                id: mark

                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                name: option.modelData.checked ? "check" : ""
                                size: Theme.size.iconSmall
                                color: Theme.colors.accentText
                            }

                            Text {
                                anchors.left: mark.right
                                anchors.right: keys.left
                                anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                                anchors.rightMargin: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: option.text
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                font.weight: Theme.type.label.weight
                                elide: Text.ElideRight
                            }

                            Text {
                                id: keys

                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: (option.modelData.shortcut ?? []).join(" ")
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }

        Item {
            id: footer

            width: parent.width
            height: Theme.size.paletteFooter

            Row {
                x: Theme.space.md + Theme.space.xxs
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.lg + Theme.space.xxs

                Hint {
                    keys: ["↑", "↓"]
                    label: qsTr("Select")
                }

                Hint {
                    keys: ["Enter"]
                    label: commandPalette.choosing ? qsTr("Apply") : qsTr("Run")
                }

                Hint {
                    keys: [commandPalette.choosing ? "←" : "Tab"]
                    label: commandPalette.choosing ? qsTr("Back") : qsTr("Options")
                }
            }
        }
    }

    background: PopupSurface {
        radius: Theme.radius.lg
    }

    T.Overlay.modal: Item {}

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.enterScale
                to: 1
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.exit
        }
    }

    component Hint: Row {
        id: hint

        property list<string> keys
        property string label

        spacing: Theme.space.xs + Theme.space.xxs

        Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs

            Repeater {
                model: hint.keys

                delegate: Keycap {
                    required property string modelData

                    text: modelData
                }
            }
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: hint.label
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }
    }
}
