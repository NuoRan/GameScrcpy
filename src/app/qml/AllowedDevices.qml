pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: allowed

    required property string owner
    readonly property var devices: HardwareAccess.grants[allowed.owner] ?? []
    readonly property int inset: Theme.space.lg + Theme.space.xxs

    function iconOf(kind: string): string {
        switch (kind) {
        case "ble":
            return "bluetooth"
        case "hid":
            return "usb"
        default:
            return "plug"
        }
    }

    objectName: "allowedDevices"
    width: parent ? parent.width : 0
    visible: allowed.devices.length > 0

    Repeater {
        model: allowed.devices

        delegate: SettingsRow {
            id: deviceRow

            required property var modelData
            required property int index

            objectName: "allowedDevice"
            width: allowed.width
            divider: deviceRow.index > 0
            title: deviceRow.modelData.name ?? ""
            note: deviceRow.modelData.present === true ? deviceRow.modelData.detail ?? "" : qsTr("Not connected")

            Icon {
                name: allowed.iconOf(deviceRow.modelData.kind ?? "")
                color: Theme.colors.textTertiary
            }

            Button {
                objectName: "takeBackDevice"
                tiny: true
                tone: "ghost"
                iconName: "unlink"
                text: qsTr("Take back")
                Accessible.description: deviceRow.modelData.name ?? ""
                onClicked: HardwareAccess.forget(allowed.owner, deviceRow.modelData.id ?? "")
            }
        }
    }
}
