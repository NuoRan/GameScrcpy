pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: disc

    property var key: null
    property bool keyed: true
    readonly property string slot: disc.key !== null ? disc.key.slot ?? "" : ""
    readonly property string label: disc.key !== null ? disc.key.text ?? "" : ""
    property string text: disc.key === null ? "" : disc.key.glyph ? disc.key.prefix ?? "" : disc.key.text ?? ""
    property string glyph: disc.key !== null ? disc.key.glyph ?? "" : ""
    property string icon
    property real radius: Theme.hint.disc
    property real corner: disc.height / 2
    property real pad: Theme.hint.discPad
    property TextStyle face: Theme.type.monoKey
    property bool selected: false
    property color fill: Theme.colors.keyHintFace
    property color edge: Theme.colors.keyHintEdge
    property real edgeWidth: Theme.hint.edge
    property bool shaped: true
    property real inset: 0
    property color insetColor: Theme.colors.keyHintFaint
    property real mouseScale: Theme.hint.discMouse
    property real cx: 0
    property real cy: 0
    readonly property real contentWidth: content.implicitWidth
    readonly property real ring: disc.selected ? Math.max(disc.edgeWidth, Theme.size.focusRing) : disc.edgeWidth
    readonly property color ringColor: disc.selected ? Theme.colors.accent : disc.edge

    objectName: disc.keyed ? "hintKey" : ""
    x: disc.cx - disc.width / 2
    y: disc.cy - disc.height / 2
    width: Math.max(2 * disc.radius, content.implicitWidth + 2 * disc.pad)
    height: 2 * disc.radius

    Rectangle {
        objectName: "discFace"
        visible: disc.shaped
        x: -disc.ring / 2
        y: -disc.ring / 2
        width: disc.width + disc.ring
        height: disc.height + disc.ring
        radius: disc.corner + disc.ring / 2
        color: disc.fill
        border.width: disc.ring
        border.color: disc.ringColor
    }

    Rectangle {
        objectName: "discInset"
        visible: disc.shaped && disc.inset > 0
        x: disc.inset - Theme.hint.capRingWidth / 2
        y: disc.inset - Theme.hint.capRingWidth / 2
        width: disc.width - 2 * disc.inset + Theme.hint.capRingWidth
        height: disc.height - 2 * disc.inset + Theme.hint.capRingWidth
        radius: Math.max(0, disc.corner - disc.inset) + Theme.hint.capRingWidth / 2
        color: "transparent"
        border.width: Theme.hint.capRingWidth
        border.color: disc.insetColor
    }

    Row {
        id: content

        anchors.centerIn: parent
        spacing: Theme.space.xxs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: disc.icon !== ""
            name: disc.icon
            size: Theme.size.iconSmall
            color: Theme.colors.keyHintInk
        }

        HintLabel {
            anchors.verticalCenter: parent.verticalCenter
            visible: text !== ""
            text: disc.text
            face: disc.face
        }

        HintMouse {
            anchors.verticalCenter: parent.verticalCenter
            visible: disc.glyph !== ""
            button: disc.glyph
            factor: disc.mouseScale
        }
    }
}
