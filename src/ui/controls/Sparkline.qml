import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: spark

    property var values: []
    property color color: Theme.colors.textSecondary
    readonly property real low: values.length > 0 ? Math.min(...values) : 0
    readonly property real high: values.length > 0 ? Math.max(...values) : 0

    implicitHeight: Theme.size.spark

    Shape {
        anchors.fill: parent
        visible: spark.values.length > 1
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: spark.color
            strokeWidth: Theme.size.stroke + Theme.size.stroke / 2
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathPolyline {
                path: {
                    const count = spark.values.length
                    if (count < 2)
                        return []
                    const span = spark.high - spark.low
                    const inset = Theme.size.stroke
                    const usable = Math.max(0, spark.height - 2 * inset)
                    const points = []
                    for (let index = 0; index < count; ++index) {
                        const share = span > 0 ? (spark.values[index] - spark.low) / span : 0.5
                        points.push(Qt.point(index * spark.width / (count - 1), inset + (1 - share) * usable))
                    }
                    return points
                }
            }
        }
    }
}
