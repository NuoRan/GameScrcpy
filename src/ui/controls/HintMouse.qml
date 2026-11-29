import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

import "HintPaths.js" as HintPaths

Item {
    id: mouse

    property string button
    property real factor: 1

    readonly property real halfWidth: Theme.hint.mouseWidth / 2
    readonly property real halfHeight: Theme.hint.mouseHeight / 2
    readonly property bool sideways: mouse.button === "wheelLeft" || mouse.button === "wheelRight"
    readonly property real spare: mouse.sideways ? Theme.hint.wheelReach + Theme.hint.wheelArrow : 0
    readonly property bool wheel: ["middle", "wheel", "wheelUp", "wheelDown", "wheelLeft", "wheelRight"]
                                  .indexOf(mouse.button) >= 0
    readonly property bool side: mouse.button === "back" || mouse.button === "forward"
    readonly property var heading: ({ wheelUp: -90, wheelDown: 90, wheelLeft: 180, wheelRight: 0 })[mouse.button]
    readonly property var tip: {
        const reach = Theme.hint.wheelReach
        switch (mouse.button) {
        case "wheelUp":
            return [0, -mouse.halfHeight - reach]
        case "wheelDown":
            return [0, mouse.halfHeight + reach]
        case "wheelLeft":
            return [-mouse.halfWidth - reach, 0]
        case "wheelRight":
            return [mouse.halfWidth + reach, 0]
        }
        return [0, 0]
    }

    implicitWidth: (Theme.hint.mouseWidth + 2 * mouse.spare) * mouse.factor
    implicitHeight: Theme.hint.mouseHeight * mouse.factor

    Shape {
        x: mouse.width / 2
        y: mouse.height / 2
        scale: mouse.factor
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: Theme.colors.keyHintFace
            strokeColor: Theme.colors.keyHintInk
            strokeWidth: Theme.hint.mouseEdge

            PathRectangle {
                x: -mouse.halfWidth
                y: -mouse.halfHeight
                width: Theme.hint.mouseWidth
                height: Theme.hint.mouseHeight
                radius: Theme.hint.mouseCorner
            }
        }

        ShapePath {
            fillColor: mouse.button === "left" || mouse.button === "right" ? Theme.colors.accent : "transparent"
            strokeColor: "transparent"
            strokeWidth: -1

            PathSvg {
                path: mouse.button === "left" || mouse.button === "right"
                      ? HintPaths.mouseButton(mouse.halfWidth, mouse.halfHeight, Theme.hint.mouseCorner,
                                              Theme.hint.mouseSplit, mouse.button === "right" ? 1 : -1)
                      : ""
            }
        }

        ShapePath {
            fillColor: "transparent"
            strokeColor: Theme.colors.keyHintInk
            strokeWidth: Theme.hint.mouseLine
            capStyle: ShapePath.RoundCap
            startX: 0
            startY: -mouse.halfHeight

            PathLine {
                x: 0
                y: Theme.hint.mouseSplit - mouse.halfHeight
            }
        }

        ShapePath {
            fillColor: mouse.wheel ? Theme.colors.accent : "transparent"
            strokeColor: "transparent"
            strokeWidth: -1

            PathRectangle {
                x: -Theme.hint.wheelWidth / 2
                y: Theme.hint.wheelTop - mouse.halfHeight
                width: Theme.hint.wheelWidth
                height: Theme.hint.wheelHeight
                radius: Theme.hint.wheelWidth / 2
            }
        }

        ShapePath {
            fillColor: mouse.side ? Theme.colors.accent : "transparent"
            strokeColor: "transparent"
            strokeWidth: -1

            PathRectangle {
                x: -mouse.halfWidth - Theme.hint.sideWidth / 2
                y: mouse.button === "forward" ? Theme.hint.forwardTop : Theme.hint.backTop
                width: Theme.hint.sideWidth
                height: Theme.hint.sideHeight
                radius: Theme.hint.sideWidth / 2
            }
        }

        ShapePath {
            fillColor: "transparent"
            strokeColor: mouse.heading !== undefined ? Theme.colors.accent : "transparent"
            strokeWidth: Theme.hint.mouseEdge
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathSvg {
                path: mouse.heading !== undefined
                      ? HintPaths.chevron(mouse.tip, mouse.heading, Theme.hint.wheelArrow, Theme.hint.chevronOpen) : ""
            }
        }
    }
}
