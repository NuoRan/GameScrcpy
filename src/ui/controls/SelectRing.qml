import QtQuick
import GameScrcpy.Theme

Rectangle {
    property real baseRadius: 0
    property real thickness: Theme.size.selectRing
    property color ink: Theme.colors.accent

    objectName: "selectRing"
    anchors.fill: parent
    z: 1
    radius: baseRadius
    color: "transparent"
    border.width: thickness
    border.color: ink
}
