import QtQuick
import GameScrcpy.Theme

Item {
    id: frame

    property bool focused: false
    property bool error: false
    property bool warning: false
    property bool hovered: false
    property bool bare: false
    property real radius: Theme.radius.md

    readonly property bool plain: bare && !focused && !error

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Theme.space.xs + Theme.size.stroke
        visible: frame.focused || frame.error
        radius: frame.radius + Theme.space.xs - Theme.size.stroke
        color: "transparent"
        border.width: Theme.space.xs - Theme.size.stroke
        border.color: frame.error ? Theme.glass.dangerGlow : Theme.glass.focusGlow
    }

    Rectangle {
        objectName: "face"
        anchors.fill: parent
        radius: frame.radius
        color: frame.plain ? "transparent" : Theme.glass.well
        border.width: frame.plain ? 0 : Theme.size.stroke
        border.color: frame.error ? Theme.colors.danger
                      : frame.focused ? Theme.colors.accent
                      : frame.warning ? Theme.colors.warning : Theme.glass.wellStroke
    }
}
