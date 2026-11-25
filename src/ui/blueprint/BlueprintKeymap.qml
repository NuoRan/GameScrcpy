pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Rectangle {
    id: map

    property var hints: []
    property string current: ""

    signal controlChosen(string control)

    readonly property real picture: Math.max(0, width - 2 * Theme.space.sm)
    readonly property real screenHeight: Math.round(Theme.size.bpKeymap * 0.47)

    objectName: "bpKeymap"
    implicitWidth: Theme.size.bpKeymap
    implicitHeight: caption.implicitHeight + map.screenHeight + 3 * Theme.space.sm
    radius: Theme.radius.lg
    color: Theme.colors.bgOverlay
    border.width: Theme.size.stroke
    border.color: Theme.colors.strokeDefault

    Text {
        id: caption

        x: Theme.space.sm
        y: Theme.space.sm
        width: parent.width - 2 * x
        textFormat: Text.PlainText
        text: qsTr("Keys: click one to open its file")
        elide: Text.ElideRight
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.micro.size
        font.weight: Theme.type.micro.weight
    }

    Rectangle {
        id: screen

        x: Theme.space.sm
        y: caption.y + caption.height + Theme.space.xs
        width: map.picture
        height: map.screenHeight
        radius: Theme.radius.sm
        color: Theme.colors.bgBase
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeSubtle
        clip: true
    }

    Repeater {
        model: map.hints

        delegate: Rectangle {
            id: key

            required property var modelData
            readonly property string control: String(modelData.id ?? "")
            readonly property bool chosen: key.control !== "" && key.control === map.current
            readonly property bool stick: String(modelData.type ?? "") === "wasd"
                                      || String(modelData.type ?? "") === "padStick"

            objectName: "bpKeymap_" + key.control
            x: screen.x + Number(modelData.x ?? 0) * screen.width - width / 2
            y: screen.y + Number(modelData.y ?? 0) * screen.height - height / 2
            width: key.stick ? Theme.size.bpKeymapStick
                             : Math.max(Theme.size.bpKeymapKey, keyText.implicitWidth + 2 * Theme.space.xxs)
            height: key.stick ? Theme.size.bpKeymapStick : Theme.size.bpKeymapKey
            radius: width / 2
            color: key.chosen ? Theme.colors.accent : Theme.colors.bgRaised
            border.width: Theme.size.stroke
            border.color: key.chosen ? Theme.colors.accent : Theme.colors.strokeDefault
            opacity: key.stick ? Theme.disabledOpacity : 1.0

            Accessible.role: Accessible.Button
            Accessible.name: key.control
            Accessible.description: qsTr("Open the logic of this key")

            Text {
                id: keyText

                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: {
                    const keys = key.modelData.keys ?? []
                    return keys.length > 0 ? String(keys[0].text ?? "") : ""
                }
                color: key.chosen ? Theme.colors.textOnAccent : Theme.colors.textPrimary
                font.pixelSize: Theme.type.micro.size
                font.weight: Font.DemiBold
            }

            TapHandler {
                onTapped: map.controlChosen(key.control)
            }
        }
    }
}