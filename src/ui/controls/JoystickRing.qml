import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: ring

    property bool selected: false

    Shadows {
        anchors.fill: parent
        visible: ring.selected
        radius: width / 2
        specs: Theme.glass.joySelectedGlow
    }

    Shape {
        objectName: "joystickFill"
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: ring.width / 2
                centerY: ring.height / 2
                centerRadius: ring.width * Math.SQRT1_2
                focalX: ring.width / 2
                focalY: ring.height / 2

                GradientStop {
                    position: 0
                    color: Theme.colors.keyHintRingFill
                }
                GradientStop {
                    position: 1
                    color: Theme.glass.joyFillEdge
                }
            }

            PathAngleArc {
                centerX: ring.width / 2
                centerY: ring.height / 2
                radiusX: ring.width / 2
                radiusY: ring.height / 2
                startAngle: 0
                sweepAngle: 360
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: "transparent"
        border.width: ring.selected ? Theme.size.focusRing : Theme.size.strokeBold
        border.color: ring.selected ? Theme.colors.accent : Theme.colors.keyHintRing
    }
}
