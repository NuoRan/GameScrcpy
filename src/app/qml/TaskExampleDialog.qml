pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string failure
    property string picked: "blueprint"
    property bool nameEdited: false
    readonly property var examples: TaskLibrary.examples
    readonly property var choices: dialog.examples.map(example => ({ key: "example:" + example.id, name: example.name,
                                                                     description: example.description,
                                                                     icon: example.icon ?? "bot", example: example }))
                                   .concat([{ key: "blueprint", name: qsTr("Blank task"), description: qsTr("A blank blueprint"),
                                              icon: "plus", example: null },
                                            { key: "code", name: qsTr("Code task"), description: qsTr("A blank code file"),
                                              icon: "code", example: null }])
    readonly property var current: dialog.choices.find(choice => choice.key === dialog.picked) ?? null

    signal copied(string id, string name)
    signal blankWanted(string kind)

    function start() {
        dialog.failure = ""
        dialog.nameEdited = false
        dialog.picked = dialog.examples.length > 0 ? "example:" + dialog.examples[0].id : "blueprint"
        nameField.text = dialog.current !== null ? dialog.current.name : ""
        dialog.open()
    }

    function choose(key: string) {
        dialog.picked = key
        if (!dialog.nameEdited && dialog.current !== null)
            nameField.text = dialog.current.name
    }

    function create() {
        dialog.failure = ""
        const choice = dialog.current
        if (choice === null)
            return
        const id = choice.example !== null ? TaskLibrary.copyExample(choice.example.id) : TaskLibrary.add(nameField.text.trim(), choice.key)
        if (id === "") {
            dialog.failure = choice.example !== null ? qsTr("The example could not be copied.")
                                                     : qsTr("The task could not be created.")
            return
        }
        const wanted = nameField.text.trim()
        if (choice.example !== null && wanted !== "" && wanted !== choice.name)
            TaskLibrary.rename(id, wanted)
        const made = TaskLibrary.tasks.find(task => task.id === id)
        dialog.close()
        dialog.copied(id, made !== undefined ? made.name : choice.name)
        const problem = DeviceManager.openTaskLogic(id)
        if (problem !== "")
            dialog.failure = problem
    }

    objectName: "taskExampleDialog"
    implicitWidth: Theme.size.newTaskDialog
    iconName: "bot"
    tone: "teal"
    title: qsTr("New task")
    acceptText: qsTr("Create and edit logic")
    acceptCloses: false
    rejectText: qsTr("Cancel")
    onAcceptWanted: dialog.create()

    Column {
        width: parent.width
        spacing: Theme.space.sm

        Repeater {
            model: dialog.choices

            delegate: T.AbstractButton {
                id: card

                required property var modelData
                readonly property bool chosen: card.modelData.key === dialog.picked

                objectName: card.modelData.example !== null ? "taskExample" : "taskBlank_" + card.modelData.key
                width: parent ? parent.width : implicitWidth
                implicitHeight: implicitContentHeight + topPadding + bottomPadding
                padding: Theme.space.md
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.RadioButton
                Accessible.name: card.modelData.name
                Accessible.description: card.modelData.description
                Accessible.checked: card.chosen
                Keys.onReturnPressed: {
                    dialog.choose(card.modelData.key)
                    dialog.create()
                }
                Keys.onEnterPressed: {
                    dialog.choose(card.modelData.key)
                    dialog.create()
                }
                onClicked: dialog.choose(card.modelData.key)
                onDoubleClicked: {
                    dialog.choose(card.modelData.key)
                    dialog.create()
                }

                background: Item {
                    GlassPanel {
                        anchors.fill: parent
                        level: GlassPanel.Card
                        radius: Theme.radius.lg
                        hovered: card.hovered
                    }

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -Theme.size.strokeBold
                        visible: card.chosen
                        radius: Theme.radius.lg + Theme.size.strokeBold
                        color: "transparent"
                        border.width: Theme.size.strokeBold
                        border.color: Theme.colors.accent
                    }

                    FocusRing {
                        visible: card.visualFocus
                        baseRadius: Theme.radius.lg
                    }
                }

                contentItem: Row {
                    spacing: Theme.space.md

                    Tile {
                        anchors.verticalCenter: parent.verticalCenter
                        iconName: card.modelData.icon
                        tone: card.modelData.example !== null ? "teal" : "slate"
                    }

                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(0, card.availableWidth - Theme.size.tile - Theme.space.md)

                        Text {
                            objectName: "taskExampleName"
                            width: parent.width
                            textFormat: Text.PlainText
                            text: card.modelData.name
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font: Theme.type.label.font
                        }

                        Text {
                            objectName: "taskExampleDescription"
                            width: parent.width
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: card.modelData.description
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }
                    }
                }
            }
        }

        Text {
            width: parent.width
            topPadding: Theme.space.sm
            textFormat: Text.PlainText
            text: qsTr("Name")
            color: Theme.colors.textSecondary
            font: Theme.type.cap.font
        }

        TextField {
            id: nameField

            objectName: "newTaskName"
            width: parent.width
            maximumLength: 64
            Accessible.name: qsTr("Name")
            onTextEdited: dialog.nameEdited = true
            onAccepted: dialog.create()
        }

        Text {
            objectName: "taskExampleFailure"
            width: parent.width
            visible: dialog.failure !== ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: dialog.failure
            color: Theme.colors.dangerText
            font: Theme.type.cap.font
        }
    }
}
