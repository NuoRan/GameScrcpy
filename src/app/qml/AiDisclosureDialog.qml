pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Dialog {
    id: dialog

    readonly property bool remember: true
    readonly property string destination: AiAssistant.service === "extension" ? AiAssistant.providerTitle : AiAssistant.host
    readonly property var sent: {
        const conversation = AiChats.conversation
        const parts = []
        if (conversation.seesDevice)
            parts.push(qsTr("this phone"))
        if (conversation.seesProfile)
            parts.push(qsTr("this profile"))
        if (conversation.seesBlueprint)
            parts.push(qsTr("the open blueprint"))
        if (conversation.seesLogs)
            parts.push(qsTr("the latest log"))
        return parts
    }

    objectName: "aiDisclosure"
    iconName: "sparkles"
    tone: "accent"
    implicitWidth: Theme.size.mcpConfirmDialog
    title: qsTr("Before sending to AI")
    acceptText: qsTr("Send")
    rejectText: qsTr("Cancel")

    Column {
        width: parent.width
        spacing: Theme.space.sm

        Row {
            objectName: "aiDisclosureSends"
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "globe"
                color: Theme.colors.textTertiary
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("Sent to: %1").arg(dialog.destination)
                color: Theme.colors.textPrimary
                font: Theme.type.helpProse.font
            }
        }

        Row {
            objectName: "aiDisclosureKeeps"
            width: parent.width
            spacing: Theme.space.sm

            Icon {
                y: (Theme.type.helpProse.lineHeight - height) / 2
                name: "eye"
                color: Theme.colors.textTertiary
            }

            Text {
                width: parent.width - Theme.size.icon - parent.spacing
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: dialog.sent.length > 0
                      ? qsTr("With it: %1").arg(dialog.sent.join(qsTr(", ", "list separator")))
                      : qsTr("With it: only what you write")
                color: Theme.colors.textPrimary
                font: Theme.type.helpProse.font
                lineHeight: Theme.type.helpProse.lineHeight
                lineHeightMode: Text.FixedHeight
            }
        }
    }
}
