import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: keycap

    property string text
    property string iconName
    property bool large: false

    implicitWidth: Math.max(Theme.size.kbd, content.implicitWidth + 2 * Theme.size.kbdPadding)
    implicitHeight: Theme.size.kbd
    Accessible.role: Accessible.StaticText
    Accessible.name: keycap.text

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Theme.size.stroke
        radius: Theme.radius.kbd + Theme.size.stroke
        color: "transparent"
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeDefault
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius.kbd
        color: Theme.glass.control
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.radius.kbd / 2
        anchors.rightMargin: Theme.radius.kbd / 2
        height: Theme.size.stroke
        color: Theme.colors.strokeStrong
    }

    Row {
        id: content

        anchors.centerIn: parent
        spacing: Theme.space.xxs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: keycap.iconName !== ""
            name: keycap.iconName
            size: Theme.size.iconTiny
            color: Theme.colors.textSecondary
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: keycap.text !== ""
            textFormat: Text.PlainText
            text: keycap.text
            font: Theme.type.kbd.font
            color: Theme.colors.textSecondary
        }
    }
}
