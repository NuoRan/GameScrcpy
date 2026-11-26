import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: spark

    property var values: []
    property color color: Theme.colors.accent
    readonly property real low: values.length > 0 ? Math.min(...values) : 0
    readonly property real high: values.length > 0 ? Math.max(...values) : 0
    readonly property var points: {
        const count = spark.values.length
        if (count < 2)
            return []
        const span = spark.high - spark.low || 1
        const top = Theme.size.sparkline
        return spark.values.map((value, index) => Qt.point(index * Theme.size.sparkWidth / (count - 1),
                                                         top - Theme.size.sparkFloor
                                                         - (value - spark.low) / span * (top - Theme.size.sparkRoom)))
    }

    implicitWidth: Theme.size.sparkWidth
    implicitHeight: Theme.size.sparkline

    Shape {
        width: Theme.size.sparkWidth
        height: Theme.size.sparkline
        visible: spark.points.length > 1
        preferredRendererType: Shape.CurveRenderer
        transform: Scale {
            xScale: spark.width / Theme.size.sparkWidth
            yScale: spark.height / Theme.size.sparkline
        }

        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillColor: Theme.alpha(spark.color, Theme.size.sparkArea)

            PathPolyline {
                path: spark.points.length > 1
                      ? spark.points.concat([Qt.point(Theme.size.sparkWidth, Theme.size.sparkline),
                                             Qt.point(0, Theme.size.sparkline)])
                      : []
            }
        }

        ShapePath {
            strokeColor: spark.color
            strokeWidth: Theme.size.sparkStroke
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathPolyline {
                path: spark.points
            }
        }
    }
}
