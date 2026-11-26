import QtQuick
import GameScrcpy.Theme

Item {
    id: bar

    property real value: 0

    implicitWidth: Theme.size.fieldWidth
    implicitHeight: Theme.size.progress
    Accessible.role: Accessible.ProgressBar
    Accessible.name: Math.round(bar.value * 100) + "%"

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.glass.well
        clip: true

        Rectangle {
            objectName: "fill"
            width: parent.width * Math.max(0, Math.min(1, bar.value))
            height: parent.height
            radius: height / 2
            color: Theme.colors.accent
        }
    }
}
