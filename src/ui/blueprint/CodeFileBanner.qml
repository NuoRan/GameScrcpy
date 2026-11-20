pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Rectangle {
    id: banner

    signal newBlueprint()
    signal dismissed()

    objectName: "oldLayoutBanner"
    implicitHeight: content.implicitHeight + 2 * Theme.space.sm
    radius: Theme.radius.md
    color: Theme.colors.infoSubtle
    border.width: Theme.size.stroke
    border.color: Theme.colors.strokeDefault

    Row {
        id: content

        x: Theme.space.md
        y: Theme.space.sm
        width: parent.width - 2 * x
        spacing: Theme.space.sm

        Icon {
            id: mark

            anchors.verticalCenter: parent.verticalCenter
            name: "info"
            size: Theme.size.icon
            color: Theme.colors.infoText
        }

        Text {
            id: message

            width: parent.width - mark.width - create.width - dismiss.width - 3 * parent.spacing
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("This is a code file. Blueprints drawn with the old version now show as code and still run; "
                       + "to use a blueprint, create one in the left panel.")
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.caption.size
        }

        Button {
            id: create

            objectName: "oldLayoutNewBlueprint"
            anchors.verticalCenter: parent.verticalCenter
            small: true
            tone: "primary"
            text: qsTr("New blueprint")
            onClicked: banner.newBlueprint()
        }

        Button {
            id: dismiss

            objectName: "oldLayoutDismiss"
            anchors.verticalCenter: parent.verticalCenter
            tone: "ghost"
            small: true
            iconName: "x"
            description: qsTr("Close")
            onClicked: banner.dismissed()
        }
    }
}
