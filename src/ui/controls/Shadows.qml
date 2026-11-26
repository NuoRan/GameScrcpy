pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: shadows

    property var specs: []
    property real radius: 0

    Repeater {
        model: shadows.specs.length

        delegate: SoftShadow {
            id: cast

            required property int index
            readonly property var spec: shadows.specs[shadows.specs.length - 1 - cast.index] ?? ({})

            anchors.fill: parent
            radius: shadows.radius
            color: cast.spec.color ?? "transparent"
            blur: cast.spec.blur ?? 0
            spread: cast.spec.spread ?? 0
            offset: cast.spec.y ?? 0
        }
    }
}
