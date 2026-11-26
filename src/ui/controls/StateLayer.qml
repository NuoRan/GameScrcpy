import QtQuick
import GameScrcpy.Theme

Rectangle {
    property bool hovered: false
    property bool pressed: false

    color: pressed ? Theme.colors.statePress : hovered ? Theme.colors.stateHover : "transparent"
}
