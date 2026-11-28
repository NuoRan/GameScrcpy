pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: preview

    property var markers: []
    property bool portrait: false
    property url picture
    property real radius: Theme.radius.thumb
    property bool topOnly: false

    implicitWidth: portrait ? Theme.size.previewPortrait : Theme.size.previewLong
    implicitHeight: Theme.size.previewShort

    Accessible.role: Accessible.Graphic
    Accessible.ignored: true

    Rectangle {
        id: plate

        anchors.fill: parent
        radius: preview.radius
        bottomLeftRadius: preview.topOnly ? 0 : preview.radius
        bottomRightRadius: preview.topOnly ? 0 : preview.radius
        color: Theme.colors.videoBackdrop
        clip: true

        Image {
            anchors.fill: parent
            visible: preview.picture.toString() !== ""
            source: preview.picture
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            smooth: true
        }

        Rectangle {
            anchors.fill: parent
            radius: plate.radius
            bottomLeftRadius: plate.bottomLeftRadius
            bottomRightRadius: plate.bottomRightRadius
            color: Theme.glass.thumbDim
        }

        Repeater {
            model: preview.markers

            delegate: Item {
                id: marker

                required property var modelData
                readonly property string kind: modelData.type ?? ""
                readonly property real reachX: (modelData.rx ?? 0) * preview.width
                readonly property real reachY: (modelData.ry ?? 0) * preview.height
                readonly property bool ringed: ["wasd", "rightWalk", "padStick", "dial", "actionWheel"].includes(kind)
                                               && reachX > 0 && reachY > 0
                readonly property bool zoned: ["camera", "padCamera", "freeLook"].includes(kind) && reachX > 0 && reachY > 0

                objectName: "marker"
                x: modelData.x * preview.width
                y: modelData.y * preview.height

                JoystickRing {
                    visible: marker.ringed
                    x: -width / 2
                    y: -height / 2
                    width: Math.max(Theme.size.keyCapTiny, 2 * Math.min(marker.reachX, marker.reachY))
                    height: width
                }

                CameraZone {
                    visible: marker.zoned
                    x: -width / 2
                    y: -height / 2
                    width: Math.max(Theme.size.keyCapTiny, 2 * marker.reachX)
                    height: Math.max(Theme.size.keyCapTiny, 2 * marker.reachY)
                }

                KeyHint {
                    visible: !marker.ringed && !marker.zoned
                    x: -width / 2
                    y: -height / 2
                    tiny: true
                    frosted: false
                    type: marker.kind
                }
            }
        }
    }
}
