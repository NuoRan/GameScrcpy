pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: card

    property var conversation: AiChats.conversation
    property int row: -1
    property string tool: ""
    property string input: ""
    property bool detailsShown: false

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
    readonly property string title: card.names[card.tool] ?? card.tool

    width: parent ? parent.width : 0
    implicitHeight: body.implicitHeight + 2 * Theme.space.md

    GlassPanel {
        anchors.fill: parent
        level: GlassPanel.Card
        radius: Theme.radius.lg
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius.lg
        color: "transparent"
        border.width: Theme.size.stroke
        border.color: Theme.colors.accentLine
    }

    Column {
        id: body

        x: Theme.space.md
        y: Theme.space.md
        width: parent.width - 2 * Theme.space.md

        Text {
            objectName: "aiPermissionTitle"
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: card.title
            color: Theme.colors.textPrimary
            font: Theme.type.label.font
        }

        Text {
            objectName: "aiPermissionNote"
            width: parent.width
            topPadding: Theme.space.xs
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("It goes into a draft and can be undone.")
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }

        Rectangle {
            width: parent.width
            height: card.detailsShown && card.input !== "" ? inputText.implicitHeight + 2 * Theme.space.sm : 0
            visible: card.detailsShown && card.input !== ""
            radius: Theme.radius.md
            color: Theme.glass.well
            border.width: Theme.size.stroke
            border.color: Theme.glass.wellStroke

            TextEdit {
                id: inputText

                objectName: "aiPermissionInput"
                x: Theme.space.sm
                y: Theme.space.sm
                width: parent.width - 2 * x
                readOnly: true
                selectByMouse: true
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.WrapAnywhere
                text: card.input
                color: Theme.colors.textSecondary
                selectionColor: Theme.colors.accentLine
                selectedTextColor: Theme.colors.textPrimary
                font: Theme.type.monoSmall.font
            }
        }

        Item {
            width: parent.width
            height: Theme.space.md - Theme.space.xxs + Theme.size.buttonTiny

            Row {
                anchors.bottom: parent.bottom
                spacing: Theme.space.xs

                Button {
                    objectName: "aiPermissionDetails"
                    visible: card.input !== ""
                    tiny: true
                    tone: "ghost"
                    iconName: "diff"
                    text: card.detailsShown ? qsTr("Hide the change") : qsTr("View the change")
                    onClicked: card.detailsShown = !card.detailsShown
                }

                Button {
                    objectName: "aiAllowAlways"
                    tiny: true
                    tone: "ghost"
                    text: qsTr("Allow for this question")
                    onClicked: card.conversation.allow(card.row, true)
                }
            }

            Row {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                spacing: Theme.space.sm - Theme.space.xxs

                Button {
                    objectName: "aiRefuse"
                    tiny: true
                    text: qsTr("Refuse")
                    onClicked: card.conversation.refuse(card.row)
                }

                Button {
                    objectName: "aiAllow"
                    tiny: true
                    tone: "primary"
                    text: qsTr("Allow")
                    onClicked: card.conversation.allow(card.row, false)
                }
            }
        }
    }
}
