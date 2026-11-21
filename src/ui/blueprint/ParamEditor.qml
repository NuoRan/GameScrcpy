pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Column {
    id: editor

    property var spec: ({})
    property var rows: []

    readonly property string fieldName: spec.name ?? ""
    readonly property var types: {
        const list = (spec.types ?? []).slice()
        if (spec.allowExec === true) {
            let found = false
            for (const entry of list) {
                if (String(entry.value ?? "") === "exec")
                    found = true
            }
            if (!found)
                list.push({ value: "exec", text: qsTr("Exec") })
        }
        return list
    }
    readonly property var containers: spec.containers ?? []
    readonly property bool defaults: spec.defaults === true
    readonly property bool allowExec: spec.allowExec === true
    readonly property string newName: (spec.newName ?? "") !== "" ? String(spec.newName) : "NewParam"

    signal edited(var value)

    spacing: Theme.space.xs + Theme.space.xxs

    function reloadRows() {
        const source = spec.value ?? []
        rows = source.map(row => Object.assign({}, row))
    }

    Component.onCompleted: reloadRows()
    onSpecChanged: reloadRows()

    function typeOf(base: string, container: string): string {
        if (container === "list")
            return "list<" + base + ">"
        if (container === "set")
            return "set<" + base + ">"
        if (container === "dict")
            return "dict<text," + base + ">"
        return base
    }

    function freshName(): string {
        const used = rows.map(row => String(row.name ?? ""))
        if (used.indexOf(newName) < 0)
            return newName
        let index = 2
        while (used.indexOf(newName + index) >= 0)
            ++index
        return newName + index
    }

    function indexIn(list: var, wanted: string): int {
        for (let index = 0; index < list.length; ++index) {
            if (String(list[index].value ?? "") === wanted)
                return index
        }
        return -1
    }

    function textOf(list: var, wanted: string): string {
        for (let index = 0; index < list.length; ++index) {
            if (String(list[index].value ?? "") === wanted)
                return list[index].text ?? wanted
        }
        return wanted
    }

    function addText(): string {
        switch (editor.fieldName) {
        case "inputs":
            return qsTr("Add an input")
        case "outputs":
            return qsTr("Add an output")
        case "locals":
            return qsTr("Add a local variable")
        default:
            return qsTr("Add a parameter")
        }
    }

    function defaultTextOf(row: var): string {
        const value = row.default
        if (value === undefined || value === null)
            return ""
        if (typeof value === "boolean")
            return value ? "true" : "false"
        if (typeof value === "number")
            return String(value)
        if (typeof value === "string")
            return value
        const base = String(row.base ?? "")
        if ((base === "point" || base === "region") && typeof value === "object") {
            if (typeof value.x === "number" && typeof value.y === "number") {
                const parts = [value.x, value.y]
                if (base === "region" && typeof value.width === "number" && typeof value.height === "number")
                    parts.push(value.width, value.height)
                return parts.join(", ")
            }
        }
        return JSON.stringify(value)
    }

    function defaultHintOf(row: var): string {
        const base = String(row.base ?? "")
        const container = String(row.container ?? "")
        if (container === "list" || container === "set")
            return "[]"
        if (container === "dict")
            return "{}"
        if (base === "point")
            return qsTr("0.5, 0.5")
        if (base === "region")
            return qsTr("0, 0, 1, 1")
        if (base.startsWith("struct:"))
            return "{}"
        return ""
    }

    function replaceRow(index: int, changes: var, drop: var) {
        const next = rows.map(row => Object.assign({}, row))
        if (index < 0 || index >= next.length)
            return
        Object.assign(next[index], changes)
        for (const key of drop ?? [])
            delete next[index][key]
        rows = next
        editor.edited(next)
    }

    function changeType(index: int, base: string) {
        const row = rows[index]
        if (row === undefined)
            return
        const container = base === "exec" ? "" : String(row.container ?? "")
        replaceRow(index, { base: base, container: container, type: typeOf(base, container) },
                   ["default", "defaultText"])
    }

    function changeContainer(index: int, container: string) {
        const row = rows[index]
        if (row === undefined)
            return
        replaceRow(index, { container: container, type: typeOf(String(row.base ?? "any"), container) },
                   ["default", "defaultText"])
    }

    function addRow() {
        const next = rows.map(row => Object.assign({}, row))
        next.push({ id: "", name: freshName(), type: "bool", base: "bool", container: "" })
        rows = next
        editor.edited(next)
    }

    function removeRow(index: int) {
        const next = rows.map(row => Object.assign({}, row))
        next.splice(index, 1)
        rows = next
        editor.edited(next)
    }

    function moveRow(index: int, delta: int) {
        const target = index + delta
        if (index < 0 || index >= rows.length || target < 0 || target >= rows.length)
            return
        const next = rows.map(row => Object.assign({}, row))
        const held = next[index]
        next[index] = next[target]
        next[target] = held
        rows = next
        editor.edited(next)
    }

    component RowButton: Button {
        id: rowButton

        property int arrowTurn: 0

        small: true
        tone: "ghost"
        contentItem: Icon {
            anchors.centerIn: parent
            name: "chevron-down"
            rotation: rowButton.arrowTurn
            size: Theme.size.iconSmall
            color: rowButton.foreground
        }
    }

    Repeater {
        model: editor.rows

        delegate: Rectangle {
            id: card

            required property var modelData
            required property int index

            readonly property string base: String(card.modelData.base ?? "any")
            readonly property string container: String(card.modelData.container ?? "")
            readonly property string rowName: String(card.modelData.name ?? "")

            objectName: "bpParam_" + editor.fieldName + "_" + card.index
            width: editor.width
            implicitHeight: body.implicitHeight + 2 * Theme.space.sm
            radius: Theme.radius.md
            color: Theme.colors.bgSunken
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault

            Column {
                id: body

                x: Theme.space.sm
                y: Theme.space.sm
                width: parent.width - 2 * Theme.space.sm
                spacing: Theme.space.xs

                Row {
                    width: parent.width
                    spacing: Theme.space.xs

                    TextField {
                        id: nameField

                        objectName: "bpParamName_" + editor.fieldName + "_" + card.index
                        width: parent.width - (moveUp.width + moveDown.width + dropButton.width + 3 * parent.spacing)
                        text: card.rowName
                        placeholderText: editor.newName
                        Accessible.name: qsTr("Name")
                        onEditingFinished: {
                            if (nameField.text !== card.rowName)
                                editor.replaceRow(card.index, { name: nameField.text }, [])
                        }
                    }

                    RowButton {
                        id: moveUp

                        objectName: "bpParamUp_" + editor.fieldName + "_" + card.index
                        arrowTurn: 180
                        enabled: card.index > 0
                        description: qsTr("Move up")
                        onClicked: editor.moveRow(card.index, -1)
                    }

                    RowButton {
                        id: moveDown

                        objectName: "bpParamDown_" + editor.fieldName + "_" + card.index
                        enabled: card.index < editor.rows.length - 1
                        description: qsTr("Move down")
                        onClicked: editor.moveRow(card.index, 1)
                    }

                    Button {
                        id: dropButton

                        objectName: "bpParamDelete_" + editor.fieldName + "_" + card.index
                        small: true
                        tone: "ghost"
                        iconName: "trash-2"
                        description: qsTr("Remove “%1”").arg(card.rowName)
                        onClicked: editor.removeRow(card.index)
                    }
                }

                Row {
                    width: parent.width
                    spacing: Theme.space.xs

                    Select {
                        objectName: "bpParamType_" + editor.fieldName + "_" + card.index
                        width: card.base === "exec" ? parent.width
                                                    : (parent.width - parent.spacing) * 0.58
                        model: editor.types
                        textRole: "text"
                        currentIndex: editor.indexIn(editor.types, card.base)
                        Accessible.name: editor.textOf(editor.types, card.base)
                        Accessible.description: qsTr("Type")
                        onActivated: index => editor.changeType(card.index, String(editor.types[index].value ?? "any"))
                    }

                    Select {
                        objectName: "bpParamContainer_" + editor.fieldName + "_" + card.index
                        width: (parent.width - parent.spacing) * 0.42
                        visible: card.base !== "exec"
                        model: editor.containers
                        textRole: "text"
                        currentIndex: editor.indexIn(editor.containers, card.container)
                        Accessible.name: editor.textOf(editor.containers, card.container)
                        Accessible.description: qsTr("One or many")
                        onActivated: index => editor.changeContainer(card.index,
                                                                     String(editor.containers[index].value ?? ""))
                    }
                }

                Column {
                    width: parent.width
                    spacing: Theme.space.xxs
                    visible: editor.defaults && card.base !== "exec"

                    Text {
                        textFormat: Text.PlainText
                        text: qsTr("Default value")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.micro.size
                        font.weight: Theme.type.micro.weight
                    }

                    Switch {
                        objectName: "bpParamDefaultSwitch_" + editor.fieldName + "_" + card.index
                        visible: card.base === "bool"
                        checked: card.modelData.default === true
                        Accessible.name: qsTr("Default value")
                        onToggled: {
                            const changes = {}
                            changes["default"] = checked
                            editor.replaceRow(card.index, changes, ["defaultText"])
                        }
                    }

                    TextField {
                        id: defaultValue

                        objectName: "bpParamDefault_" + editor.fieldName + "_" + card.index
                        width: parent.width
                        visible: card.base !== "bool" && !card.base.startsWith("object:")
                        mono: true
                        text: editor.defaultTextOf(card.modelData)
                        placeholderText: editor.defaultHintOf(card.modelData)
                        suffix: card.base === "duration" ? qsTr("ms") : ""
                        Accessible.name: qsTr("Default value")
                        onEditingFinished: {
                            if (defaultValue.text !== editor.defaultTextOf(card.modelData))
                                editor.replaceRow(card.index, { defaultText: defaultValue.text }, ["default"])
                        }
                    }
                }
            }
        }
    }

    Button {
        objectName: "bpParamAdd_" + editor.fieldName
        small: true
        tone: "ghost"
        iconName: "plus"
        text: editor.addText()
        Accessible.name: text
        onClicked: editor.addRow()
    }
}
