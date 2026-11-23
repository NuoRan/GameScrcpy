pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.Popup {
    id: editor

    property var model: null
    property string typeName: ""
    property string problem: ""
    property var info: ({})
    property int openField: -1

    readonly property string kind: info.kind ?? ""
    readonly property bool readOnly: info.readOnly === true
    readonly property var bases: info.bases ?? []
    readonly property string base: info.base ?? ""
    readonly property var fields: info.fields ?? []
    readonly property var options: info.options ?? []
    readonly property var members: info.members ?? []
    readonly property var params: info.params ?? []
    readonly property var paramField: info.paramField ?? ({})
    readonly property string shownName: (info.name ?? "") !== "" ? String(info.name) : typeName

    function showType(name: string) {
        typeName = name
        problem = ""
        openField = -1
        refresh()
        open()
    }

    function refresh() {
        info = model !== null && typeName !== "" ? model.typeInfo(typeName) : ({})
    }

    function edit(field: string, value: var) {
        if (model === null || typeName === "" || readOnly)
            return
        problem = model.editType(typeName, field, value)
        refresh()
        if (problem === "" && (field === "delete" || field === "name"))
            close()
    }

    function kindName(): string {
        return kind === "struct" ? qsTr("Structure")
             : kind === "enum" ? qsTr("Enum")
             : kind === "dispatcher" ? qsTr("Event dispatcher")
             : kind === "class" ? qsTr("Class") : ""
    }

    function typeChoices(): var {
        const list = editor.info.types ?? []
        return list.length > 0 ? list : [{ value: "any", text: "any" }]
    }

    function containerChoices(): var {
        const list = editor.info.containers ?? []
        return list.length > 0 ? list : [{ value: "", text: qsTr("One") }]
    }

    function fieldTypeOf(base: string, container: string): string {
        if (container === "list")
            return "list<" + base + ">"
        if (container === "set")
            return "set<" + base + ">"
        if (container === "dict")
            return "dict<text," + base + ">"
        return base
    }

    function setFieldType(row: var, base: string, container: string) {
        editor.edit("field." + row.name + ".type", editor.fieldTypeOf(base, container))
    }

    function textOfChoices(list: var, wanted: string): string {
        for (let index = 0; index < list.length; ++index) {
            if (String(list[index].value ?? "") === wanted)
                return list[index].text ?? wanted
        }
        return wanted
    }

    function indexOfChoices(list: var, wanted: string): int {
        for (let index = 0; index < list.length; ++index) {
            if (String(list[index].value ?? "") === wanted)
                return index
        }
        return -1
    }

    function baseChoices(): var {
        const list = [{ value: "", text: qsTr("None") }]
        for (const name of editor.bases) {
            if (name !== editor.typeName)
                list.push({ value: name, text: name })
        }
        return list
    }

    objectName: "bpTypeEditor"
    parent: T.Overlay.overlay
    x: parent ? Math.max(Theme.space.md, (parent.width - width) / 2) : 0
    y: parent ? Math.max(Theme.space.md, (parent.height - height) / 2) : 0
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape
    width: Math.min(parent ? parent.width - 2 * Theme.space.xl : Theme.size.workbenchSidebar,
                    Theme.size.workbenchSidebar + Theme.size.bpSection * 6)
    height: Math.min((contentItem ? contentItem.implicitHeight : 0) + 2 * Theme.space.lg,
                     parent ? parent.height - 2 * Theme.space.xl : Theme.size.workbenchCode)
    padding: Theme.space.lg
    background: Rectangle {
        radius: Theme.radius.lg
        color: Theme.colors.bgElevated
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeDefault
    }

    contentItem: Flickable {
        id: scroller

        implicitHeight: content.implicitHeight
        contentWidth: content.width
        contentHeight: content.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        interactive: contentHeight > height

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: content

            width: scroller.width
            spacing: Theme.space.md

            Row {
                width: parent.width
                spacing: Theme.space.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: editor.kind === "enum" ? "layers" : "square"
                    size: Theme.size.iconSmall
                    color: Theme.colors.accentText
                }

                Text {
                    id: heading

                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - parent.spacing - Theme.size.iconSmall - closeButton.width
                    textFormat: Text.PlainText
                    text: editor.shownName
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.heading.size
                    font.weight: Theme.type.heading.weight
                }

                Button {
                    id: closeButton

                    objectName: "bpTypeEditorClose"
                    tone: "ghost"
                    small: true
                    iconName: "x"
                    description: qsTr("Close")
                    onClicked: editor.close()
                }
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: editor.kindName()
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }

            Text {
                objectName: "bpTypeEditorReadOnly"

                width: parent.width
                visible: editor.readOnly
                textFormat: Text.PlainText
                text: qsTr("Defined in code; this type is read-only here")
                wrapMode: Text.Wrap
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            Text {
                width: parent.width
                visible: editor.problem !== ""
                textFormat: Text.PlainText
                text: editor.problem
                wrapMode: Text.Wrap
                color: Theme.colors.danger
                font.pixelSize: Theme.type.caption.size
            }

            DetailField {
                width: parent.width
                visible: !editor.readOnly
                spec: ({ name: "name", label: qsTr("Name"), kind: "text", value: editor.shownName })
                onEdited: value => editor.edit("name", value)
            }

            DetailField {
                width: parent.width
                visible: editor.kind === "class"
                spec: ({ name: "base", label: qsTr("Parent class"), kind: "choice", value: editor.base,
                         choices: editor.baseChoices() })
                onEdited: value => editor.edit("base", value)
            }

            Column {
                width: parent.width
                spacing: Theme.space.xxs
                visible: editor.kind === "struct"
                enabled: !editor.readOnly

                Repeater {
                    model: editor.fields.length

                    delegate: Item {
                        id: fieldRow

                        required property int index
                        readonly property var modelData: editor.fields[index] ?? ({})
                        readonly property string fieldName: String(modelData.name ?? "")
                        readonly property string fieldBase: String(modelData.base ?? "any")
                        readonly property string fieldContainer: String(modelData.container ?? "")
                        readonly property bool open: editor.openField === index

                        objectName: "bpTypeField_" + index
                        width: content.width
                        height: fieldHead.height + (open ? fieldMore.height + Theme.space.sm : 0)

                        Row {
                            id: fieldHead

                            width: fieldRow.width
                            height: Theme.size.control
                            spacing: Theme.space.xs

                            Button {
                                id: fieldExpand

                                objectName: "bpTypeFieldExpand_" + fieldRow.index
                                anchors.verticalCenter: parent.verticalCenter
                                small: true
                                tone: "ghost"
                                iconName: "chevron-right"
                                rotation: fieldRow.open ? 90 : 0
                                description: fieldRow.open ? qsTr("Hide the details of “%1”").arg(fieldRow.fieldName)
                                                           : qsTr("Show the details of “%1”").arg(fieldRow.fieldName)
                                Accessible.name: description
                                onClicked: editor.openField = fieldRow.open ? -1 : fieldRow.index
                            }

                            TextField {
                                id: fieldName

                                objectName: "bpTypeFieldName_" + fieldRow.index
                                anchors.verticalCenter: parent.verticalCenter
                                width: fieldHead.width - fieldExpand.width - fieldType.width - removeField.width
                                       - 3 * fieldHead.spacing
                                bare: true
                                dense: true
                                mono: true
                                text: fieldRow.fieldName
                                Accessible.name: qsTr("Field name")
                                onEditingFinished: {
                                    if (text !== fieldRow.fieldName)
                                        editor.edit("field." + fieldRow.fieldName + ".name", text)
                                }
                            }

                            Select {
                                id: fieldType

                                objectName: "bpTypeFieldType_" + fieldRow.index
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.size.numberFieldWide
                                leftPadding: Theme.space.sm + Theme.size.bpMemberMark + Theme.space.sm
                                model: editor.typeChoices()
                                textRole: "text"
                                currentIndex: editor.indexOfChoices(editor.typeChoices(), fieldRow.fieldBase)
                                shownText: fieldRow.fieldContainer === ""
                                           ? editor.textOfChoices(editor.typeChoices(), fieldRow.fieldBase)
                                           : qsTr("%1 · %2").arg(editor.textOfChoices(editor.typeChoices(), fieldRow.fieldBase))
                                                            .arg(editor.textOfChoices(editor.containerChoices(),
                                                                                      fieldRow.fieldContainer))
                                Accessible.name: displayText
                                Accessible.description: qsTr("Field type")
                                onActivated: index => editor.setFieldType(fieldRow.modelData,
                                                                          String(editor.typeChoices()[index].value
                                                                                 ?? "any"),
                                                                          fieldRow.fieldContainer)

                                Rectangle {
                                    x: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.bpMemberMark
                                    height: width
                                    radius: width / 2
                                    color: BlueprintLook.pin(BlueprintLook.typeTone(fieldRow.fieldBase,
                                                                                    fieldRow.fieldContainer))
                                }
                            }

                            Button {
                                id: removeField

                                objectName: "bpTypeFieldRemove_" + fieldRow.index
                                anchors.verticalCenter: parent.verticalCenter
                                tone: "ghost"
                                small: true
                                iconName: "trash-2"
                                description: qsTr("Remove “%1”").arg(fieldRow.fieldName)
                                Accessible.name: description
                                onClicked: editor.edit("removeField." + fieldRow.fieldName, "")
                            }
                        }

                        Item {
                            id: fieldMore

                            x: fieldName.x
                            y: fieldHead.height + Theme.space.xxs
                            width: fieldRow.width - x - removeField.width - fieldHead.spacing
                            height: fieldList.implicitHeight
                            visible: fieldRow.open

                            Rectangle {
                                width: Theme.size.focusRing
                                height: parent.height
                                color: Theme.colors.strokeDefault
                            }

                            Column {
                                id: fieldList

                                x: Theme.space.md
                                width: fieldMore.width - x
                                spacing: Theme.space.sm

                                Column {
                                    width: fieldList.width
                                    visible: editor.containerChoices().length > 1
                                    spacing: Theme.space.xs

                                    Text {
                                        textFormat: Text.PlainText
                                        text: qsTr("Container")
                                        color: Theme.colors.textSecondary
                                        font.pixelSize: Theme.type.caption.size
                                    }

                                    SegmentedControl {
                                        objectName: "bpTypeFieldContainer_" + fieldRow.index
                                        width: fieldList.width
                                        model: editor.containerChoices().map(choice => String(choice.text ?? choice.value ?? ""))
                                        currentIndex: Math.max(0, editor.indexOfChoices(editor.containerChoices(),
                                                                                        fieldRow.fieldContainer))
                                        Accessible.name: editor.textOfChoices(editor.containerChoices(),
                                                                              fieldRow.fieldContainer)
                                        Accessible.description: qsTr("Container")
                                        onActivated: index => editor.setFieldType(
                                                         fieldRow.modelData, fieldRow.fieldBase,
                                                         String(editor.containerChoices()[index].value ?? ""))
                                    }
                                }

                                Item {
                                    width: fieldList.width
                                    height: Theme.size.control

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: qsTr("Optional")
                                        color: Theme.colors.textSecondary
                                        font.pixelSize: Theme.type.caption.size
                                    }

                                    Switch {
                                        objectName: "bpTypeFieldOptional_" + fieldRow.index
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        checked: fieldRow.modelData.optional === true
                                        Accessible.name: qsTr("Optional")
                                        onToggled: on => editor.edit("field." + fieldRow.fieldName + ".optional", on)
                                    }
                                }
                            }
                        }
                    }
                }

                Button {
                    objectName: "bpTypeAddField"
                    small: true
                    tone: "ghost"
                    iconName: "plus"
                    text: qsTr("Add a field")
                    onClicked: editor.edit("addField", "")
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space.xs
                visible: editor.kind === "enum"
                enabled: !editor.readOnly

                Repeater {
                    model: editor.options

                    delegate: Row {
                        id: optionRow

                        required property var modelData
                        required property int index

                        objectName: "bpTypeOption_" + optionRow.index
                        width: content.width
                        spacing: Theme.space.xs

                        TextField {
                            id: optionName

                            objectName: "bpTypeOptionName_" + optionRow.index
                            width: parent.width - removeOption.width - parent.spacing
                            text: optionRow.modelData ?? ""
                            Accessible.name: qsTr("Option")
                            onEditingFinished: editor.edit("option." + optionRow.modelData, optionName.text)
                        }

                        Button {
                            id: removeOption

                            objectName: "bpTypeOptionRemove_" + optionRow.index
                            tone: "ghost"
                            small: true
                            iconName: "trash-2"
                            description: qsTr("Remove the option “%1”").arg(optionName.text)
                            onClicked: editor.edit("removeOption." + optionRow.modelData, "")
                        }
                    }
                }

                Button {
                    objectName: "bpTypeAddOption"
                    small: true
                    tone: "ghost"
                    iconName: "plus"
                    text: qsTr("Add an option")
                    onClicked: editor.edit("addOption", "")
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space.xs
                visible: editor.kind === "class"

                Repeater {
                    model: editor.members

                    delegate: Row {
                        id: memberRow

                        required property var modelData
                        required property int index

                        readonly property string memberKind: memberRow.modelData.kind ?? ""

                        objectName: "bpTypeMember_" + memberRow.index
                        width: content.width
                        spacing: Theme.space.xs

                        TextField {
                            id: memberName

                            width: (parent.width - privateSwitch.width - removeMember.width - 2 * parent.spacing) * 0.62
                            text: memberRow.modelData.name ?? ""
                            Accessible.name: qsTr("Name")
                            onEditingFinished: editor.edit(memberRow.memberKind + "." + memberRow.modelData.name + ".name",
                                                           memberName.text)
                        }

                        Text {
                            width: (parent.width - privateSwitch.width - removeMember.width - 2 * parent.spacing) * 0.38
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: memberRow.memberKind === "function" ? qsTr("Function")
                                : memberRow.memberKind === "event" ? qsTr("Event") : qsTr("Variable")
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                        }

                        Switch {
                            id: privateSwitch

                            checked: memberRow.modelData.private === true
                            Accessible.name: qsTr("Private")
                            onToggled: on => editor.edit(memberRow.memberKind + "." + memberRow.modelData.name + ".private",
                                                         on)
                        }

                        Button {
                            id: removeMember

                            tone: "ghost"
                            small: true
                            iconName: "trash-2"
                            description: qsTr("Remove “%1”").arg(memberRow.modelData.name ?? "")
                            onClicked: editor.edit(memberRow.memberKind + "." + memberRow.modelData.name + ".remove", "")
                        }
                    }
                }

                Row {
                    spacing: Theme.space.xs

                    Button {
                        objectName: "bpTypeAddVariable"
                        small: true
                        tone: "ghost"
                        iconName: "plus"
                        text: qsTr("Add a variable")
                        onClicked: editor.edit("addMember", "")
                    }

                    Button {
                        objectName: "bpTypeAddFunction"
                        small: true
                        tone: "ghost"
                        iconName: "plus"
                        text: qsTr("Add a function")
                        onClicked: editor.edit("addFunction", "")
                    }

                    Button {
                        objectName: "bpTypeAddEvent"
                        small: true
                        tone: "ghost"
                        iconName: "plus"
                        text: qsTr("Add a dispatcher")
                        onClicked: editor.edit("addEvent", "")
                    }
                }

                Repeater {
                    model: editor.params

                    delegate: Row {
                        id: paramRow

                        required property var modelData
                        required property int index

                        objectName: "bpTypeParam_" + paramRow.index
                        width: content.width
                        spacing: Theme.space.xs

                        TextField {
                            id: paramName

                            width: parent.width - removeParam.width - parent.spacing
                            text: paramRow.modelData.name ?? ""
                            placeholderText: qsTr("Constructor parameter")
                            Accessible.name: qsTr("Constructor parameter")
                            onEditingFinished: {
                                if (paramName.text !== "" && paramName.text !== (paramRow.modelData.name ?? "")) {
                                    editor.edit("ctor.remove." + paramRow.modelData.name, "")
                                    editor.edit("addCtorParam", ({ name: paramName.text, type: "" }))
                                }
                            }
                        }

                        Button {
                            id: removeParam

                            tone: "ghost"
                            small: true
                            iconName: "trash-2"
                            description: qsTr("Remove “%1”").arg(paramRow.modelData.name ?? "")
                            onClicked: editor.edit("ctor.remove." + paramRow.modelData.name, "")
                        }
                    }
                }

                Button {
                    objectName: "bpTypeAddParam"
                    small: true
                    tone: "ghost"
                    iconName: "plus"
                    text: qsTr("Add a constructor parameter")
                    onClicked: editor.edit("addCtorParam", "")
                }
            }

            Column {
                width: parent.width
                spacing: Theme.space.xs
                visible: editor.kind === "dispatcher" && Object.keys(editor.paramField).length > 0

                DetailField {
                    objectName: "bpDispatcherParams"
                    width: parent.width
                    spec: editor.paramField
                    onEdited: value => editor.edit("params", value)
                }
            }

            Row {
                width: parent.width
                spacing: Theme.space.sm
                visible: !editor.readOnly

                Item {
                    width: parent.width - deleteButton.width - parent.spacing
                    height: 1
                }

                Button {
                    id: deleteButton

                    objectName: "bpTypeDelete"
                    small: true
                    tone: "danger"
                    iconName: "trash-2"
                    text: qsTr("Delete")
                    onClicked: editor.edit("delete", "")
                }
            }
        }
    }
}
