pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: panel

    property ProfileEditor editor
    property var row: null
    property string iconName
    property string typeText
    property string typeHint
    readonly property string keyId: row !== null ? row.id : ""
    readonly property bool onAtStart: row === null || row.enabled !== false
    readonly property var keyData: {
        if (editor === null || keyId === "")
            return ({ revision: -1, native: -1, addOns: -1, component: "", cells: [], targets: [], params: [],
                      paramsUnreadable: false, attached: [], offers: [], logicFiles: [] })
        return ({ revision: editor.contentRevision,
                  native: ExtensionHost.nativeRevision,
                  addOns: ExtensionHost.addOnsRevision,
                  component: editor.componentOf(keyId),
                  cells: editor.wheelCells(keyId),
                  targets: editor.wheelTargets(keyId),
                  params: editor.behaviorParams(keyId),
                  paramsUnreadable: editor.behaviorParamsUnreadable(keyId),
                  attached: editor.attachmentsOf(keyId),
                  offers: editor.attachable(keyId),
                  logicFiles: editor.keyLogicFiles() })
    }
    readonly property string component: keyData.component ?? ""
    readonly property string placedRef: row !== null ? row.component ?? "" : ""
    readonly property var keyLogicFile: {
        const rows = keyData.logicFiles ?? []
        for (let i = 0; i < rows.length; ++i) {
            if (rows[i].control === keyId)
                return rows[i]
        }
        return null
    }
    readonly property real inset: Theme.size.islandPaddingH

    signal finished()
    signal opened(string ref)
    signal logicRequested(string id)

    function rename() {
        nameField.forceActiveFocus(Qt.ShortcutFocusReason)
        nameField.selectAll()
    }

    function cancelSelection() {
        if (editor !== null)
            editor.select([])
        finished()
    }

    Keys.onEscapePressed: panel.cancelSelection()

    ProfileForm {
        id: propertyForm

        editor: panel.editor
        keyId: panel.keyId
    }

    ProfileForm {
        id: conditionForm

        editor: panel.editor
        keyId: panel.keyId
        behavior: true
    }

    component Group: Item {
        id: group

        property string title
        property string caption
        property string info
        property bool divided: true
        default property alias content: body.data

        width: parent !== null ? parent.width : 0
        implicitHeight: (group.title !== "" ? heading.height + Theme.space.xs + Theme.space.xxs : 0)
                        + body.implicitHeight + 2 * Theme.space.md

        Rectangle {
            objectName: "groupDivider"
            visible: group.divided
            x: panel.inset
            width: parent.width - 2 * panel.inset
            height: Theme.size.stroke
            color: Theme.glass.divider
        }

        Item {
            id: heading

            x: panel.inset
            y: Theme.space.md
            width: parent.width - 2 * panel.inset
            visible: group.title !== ""
            height: Math.max(titleText.implicitHeight, group.info !== "" ? groupInfo.implicitHeight : 0)

            Text {
                id: titleText

                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width - (group.info !== "" ? groupInfo.width + Theme.space.xs : 0))
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: group.title
                color: Theme.colors.textSecondary
                font: Theme.type.capMedium.font
            }

            InfoButton {
                id: groupInfo

                objectName: "groupInfo"
                x: titleText.width + Theme.space.xs + Theme.space.xxs
                anchors.verticalCenter: titleText.verticalCenter
                visible: group.info !== ""
                title: group.title
                info: group.info
            }

            Text {
                anchors.right: parent.right
                anchors.verticalCenter: titleText.verticalCenter
                width: Math.max(0, parent.width - titleText.width - Theme.space.sm
                                - (group.info !== "" ? groupInfo.width + Theme.space.xs : 0))
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: group.caption
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }

        Item {
            id: body

            x: panel.inset
            y: group.title !== "" ? heading.y + heading.height + Theme.space.xs + Theme.space.xxs : Theme.space.md
            width: parent.width - 2 * panel.inset
            implicitHeight: childrenRect.height
        }
    }

    component LineRow: Item {
        id: line

        property string text
        property string info
        default property alias trailing: trailingRow.data

        width: parent !== null ? parent.width : 0
        implicitHeight: Math.max(lineText.implicitHeight, trailingRow.implicitHeight)

        Row {
            anchors.left: parent.left
            anchors.right: trailingRow.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs + Theme.space.xxs

            Text {
                id: lineText

                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width - (line.info !== "" ? lineInfo.width + parent.spacing : 0))
                textFormat: Text.PlainText
                text: line.text
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            InfoButton {
                id: lineInfo

                anchors.verticalCenter: parent.verticalCenter
                visible: line.info !== ""
                title: line.text
                info: line.info
            }
        }

        Row {
            id: trailingRow

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm
        }
    }

    MouseArea {
        anchors.fill: parent
        onPressed: mouse => {
            mouse.accepted = false
            panel.finished()
        }
    }

    Item {
        id: header

        objectName: "propertyHeader"
        width: parent.width
        height: Theme.space.lg + Theme.size.tileLarge + Theme.space.md

        Tile {
            id: tile

            objectName: "propertyTile"
            x: panel.inset
            y: Theme.space.lg
            large: true
            iconName: panel.iconName
            tone: "slate"
        }

        TextField {
            id: nameField

            property string editingId

            objectName: "propertyName"
            x: tile.x + tile.width + Theme.space.md - Theme.space.xs
            y: tile.y - Theme.space.xxs
            width: more.x - x - Theme.space.sm
            height: Theme.size.fieldSmall
            dense: true
            bare: true
            maximumLength: 64
            value: panel.row !== null ? panel.row.name : ""
            font: Theme.type.head.font
            Accessible.name: qsTr("Name")

            onEdited: entered => {
                const id = editingId
                editingId = ""
                if (id !== "" && panel.editor !== null && entered.trim() !== "" && entered !== value)
                    panel.editor.rename(id, entered)
                else
                    nameField.revert()
            }
            onActiveFocusChanged: editingId = activeFocus ? panel.keyId : ""
            onAccepted: panel.finished()
            Keys.onEscapePressed: {
                if (nameField.typed || nameField.replaced)
                    nameField.revert()
                else
                    panel.cancelSelection()
            }
        }

        Text {
            objectName: "propertyType"
            x: tile.x + tile.width + Theme.space.md
            y: nameField.y + nameField.height
            width: more.x - x - Theme.space.sm
            textFormat: Text.PlainText
            text: panel.typeText
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }

        Button {
            id: more

            objectName: "propertyMore"
            x: parent.width - width - panel.inset
            y: tile.y + (tile.height - height) / 2
            small: true
            tone: "ghost"
            iconName: "dots"
            description: qsTr("More")
            toolTip: description
            onClicked: moreMenu.open()

            Menu {
                id: moreMenu

                property bool renaming: false

                x: more.width - width
                y: more.height + Theme.space.xs
                onClosed: {
                    if (renaming) {
                        renaming = false
                        panel.rename()
                    } else {
                        panel.finished()
                    }
                }

                MenuItem {
                    objectName: "renameKey"
                    iconName: "pencil"
                    text: qsTr("Rename")
                    onTriggered: moreMenu.renaming = true
                }

                MenuItem {
                    objectName: "duplicateKey"
                    iconName: "copy"
                    text: qsTr("Duplicate")
                    shortcut: Commands.shortcutText("editor.duplicate")
                    onTriggered: panel.editor.duplicateSelection()
                }

                MenuItem {
                    objectName: "copyKey"
                    iconName: "copy"
                    text: qsTr("Copy")
                    shortcut: "Ctrl+C"
                    onTriggered: panel.editor.copySelection()
                }

                MenuItem {
                    objectName: "pasteKey"
                    iconName: "copy"
                    text: qsTr("Paste in the middle")
                    shortcut: "Ctrl+V"
                    enabled: moreMenu.visible && panel.editor !== null && panel.editor.canPaste()
                    onTriggered: panel.editor.pasteAt(0.5, 0.5)
                }

                MenuSeparator {}

                MenuItem {
                    objectName: "saveAsDefault"
                    iconName: "pin"
                    text: qsTr("Set as default for new keys")
                    enabled: panel.component !== ""
                    onTriggered: panel.editor.saveAsDefault(panel.keyId)
                }

                MenuItem {
                    objectName: "restoreDefault"
                    iconName: "reset"
                    text: qsTr("Restore factory default")
                    enabled: moreMenu.visible && panel.component !== "" && panel.editor.hasSavedDefault(panel.keyId)
                    onTriggered: panel.editor.restoreFactoryDefault(panel.keyId)
                }

                MenuSeparator {}

                MenuItem {
                    objectName: "deleteKey"
                    iconName: "trash"
                    danger: true
                    text: qsTr("Delete")
                    shortcut: Commands.shortcutText("editor.delete")
                    onTriggered: panel.editor.removeSelection()
                }
            }
        }
    }

    Flickable {
        id: properties

        objectName: "propertyForm"
        anchors.fill: parent
        anchors.topMargin: header.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: groupColumn.implicitHeight + Theme.space.md

        MouseArea {
            width: properties.width
            height: Math.max(properties.height, groupColumn.implicitHeight)
            onPressed: mouse => {
                mouse.accepted = false
                panel.finished()
            }
        }

        Column {
            id: groupColumn

            width: properties.width

            Repeater {
                id: rows

                model: propertyForm

                delegate: KeyFieldRow {
                    width: groupColumn.width
                    editor: panel.editor
                    keyId: panel.keyId
                }
            }

            Group {
                objectName: "onAtStart"
                title: ""

                Column {
                    width: parent.width
                    spacing: Theme.space.md

                    LineRow {
                        text: qsTr("On at start")
                        info: qsTr("Off means the key does nothing until the logic turns it on.")

                        Switch {
                            id: startSwitch

                            objectName: "onAtStartSwitch"
                            checked: panel.onAtStart
                            Accessible.name: qsTr("On at start")
                            onToggled: on => {
                                if (panel.editor !== null && panel.keyId !== "")
                                    panel.editor.setValue(panel.keyId, "enabled", on)
                            }
                        }
                    }

                    Repeater {
                        model: conditionForm

                        delegate: KeyFieldRow {
                            width: parent.width
                            editor: panel.editor
                            keyId: panel.keyId
                            compact: true
                        }
                    }
                }
            }

            Group {
                id: wheelGroup

                readonly property bool shown: panel.row !== null && panel.row.type === "actionWheel"
                readonly property var cells: wheelGroup.shown ? panel.keyData.cells : []
                readonly property var targets: wheelGroup.shown ? panel.keyData.targets : []
                readonly property var actions: ["none", "control", "tap", "logic"]

                objectName: "wheelCells"
                visible: shown
                title: qsTr("Cells")
                caption: qsTr("%1 cells").arg(cells.length)

                Column {
                    width: parent.width
                    spacing: Theme.space.sm

                    Slider {
                        objectName: "wheelCellCount"
                        width: parent.width
                        from: 2
                        to: 12
                        stepSize: 1
                        value: wheelGroup.cells.length
                        Accessible.name: qsTr("Cell count")
                        onValueEdited: value => {
                            if (panel.editor !== null)
                                panel.editor.setWheelCellCount(panel.keyId, Math.round(value))
                        }
                    }

                    Repeater {
                        model: wheelGroup.cells

                        delegate: Column {
                            id: cellRow

                            required property var modelData
                            required property int index

                            objectName: "wheelCell"
                            width: parent.width
                            spacing: Theme.space.xs

                            Row {
                                width: parent.width
                                spacing: Theme.space.xs

                                Text {
                                    width: Theme.size.wheelCellIndex
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: (cellRow.index + 1).toString()
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.figures
                                }

                                TextField {
                                    id: cellNameField

                                    objectName: "wheelCellName"
                                    width: (parent.width - Theme.size.wheelCellIndex - 2 * Theme.space.xs) / 2
                                    dense: true
                                    showsMessage: false
                                    value: cellRow.modelData.name ?? ""
                                    placeholderText: qsTr("Name")
                                    Accessible.name: qsTr("Name of cell %1").arg(cellRow.index + 1)
                                    onEdited: entered => {
                                        if (panel.editor !== null && entered !== cellRow.modelData.name)
                                            panel.editor.setWheelCell(panel.keyId, cellRow.index, "name", entered)
                                    }
                                    Keys.onEscapePressed: {
                                        if (cellNameField.typed || cellNameField.replaced)
                                            cellNameField.revert()
                                        else
                                            panel.cancelSelection()
                                    }
                                }

                                Select {
                                    objectName: "wheelCellAction"
                                    width: (parent.width - Theme.size.wheelCellIndex - 2 * Theme.space.xs) / 2
                                    dense: true
                                    model: [qsTr("Empty"), qsTr("Press a component"), qsTr("Tap a spot"), qsTr("Hand to logic")]
                                    currentIndex: wheelGroup.actions.indexOf(cellRow.modelData.action)
                                    Accessible.name: qsTr("What cell %1 does").arg(cellRow.index + 1)
                                    onActivated: index => {
                                        if (panel.editor !== null)
                                            panel.editor.setWheelCell(panel.keyId, cellRow.index, "action",
                                                                      wheelGroup.actions[index])
                                    }
                                }
                            }

                            Select {
                                objectName: "wheelCellControl"
                                visible: cellRow.modelData.action === "control"
                                x: Theme.size.wheelCellIndex + Theme.space.xs
                                width: parent.width - x
                                dense: true
                                model: wheelGroup.targets.map(target => target.name)
                                currentIndex: wheelGroup.targets.findIndex(target => target.id === cellRow.modelData.control)
                                shownText: currentIndex < 0 ? qsTr("Choose a component") : currentText
                                Accessible.name: qsTr("Component for cell %1").arg(cellRow.index + 1)
                                onActivated: index => {
                                    if (panel.editor !== null)
                                        panel.editor.setWheelCell(panel.keyId, cellRow.index, "control",
                                                                  wheelGroup.targets[index].id)
                                }
                            }

                            Text {
                                visible: cellRow.modelData.action === "tap"
                                x: Theme.size.wheelCellIndex + Theme.space.xs
                                width: parent.width - x
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText
                                text: qsTr("Drag dot %1 on the picture").arg(cellRow.index + 1)
                                color: Theme.colors.textTertiary
                                font: Theme.type.cap.font
                            }
                        }
                    }
                }
            }

            Group {
                id: behaviorGroup

                readonly property var params: panel.row !== null && panel.row.type === "behavior"
                                              ? panel.keyData.params : []
                readonly property bool unreadable: panel.row !== null && panel.row.type === "behavior"
                                                    && panel.keyData.paramsUnreadable === true

                objectName: "behaviorParams"
                visible: params.length > 0 || unreadable
                title: qsTr("Parameters")

                DeclaredParams {
                    width: parent.width
                    visible: !behaviorGroup.unreadable
                    editor: panel.editor
                    params: behaviorGroup.params
                    onEdited: (key, json) => panel.editor.setModuleParam(panel.keyId, -1, key, json)
                }

                Text {
                    objectName: "behaviorParamsUnreadable"
                    width: parent.width
                    visible: behaviorGroup.unreadable
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: qsTr("The saved values of this component are nested too deeply to be read, so they cannot be shown here and nothing will be changed.")
                    color: Theme.colors.warningText
                    font: Theme.type.cap.font
                }
            }

            Group {
                id: addOns

                readonly property bool watching: panel.editor !== null && panel.keyId !== ""
                readonly property var attached: watching ? panel.keyData.attached : []
                readonly property var offers: watching ? panel.keyData.offers : []
                readonly property var blank: ({ title: "", extension: "", module: "", enabled: false, available: false,
                                                fits: false, global: false, place: -1, params: [] })
                readonly property int own: attached.filter(item => item.global !== true).length
                readonly property int most: 8

                objectName: "addOns"
                visible: attached.length > 0 || offers.length > 0
                title: qsTr("Add-ons")
                caption: attached.length > 1 ? qsTr("Applied from top to bottom") : ""

                Column {
                    width: parent.width
                    spacing: Theme.space.md

                    Repeater {
                        model: addOns.attached.length

                        delegate: Column {
                            id: addOn

                            required property int index
                            readonly property var modelData: index < addOns.attached.length ? addOns.attached[index]
                                                                                             : addOns.blank
                            readonly property bool fromGlobal: modelData.global === true
                            readonly property int place: modelData.place ?? -1
                            readonly property string note: addOn.fromGlobal
                                                           ? qsTr("Global · change it in this extension's settings on the Extensions page")
                                                           : !modelData.available
                                                           ? qsTr("%1 is not installed or is off").arg(modelData.extension)
                                                           : !modelData.fits ? qsTr("Does not fit this kind of component")
                                                                             : ""

                            objectName: "addOn"
                            width: parent.width
                            spacing: Theme.space.sm

                            LineRow {
                                text: addOn.modelData.title

                                Chip {
                                    objectName: "addOnSource"
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: addOn.modelData.extension !== ""
                                    iconName: "puzzle"
                                    text: addOn.modelData.extension
                                }

                                Switch {
                                    id: addOnSwitch

                                    objectName: "addOnSwitch"
                                    anchors.verticalCenter: parent.verticalCenter
                                    checked: addOn.modelData.enabled
                                    enabled: addOn.modelData.available
                                    Accessible.name: qsTr("Use %1").arg(addOn.modelData.title)
                                    onToggled: on => {
                                        if (panel.editor !== null) {
                                            if (addOn.fromGlobal)
                                                panel.editor.skipGlobal(panel.keyId, addOn.modelData.module, !on)
                                            else
                                                panel.editor.enableAttachment(panel.keyId, addOn.place, on)
                                        }
                                    }
                                }

                                Button {
                                    id: addOnMore

                                    objectName: "addOnMore"
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: !addOn.fromGlobal
                                    tiny: true
                                    tone: "ghost"
                                    iconName: "dots"
                                    description: qsTr("More")
                                    toolTip: description
                                    onClicked: addOnMenu.open()

                                    Menu {
                                        id: addOnMenu

                                        x: addOnMore.width - width
                                        y: addOnMore.height + Theme.space.xs

                                        MenuItem {
                                            objectName: "addOnUp"
                                            text: qsTr("Move up")
                                            enabled: addOn.place > 0
                                            onTriggered: panel.editor.moveAttachment(panel.keyId, addOn.place, -1)
                                        }

                                        MenuItem {
                                            objectName: "addOnDown"
                                            text: qsTr("Move down")
                                            enabled: addOn.place >= 0 && addOn.place < addOns.own - 1
                                            onTriggered: panel.editor.moveAttachment(panel.keyId, addOn.place, 1)
                                        }

                                        MenuSeparator {}

                                        MenuItem {
                                            objectName: "addOnRemove"
                                            iconName: "trash"
                                            danger: true
                                            text: qsTr("Remove")
                                            onTriggered: panel.editor.removeAttachment(panel.keyId, addOn.place)
                                        }
                                    }
                                }
                            }

                            Text {
                                objectName: "addOnNote"
                                width: parent.width
                                visible: text !== ""
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                                text: addOn.note
                                color: addOn.modelData.available && addOn.modelData.fits ? Theme.colors.textTertiary
                                                                                         : Theme.colors.warningText
                                font: Theme.type.cap.font
                            }

                            DeclaredParams {
                                width: parent.width
                                visible: !addOn.fromGlobal && addOn.modelData.available && addOn.modelData.enabled
                                         && addOn.modelData.paramsUnreadable !== true && params.length > 0
                                editor: panel.editor
                                params: addOn.modelData.params ?? []
                                onEdited: (key, json) => panel.editor.setModuleParam(panel.keyId, addOn.place, key, json)
                            }

                            Text {
                                objectName: "addOnParamsUnreadable"
                                width: parent.width
                                visible: !addOn.fromGlobal && addOn.modelData.available
                                         && addOn.modelData.paramsUnreadable === true
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText
                                text: qsTr("The saved values of this add-on are nested too deeply to be read, so they cannot be shown here and nothing will be changed.")
                                color: Theme.colors.warningText
                                font: Theme.type.cap.font
                            }
                        }
                    }

                    Button {
                        id: addAddOn

                        objectName: "addAddOn"
                        visible: addOns.offers.length > 0
                        tiny: true
                        tone: "ghost"
                        iconName: "plus"
                        text: qsTr("Add")
                        enabled: addOns.own < addOns.most
                        toolTip: addOns.own >= addOns.most ? qsTr("A component takes at most %1 add-ons").arg(addOns.most)
                                                           : ""
                        onClicked: offerMenu.open()

                        Menu {
                            id: offerMenu

                            objectName: "addOnOffers"
                            y: addAddOn.height + Theme.space.xs

                            Instantiator {
                                model: addOns.offers

                                delegate: MenuItem {
                                    required property var modelData

                                    objectName: "addOnOffer"
                                    text: modelData.title
                                    shortcut: modelData.extension
                                    onTriggered: panel.editor.addAttachment(panel.keyId, modelData.module)
                                }

                                onObjectAdded: (index, object) => offerMenu.insertItem(index, object as Item)
                                onObjectRemoved: (index, object) => offerMenu.removeItem(object as Item)
                            }
                        }
                    }
                }
            }

            Group {
                objectName: "logicGroup"
                visible: panel.keyId !== "" && panel.editor !== null
                title: qsTr("Logic")

                Column {
                    width: parent.width
                    spacing: Theme.space.md

                    Item {
                        objectName: "keyLogicFile"
                        width: parent.width
                        height: Math.max(keyLogicName.implicitHeight, keyLogicActions.height)
                        visible: panel.keyLogicFile !== null

                        Text {
                            id: keyLogicName

                            objectName: "keyLogicName"
                            anchors.left: parent.left
                            anchors.right: keyLogicActions.left
                            anchors.rightMargin: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: {
                                const row = panel.keyLogicFile
                                const file = String(row !== null ? row.file ?? "" : "").replace(/\\/g, "/")
                                return file.split("/").pop()
                            }
                            elide: Text.ElideMiddle
                            color: Theme.colors.textPrimary
                            font: Theme.type.mono.font
                        }

                        Row {
                            id: keyLogicActions

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Theme.space.sm

                            Chip {
                                objectName: "keyLogicUnreadable"
                                visible: panel.keyLogicFile !== null && panel.keyLogicFile.unreadable === true
                                tone: "warn"
                                text: qsTr("Can't be read")
                            }

                            Chip {
                                objectName: "keyLogicMissing"
                                visible: panel.keyLogicFile !== null && panel.keyLogicFile.onDisk === false
                                text: qsTr("Not on disk")
                            }

                            Chip {
                                objectName: "keyLogicDefault"
                                visible: panel.keyLogicFile !== null && panel.keyLogicFile.default === true
                                tone: "ok"
                                text: qsTr("Default")
                            }

                            Button {
                                objectName: "openKeyLogic"
                                tiny: true
                                iconName: "workflow"
                                text: qsTr("Open")
                                onClicked: panel.logicRequested(panel.keyId)
                            }
                        }
                    }

                    Item {
                        objectName: "logicFile"
                        width: parent.width
                        height: Math.max(logicName.implicitHeight, openButton.implicitHeight)
                        visible: panel.placedRef !== ""

                        Text {
                            id: logicName

                            anchors.left: parent.left
                            anchors.right: openButton.left
                            anchors.rightMargin: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: panel.placedRef
                            elide: Text.ElideMiddle
                            color: Theme.colors.textPrimary
                            font: Theme.type.mono.font
                        }

                        Button {
                            id: openButton

                            objectName: "openComponent"
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            tiny: true
                            iconName: "workflow"
                            text: qsTr("Open")
                            onClicked: panel.opened(panel.placedRef)
                        }
                    }

                    Column {
                        id: codeNameColumn

                        objectName: "codeName"
                        width: parent.width
                        spacing: Theme.space.xs + Theme.space.xxs

                        Text {
                            textFormat: Text.PlainText
                            text: qsTr("Code name")
                            color: Theme.colors.textSecondary
                            font: Theme.type.capMedium.font
                        }

                        TextField {
                            id: codeNameField

                            objectName: "propertyCodeName"
                            width: parent.width
                            dense: true
                            mono: true
                            maximumLength: 64
                            value: panel.keyId
                            placeholderText: qsTr("The logic calls it controls.%1").arg(panel.keyId)
                            Accessible.name: qsTr("Code name")
                            onEdited: entered => {
                                if (panel.editor === null || entered === panel.keyId)
                                    return
                                const problem = panel.editor.codeNameProblem(panel.keyId, entered)
                                errorText = problem
                                if (problem === "")
                                    panel.editor.renameCode(panel.keyId, entered)
                            }
                            onTextEdited: errorText = ""
                            Keys.onEscapePressed: {
                                if (codeNameField.typed || codeNameField.replaced)
                                    codeNameField.revert()
                                else
                                    panel.cancelSelection()
                            }
                        }
                    }

                    Row {
                        id: logicKeyNote

                        objectName: "logicKeyNote"
                        width: parent.width
                        visible: panel.row !== null && panel.row.logicKey === true
                        spacing: Theme.space.xs + Theme.space.xxs

                        Icon {
                            name: "workflow"
                            color: Theme.colors.accentText
                        }

                        Text {
                            width: logicKeyNote.width - Theme.size.icon - logicKeyNote.spacing
                            textFormat: Text.PlainText
                            text: qsTr("Pressing %1 only runs the logic").arg(panel.row !== null ? panel.row.keys : "")
                            color: Theme.colors.textSecondary
                            font: Theme.type.cap.font
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }
    }
}
