import QtQuick
import GameScrcpy.Theme

ShaderEffect {
    id: glint

    property real radius: 0
    property real angleDegrees: 140
    property real reach: 0.34
    property color color: Theme.glass.glint

    readonly property size area: Qt.size(width, height)
    readonly property real angle: angleDegrees * Math.PI / 180
    readonly property color tint: glint.color

    visible: glint.color.a > 0 && width > 0 && height > 0 && GraphicsInfo.shaderType === GraphicsInfo.RhiShader
    fragmentShader: "shaders/glint.frag.qsb"
}
