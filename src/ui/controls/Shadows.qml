import QtQuick
import GameScrcpy.Theme

Item {
    id: shadows

    property var specs: []
    property real radius: 0

    Repeater {
        model: shadows.specs.length

        delegate: SoftShadow {
            required property int index
            readonly property var spec: shadows.specs[shadows.specs.length - 1 - index] ?? ({})

            anchors.fill: parent
            radius: shadows.radius
            color: spec.color ?? "transparent"
            blur: spec.blur ?? 0
            spread: spec.spread ?? 0
            offset: spec.y ?? 0
        }
    }
}
