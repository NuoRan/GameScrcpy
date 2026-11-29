pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: glint

    property real radius: 0
    property real angleDegrees: Theme.glass.glintAngle
    property real reach: Theme.glass.glintReach
    property color color: Theme.glass.glint
    property bool reached: false

    readonly property size area: Qt.size(width, height)
    readonly property real angle: angleDegrees * Math.PI / 180
    readonly property color tint: color

    onVisibleChanged: if (visible) glint.reached = true
    Component.onCompleted: if (visible) glint.reached = true

    Loader {
        anchors.fill: parent
        active: glint.reached
        sourceComponent: ShaderEffect {
            objectName: "glintEffect"
            anchors.fill: parent
            readonly property size area: glint.area
            property real radius: glint.radius
            readonly property real angle: glint.angle
            property real reach: glint.reach
            readonly property color tint: glint.tint
            visible: glint.color.a > 0 && width > 0 && height > 0
                     && GraphicsInfo.shaderType === GraphicsInfo.RhiShader
            fragmentShader: "shaders/glint.frag.qsb"
        }
    }
}
