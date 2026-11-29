pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import GameScrcpy.Theme

Item {
    id: frosted

    property real radius: 0
    property real blur: Theme.glass.thickBlur
    property real saturation: Theme.glass.thickSaturation
    readonly property real strength: Math.min(1, frosted.blur / 32)
    readonly property real reach: Math.ceil(effect.blurMax * frosted.strength)
    readonly property bool active: !Theme.reducedTransparency && sources.items.length > 0 && frosted.visible
                                   && frosted.width > 0 && frosted.height > 0

    FrostSources {
        id: sources

        item: frosted
    }

    Rectangle {
        objectName: "frostBase"
        anchors.fill: parent
        visible: frosted.active
        radius: frosted.radius
        color: frosted.Window.window !== null ? frosted.Window.window.color : Theme.glass.base
    }

    Item {
        id: grabs

        x: -frosted.reach
        y: -frosted.reach
        width: frosted.width + 2 * frosted.reach
        height: frosted.height + 2 * frosted.reach
        visible: false

        Repeater {
            model: frosted.active ? sources.items : []

            ShaderEffectSource {
                id: grab

                required property Item modelData

                objectName: "frostGrab"
                anchors.fill: parent
                sourceItem: grab.modelData
                sourceRect: placement.rect
                live: true

                MappedRect {
                    id: placement

                    item: frosted
                    to: grab.modelData
                    margin: frosted.reach
                }
            }
        }
    }

    Item {
        id: shape

        objectName: "frostShape"
        width: grabs.width
        height: grabs.height
        visible: false
        layer.enabled: frosted.active

        Rectangle {
            x: frosted.reach
            y: frosted.reach
            width: frosted.width
            height: frosted.height
            radius: frosted.radius
        }
    }

    MultiEffect {
        id: effect

        objectName: "frostBlur"
        x: grabs.x
        y: grabs.y
        width: grabs.width
        height: grabs.height
        visible: frosted.active
        source: grabs
        autoPaddingEnabled: false
        blurEnabled: frosted.active
        blurMax: 64
        blur: frosted.strength
        saturation: frosted.saturation - 1
        maskEnabled: true
        maskSource: shape
    }
}
