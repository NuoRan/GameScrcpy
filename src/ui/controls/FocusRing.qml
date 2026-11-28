import QtQuick
import GameScrcpy.Theme

Rectangle {
    property real baseRadius: 0
    readonly property int gap: Theme.size.focusOffset

    anchors.fill: parent
    anchors.margins: -Theme.size.ringRoom
    radius: baseRadius + Theme.size.ringRoom
    color: "transparent"
    border.width: Theme.size.focusRing
    border.color: Theme.colors.accent
}
