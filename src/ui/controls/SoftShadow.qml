import QtQuick
import GameScrcpy.Theme

Item {
    id: soft

    property real radius: 0
    property color color: "transparent"
    property real blur: 0
    property real spread: 0
    property real offset: 0
    readonly property real margin: blur + Math.max(0, spread) + Math.abs(offset)

    ShaderEffect {
        property size area: Qt.size(width, height)
        property rect faceRect: Qt.rect(soft.margin, soft.margin, soft.width, soft.height)
        property real faceRadius: Math.min(soft.radius, soft.width / 2, soft.height / 2)
        property rect shadeRect: Qt.rect(soft.margin - soft.spread, soft.margin + soft.offset - soft.spread,
                                         Math.max(0, soft.width + 2 * soft.spread),
                                         Math.max(0, soft.height + 2 * soft.spread))
        property real shadeRadius: Math.max(0, Math.min(soft.radius + soft.spread, shadeRect.width / 2,
                                                        shadeRect.height / 2))
        property real sigma: Math.max(Theme.size.stroke / 2, soft.blur / 2)
        property color tint: soft.color

        x: -soft.margin
        y: -soft.margin
        width: soft.width + 2 * soft.margin
        height: soft.height + 2 * soft.margin
        visible: soft.color.a > 0 && soft.width > 0 && soft.height > 0
                 && GraphicsInfo.shaderType === GraphicsInfo.RhiShader
        fragmentShader: "shaders/softshadow.frag.qsb"
    }
}
