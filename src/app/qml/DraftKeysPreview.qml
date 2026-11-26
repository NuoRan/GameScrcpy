pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: preview

    property var keys: []
    property bool portrait: false
    property url picture
    readonly property real ratio: preview.portrait ? 9 / 16 : 16 / 9

    implicitHeight: preview.width / preview.ratio
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("%n key(s)", "", preview.keys.length)

    Rectangle {
        id: frame

        anchors.fill: parent
        radius: Theme.radius.thumb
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
            radius: frame.radius
            color: Theme.glass.previewDim
        }

        Repeater {
            model: preview.keys

            delegate: Item {
                id: mark

                required property var modelData
                readonly property string change: modelData.change ?? ""
                readonly property bool lit: mark.change === "changed" || mark.change === "added"

                x: modelData.x * frame.width - width / 2
                y: modelData.y * frame.height - height / 2
                width: Theme.size.keyCap
                height: Theme.size.keyCap
                opacity: mark.change === "removed" ? Theme.disabledOpacity : 1

                Shadows {
                    anchors.fill: parent
                    radius: width / 2
                    specs: mark.lit ? Theme.glass.previewKeyGlow : Theme.glass.keyCapShadow
                }

                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: Theme.colors.keyHintFill
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: mark.lit ? -Theme.size.focusRing : -Theme.size.stroke
                    radius: width / 2
                    color: "transparent"
                    border.width: mark.lit ? Theme.size.focusRing : Theme.size.stroke
                    border.color: mark.change === "added" ? Theme.colors.success
                                  : mark.change === "changed" ? Theme.colors.accent
                                  : mark.change === "removed" ? Theme.colors.danger : Theme.colors.keyHintStroke
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - Theme.space.xs
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    text: mark.modelData.key !== "" ? mark.modelData.key : mark.modelData.name
                    color: Theme.colors.keyHintText
                    font: Theme.type.monoKey.font
                    elide: Text.ElideRight
                }
            }
        }
    }
}
