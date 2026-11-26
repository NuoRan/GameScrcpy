import QtQuick
import GameScrcpy.Theme

Rectangle {
    property real baseRadius: 0
    readonly property int gap: Theme.size.focusOffset

    anchors.fill: parent
    anchors.margins: -(gap + Theme.size.focusRing)
    radius: baseRadius + gap + Theme.size.focusRing
    color: "transparent"
    border.width: Theme.size.focusRing
    border.color: Theme.colors.accent
}
