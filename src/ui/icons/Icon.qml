pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

import "IconPaths.js" as IconPaths

Item {
    id: icon

    property string name
    property string customPath: ""
    property real size: Theme.size.icon
    property real stroke: Theme.size.iconStroke
    property color color: Theme.colors.textSecondary
    property bool filled: false
    property bool reached: false

    readonly property real grid: 24
    readonly property var drawing: {
        if (icon.customPath !== "")
            return { s: icon.customPath }
        const found = IconPaths.icons[icon.name]
        if (found === undefined && icon.name !== "")
            console.warn("no icon named", icon.name)
        return found ?? ({})
    }

    implicitWidth: icon.size
    implicitHeight: icon.size

    onVisibleChanged: if (visible) icon.reached = true
    Component.onCompleted: {
        const found = icon.drawing
        if (visible)
            icon.reached = true
    }

    Loader {
        anchors.fill: parent
        active: icon.reached
        sourceComponent: Shape {
            objectName: "iconShape"
            width: icon.grid
            height: icon.grid
            scale: icon.size / icon.grid
            transformOrigin: Item.TopLeft
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: icon.filled ? "transparent" : icon.color
                strokeWidth: icon.filled ? -1 : icon.stroke
                fillColor: icon.filled ? icon.color : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin

                PathSvg {
                    path: icon.drawing.s ?? ""
                }
            }

            ShapePath {
                strokeColor: icon.filled ? "transparent" : icon.color
                strokeWidth: icon.filled ? -1 : icon.stroke
                fillColor: icon.color
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin

                PathSvg {
                    path: icon.drawing.f ?? ""
                }
            }

            ShapePath {
                strokeColor: icon.filled ? "transparent" : icon.color
                strokeWidth: icon.filled ? -1 : icon.stroke
                strokeStyle: ShapePath.DashLine
                dashPattern: (icon.drawing.g ?? [1, 0]).map(length => length / icon.stroke)
                fillColor: icon.filled ? icon.color : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin

                PathSvg {
                    path: icon.drawing.d ?? ""
                }
            }
        }
    }
}
