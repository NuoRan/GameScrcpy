import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: spinner

    property real size: Theme.size.spinner

    implicitWidth: spinner.size
    implicitHeight: spinner.size
    Accessible.role: Accessible.Indicator
    Accessible.name: qsTr("Working")

    Shape {
        id: glyph

        readonly property real reach: spinner.width / 2 - Theme.size.spinnerStroke / 2

        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: Theme.glass.spinnerTrack
            strokeWidth: Theme.size.spinnerStroke
            fillColor: "transparent"

            PathAngleArc {
                centerX: spinner.width / 2
                centerY: spinner.height / 2
                radiusX: glyph.reach
                radiusY: glyph.reach
                startAngle: 0
                sweepAngle: 360
            }
        }

        ShapePath {
            strokeColor: Theme.colors.accent
            strokeWidth: Theme.size.spinnerStroke
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap

            PathAngleArc {
                centerX: spinner.width / 2
                centerY: spinner.height / 2
                radiusX: glyph.reach
                radiusY: glyph.reach
                startAngle: -135
                sweepAngle: 90
            }
        }

        RotationAnimator on rotation {
            running: spinner.visible && !Theme.reducedMotion
            from: 0
            to: 360
            duration: Theme.motion.spin
            loops: Animation.Infinite
        }
    }
}
