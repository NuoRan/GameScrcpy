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

            delegate: KeyHint {
                id: mark

                required property var modelData
                readonly property string change: modelData.change ?? ""

                x: modelData.x * frame.width - width / 2
                y: modelData.y * frame.height - height / 2
                type: modelData.type ?? ""
                frosted: false
                text: (modelData.key ?? "") !== "" ? modelData.key : (modelData.name ?? "")
                selected: mark.change === "changed" || mark.change === "added"
                ink: mark.change === "added" ? Theme.colors.success : Theme.colors.accent
                edge: mark.change === "removed" ? Theme.colors.danger : Theme.colors.keyHintStroke
                opacity: mark.change === "removed" ? Theme.disabledOpacity : 1
            }
        }
    }
}
