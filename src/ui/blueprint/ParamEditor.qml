pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Column {
    id: editor

    property var spec: ({})
    property var rows: []
    property string problem: ""
    property int opened: -1

    readonly property string fieldName: spec.name ?? ""
    readonly property var types: {
        const list = (spec.types ?? []).slice()
        if (spec.allowExec === true && !list.some(entry => String(entry.value ?? "") === "exec"))
            list.push({ value: "exec", text: qsTr("Exec") })
        return list
    }
    readonly property var containers: spec.containers ?? []
    readonly property bool defaults: spec.defaults === true
    readonly property string newName: (spec.newName ?? "") !== "" ? String(spec.newName) : "NewParam"

    signal edited(var value)
    signal problemRaised()

    spacing: Theme.space.xxs

    Component.onCompleted: load()
    onSpecChanged: load()
    onProblemChanged: {
        if (problem === "")
            return
        load()
        editor.problemRaised()
    }

    function load() {
        rows = (spec.value ?? []).map(row => Object.assign({}, row))
        if (opened >= rows.length)
            opened = -1
    }

    function choiceIndex(list: var, value: string): int {
        return list.findIndex(entry => String(entry.value ?? "") === value)
    }

    function choiceText(list: var, value: string): string {
        const found = list.find(entry => String(entry.value ?? "") === value)
        return found !== undefined ? String(found.text ?? value) : value
    }

    function typeText(row: var): string {
        const base = String(row.base ?? "any")
        const container = String(row.container ?? "")
        const name = choiceText(types, base)
        return base === "exec" || container === "" ? name : qsTr("%1 · %2").arg(name).arg(choiceText(containers, container))
    }

    function typeName(base: string, container: string): string {
        switch (container) {
        case "list":
            return "list<" + base + ">"
        case "set":
            return "set<" + base + ">"
        case "dict":
            return "dict<text," + base + ">"
        default:
            return base
        }
    }

    function addLabel(): string {
        if (fieldName === "inputs")
            return qsTr("Add an input")
        if (fieldName === "outputs")
            return qsTr("Add an output")
        if (fieldName === "locals")
            return qsTr("Add a local variable")
        return qsTr("Add a parameter")
    }

    function defaultText(row: var): string {
        const value = row.default
        if (value === undefined || value === null)
            return ""
        if (typeof value === "string")
            return value
        if (typeof value === "number" || typeof value === "boolean")
            return String(value)
        if (typeof value === "object" && typeof value.x === "number" && typeof value.y === "number") {
            const parts = [value.x, value.y]
            if (typeof value.width === "number" && typeof value.height === "number")
                parts.push(value.width, value.height)
            return parts.join(", ")
        }
        return JSON.stringify(value)
    }

    function defaultPlaceholder(row: var): string {
        const container = String(row.container ?? "")
        const base = String(row.base ?? "")
        if (container === "list" || container === "set")
            return "[]"
        if (container === "dict" || base.startsWith("struct:"))
            return "{}"
        if (base === "point")
            return qsTr("0.5, 0.5")
        if (base === "region")
            return qsTr("0, 0, 1, 1")
        return ""
    }

    function publish(next: var) {
        rows = next
        edited(next)
    }

    function change(index: int, changes: var, cleared: var) {
        if (index < 0 || index >= rows.length)
            return
        const next = rows.map(row => Object.assign({}, row))
        const changed = Object.assign({}, next[index], changes)
        next[index] = {}
        for (const key of Object.keys(changed)) {
            if (cleared.indexOf(key) < 0)
                next[index][key] = changed[key]
        }
        publish(next)
    }

    function setBase(index: int, base: string) {
        const container = base === "exec" ? "" : String(rows[index].container ?? "")
        change(index, { base: base, container: container, type: typeName(base, container) }, ["default", "defaultText"])
    }

    function setContainer(index: int, container: string) {
        const base = String(rows[index].base ?? "any")
        change(index, { container: container, type: typeName(base, container) }, ["default", "defaultText"])
    }

    function addRow() {
        const used = rows.map(row => String(row.name ?? ""))
        let name = newName
        for (let number = 2; used.indexOf(name) >= 0; ++number)
            name = newName + number
        opened = -1
        publish(rows.concat([{ id: "", name: name, type: "bool", base: "bool", container: "" }]))
    }

    function removeRow(index: int) {
        opened = opened === index ? -1 : opened > index ? opened - 1 : opened
        publish(rows.filter((row, at) => at !== index))
    }

    function moveRow(index: int, by: int) {
        const target = index + by
        if (target < 0 || target >= rows.length)
            return
        const next = rows.map(row => Object.assign({}, row))
        next.splice(target, 0, next.splice(index, 1)[0])
        opened = opened === index ? target : opened === target ? index : opened
        publish(next)
    }

    Repeater {
        model: editor.rows.length

        delegate: Item {
            id: entry

            required property int index
            readonly property var modelData: editor.rows[index] ?? ({})

            readonly property string base: String(modelData.base ?? "any")
            readonly property string container: String(modelData.container ?? "")
            readonly property string name: String(modelData.name ?? "")
            readonly property bool open: editor.opened === index
            readonly property bool exec: base === "exec"
            readonly property bool switched: base === "bool" && container === ""
            readonly property bool takesDefault: editor.defaults && !exec && !base.startsWith("object:")

            objectName: "bpParam_" + editor.fieldName + "_" + index
            width: editor.width
            height: head.height + (open ? details.height + Theme.space.sm : 0)

            Connections {
                target: editor

                function onProblemRaised() {
                    nameField.revert()
                    valueField.revert()
                }
            }

            Row {
                id: head

                width: entry.width
                height: Theme.size.control
                spacing: Theme.space.xs

                Button {
                    id: expander

                    objectName: "bpParamExpand_" + editor.fieldName + "_" + entry.index
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "ghost"
                    iconName: "chevron-right"
                    rotation: entry.open ? 90 : 0
                    description: entry.open ? qsTr("Hide the details of “%1”").arg(entry.name)
                                            : qsTr("Show the details of “%1”").arg(entry.name)
                    Accessible.name: description
                    onClicked: editor.opened = entry.open ? -1 : entry.index

                    Behavior on rotation {
                        NumberAnimation {
                            duration: Theme.motion.fast
                            easing.type: Easing.OutCubic
                        }
                    }
                }

                TextField {
                    id: nameField

                    objectName: "bpParamName_" + editor.fieldName + "_" + entry.index
                    anchors.verticalCenter: parent.verticalCenter
                    width: head.width - expander.width - typeBox.width - more.width - 3 * head.spacing
                    bare: true
                    dense: true
                    mono: true
                    value: entry.name
                    placeholderText: editor.newName
                    Accessible.name: qsTr("Name")
                    onEdited: entered => {
                        if (entered !== entry.name)
                            editor.change(entry.index, { name: entered }, [])
                    }
                }

                Select {
                    id: typeBox

                    objectName: "bpParamType_" + editor.fieldName + "_" + entry.index
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.numberFieldWide
                    leftPadding: Theme.space.sm + Theme.size.bpMemberMark + Theme.space.sm
                    model: editor.types
                    textRole: "text"
                    currentIndex: editor.choiceIndex(editor.types, entry.base)
                    shownText: editor.typeText(entry.modelData)
                    Accessible.name: displayText
                    Accessible.description: qsTr("Type")
                    onActivated: index => editor.setBase(entry.index, String(editor.types[index].value ?? "any"))

                    Rectangle {
                        x: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.size.bpMemberMark
                        height: Theme.size.bpMemberMark
                        radius: width / 2
                        color: BlueprintLook.pin(BlueprintLook.typeTone(entry.base, entry.container))
                    }
                }

                Button {
                    id: more

                    objectName: "bpParamMore_" + editor.fieldName + "_" + entry.index
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "ghost"
                    iconName: "ellipsis"
                    description: qsTr("More for “%1”").arg(entry.name)
                    Accessible.name: description
                    onClicked: menu.popup(more, 0, more.height)

                    Menu {
                        id: menu

                        objectName: "bpParamMenu_" + editor.fieldName + "_" + entry.index

                        MenuItem {
                            objectName: "bpParamMoveUp"
                            text: qsTr("Move up")
                            enabled: entry.index > 0
                            onTriggered: editor.moveRow(entry.index, -1)
                        }

                        MenuItem {
                            objectName: "bpParamMoveDown"
                            text: qsTr("Move down")
                            enabled: entry.index < editor.rows.length - 1
                            onTriggered: editor.moveRow(entry.index, 1)
                        }

                        MenuSeparator {}

                        MenuItem {
                            objectName: "bpParamRemove"
                            text: qsTr("Delete")
                            iconName: "trash-2"
                            danger: true
                            onTriggered: editor.removeRow(entry.index)
                        }
                    }
                }
            }

            Item {
                id: details

                x: nameField.x
                y: head.height + Theme.space.xxs
                width: entry.width - x - more.width - head.spacing
                height: list.implicitHeight
                visible: entry.open

                Rectangle {
                    width: Theme.size.focusRing
                    height: parent.height
                    color: Theme.colors.strokeDefault
                }

                Column {
                    id: list

                    x: Theme.space.md
                    width: details.width - x
                    spacing: Theme.space.sm

                    Column {
                        width: list.width
                        visible: !entry.exec && editor.containers.length > 1
                        spacing: Theme.space.xs

                        Text {
                            textFormat: Text.PlainText
                            text: qsTr("Container")
                            color: Theme.colors.textSecondary
                            font.pixelSize: Theme.type.caption.size
                        }

                        SegmentedControl {
                            objectName: "bpParamContainer_" + editor.fieldName + "_" + entry.index
                            width: list.width
                            model: editor.containers.map(choice => String(choice.text ?? choice.value ?? ""))
                            currentIndex: Math.max(0, editor.choiceIndex(editor.containers, entry.container))
                            Accessible.name: editor.choiceText(editor.containers, entry.container)
                            Accessible.description: qsTr("Container")
                            onActivated: index => editor.setContainer(entry.index,
                                                                      String(editor.containers[index].value ?? ""))
                        }
                    }

                    Item {
                        width: list.width
                        height: Theme.size.control
                        visible: entry.takesDefault && entry.switched

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: qsTr("Default value")
                            color: Theme.colors.textSecondary
                            font.pixelSize: Theme.type.caption.size
                        }

                        Switch {
                            objectName: "bpParamDefaultSwitch_" + editor.fieldName + "_" + entry.index
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            checked: entry.modelData.default === true
                            Accessible.name: qsTr("Default value")
                            onToggled: on => editor.change(entry.index, { "default": on }, ["defaultText"])
                        }
                    }

                    Column {
                        width: list.width
                        visible: entry.takesDefault && !entry.switched
                        spacing: Theme.space.xs

                        Text {
                            textFormat: Text.PlainText
                            text: qsTr("Default value")
                            color: Theme.colors.textSecondary
                            font.pixelSize: Theme.type.caption.size
                        }

                        TextField {
                            id: valueField

                            objectName: "bpParamDefault_" + editor.fieldName + "_" + entry.index
                            width: list.width
                            dense: true
                            mono: true
                            value: editor.defaultText(entry.modelData)
                            placeholderText: editor.defaultPlaceholder(entry.modelData)
                            suffix: entry.base === "duration" ? qsTr("ms") : ""
                            Accessible.name: qsTr("Default value")
                            onEdited: entered => {
                                if (entered !== editor.defaultText(entry.modelData))
                                    editor.change(entry.index, { defaultText: entered }, ["default"])
                            }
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
        text: editor.addLabel()
        Accessible.name: text
        onClicked: editor.addRow()
    }
}
