pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: backdrop

    property color colorA: Theme.glass.glowA
    property color colorB: Theme.glass.glowB
    property color colorC: Theme.glass.glowC
    property bool drifting: true
    readonly property bool moving: drifting && visible && Window.active
                                   && !Theme.reducedMotion && !Theme.reducedTransparency
    readonly property real span: Math.max(width, height)

    clip: true

    component Glow: Shape {
        id: glow

        required property color tint
        required property real cx
        required property real cy
        required property real size
        property real reach: 0
        property int period: Theme.motion.drift
        property real offsetX: 0
        property real offsetY: 0

        x: cx * backdrop.width - size / 2 + offsetX
        y: cy * backdrop.height - size / 2 + offsetY
        width: size
        height: size
        preferredRendererType: Shape.CurveRenderer

        Behavior on tint {
            ColorAnimation {
                duration: Theme.motion.ambientFade
            }
        }

        SequentialAnimation {
            running: backdrop.moving
            loops: Animation.Infinite

            ParallelAnimation {
                NumberAnimation {
                    target: glow
                    property: "offsetX"
                    to: glow.reach
                    duration: glow.period / 2
                    easing.type: Easing.InOutSine
                }
                NumberAnimation {
                    target: glow
                    property: "offsetY"
                    to: glow.reach / 2
                    duration: glow.period / 2
                    easing.type: Easing.InOutSine
                }
            }
            ParallelAnimation {
                NumberAnimation {
                    target: glow
                    property: "offsetX"
                    to: -glow.reach / 2
                    duration: glow.period / 2
                    easing.type: Easing.InOutSine
                }
                NumberAnimation {
                    target: glow
                    property: "offsetY"
                    to: glow.reach
                    duration: glow.period / 2
                    easing.type: Easing.InOutSine
                }
            }
        }

        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: glow.size / 2
                centerY: glow.size / 2
                centerRadius: glow.size / 2
                focalX: glow.size / 2
                focalY: glow.size / 2

                GradientStop {
                    position: 0
                    color: glow.tint
                }
                GradientStop {
                    position: 1
                    color: Theme.clearOf(glow.tint)
                }
            }

            PathRectangle {
                width: glow.size
                height: glow.size
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.glass.base
    }

    Item {
        anchors.fill: parent
        opacity: Theme.glass.glowStrength

        Glow {
            tint: backdrop.colorA
            cx: 0.18
            cy: 0.12
            size: backdrop.span * 0.72
            reach: backdrop.span * 0.05
        }
        Glow {
            tint: backdrop.colorB
            cx: 0.86
            cy: 0.42
            size: backdrop.span * 0.8
            reach: -backdrop.span * 0.06
            period: Theme.motion.drift * 1.25
        }
        Glow {
            tint: backdrop.colorC
            cx: 0.48
            cy: 1.02
            size: backdrop.span * 0.66
            reach: backdrop.span * 0.045
            period: Theme.motion.drift * 1.12
            opacity: Theme.glass.glowWeakWeight
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.glass.dim
    }

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: backdrop.width / 2
                centerY: backdrop.height * 0.45
                centerRadius: backdrop.span * 0.55
                focalX: centerX
                focalY: centerY

                GradientStop {
                    position: 0
                    color: Theme.glass.vignette
                }
                GradientStop {
                    position: 1
                    color: Theme.clearOf(Theme.glass.vignette)
                }
            }

            PathRectangle {
                width: backdrop.width
                height: backdrop.height
            }
        }
    }
}
