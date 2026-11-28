pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.Popup {
    id: editor

    readonly property PopupFollower follower: PopupFollower {
        target: editor
        dismissible: true
    }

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

    function summary(): string {
        const parts = [editor.kindName()]
        if (editor.kind === "struct")
            parts.push(qsTr("%n field(s)", "", editor.fields.length))
        else if (editor.kind === "enum")
            parts.push(qsTr("%n option(s)", "", editor.options.length))
        else if (editor.kind === "class")
            parts.push(qsTr("%n member(s)", "", editor.members.length))
        return parts.filter(part => part !== "").join(" · ")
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
    width: Math.min(parent ? parent.width - 2 * Theme.space.xl : Theme.size.typeEditor, Theme.size.typeEditor)
    height: Math.min((contentItem ? contentItem.implicitHeight : 0) + topPadding + bottomPadding,
                     parent ? parent.height - 2 * Theme.space.xl : Theme.size.typeEditor)
    topPadding: Theme.space.xxl - Theme.space.xxs
    bottomPadding: Theme.space.xxl - Theme.space.xxs
    leftPadding: Theme.size.pagePaddingH
    rightPadding: Theme.size.pagePaddingH

    background: PopupSurface {
        radius: Theme.radius.xxl
    }

    component RowMenuButton: Button {
        tiny: true
        tone: "ghost"
        iconName: "dots"
        description: qsTr("More")
        toolTip: description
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
            spacing: Theme.space.lg + Theme.space.xxs

            Item {
                width: parent.width
                height: Theme.size.tileLarge

                Tile {
                    id: typeTile

                    large: true
                    iconName: editor.kind === "enum" ? "list" : editor.kind === "class" ? "box" : "struct"
                    tone: editor.kind === "enum" ? "azure" : editor.kind === "class" ? "violet" : "teal"
                }

                Column {
                    x: typeTile.width + Theme.space.md
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - x - closeButton.width - Theme.space.sm

                    Text {
                        id: heading

                        width: parent.width
                        textFormat: Text.PlainText
                        text: editor.shownName
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.title.font
                    }

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: editor.summary()
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }
                }

                Button {
                    id: closeButton

                    objectName: "bpTypeEditorClose"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    tone: "ghost"
                    tiny: true
                    iconName: "x"
                    description: qsTr("Close")
                    toolTip: description
                    onClicked: editor.close()
                }
            }

            InlineAlert {
                objectName: "bpTypeEditorReadOnly"
                width: parent.width
                visible: editor.readOnly
                tone: "info"
                compact: true
                title: qsTr("Defined in code; this type is read-only here")
            }

            InlineAlert {
                width: parent.width
                visible: editor.problem !== ""
                tone: "bad"
                compact: true
                title: editor.problem
            }

            DetailField {
                width: Math.min(parent.width, Theme.size.typeCard)
                visible: !editor.readOnly
                spec: ({ name: "name", label: qsTr("Name"), kind: "text", value: editor.shownName })
                onEdited: value => editor.edit("name", value)
            }

            DetailField {
                width: Math.min(parent.width, Theme.size.typeCard)
                visible: editor.kind === "class"
                spec: ({ name: "base", label: qsTr("Parent class"), kind: "choice", value: editor.base,
                         choices: editor.baseChoices() })
                onEdited: value => editor.edit("base", value)
            }

            Item {
                width: Math.min(parent.width, Theme.size.typeCard)
                height: fieldCard.implicitHeight
                visible: editor.kind === "struct"
                enabled: !editor.readOnly

                GlassPanel {
                    anchors.fill: parent
                    level: GlassPanel.Card
                    radius: Theme.radius.lg
                }

                Column {
                    id: fieldCard

                    x: Theme.space.sm - Theme.space.xxs
                    width: parent.width - 2 * x
                    topPadding: Theme.space.sm - Theme.space.xxs
                    bottomPadding: Theme.space.sm - Theme.space.xxs

                    Repeater {
                        model: editor.fields.length

                        delegate: Column {
                            id: fieldRow

                            required property int index
                            readonly property var modelData: editor.fields[index] ?? ({})
                            readonly property string fieldName: String(modelData.name ?? "")
                            readonly property string fieldBase: String(modelData.base ?? "any")
                            readonly property string fieldContainer: String(modelData.container ?? "")
                            readonly property bool open: editor.openField === index

                            objectName: "bpTypeField_" + index
                            width: fieldCard.width

                            Item {
                                id: fieldHead

                                width: fieldRow.width
                                height: Theme.size.settingCompact

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.radius.md
                                    color: fieldRow.open ? Theme.colors.stateSelected
                                         : headHover.hovered ? Theme.colors.stateHover : "transparent"
                                }

                                HoverHandler {
                                    id: headHover
                                }

                                T.AbstractButton {
                                    id: fieldExpand

                                    objectName: "bpTypeFieldExpand_" + fieldRow.index
                                    x: Theme.space.md - Theme.space.xxs
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.icon
                                    height: Theme.size.icon
                                    focusPolicy: Qt.TabFocus
                                    Accessible.name: fieldRow.open ? qsTr("Hide the details of “%1”").arg(fieldRow.fieldName)
                                                                   : qsTr("Show the details of “%1”").arg(fieldRow.fieldName)
                                    onClicked: editor.openField = fieldRow.open ? -1 : fieldRow.index

                                    contentItem: Icon {
                                        name: fieldRow.open ? "cd" : "cr"
                                        color: Theme.colors.textTertiary
                                    }
                                }

                                TextField {
                                    id: fieldName

                                    objectName: "bpTypeFieldName_" + fieldRow.index
                                    x: fieldExpand.x + fieldExpand.width + Theme.space.md - Theme.space.xxs
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.typeFieldName
                                    bare: true
                                    dense: true
                                    mono: true
                                    value: fieldRow.fieldName
                                    Accessible.name: qsTr("Field name")
                                    onEdited: entered => {
                                        if (entered !== fieldRow.fieldName)
                                            editor.edit("field." + fieldRow.fieldName + ".name", entered)
                                    }
                                }

                                Select {
                                    id: fieldType

                                    objectName: "bpTypeFieldType_" + fieldRow.index
                                    x: fieldName.x + fieldName.width + Theme.space.md - Theme.space.xxs
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.typeFieldType
                                    dense: true
                                    leftPadding: Theme.size.fieldPadding + Theme.size.bpMemberMark + Theme.space.sm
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
                                        x: Theme.size.fieldPadding
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Theme.size.bpMemberMark
                                        height: width
                                        radius: width / 2
                                        color: BlueprintLook.pin(BlueprintLook.typeTone(fieldRow.fieldBase,
                                                                                        fieldRow.fieldContainer))
                                    }
                                }

                                RowMenuButton {
                                    id: fieldMore

                                    objectName: "bpTypeFieldMore_" + fieldRow.index
                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space.sm
                                    anchors.verticalCenter: parent.verticalCenter
                                    onClicked: fieldMenu.popup(fieldMore, 0, fieldMore.height)

                                    Menu {
                                        id: fieldMenu

                                        MenuItem {
                                            objectName: "bpTypeFieldRemove_" + fieldRow.index
                                            iconName: "trash"
                                            danger: true
                                            text: qsTr("Remove “%1”").arg(fieldRow.fieldName)
                                            onTriggered: editor.edit("removeField." + fieldRow.fieldName, "")
                                        }
                                    }
                                }
                            }

                            Item {
                                x: Theme.size.treeIndent + Theme.space.sm
                                width: fieldRow.width - x - Theme.space.sm
                                height: fieldList.implicitHeight
                                visible: fieldRow.open

                                Rectangle {
                                    width: Theme.size.focusRing
                                    height: parent.height
                                    color: Theme.colors.strokeDefault
                                }

                                Column {
                                    id: fieldList

                                    x: Theme.space.md - Theme.space.xxs
                                    width: parent.width - x
                                    topPadding: Theme.space.sm - Theme.space.xxs
                                    bottomPadding: Theme.space.md - Theme.space.xxs
                                    spacing: Theme.space.sm

                                    Row {
                                        visible: editor.containerChoices().length > 1
                                        spacing: Theme.space.md

                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: Theme.size.typeFieldLabel
                                            textFormat: Text.PlainText
                                            text: qsTr("Container")
                                            color: Theme.colors.textTertiary
                                            font: Theme.type.cap.font
                                        }

                                        SegmentedControl {
                                            objectName: "bpTypeFieldContainer_" + fieldRow.index
                                            small: true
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

                                    Row {
                                        spacing: Theme.space.md

                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: Theme.size.typeFieldLabel
                                            textFormat: Text.PlainText
                                            text: qsTr("Optional")
                                            color: Theme.colors.textTertiary
                                            font: Theme.type.cap.font
                                        }

                                        Switch {
                                            objectName: "bpTypeFieldOptional_" + fieldRow.index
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

                    Item {
                        width: fieldCard.width
                        height: Theme.size.buttonTiny + Theme.space.md

                        Button {
                            objectName: "bpTypeAddField"
                            x: Theme.space.sm - Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            tiny: true
                            tone: "ghost"
                            iconName: "plus"
                            text: qsTr("Add a field")
                            onClicked: editor.edit("addField", "")
                        }
                    }
                }
            }

            Column {
                width: Math.min(parent.width, Theme.size.typeCard)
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
                        width: parent.width
                        spacing: Theme.space.xs

                        TextField {
                            id: optionName

                            objectName: "bpTypeOptionName_" + optionRow.index
                            width: parent.width - removeOption.width - parent.spacing
                            dense: true
                            mono: true
                            value: optionRow.modelData ?? ""
                            Accessible.name: qsTr("Option")
                            onEdited: entered => editor.edit("option." + optionRow.modelData, entered)
                        }

                        Button {
                            id: removeOption

                            objectName: "bpTypeOptionRemove_" + optionRow.index
                            anchors.verticalCenter: parent.verticalCenter
                            tone: "ghost"
                            tiny: true
                            iconName: "trash"
                            description: qsTr("Remove the option “%1”").arg(optionName.text)
                            toolTip: description
                            onClicked: editor.edit("removeOption." + optionRow.modelData, "")
                        }
                    }
                }

                Button {
                    objectName: "bpTypeAddOption"
                    tiny: true
                    tone: "ghost"
                    iconName: "plus"
                    text: qsTr("Add an option")
                    onClicked: editor.edit("addOption", "")
                }
            }

            Column {
                width: Math.min(parent.width, Theme.size.typeCard)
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
                        width: parent.width
                        spacing: Theme.space.sm

                        TextField {
                            id: memberName

                            width: parent.width - memberKindText.width - privateSwitch.width - removeMember.width
                                   - 3 * parent.spacing
                            dense: true
                            mono: true
                            value: memberRow.modelData.name ?? ""
                            Accessible.name: qsTr("Name")
                            onEdited: entered => editor.edit(memberRow.memberKind + "." + memberRow.modelData.name + ".name",
                                                             entered)
                        }

                        Text {
                            id: memberKindText

                            width: Theme.size.typeFieldLabel
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: memberRow.memberKind === "function" ? qsTr("Function")
                                : memberRow.memberKind === "event" ? qsTr("Event") : qsTr("Variable")
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        Switch {
                            id: privateSwitch

                            anchors.verticalCenter: parent.verticalCenter
                            checked: memberRow.modelData.private === true
                            Accessible.name: qsTr("Private")
                            onToggled: on => editor.edit(memberRow.memberKind + "." + memberRow.modelData.name + ".private",
                                                         on)
                        }

                        Button {
                            id: removeMember

                            anchors.verticalCenter: parent.verticalCenter
                            tone: "ghost"
                            tiny: true
                            iconName: "trash"
                            description: qsTr("Remove “%1”").arg(memberRow.modelData.name ?? "")
                            toolTip: description
                            onClicked: editor.edit(memberRow.memberKind + "." + memberRow.modelData.name + ".remove", "")
                        }
                    }
                }

                Flow {
                    width: parent.width
                    spacing: Theme.space.xs

                    Button {
                        objectName: "bpTypeAddVariable"
                        tiny: true
                        tone: "ghost"
                        iconName: "plus"
                        text: qsTr("Add a variable")
                        onClicked: editor.edit("addMember", "")
                    }

                    Button {
                        objectName: "bpTypeAddFunction"
                        tiny: true
                        tone: "ghost"
                        iconName: "plus"
                        text: qsTr("Add a function")
                        onClicked: editor.edit("addFunction", "")
                    }

                    Button {
                        objectName: "bpTypeAddEvent"
                        tiny: true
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
                        width: parent.width
                        spacing: Theme.space.xs

                        TextField {
                            id: paramName

                            width: parent.width - removeParam.width - parent.spacing
                            dense: true
                            value: paramRow.modelData.name ?? ""
                            placeholderText: qsTr("Constructor parameter")
                            Accessible.name: qsTr("Constructor parameter")
                            onEdited: entered => {
                                if (entered !== "" && entered !== (paramRow.modelData.name ?? "")) {
                                    editor.edit("ctor.remove." + paramRow.modelData.name, "")
                                    editor.edit("addCtorParam", ({ name: entered, type: "" }))
                                }
                            }
                        }

                        Button {
                            id: removeParam

                            anchors.verticalCenter: parent.verticalCenter
                            tone: "ghost"
                            tiny: true
                            iconName: "trash"
                            description: qsTr("Remove “%1”").arg(paramRow.modelData.name ?? "")
                            toolTip: description
                            onClicked: editor.edit("ctor.remove." + paramRow.modelData.name, "")
                        }
                    }
                }

                Button {
                    objectName: "bpTypeAddParam"
                    tiny: true
                    tone: "ghost"
                    iconName: "plus"
                    text: qsTr("Add a constructor parameter")
                    onClicked: editor.edit("addCtorParam", "")
                }
            }

            Column {
                width: Math.min(parent.width, Theme.size.typeCard)
                spacing: Theme.space.xs
                visible: editor.kind === "dispatcher" && Object.keys(editor.paramField).length > 0

                DetailField {
                    objectName: "bpDispatcherParams"
                    width: parent.width
                    spec: editor.paramField
                    onEdited: value => editor.edit("params", value)
                }
            }

            Item {
                width: parent.width
                height: deleteButton.height
                visible: !editor.readOnly

                Button {
                    id: deleteButton

                    objectName: "bpTypeDelete"
                    small: true
                    tone: "ghost"
                    danger: true
                    iconName: "trash"
                    text: qsTr("Delete")
                    onClicked: editor.edit("delete", "")
                }
            }
        }
    }
}
