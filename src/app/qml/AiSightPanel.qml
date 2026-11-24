pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Column {
    id: sight

    property var context: ({})
    property var conversation: AiChats.conversation
    readonly property string phoneName: String(sight.context.phone ?? "")
    readonly property string serial: String(sight.context.serial ?? "")
    readonly property string profileId: String(sight.context.profile ?? "")
    readonly property string profileLabel: String(sight.context.profileName ?? "")
    readonly property string blueprint: String(sight.context.blueprint ?? "")
    readonly property bool hasPhone: sight.serial !== ""
    readonly property bool hasProfile: sight.profileId !== ""
    readonly property bool hasBlueprint: sight.blueprint !== ""

    spacing: Theme.space.lg

    Item {
        width: parent.width
        height: heading.implicitHeight

        Text {
            id: heading

            anchors.left: parent.left
            anchors.right: parent.right
            textFormat: Text.PlainText
            elide: Text.ElideRight
            text: qsTr("What it can see")
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.micro.size
            font.weight: Theme.type.micro.weight
        }
    }

    Column {
        width: parent.width
        spacing: Theme.space.xs

        SightRow {
            objectName: "aiSightDevice"
            listed: sight.hasPhone
            title: sight.phoneName !== "" ? sight.phoneName : sight.serial
            detail: qsTr("Connected phone · id %1").arg(sight.serial)
            watched: sight.conversation.seesDevice
            onToggled: next => sight.conversation.seesDevice = next
        }

        SightRow {
            objectName: "aiSightProfile"
            listed: sight.hasProfile
            title: sight.profileLabel !== "" ? sight.profileLabel : sight.profileId
            detail: qsTr("Profile open here · id %1").arg(sight.profileId)
            watched: sight.conversation.seesProfile
            onToggled: next => sight.conversation.seesProfile = next
        }

        SightRow {
            objectName: "aiSightBlueprint"
            listed: sight.hasBlueprint
            title: sight.blueprint
            detail: qsTr("Open in the logic editor")
            watched: sight.conversation.seesBlueprint
            onToggled: next => sight.conversation.seesBlueprint = next
        }

        SightRow {
            objectName: "aiSightLogs"
            title: qsTr("The latest log lines")
            detail: qsTr("The last 200 lines, oldest first")
            watched: sight.conversation.seesLogs
            onToggled: next => sight.conversation.seesLogs = next
        }
    }

    Text {
        objectName: "aiSightNote"
        width: parent.width
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: qsTr("What is switched off is not sent. A picture of the phone is taken only when the assistant calls "
                   + "its screen tool.")
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.caption.size
        lineHeight: Theme.type.caption.lineHeight
        lineHeightMode: Text.FixedHeight
    }

    component SightRow: Rectangle {
        id: row

        property bool listed: true
        property string title
        property string detail
        property bool watched: true

        signal toggled(bool next)

        visible: row.listed
        width: parent ? parent.width : 0
        height: Theme.size.settingsRow + Theme.space.sm
        radius: Theme.radius.md
        color: Theme.colors.bgOverlay
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeSubtle

        Column {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.sm
            anchors.right: toggle.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xxs

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: row.title
                elide: Text.ElideMiddle
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: row.detail
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }
        }

        Switch {
            id: toggle

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            objectName: "aiSightSwitch"
            checked: row.watched
            Accessible.name: row.title
            onToggled: on => row.toggled(on)
        }
    }
}
