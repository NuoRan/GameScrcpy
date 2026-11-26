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

                objectName: "marker"
                x: modelData.x * preview.width
                y: modelData.y * preview.height

                Rectangle {
                    x: -width / 2
                    y: -height / 2
                    width: Theme.size.keyCapTiny
                    height: width
                    radius: width / 2
                    color: Theme.colors.keyHintFill

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -Theme.size.stroke
                        radius: width / 2
                        color: "transparent"
                        border.width: Theme.size.stroke
                        border.color: Theme.colors.keyHintStroke
                    }
                }
            }
        }
    }
}
