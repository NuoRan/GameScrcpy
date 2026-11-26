pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: preview

    property var keys: []
    property bool portrait: false
    readonly property real ratio: preview.portrait ? 9 / 16 : 16 / 9
    readonly property real frameWidth: Math.min(preview.width, preview.height * preview.ratio)
    readonly property real frameHeight: preview.frameWidth / preview.ratio

    implicitHeight: preview.width / preview.ratio
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("%n key(s)", "", preview.keys.length)

    Rectangle {
        id: frame

        anchors.centerIn: parent
        width: preview.frameWidth
        height: preview.frameHeight
        radius: Theme.radius.md
        color: Theme.colors.videoBackdrop
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeDefault

        Repeater {
            model: preview.keys

            delegate: Item {
                id: mark

                required property var modelData
                readonly property string change: modelData.change ?? ""
                readonly property real side: Math.max(Theme.size.segment,
                                                      Math.min(modelData.width * frame.width,
                                                               modelData.height * frame.height))

                x: modelData.x * frame.width - width / 2
                y: modelData.y * frame.height - height / 2
                width: mark.side
                height: mark.side

                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: Theme.glass.thick
                    opacity: mark.change === "removed" ? Theme.disabledOpacity : 1
                    border.width: Theme.size.stroke
                    border.color: mark.change === "added" ? Theme.colors.successText
                                  : mark.change === "changed" ? Theme.colors.accent
                                  : mark.change === "removed" ? Theme.colors.dangerText
                                  : Theme.colors.strokeStrong
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - Theme.space.xxs
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    text: mark.modelData.key !== "" ? mark.modelData.key : mark.modelData.name
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.micro.size
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
            }
        }
    }
}
