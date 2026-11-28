import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: logo

    readonly property real unit: logo.width / Theme.size.logo

    implicitWidth: Theme.size.logo
    implicitHeight: Theme.size.logo

    Accessible.ignored: true

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: 0
                y1: 0
                x2: logo.width
                y2: logo.height

                GradientStop {
                    position: 0
                    color: Theme.glass.brandFrom
                }
                GradientStop {
                    position: 0.55
                    color: Theme.glass.brandMid
                }
                GradientStop {
                    position: 1
                    color: Theme.glass.brandTo
                }
            }

            PathRectangle {
                width: logo.width
                height: logo.height
                radius: Theme.radius.logo * logo.unit
            }
        }

        ShapePath {
            strokeWidth: Theme.size.stroke
            strokeColor: Theme.glass.brandEdge
            fillColor: "transparent"

            PathRectangle {
                x: Theme.size.stroke / 2
                y: Theme.size.stroke / 2
                width: logo.width - Theme.size.stroke
                height: logo.height - Theme.size.stroke
                radius: Theme.radius.logo * logo.unit - Theme.size.stroke / 2
            }
        }

        ShapePath {
            strokeWidth: Theme.size.logoStroke * logo.unit
            strokeColor: Theme.glass.brandInk
            fillColor: "transparent"

            PathRectangle {
                x: (Theme.size.logoFrameX + Theme.size.logoStroke / 2) * logo.unit
                y: (Theme.size.logoFrameY + Theme.size.logoStroke / 2) * logo.unit
                width: (Theme.size.logoFrameWidth + Theme.size.logoStroke) * logo.unit
                height: (Theme.size.logoFrameHeight + Theme.size.logoStroke) * logo.unit
                radius: (Theme.radius.logoFrame - Theme.size.logoStroke / 2) * logo.unit
            }
        }
    }
}
