pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: editor

    property var spec: ({})
    property bool nameTouched: false
    property string problem: ""

    property string name: ""
    property string kind: "integer"
    property string container: "single"
    property string keyKind: "text"
    property string value: ""
    property string loadedValue: ""
    property string category: ""
    property string description: ""
    property bool keep: false
    property bool editable: false
    property bool constant: false

    readonly property bool creating: (spec.key ?? "") === ""
    readonly property var types: spec.types ?? []
    readonly property var containers: spec.containers ?? []
    readonly property var keyKinds: spec.keyKinds ?? []
    readonly property bool many: container === "list" || container === "dict" || container === "set"
    readonly property bool byName: container === "dict"
    readonly property bool canBeEditable: spec.canBeEditable === true
    readonly property bool kindEditable: kind === "bool" || kind === "int" || kind === "float"
                                         || kind === "duration" || kind === "text" || kind === "point"
                                         || kind === "key" || kind === "component" || kind === "image"

    signal saved(var spec)
    signal removed()
    signal cancelled()

    objectName: "bpVariableEditor"
    implicitWidth: Theme.size.dialogWidth
    implicitHeight: column.implicitHeight + 2 * Theme.space.lg

    Accessible.role: Accessible.Dialog
    Accessible.name: editor.creating ? qsTr("New variable") : qsTr("Variable")

    function indexOf(list: var, wanted: string): int {
        for (let index = 0; index < list.length; ++index) {
            if ((list[index].value ?? "") === wanted)
                return index
        }
        return 0
    }

    function textOf(list: var, wanted: string): string {
        for (let index = 0; index < list.length; ++index) {
            if ((list[index].value ?? "") === wanted)
                return list[index].text ?? wanted
        }
        return wanted
    }

    function hasTypeIn(list: var, wanted: string): bool {
        for (let index = 0; index < list.length; ++index) {
            if (String(list[index].value ?? "") === wanted)
                return true
        }
        return false
    }

    function codeType(entry: var): bool {
        return entry.code === true
    }

    readonly property var typeRows: {
        const rows = []
        for (const entry of editor.types) {
            if (!editor.codeType(entry))
                rows.push({ heading: false, value: String(entry.value ?? ""), text: String(entry.text ?? "") })
        }
        const code = editor.types.filter(entry => editor.codeType(entry))
        if (code.length > 0) {
            rows.push({ heading: true, value: "", text: qsTr("Code types") })
            for (const entry of code)
                rows.push({ heading: false, value: String(entry.value ?? ""), text: String(entry.text ?? "") })
        }
        return rows
    }

    function typeRowOf(wanted: string): int {
        for (let index = 0; index < editor.typeRows.length; ++index) {
            const row = editor.typeRows[index]
            if (row.heading !== true && row.value === wanted)
                return index
        }
        return -1
    }

    function typeOf(base: string, container: string): string {
        if (container === "list")
            return "list<" + base + ">"
        if (container === "set")
            return "set<" + base + ">"
        if (container === "dict")
            return "dict<text," + base + ">"
        return base
    }

    function defaultTextOf(base: string, container: string): string {
        if (container === "list" || container === "set")
            return "[]"
        if (container === "dict")
            return "{}"
        switch (base) {
        case "bool":
            return "false"
        case "int":
        case "float":
        case "duration":
            return "0"
        case "point":
            return "{ \"x\": 0.5, \"y\": 0.5 }"
        case "region":
            return "{ \"x\": 0, \"y\": 0, \"width\": 1, \"height\": 1 }"
        case "color":
            return "#000000"
        default:
            return ""
        }
    }

    function resetValue() {
        editor.value = editor.defaultTextOf(editor.kind, editor.container === "single" ? "" : editor.container)
        editor.loadedValue = editor.value
    }

    function load(next: var) {
        const source = next ?? ({})
        const typeList = source.types ?? []
        name = source.name ?? ""
        nameTouched = false
        const givenKind = String(source.kind ?? "")
        const givenType = String(source.type ?? "")
        kind = editor.hasTypeIn(typeList, givenKind) ? givenKind
             : editor.hasTypeIn(typeList, givenType) ? givenType : "bool"
        container = (source.container ?? "") !== "" ? source.container : "single"
        keyKind = (source.keyKind ?? "") !== "" ? source.keyKind : "text"
        value = source.value === undefined || source.value === null ? "" : String(source.value)
        loadedValue = value
        category = source.category ?? ""
        description = source.description ?? ""
        keep = source.keep === true
        editable = source.editable === true
        constant = source.constant === true
    }

    function payload(): var {
        const made = {}
        for (const key of Object.keys(spec ?? {})) {
            if (key !== "default" && key !== "value")
                made[key] = spec[key]
        }
        Object.assign(made, {
            name: name,
            kind: kind,
            container: container === "single" ? "" : container,
            keyKind: keyKind,
            category: category,
            description: description,
            keep: keep,
            editable: editable && canBeEditable && kindEditable,
            constant: constant
        })
        made.type = editor.typeOf(editor.kind, editor.container === "single" ? "" : editor.container)
        if (editor.value !== editor.loadedValue)
            made.value = editor.value
        return made
    }

    onSpecChanged: load(spec)

    Column {
        id: column

        x: Theme.space.lg
        y: Theme.space.lg
        width: parent.width - 2 * Theme.space.lg
        spacing: Theme.space.md

        Text {
            objectName: "bpVarTitle"
            width: parent.width
            textFormat: Text.PlainText
            text: editor.creating ? qsTr("New variable") : qsTr("Variable")
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.heading.size
            font.weight: Theme.type.heading.weight
            elide: Text.ElideRight
        }

        Text {
            width: parent.width
            visible: (editor.spec.pageTitle ?? "") !== ""
            textFormat: Text.PlainText
            text: editor.spec.pageTitle ?? ""
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
            elide: Text.ElideRight
        }

        Column {
            width: parent.width

            spacing: Theme.space.xs

            Text {
                textFormat: Text.PlainText
                text: qsTr("Name")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            TextField {
                id: nameField

                objectName: "bpVarName"
                Accessible.name: qsTr("Name")
                width: parent.width
                mono: true
                text: editor.name
                placeholderText: qsTr("health")
                errorText: editor.nameTouched && editor.name.trim() === "" ? qsTr("Enter a name") : ""
                onTextEdited: {
                    editor.nameTouched = true
                    editor.name = nameField.text
                }
            }
        }

        Row {
            width: parent.width
            spacing: Theme.space.md

            Column {
                width: (parent.width - Theme.space.md) / 2
                spacing: Theme.space.xs

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Type")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                }

                FocusScope {
                    id: kindField

                    objectName: "bpVarType"
                    width: parent.width
                    height: Theme.size.control
                    activeFocusOnTab: true
                    Accessible.role: Accessible.ComboBox
                    Accessible.name: editor.textOf(editor.types, editor.kind)
                    Accessible.description: qsTr("Type")
                    Accessible.onPressAction: kindPopup.opened ? kindPopup.close() : kindPopup.open()

                    function toggle() {
                        if (kindPopup.opened)
                            kindPopup.close()
                        else
                            kindPopup.open()
                    }

                    Keys.onSpacePressed: kindField.toggle()
                    Keys.onEnterPressed: kindField.toggle()
                    Keys.onReturnPressed: kindField.toggle()
                    Keys.onDownPressed: {
                        if (!kindPopup.opened && kindField.activeFocus)
                            kindPopup.open()
                    }

                    FieldFrame {
                        anchors.fill: parent
                        focused: kindField.activeFocus || kindPopup.visible
                        hovered: kindArea.containsMouse
                    }

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.space.md
                        anchors.right: chevron.left
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: editor.textOf(editor.types, editor.kind)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.label.size
                    }

                    Icon {
                        id: chevron

                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.md
                        anchors.verticalCenter: parent.verticalCenter
                        name: "chevron-down"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textSecondary
                        rotation: kindPopup.visible ? 180 : 0
                    }

                    MouseArea {
                        id: kindArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: kindField.toggle()
                    }

                    T.Popup {
                        id: kindPopup

                        objectName: "bpVarTypePopup"
                        property int current: 0
                        x: 0
                        y: kindField.height + Theme.space.xs
                        width: kindField.width
                        implicitHeight: typeList.implicitHeight + topPadding + bottomPadding
                        padding: Theme.space.xs + Theme.space.xxs
                        margins: Theme.space.sm
                        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
                        focus: true

                        function move(step: int) {
                            if (editor.typeRows.length === 0)
                                return
                            let at = current
                            for (let tries = 0; tries < editor.typeRows.length; ++tries) {
                                at = (at + step + editor.typeRows.length) % editor.typeRows.length
                                if (editor.typeRows[at].heading !== true) {
                                    current = at
                                    return
                                }
                            }
                        }

                        function choose(index: int) {
                            if (index < 0 || index >= editor.typeRows.length || editor.typeRows[index].heading === true)
                                return
                            const next = String(editor.typeRows[index].value ?? "any")
                            close()
                            if (next !== editor.kind) {
                                editor.kind = next
                                editor.resetValue()
                            }
                        }

                        onOpened: current = Math.max(0, editor.typeRowOf(editor.kind))

                        background: PopupSurface {}

                        contentItem: ListView {
                            id: typeList

                            implicitHeight: Math.min(contentHeight, Theme.size.selectListMax)
                            clip: true
                            focus: true
                            model: editor.typeRows
                            currentIndex: kindPopup.current
                            boundsBehavior: Flickable.StopAtBounds

                            T.ScrollBar.vertical: ScrollBar {}

                            Keys.onUpPressed: kindPopup.move(-1)
                            Keys.onDownPressed: kindPopup.move(1)
                            Keys.onReturnPressed: kindPopup.choose(kindPopup.current)
                            Keys.onEnterPressed: kindPopup.choose(kindPopup.current)

                            delegate: Item {
                                id: typeRow

                                required property int index
                                required property var modelData
                                readonly property bool heading: modelData.heading === true
                                readonly property bool current: !heading && String(modelData.value ?? "") === editor.kind

                                objectName: heading ? "bpVarTypeHeading" : "bpVarTypeRow_" + String(modelData.value ?? "")
                                width: ListView.view.width
                                height: heading ? Theme.size.bpSection : Theme.size.menuItem

                                Accessible.role: heading ? Accessible.Heading : Accessible.MenuItem
                                Accessible.name: String(modelData.text ?? "")

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.radius.sm
                                    color: typeRow.heading ? "transparent"
                                           : typeRow.index === kindPopup.current ? Theme.colors.statePress
                                           : typeArea.containsMouse ? Theme.colors.stateHover : "transparent"
                                }

                                Text {
                                    x: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - 2 * x - check.width
                                    textFormat: Text.PlainText
                                    text: typeRow.modelData.text ?? ""
                                    elide: Text.ElideRight
                                    color: typeRow.heading ? Theme.colors.textTertiary : Theme.colors.textPrimary
                                    font.pixelSize: typeRow.heading ? Theme.type.micro.size : Theme.type.label.size
                                    font.weight: typeRow.heading ? Theme.type.micro.weight : Theme.type.label.weight
                                }

                                Icon {
                                    id: check

                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: typeRow.current
                                    name: "check"
                                    size: Theme.size.iconSmall
                                    color: Theme.colors.accentText
                                }

                                MouseArea {
                                    id: typeArea

                                    anchors.fill: parent
                                    enabled: !typeRow.heading
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: kindPopup.choose(typeRow.index)
                                }
                            }
                        }
                    }
                }
            }

            Column {
                width: (parent.width - Theme.space.md) / 2
                spacing: Theme.space.xs

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("One or many")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                }

                Select {
                    id: containerSelect

                    objectName: "bpVarContainer"
                    width: parent.width
                    model: editor.containers
                    textRole: "text"
                    currentIndex: editor.indexOf(editor.containers, editor.container)
                    Accessible.name: editor.textOf(editor.containers, editor.container)
                    Accessible.description: qsTr("One or many")
                    onActivated: index => {
                        const next = String(editor.containers[index].value ?? "single")
                        if (next !== editor.container) {
                            editor.container = next
                            editor.resetValue()
                        }
                    }
                }
            }
        }

        Column {
            width: parent.width
            visible: editor.byName
            spacing: Theme.space.xs

            Text {
                textFormat: Text.PlainText
                text: qsTr("Keys are")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            Select {
                id: keySelect

                objectName: "bpVarKeyType"
                width: parent.width
                model: editor.keyKinds
                textRole: "text"
                currentIndex: editor.indexOf(editor.keyKinds, editor.keyKind)
                Accessible.name: editor.textOf(editor.keyKinds, editor.keyKind)
                Accessible.description: qsTr("Keys are")
                onActivated: index => editor.keyKind = editor.keyKinds[index].value
            }
        }

        Column {
            width: parent.width

            spacing: Theme.space.xs

            Row {
                spacing: Theme.space.xs

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Starting value")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                }

                InfoButton {
                    objectName: "bpVarValueInfo"
                    anchors.verticalCenter: parent.verticalCenter
                    title: qsTr("Starting value")
                    info: qsTr("Written as code, such as 0, \"text\", [] or { x: 0.5, y: 0.5 }")
                }
            }

            TextField {
                id: valueField

                objectName: "bpVarValue"
                Accessible.name: qsTr("Initial value")
                width: parent.width
                mono: true
                text: editor.value
                placeholderText: editor.many ? "[]" : ""
                onTextEdited: editor.value = valueField.text
            }
        }

        Column {
            width: parent.width

            spacing: Theme.space.xs

            Text {
                textFormat: Text.PlainText
                text: qsTr("Category")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            TextField {
                id: categoryField

                objectName: "bpVarCategory"
                Accessible.name: qsTr("Category")
                width: parent.width
                text: editor.category
                placeholderText: qsTr("Battle")
                onTextEdited: editor.category = categoryField.text
            }
        }

        Column {
            width: parent.width

            spacing: Theme.space.xs

            Text {
                textFormat: Text.PlainText
                text: qsTr("Description")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            TextField {
                id: descriptionField

                objectName: "bpVarDescription"
                Accessible.name: qsTr("Description")
                width: parent.width
                text: editor.description
                placeholderText: qsTr("Health of the hero")
                onTextEdited: editor.description = descriptionField.text
            }
        }

        Row {
            spacing: Theme.space.xs

            Checkbox {
                id: keepBox

                objectName: "bpVarKeep"
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Keep it for next time")
                checkState: editor.keep ? Qt.Checked : Qt.Unchecked
                onToggled: on => editor.keep = on
            }

            InfoButton {
                objectName: "bpVarKeepInfo"
                anchors.verticalCenter: parent.verticalCenter
                title: qsTr("Keep it for next time")
                info: qsTr("Saved with the program, so it starts where it ended last time")
            }
        }

        Column {
            width: parent.width
            visible: editor.canBeEditable
            spacing: Theme.space.xs

            Checkbox {
                id: editableBox

                objectName: "bpVarEditable"
                text: qsTr("Change it in the property panel")
                enabled: editor.kindEditable
                checkState: editor.editable && editor.kindEditable ? Qt.Checked : Qt.Unchecked
                onToggled: on => editor.editable = on
            }

            Text {
                objectName: "bpVarEditableNote"
                x: Theme.size.checkbox + Theme.space.sm
                width: parent.width - x
                visible: !editor.kindEditable
                textFormat: Text.PlainText
                text: qsTr("This type cannot be changed in the property panel")
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.micro.size
                wrapMode: Text.Wrap
            }
        }

        Text {
            objectName: "bpVarProblem"
            width: parent.width
            visible: editor.problem !== ""
            textFormat: Text.PlainText
            text: editor.problem
            color: Theme.colors.dangerText
            font.pixelSize: Theme.type.caption.size
            wrapMode: Text.Wrap
        }

        Item {
            width: parent.width
            height: Theme.space.xs
        }

        Row {
            width: parent.width
            spacing: Theme.space.sm
            layoutDirection: Qt.RightToLeft

            Button {
                objectName: "bpVarSave"
                tone: "primary"
                text: qsTr("Save")
                enabled: editor.name.trim() !== ""
                onClicked: editor.saved(editor.payload())
            }

            Button {
                objectName: "bpVarCancel"
                tone: "ghost"
                text: qsTr("Cancel")
                onClicked: editor.cancelled()
            }

            Button {
                objectName: "bpVarDelete"
                tone: "ghost"
                visible: !editor.creating
                text: qsTr("Delete")
                onClicked: editor.removed()
            }
        }
    }
}
