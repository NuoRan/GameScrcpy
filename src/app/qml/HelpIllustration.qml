pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: art

    property string kind: "connect"
    readonly property real fit: Math.min(art.width / Theme.size.helpArtWidth, art.height / Theme.size.helpArtHeight)
    readonly property color accent: Theme.colors.accent
    readonly property color line: Theme.colors.textTertiary
    readonly property color fill: Theme.glass.chip
    readonly property color press: Theme.colors.statePress

    function tint(alpha: real): color {
        return Qt.rgba(art.accent.r, art.accent.g, art.accent.b, alpha)
    }

    implicitWidth: Theme.size.helpArtWidth
    implicitHeight: Theme.size.helpArtHeight
    Accessible.ignored: true

    component Box: Rectangle {
        property real left
        property real top
        property color stroke: art.line
        property real strokeWidth: 2

        x: left
        y: top
        color: art.fill
        border.color: stroke
        border.width: strokeWidth
    }

    component Ring: Rectangle {
        property real cx
        property real cy
        property real r
        property real strokeWidth: 2

        x: cx - r
        y: cy - r
        width: 2 * r
        height: 2 * r
        radius: r
        color: "transparent"
        border.color: art.line
        border.width: strokeWidth
    }

    Item {
        id: canvas

        x: (art.width - width * art.fit) / 2
        y: (art.height - height * art.fit) / 2
        width: Theme.size.helpArtWidth
        height: Theme.size.helpArtHeight
        scale: art.fit
        transformOrigin: Item.TopLeft

        Item {
            anchors.fill: parent
            visible: art.kind === "connect"

            Box {
                left: 40
                top: 22
                width: 44
                height: 78
                radius: 9
            }

            Rectangle {
                x: 48
                y: 32
                width: 28
                height: 52
                radius: 3
                color: art.tint(0.25)
            }

            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: art.accent
                    strokeWidth: 2.5
                    fillColor: "transparent"
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [2, 2]

                    PathSvg {
                        path: "M62 100 C 62 120 130 122 140 96"
                    }
                }
            }

            Box {
                left: 128
                top: 28
                width: 96
                height: 64
                radius: 7
            }

            Rectangle {
                x: 136
                y: 36
                width: 80
                height: 48
                radius: 3
                color: art.tint(0.2)
            }
        }

        Item {
            anchors.fill: parent
            visible: art.kind === "mirror"

            Box {
                left: 30
                top: 18
                width: 200
                height: 88
                radius: 8
            }

            Rectangle {
                x: 30
                y: 18
                width: 200
                height: 16
                radius: 8
                color: art.press
            }

            Rectangle {
                x: 80
                y: 40
                width: 100
                height: 14
                radius: 7
                color: art.tint(0.45)
            }

            Ring {
                cx: 60
                cy: 86
                r: 10
            }

            Ring {
                cx: 200
                cy: 84
                r: 8
            }
        }

        Item {
            anchors.fill: parent
            visible: art.kind === "editor"

            Box {
                left: 30
                top: 18
                width: 200
                height: 88
                radius: 8
            }

            Ring {
                cx: 70
                cy: 74
                r: 18
            }

            Repeater {
                model: [[70, 56], [52, 74], [88, 74], [70, 92]]

                delegate: Rectangle {
                    required property var modelData

                    x: modelData[0] - 7
                    y: modelData[1] - 7
                    width: 14
                    height: 14
                    radius: 4
                    color: art.press
                }
            }

            Rectangle {
                x: 178
                y: 66
                width: 24
                height: 24
                radius: 12
                color: art.tint(0.3)
                border.color: art.accent
                border.width: 2
            }

            Rectangle {
                x: 152
                y: 42
                width: 16
                height: 16
                radius: 8
                color: art.press
            }
        }

        Item {
            anchors.fill: parent
            visible: art.kind === "profiles"

            Repeater {
                model: 3

                delegate: Box {
                    required property int index

                    left: 56 + index * 16
                    top: 22 + index * 10
                    width: 120
                    height: 70
                    radius: 8
                    opacity: 0.5 + index * 0.25
                }
            }

            Rectangle {
                x: 114
                y: 74
                width: 12
                height: 12
                radius: 6
                color: art.accent
            }

            Rectangle {
                x: 144
                y: 64
                width: 12
                height: 12
                radius: 6
                color: art.accent
            }
        }

        Item {
            anchors.fill: parent
            visible: art.kind === "logic"

            Box {
                left: 30
                top: 30
                width: 70
                height: 40
                radius: 7
                color: Theme.glass.helpArtRed
                strokeWidth: 1.5
            }

            Box {
                left: 150
                top: 20
                width: 76
                height: 40
                radius: 7
                color: Theme.glass.helpArtBlue
                strokeWidth: 1.5
            }

            Box {
                left: 150
                top: 70
                width: 76
                height: 40
                radius: 7
                color: Theme.glass.helpArtGreen
                strokeWidth: 1.5
            }

            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: art.accent
                    strokeWidth: 2
                    fillColor: "transparent"

                    PathSvg {
                        path: "M100 50 C 125 50 125 40 150 40 M100 50 C 125 50 125 90 150 90"
                    }
                }
            }
        }

        Item {
            anchors.fill: parent
            visible: art.kind === "faq"

            Box {
                left: 54
                top: 20
                width: 110
                height: 56
                radius: 14
            }

            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: art.line
                    strokeWidth: 2
                    fillColor: art.fill

                    PathSvg {
                        path: "M80 76 l-8 18 20-18Z"
                    }
                }
            }

            Text {
                x: 109 - width / 2
                y: 57 - Theme.type.helpArtMark.lineHeight * 0.8
                textFormat: Text.PlainText
                text: "?"
                color: art.accent
                font: Theme.type.helpArtMark.font
            }

            Rectangle {
                x: 150
                y: 56
                width: 70
                height: 40
                radius: 12
                color: art.tint(0.2)
            }
        }
    }
}
