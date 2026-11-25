import QtQuick
import GameScrcpy.Theme

Item {
    id: button

    required property string glyph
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
                return mouse.pressed ? Theme.colors.dangerText : Theme.colors.danger
            return mouse.pressed ? Theme.colors.statePress : Theme.colors.stateHover
        }

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    Text {
        anchors.centerIn: parent
        textFormat: Text.PlainText
        text: button.glyph
        font.family: Theme.type.iconFamily
        font.pixelSize: Theme.type.captionGlyph.size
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
