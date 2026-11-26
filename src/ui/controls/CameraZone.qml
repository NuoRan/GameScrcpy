import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Shape {
    id: zone

    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeColor: Theme.glass.camZone
        strokeWidth: Theme.size.strokeBold
        strokeStyle: ShapePath.DashLine
        dashPattern: Theme.size.camZoneDash
        fillColor: "transparent"

        PathRectangle {
            x: Theme.size.strokeBold / 2
            y: Theme.size.strokeBold / 2
            width: zone.width - Theme.size.strokeBold
            height: zone.height - Theme.size.strokeBold
            radius: Theme.radius.lg - Theme.size.strokeBold / 2
        }
    }
}
