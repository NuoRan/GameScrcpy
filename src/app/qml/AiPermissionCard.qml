pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Rectangle {
    id: card

    property var conversation: AiChats.conversation
    property int row: -1
    property string tool: ""
    property string input: ""

    readonly property var names: ({
        write_profile: qsTr("Write files of the profile"),
        write_component: qsTr("Write files of the component"),
        write_task: qsTr("Write files of the task"),
        edit_blueprint: qsTr("Change a blueprint"),
        apply_draft: qsTr("Apply the draft"),
        discard_draft: qsTr("Throw the draft away"),
        propose_keymap: qsTr("Suggest controls"),
        request_materials: qsTr("Ask for pictures and places"),
        create_extension: qsTr("Make an extension"),
        write_extension: qsTr("Write an extension's files"),
        pack_extension: qsTr("Pack an extension")
    })
    readonly property string title: qsTr("May it %1?").arg(card.names[card.tool] ?? card.tool)

    width: parent ? parent.width : 0
    implicitHeight: body.implicitHeight + 2 * Theme.space.md
    radius: Theme.radius.lg
    color: Theme.colors.bgElevated
    border.width: Theme.size.stroke
    border.color: Theme.colors.warningLine

    Column {
        id: body

        x: Theme.space.md
        y: Theme.space.md
        width: parent.width - 2 * Theme.space.md
        spacing: Theme.space.sm

        Row {
            width: parent.width
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "triangle-alert"
                size: Theme.size.iconSmall
                color: Theme.colors.warningText
            }

            Text {
                objectName: "aiPermissionTitle"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - Theme.size.iconSmall - parent.spacing
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: card.title
                color: Theme.colors.warningText
                font.pixelSize: Theme.type.label.size
                font.weight: Font.DemiBold
            }
        }

        TextEdit {
            objectName: "aiPermissionInput"
            visible: card.input !== ""
            width: parent.width
            readOnly: true
            selectByMouse: true
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.WrapAnywhere
            text: card.input
            color: Theme.colors.textSecondary
            selectionColor: Theme.colors.accentLine
            selectedTextColor: Theme.colors.textPrimary
            font.family: Theme.type.monoFamily
            font.pixelSize: Theme.type.caption.size
        }

        Text {
            objectName: "aiPermissionNote"
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("The change goes into a draft and can be undone from the draft card.")
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.caption.size
        }

        Flow {
            width: parent.width
            spacing: Theme.space.xs

            Button {
                objectName: "aiAllow"
                small: true
                tone: "primary"
                iconName: "check"
                text: qsTr("Allow")
                onClicked: card.conversation.allow(card.row, false)
            }

            Button {
                objectName: "aiAllowAlways"
                small: true
                tone: "ghost"
                text: qsTr("Allow the rest of this question")
                onClicked: card.conversation.allow(card.row, true)
            }

            Button {
                objectName: "aiRefuse"
                small: true
                tone: "ghost"
                iconName: "x"
                text: qsTr("No")
                onClicked: card.conversation.refuse(card.row)
            }
        }
    }
}
