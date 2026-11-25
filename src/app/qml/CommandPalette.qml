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
    property string optionsGroup
    property string optionsTitle
    property string optionsTarget
    property point pointer
    property bool pointerKnown: false
    property var rows: []
    readonly property string query: input.text.trim()
    readonly property bool asksDevice: Commands.currentDevice === "" && DeviceManager.deviceCount > 1
    readonly property int groupLimit: 5
    readonly property real room: Math.max(Theme.size.searchRow + 2 * Theme.space.sm,
                                          Math.min(Theme.size.paletteListMax,
                                                   (parent ? parent.height : 0) - y - Theme.space.xxl
                                                   - bar.height - footer.height
                                                   - (deviceRow.visible ? deviceRow.height : 0)))

    signal settingWanted(string page, string title)
    signal profileWanted(string id)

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

    function rangesOf(title: string): var {
        const needle = commandPalette.query.toLowerCase()
        const at = needle === "" ? -1 : title.toLowerCase().indexOf(needle)
        return at < 0 ? [] : [[at, needle.length]]
    }

    function settingRows(): var {
        const needle = commandPalette.query.toLowerCase()
        if (needle === "")
            return []
        const found = []
        const entries = SettingsCatalog.entries
        for (const path in entries) {
            const entry = entries[path]
            const title = entry.title ?? ""
            if (title.toLowerCase().indexOf(needle) < 0 && (entry.description ?? "").toLowerCase().indexOf(needle) < 0)
                continue
            found.push({ kind: "setting", section: "settings", title: title, highlights: commandPalette.rangesOf(title),
                         subtitle: "", icon: "settings-2", shortcut: [], targetName: "", key: path,
                         page: entry.page ?? "" })
            if (found.length >= commandPalette.groupLimit)
                break
        }
        return found
    }

    function profileRows(): var {
        const needle = commandPalette.query.toLowerCase()
        if (needle === "")
            return []
        return ProfileLibrary.entries.filter(entry => (entry.name ?? "").toLowerCase().indexOf(needle) >= 0)
                                     .slice(0, commandPalette.groupLimit)
                                     .map(entry => ({ kind: "profile", section: "profiles", title: entry.name,
                                                      highlights: commandPalette.rangesOf(entry.name),
                                                      subtitle: "", icon: "layers", shortcut: [], targetName: "",
                                                      key: entry.id }))
    }

    function commandRows(): var {
        const list = []
        const limit = commandPalette.query === "" ? results.count : Math.min(results.count, 2 * commandPalette.groupLimit)
        for (let row = 0; row < limit; ++row) {
            const at = results.index(row, 0)
            const section = results.data(at, CommandModel.SectionRole) ?? ""
            list.push({ kind: results.data(at, CommandModel.KindRole), row: row,
                        section: section === "recent" ? "recent" : "commands",
                        title: results.data(at, CommandModel.TitleRole) ?? "",
                        highlights: results.data(at, CommandModel.HighlightsRole) ?? [],
                        subtitle: results.data(at, CommandModel.SubtitleRole) ?? "",
                        icon: results.data(at, CommandModel.IconRole) ?? "",
                        shortcut: results.data(at, CommandModel.ShortcutRole) ?? [],
                        targetName: results.data(at, CommandModel.TargetNameRole) ?? "" })
        }
        return list
    }

    function rebuild() {
        const next = commandPalette.commandRows().concat(commandPalette.settingRows(), commandPalette.profileRows())
        let previous = ""
        for (const entry of next) {
            entry.heading = entry.section !== previous
            previous = entry.section
        }
        commandPalette.rows = next
        if (list.currentIndex >= commandPalette.rows.length)
            list.currentIndex = Math.max(0, commandPalette.rows.length - 1)
    }

    function sectionTitle(section: string): string {
        switch (section) {
        case "recent":
            return qsTr("Recently used")
        case "settings":
            return qsTr("Settings")
        case "profiles":
            return qsTr("Profiles")
        default:
            return qsTr("Commands")
        }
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
        else if (rows.length > 0)
            list.currentIndex = Math.max(0, Math.min(rows.length - 1, list.currentIndex + delta))
    }

    function openChoices(): bool {
        const entry = rows[list.currentIndex]
        if (choosing || entry === undefined || entry.kind !== "group")
            return false
        options = results.choices(entry.row)
        const at = results.index(entry.row, 0)
        optionsGroup = results.data(at, CommandModel.CommandIdRole)
        optionsTitle = entry.title
        optionsTarget = entry.targetName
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
            results.triggerChoice(optionsGroup, option.commandId)
            close()
            return
        }
        const entry = rows[list.currentIndex]
        if (entry === undefined || openChoices())
            return
        close()
        if (entry.kind === "setting")
            commandPalette.settingWanted(entry.page, entry.title)
        else if (entry.kind === "profile")
            commandPalette.profileWanted(entry.key)
        else
            results.trigger(entry.row)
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
        results.target = ""
        deviceChoice.currentIndex = -1
        pointerKnown = false
        restart()
        rebuild()
        list.positionViewAtBeginning()
    }
    onAboutToHide: deviceChoice.popup.close()

    CommandModel {
        id: results

        query: commandPalette.query
        active: commandPalette.visible
        onModelReset: commandPalette.rebuild()
        onRowsInserted: commandPalette.rebuild()
        onRowsRemoved: commandPalette.rebuild()
        onDataChanged: commandPalette.rebuild()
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
                    commandPalette.restart()
                    commandPalette.rebuild()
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
            id: deviceRow

            visible: commandPalette.asksDevice
            width: parent.width
            height: Theme.size.control + 2 * Theme.space.sm

            Row {
                x: Theme.space.md + Theme.space.xxs
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.md

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Device")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                Select {
                    id: deviceChoice

                    anchors.verticalCenter: parent.verticalCenter
                    model: DeviceManager.sorted
                    textRole: "name"
                    valueRole: "serial"
                    focusPolicy: Qt.TabFocus
                    shownText: results.target === "" ? qsTr("Choose a device")
                                                     : Commands.device(results.target).name ?? ""
                    Accessible.name: qsTr("Device")
                    onActivated: index => {
                        results.target = deviceChoice.valueAt(index)
                        commandPalette.closeChoices()
                    }
                }
            }
        }

        Item {
            width: parent.width
            height: {
                if (commandPalette.choosing)
                    return Math.min(optionHeader.height + commandPalette.options.length * Theme.size.searchRow
                                    + Theme.space.sm, commandPalette.room)
                if (commandPalette.rows.length === 0)
                    return Theme.size.searchRow + 2 * Theme.space.lg
                return Math.min(list.contentHeight + 2 * Theme.space.sm, commandPalette.room)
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
                visible: !commandPalette.choosing && commandPalette.rows.length > 0
                topMargin: Theme.space.xs
                bottomMargin: Theme.space.sm
                clip: true
                model: commandPalette.rows
                boundsBehavior: Flickable.StopAtBounds
                highlightMoveDuration: 0
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Results")

                T.ScrollBar.vertical: ScrollBar {}

                delegate: T.AbstractButton {
                    id: row

                    required property var modelData
                    required property int index
                    readonly property real headingHeight: modelData.heading ? Theme.size.paletteSection : 0

                    width: ListView.view.width
                    implicitHeight: Theme.size.searchRow + headingHeight
                    leftInset: Theme.space.xs + Theme.space.xxs
                    rightInset: Theme.space.xs + Theme.space.xxs
                    topInset: headingHeight
                    leftPadding: Theme.space.md + Theme.space.xxs
                    rightPadding: Theme.space.md + Theme.space.xxs
                    topPadding: headingHeight
                    bottomPadding: 0
                    focusPolicy: Qt.NoFocus
                    text: modelData.title
                    Accessible.description: modelData.targetName
                    onClicked: commandPalette.pick(index)

                    Text {
                        x: Theme.space.md + Theme.space.xxs
                        width: row.width - 2 * x
                        height: row.headingHeight
                        visible: row.modelData.heading
                        verticalAlignment: Text.AlignBottom
                        bottomPadding: Theme.space.xs
                        textFormat: Text.PlainText
                        text: commandPalette.sectionTitle(row.modelData.section)
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                        font.weight: Theme.type.micro.weight
                    }

                    background: Rectangle {
                        radius: Theme.radius.md
                        color: row.ListView.isCurrentItem ? Theme.colors.stateSelected : "transparent"
                    }

                    contentItem: Item {
                        Icon {
                            id: glyph

                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            name: row.modelData.icon
                            size: Theme.size.iconSmall
                            color: Theme.colors.textSecondary
                        }

                        Text {
                            id: title

                            anchors.left: glyph.right
                            anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(0, Math.min(implicitWidth, trailing.x - x - Theme.space.md))
                            text: commandPalette.marked(row.modelData.title, row.modelData.highlights)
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
                            text: row.modelData.subtitle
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
                                width: Math.min(implicitWidth, Theme.size.paletteTarget)
                                visible: text !== ""
                                textFormat: Text.PlainText
                                text: row.modelData.targetName
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                                elide: Text.ElideRight
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: row.modelData.shortcut.length > 0
                                textFormat: Text.PlainText
                                text: row.modelData.shortcut.join(" ")
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                            }

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: row.modelData.kind === "group"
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
                visible: !commandPalette.choosing && commandPalette.rows.length === 0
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
                    text: commandPalette.optionsTarget === ""
                          ? commandPalette.optionsTitle
                          : commandPalette.optionsTitle + " · " + commandPalette.optionsTarget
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
                                text: option.modelData.shortcut.join(" ")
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
