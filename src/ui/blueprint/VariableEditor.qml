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
    property string scope: "file"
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
    readonly property var scopes: spec.scopes ?? []
    readonly property bool sharedScope: creating && (spec.local ?? false) !== true && scopes.length > 0
    readonly property var keyKinds: spec.keyKinds ?? []
    readonly property bool many: container === "list" || container === "dict" || container === "set"
    readonly property bool byName: container === "dict"
    readonly property bool canBeEditable: spec.canBeEditable === true
    readonly property bool kindEditable: kind === "bool" || kind === "int" || kind === "float"
                                         || kind === "duration" || kind === "text" || kind === "point"
                                         || kind === "key" || kind === "component" || kind === "image"
    readonly property var commonKinds: ["bool", "int", "float", "text", "point", "region", "image", "component"]
    readonly property var quickTypes: editor.commonKinds.filter(value => editor.hasTypeIn(editor.types, value))
                                                        .map(value => ({ value: value, text: editor.textOf(editor.types, value) }))

    signal saved(var spec)
    signal removed()
    signal cancelled()

    objectName: "bpVariableEditor"
    implicitWidth: editor.creating ? Theme.size.variableCard : Theme.size.dialogWidth
    implicitHeight: column.implicitHeight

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

    function chooseKind(next: string) {
        if (next === editor.kind)
            return
        editor.kind = next
        editor.resetValue()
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
        scope = String(source.scope ?? "file") === "global" ? "global" : "file"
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
        if (editor.sharedScope && editor.scope === "global")
            made.scope = "global"
        if (editor.value !== editor.loadedValue)
            made.value = editor.value
        return made
    }

    function save() {
        editor.nameTouched = true
        if (editor.name.trim() !== "")
            editor.saved(editor.payload())
    }

    onSpecChanged: load(spec)

    component FieldLabel: Text {
        width: parent ? parent.width : 0
        topPadding: Theme.space.md
        bottomPadding: Theme.space.sm - Theme.space.xxs
        textFormat: Text.PlainText
        color: Theme.colors.textSecondary
        font: Theme.type.capMedium.font
    }

    Column {
        id: column

        width: parent.width

        Item {
            width: parent.width
            height: Theme.size.buttonTiny

            Text {
                objectName: "bpVarTitle"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - closeButton.width - Theme.space.sm
                textFormat: Text.PlainText
                text: editor.creating ? qsTr("New variable") : qsTr("Variable")
                color: Theme.colors.textPrimary
                font: editor.creating ? Theme.type.label.font : Theme.type.head.font
                elide: Text.ElideRight
            }

            Button {
                id: closeButton

                objectName: "bpVarClose"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                tiny: true
                tone: "ghost"
                iconName: "x"
                description: qsTr("Close")
                toolTip: description
                onClicked: editor.cancelled()
            }
        }

        Text {
            width: parent.width
            visible: !editor.creating && (editor.spec.pageTitle ?? "") !== ""
            textFormat: Text.PlainText
            text: editor.spec.pageTitle ?? ""
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
            elide: Text.ElideRight
        }

        Item {
            width: parent.width
            height: nameField.height + Theme.space.sm

            TextField {
                id: nameField

                objectName: "bpVarName"
                y: Theme.space.sm
                width: parent.width
                dense: true
                mono: true
                text: editor.name
                placeholderText: qsTr("health")
                errorText: editor.nameTouched && editor.name.trim() === "" ? qsTr("Enter a name") : ""
                Accessible.name: qsTr("Name")
                Component.onCompleted: {
                    if (editor.creating)
                        Qt.callLater(nameField.forceActiveFocus)
                }
                onTextEdited: {
                    editor.nameTouched = true
                    editor.name = nameField.text
                }
                onAccepted: editor.save()
            }
        }

        Flow {
            id: kindField

            objectName: "bpVarType"
            width: parent.width
            topPadding: Theme.space.md - Theme.space.xxs
            spacing: Theme.space.sm - Theme.space.xxs
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Type")

            Repeater {
                model: editor.quickTypes

                delegate: FilterChip {
                    id: typeChip

                    required property var modelData

                    objectName: "bpVarTypeChip_" + typeChip.modelData.value
                    selected: editor.kind === typeChip.modelData.value
                    dot: BlueprintLook.pin(BlueprintLook.typeTone(typeChip.modelData.value, ""))
                    text: typeChip.modelData.text
                    onClicked: editor.chooseKind(typeChip.modelData.value)
                }
            }

            FilterChip {
                id: moreTypes

                objectName: "bpVarTypeMore"
                readonly property bool other: editor.commonKinds.indexOf(editor.kind) < 0

                selected: moreTypes.other
                dot: moreTypes.other ? BlueprintLook.pin(BlueprintLook.typeTone(editor.kind, "")) : "transparent"
                text: moreTypes.other ? editor.textOf(editor.types, editor.kind) : qsTr("More")
                iconName: "cd"
                onClicked: kindPopup.opened ? kindPopup.close() : kindPopup.open()

                T.Popup {
                    id: kindPopup

                    readonly property PopupFollower follower: PopupFollower {
                        target: kindPopup
                        dismissible: true
                        pressOutside: PopupFollower.Closes
                    }

                    objectName: "bpVarTypePopup"
                    property int current: 0
                    x: 0
                    y: moreTypes.height + Theme.space.xs
                    width: Theme.size.selectWidth
                    implicitHeight: typeList.implicitHeight + topPadding + bottomPadding
                    padding: Theme.size.menuPadding
                    margins: Theme.space.sm
                    closePolicy: T.Popup.CloseOnEscape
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
                        editor.chooseKind(next)
                    }

                    onOpened: current = Math.max(0, editor.typeRowOf(editor.kind))

                    background: PopupSurface {}

                    contentItem: ListView {
                        id: typeList

                        implicitHeight: Math.min(contentHeight, Theme.size.bpPickerList)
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
                                radius: Theme.radius.md
                                color: typeRow.heading ? "transparent"
                                       : typeRow.index === kindPopup.current || typeArea.containsMouse
                                         ? Theme.colors.stateSelected : "transparent"
                            }

                            Rectangle {
                                id: typeDot

                                x: Theme.size.menuItemPadding
                                anchors.verticalCenter: parent.verticalCenter
                                visible: !typeRow.heading
                                width: Theme.size.bpMemberMark
                                height: width
                                radius: width / 2
                                color: BlueprintLook.pin(BlueprintLook.typeTone(String(typeRow.modelData.value ?? ""), ""))
                            }

                            Text {
                                x: typeRow.heading ? Theme.size.menuItemPadding : typeDot.x + typeDot.width + Theme.size.menuGap
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - x - check.width - Theme.size.menuItemPadding
                                textFormat: Text.PlainText
                                text: typeRow.modelData.text ?? ""
                                elide: Text.ElideRight
                                color: typeRow.heading ? Theme.colors.textTertiary : Theme.colors.textPrimary
                                font: typeRow.heading ? Theme.type.micro.font : Theme.type.text13.font
                            }

                            Icon {
                                id: check

                                anchors.right: parent.right
                                anchors.rightMargin: Theme.size.menuItemPadding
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

        Item {
            width: parent.width
            height: containerSelect.height + Theme.space.md - Theme.space.xxs
            visible: editor.containers.length > 0

            SegmentedControl {
                id: containerSelect

                objectName: "bpVarContainer"
                y: Theme.space.md - Theme.space.xxs
                small: true
                model: editor.containers.map(entry => String(entry.text ?? ""))
                currentIndex: editor.indexOf(editor.containers, editor.container)
                Accessible.name: qsTr("One or many")
                onActivated: index => {
                    const next = String(editor.containers[index].value ?? "single")
                    if (next !== editor.container) {
                        editor.container = next
                        editor.resetValue()
                    }
                }
            }
        }

        Item {
            width: parent.width
            height: scopeSelect.height + Theme.space.md - Theme.space.xxs
            visible: editor.sharedScope

            Text {
                id: scopeLabel

                objectName: "bpVarScopeTitle"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: String(editor.spec.scopeTitle ?? "")
                color: Theme.colors.textSecondary
                font: Theme.type.capMedium.font
            }

            SegmentedControl {
                id: scopeSelect

                objectName: "bpVarScope"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - scopeLabel.width - Theme.space.sm
                small: true
                model: editor.scopes.map(entry => String(entry.text ?? ""))
                currentIndex: editor.scope === "global" ? 1 : 0
                Accessible.name: String(editor.spec.scopeTitle ?? "")
                onActivated: index => editor.scope = String(editor.scopes[index].value ?? "file") === "global"
                                        ? "global" : "file"
            }
        }

        Column {
            width: parent.width
            visible: editor.byName

            FieldLabel {
                text: qsTr("Keys are")
            }

            Select {
                id: keySelect

                objectName: "bpVarKeyType"
                width: parent.width
                dense: true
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
            visible: !editor.creating

            Row {
                spacing: Theme.space.sm - Theme.space.xxs

                FieldLabel {
                    width: implicitWidth
                    text: qsTr("Starting value")
                }

                InfoButton {
                    objectName: "bpVarValueInfo"
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Theme.space.sm - Theme.space.xxs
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

            FieldLabel {
                text: qsTr("Category")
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

            FieldLabel {
                text: qsTr("Description")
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

            Row {
                topPadding: Theme.space.md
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
                topPadding: Theme.space.sm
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
                    x: Theme.size.check + Theme.space.sm
                    width: parent.width - x
                    visible: !editor.kindEditable
                    textFormat: Text.PlainText
                    text: qsTr("This type cannot be changed in the property panel")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }
            }
        }

        Text {
            objectName: "bpVarProblem"
            width: parent.width
            visible: editor.problem !== ""
            topPadding: Theme.space.sm
            textFormat: Text.PlainText
            text: editor.problem
            color: Theme.colors.dangerText
            font: Theme.type.cap.font
            wrapMode: Text.Wrap
        }

        Item {
            width: parent.width
            height: actions.height + Theme.space.md

            Button {
                objectName: "bpVarDelete"
                y: Theme.space.md
                visible: !editor.creating
                small: true
                tone: "ghost"
                danger: true
                text: qsTr("Delete")
                onClicked: editor.removed()
            }

            Row {
                id: actions

                anchors.right: parent.right
                y: Theme.space.md
                spacing: Theme.space.sm

                Button {
                    objectName: "bpVarCancel"
                    visible: !editor.creating
                    small: true
                    tone: "ghost"
                    text: qsTr("Cancel")
                    onClicked: editor.cancelled()
                }

                Button {
                    objectName: "bpVarSave"
                    small: true
                    tone: "primary"
                    text: editor.creating ? qsTr("Create") : qsTr("Save")
                    enabled: editor.name.trim() !== ""
                    onClicked: editor.save()
                }
            }
        }
    }
}
