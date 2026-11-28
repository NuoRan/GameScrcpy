pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: preview

    property var keys: []
    property bool portrait: false
    property string serial
    property string target
    readonly property string phone: preview.serial !== "" ? preview.serial : preview.mirroringWith(preview.target)
    readonly property var picture: DeviceManager.pictureOf(preview.phone)
    readonly property bool framed: preview.picture !== null && preview.picture.hasImage
                                   && preview.picture.size.width > 0 && preview.picture.size.height > 0
                                   && (preview.picture.size.height > preview.picture.size.width) === preview.portrait
    readonly property real ratio: preview.framed ? preview.picture.size.width / preview.picture.size.height
                                                 : preview.portrait ? 9 / 16 : 16 / 9

    implicitHeight: preview.width / preview.ratio
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("%n key(s)", "", preview.keys.length)

    function mirroringWith(draft: string): string {
        const parts = draft.split(":")
        if (parts[0] !== "profile" || (parts[1] ?? "") === "")
            return ""
        return DeviceManager.mirrors.find(mirror => mirror.profileId === parts[1])?.serial ?? ""
    }

    Rectangle {
        id: frame

        anchors.fill: parent
        radius: Theme.radius.thumb
        color: Theme.colors.videoBackdrop
        clip: true

        Item {
            id: area

            readonly property real fitted: Math.min(frame.width, frame.height * preview.ratio)

            objectName: "draftScreen"
            anchors.centerIn: parent
            width: area.fitted
            height: area.fitted / preview.ratio

            Loader {
                objectName: "draftPicture"
                anchors.fill: parent
                active: preview.framed

                sourceComponent: ThumbnailView {
                    id: shot

                    radius: Theme.radius.thumb

                    Binding {
                        target: shot
                        property: "image"
                        value: preview.picture?.image
                        when: preview.picture !== null
                    }
                }
            }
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

                objectName: "draftKey"
                x: area.x + modelData.x * area.width - width / 2
                y: area.y + modelData.y * area.height - height / 2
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
