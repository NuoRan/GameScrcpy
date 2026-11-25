pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: panel

    enum Level {
        Nav,
        Island,
        Card,
        Thick
    }

    property int level: GlassPanel.Island
    property real radius: Theme.radius.xl
    property bool shadowed: level === GlassPanel.Island || level === GlassPanel.Thick
    property bool hovered: false
    property bool spotlightEnabled: false
    property real spotlightX: width / 2
    property real spotlightY: height / 2
    default property alias content: inner.data
    readonly property color tint: {
        switch (level) {
        case GlassPanel.Nav:
            return Theme.glass.nav
        case GlassPanel.Card:
            return hovered ? Theme.glass.cardHover : Theme.glass.card
        case GlassPanel.Thick:
            return Theme.glass.thick
        default:
            return Theme.glass.island
        }
    }
    readonly property bool floating: level === GlassPanel.Thick

    RectangularShadow {
        visible: panel.shadowed
        anchors.fill: face
        radius: face.radius
        offset.y: panel.floating ? Theme.glass.floatShadowOffset : Theme.glass.islandShadowOffset
        blur: panel.floating ? Theme.glass.floatShadowBlur : Theme.glass.islandShadowBlur
        color: panel.floating ? Theme.glass.floatShadow : Theme.glass.islandShadow
    }

    Rectangle {
        id: face

        anchors.fill: parent
        radius: panel.radius
        color: panel.tint
        border.width: Theme.size.stroke
        border.color: panel.floating ? Theme.glass.edgeStrong : Theme.glass.edge

        Behavior on color {
            ColorAnimation {
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    Rectangle {
        anchors.fill: face
        radius: face.radius
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Theme.glass.lightTop
            }
            GradientStop {
                position: 0.45
                color: Theme.glass.lightClear
            }
        }
    }

    Rectangle {
        x: face.radius
        y: Theme.size.stroke
        width: Math.max(0, face.width - 2 * face.radius)
        height: Theme.size.stroke
        gradient: Gradient {
            orientation: Gradient.Horizontal

            GradientStop {
                position: 0
                color: Theme.glass.sheenFade
            }
            GradientStop {
                position: 0.5
                color: Theme.glass.sheen
            }
            GradientStop {
                position: 1
                color: Theme.glass.sheenFade
            }
        }
    }

    Loader {
        anchors.fill: face
        active: panel.spotlightEnabled && panel.hovered && !Theme.reducedTransparency
        sourceComponent: Shape {
            id: spot

            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: panel.spotlightX
                    centerY: panel.spotlightY
                    centerRadius: Theme.size.spotlight
                    focalX: panel.spotlightX
                    focalY: panel.spotlightY

                    GradientStop {
                        position: 0
                        color: Theme.glass.spotlight
                    }
                    GradientStop {
                        position: 1
                        color: Theme.clearOf(Theme.glass.spotlight)
                    }
                }

                PathRectangle {
                    width: spot.width
                    height: spot.height
                    radius: face.radius
                }
            }
        }
    }

    Item {
        id: inner

        anchors.fill: parent
    }
}
