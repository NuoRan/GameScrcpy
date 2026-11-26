import QtQuick
import QtQuick.Effects
import GameScrcpy.Theme

Item {
    id: frosted

    property real radius: 0
    property real blur: Theme.glass.thickBlur
    property real saturation: Theme.glass.thickSaturation
    property Item behind: Frost.holders.length >= 0 ? Frost.itemFor(frosted.Window.window) : null
    readonly property bool active: !Theme.reducedTransparency && frosted.behind !== null && frosted.visible
                                   && frosted.width > 0 && frosted.height > 0
    readonly property rect area: frosted.active ? frosted.areaOf(frosted.x, frosted.y, frosted.width, frosted.height)
                                                : Qt.rect(0, 0, 0, 0)

    function areaOf(left: real, top: real, wide: real, high: real): rect {
        return frosted.parent !== null ? frosted.parent.mapToItem(frosted.behind, left, top, wide, high)
                                       : Qt.rect(0, 0, 0, 0)
    }

    ShaderEffectSource {
        id: grab

        width: frosted.width
        height: frosted.height
        visible: false
        live: frosted.active
        sourceItem: frosted.active ? frosted.behind : null
        sourceRect: frosted.area
    }

    Rectangle {
        id: shape

        width: frosted.width
        height: frosted.height
        radius: frosted.radius
        visible: false
        layer.enabled: frosted.active
    }

    MultiEffect {
        anchors.fill: parent
        visible: frosted.active
        source: grab
        blurEnabled: true
        blurMax: 64
        blur: Math.min(1, frosted.blur / 32)
        saturation: frosted.saturation - 1
        maskEnabled: true
        maskSource: shape
    }
}
