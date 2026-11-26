import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: button

    required property string iconName
    property bool destructive: false
    property string description

    signal clicked()

    implicitWidth: Theme.size.captionButton
    implicitHeight: Theme.size.titleBar

    Accessible.role: Accessible.Button
    Accessible.name: button.description
    Accessible.onPressAction: button.clicked()

    Rectangle {
        anchors.fill: parent
        color: {
            if (!mouse.containsMouse)
                return "transparent"
            if (button.destructive)
                return mouse.pressed ? Theme.glass.closePress : Theme.glass.closeHover
            return mouse.pressed ? Theme.colors.statePress : Theme.colors.stateHover
        }
    }

    Icon {
        anchors.centerIn: parent
        name: button.iconName
        size: Theme.size.iconSmall
        stroke: Theme.size.iconStrokeThin
        color: button.destructive && mouse.containsMouse ? Theme.colors.knob : Theme.colors.textSecondary
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        onClicked: button.clicked()
    }
}
