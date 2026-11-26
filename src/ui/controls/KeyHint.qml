import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: hint

    property string text
    property string iconName
    property string tagIcon
    property bool small: false
    property bool large: false
    property bool square: false
    property bool selected: false
    property bool conflict: false
    property string shape: "key"
    property string mouseButton

    readonly property string shownIcon: hint.iconName !== "" ? hint.iconName : hint.mouseButton !== "" ? "mouse" : ""
    readonly property real side: hint.large ? Theme.size.keyCapLarge : hint.small ? Theme.size.keyCapSmall : Theme.size.keyCap
    readonly property real corner: hint.square ? Theme.size.keyCapSquareRadius : side / 2

    implicitWidth: Math.max(side, content.implicitWidth + 2 * Theme.space.sm)
    implicitHeight: side

    Accessible.role: Accessible.StaticText
    Accessible.name: text

    Shadows {
        anchors.fill: parent
        radius: hint.corner
        specs: Theme.glass.keyCapShadow
    }

    Frosted {
        anchors.fill: parent
        radius: hint.corner
        blur: Theme.glass.hintBlur
        saturation: 1
    }

    Rectangle {
        objectName: "face"
        anchors.fill: parent
        radius: hint.corner
        color: Theme.colors.keyHintFill
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: hint.selected ? -Theme.size.focusRing : -Theme.size.stroke
        radius: hint.corner - anchors.margins
        color: "transparent"
        border.width: hint.selected ? Theme.size.focusRing : Theme.size.stroke
        border.color: hint.selected ? Theme.colors.accent : Theme.colors.keyHintStroke
    }

    Shadows {
        anchors.fill: parent
        z: -1
        visible: hint.selected
        radius: hint.corner
        specs: Theme.glass.keyCapSelectedGlow
    }

    Row {
        id: content

        anchors.centerIn: parent
        spacing: Theme.space.xxs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: hint.shownIcon !== ""
            name: hint.shownIcon
            color: Theme.colors.keyHintText
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: text !== ""
            textFormat: Text.PlainText
            text: hint.text
            color: Theme.colors.keyHintText
            font: hint.large ? Theme.type.monoKeyLarge.font : Theme.type.monoKey.font
        }
    }

    Rectangle {
        objectName: "conflict"
        visible: hint.conflict
        x: -Theme.space.xxs
        y: -Theme.space.xxs
        width: Theme.size.conflictDot
        height: width
        radius: width / 2
        color: Theme.colors.danger

        Rectangle {
            anchors.centerIn: parent
            z: -1
            width: parent.width + 2 * Theme.size.focusRing
            height: width
            radius: width / 2
            color: Theme.glass.conflictRing
        }
    }

    Rectangle {
        objectName: "tag"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: -Theme.space.xs
        anchors.topMargin: -Theme.space.xs
        visible: hint.tagIcon !== ""
        width: Theme.size.badge
        height: width
        radius: width / 2
        color: Theme.colors.accent

        Icon {
            anchors.centerIn: parent
            name: hint.tagIcon
            size: Theme.size.iconTiny
            color: Theme.colors.textOnAccent
        }
    }
}
