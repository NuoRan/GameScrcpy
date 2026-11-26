pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme

Item {
    id: art

    property string state: ""
    readonly property real fit: Math.min(art.width / Theme.size.guideCableWidth, art.height / Theme.size.guideCableHeight)
    readonly property color accent: Theme.colors.accent
    readonly property color line: Theme.colors.textTertiary

    function tint(alpha: real): color {
        return Qt.rgba(art.accent.r, art.accent.g, art.accent.b, alpha)
    }

    implicitWidth: Theme.size.guideCableWidth
    implicitHeight: Theme.size.guideCableHeight
    Accessible.ignored: true

    Item {
        x: (art.width - width * art.fit) / 2
        y: (art.height - height * art.fit) / 2
        width: Theme.size.guideCableWidth
        height: Theme.size.guideCableHeight
        scale: art.fit
        transformOrigin: Item.TopLeft

        Rectangle {
            x: 40
            y: 40
            width: 80
            height: 150
            radius: 14
            color: Theme.glass.chip
            border.color: art.line
            border.width: 2
        }

        Rectangle {
            x: 50
            y: 56
            width: 60
            height: 110
            radius: 5
            color: art.state === "ok" ? Theme.glass.guideOk : art.tint(0.22)
        }

        Shape {
            anchors.fill: parent
            visible: art.state === "ok"
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: Theme.colors.success
                strokeWidth: 5
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap

                PathSvg {
                    path: "M66 110 l10 10 20-22"
                }
            }
        }

        Rectangle {
            x: 80 - 22
            y: 111 - 22
            width: 44
            height: 44
            radius: 22
            visible: art.state === "wait"
            color: "transparent"
            border.color: art.accent
            border.width: 2
            opacity: 0.8
        }

        Rectangle {
            x: 80 - 34
            y: 111 - 34
            width: 68
            height: 68
            radius: 34
            visible: art.state === "wait"
            color: "transparent"
            border.color: art.accent
            border.width: 1.5
            opacity: 0.4

            SequentialAnimation on opacity {
                running: art.state === "wait" && art.visible && !Theme.reducedMotion
                loops: Animation.Infinite

                NumberAnimation {
                    to: 0.1
                    duration: Theme.motion.pulse
                }
                NumberAnimation {
                    to: 0.4
                    duration: Theme.motion.pulse
                }
            }
        }

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: art.accent
                strokeWidth: 2.5
                fillColor: "transparent"
                strokeStyle: ShapePath.DashLine
                dashPattern: [2.4, 2.4]

                PathSvg {
                    path: "M80 190 C 80 230 190 236 200 180"
                }
            }

            ShapePath {
                strokeColor: art.line
                strokeWidth: 2
                fillColor: "transparent"

                PathSvg {
                    path: "M200 182h40M220 164v18"
                }
            }
        }

        Rectangle {
            x: 160
            y: 80
            width: 120
            height: 84
            radius: 9
            color: Theme.glass.chip
            border.color: art.line
            border.width: 2
        }

        Rectangle {
            x: 170
            y: 90
            width: 100
            height: 64
            radius: 4
            color: art.tint(0.16)
        }
    }
}
