pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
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
        const made = Object.assign({}, spec, {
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
        delete made.default
        delete made.value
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

                Select {
                    id: kindSelect

                    objectName: "bpVarType"
                    width: parent.width
                    model: editor.types
                    textRole: "text"
                    currentIndex: editor.indexOf(editor.types, editor.kind)
                    Accessible.name: editor.textOf(editor.types, editor.kind)
                    Accessible.description: qsTr("Type")
                    onActivated: index => {
                        const next = String(editor.types[index].value ?? "any")
                        if (next !== editor.kind) {
                            editor.kind = next
                            editor.resetValue()
                        }
                        kindSelect.currentIndex = Qt.binding(() => editor.indexOf(editor.types, editor.kind))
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
                        containerSelect.currentIndex = Qt.binding(() => editor.indexOf(editor.containers, editor.container))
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
                onActivated: index => {
                    editor.keyKind = editor.keyKinds[index].value
                    keySelect.currentIndex = Qt.binding(() => editor.indexOf(editor.keyKinds, editor.keyKind))
                }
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
                checked: editor.keep
                onToggled: editor.keep = keepBox.checked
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
                checked: editor.editable && editor.kindEditable
                onToggled: editor.editable = editableBox.checked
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
