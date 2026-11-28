pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Controls
import GameScrcpy.App

SettingsSheet {
    id: sheet

    property string extension
    property string panel
    property string device
    property string deviceName
    readonly property var entry: ExtensionPanels.panels.find(each => each.where === "device"
                                                             && each.extension === sheet.extension
                                                             && each.name === sheet.panel) ?? null
    readonly property DeviceRow deviceRow: {
        for (let index = 0; index < rows.count; ++index) {
            const row = rows.objectAt(index) as DeviceRow
            if (row !== null && row.deviceId === sheet.device)
                return row
        }
        return null
    }

    function show(extension: string, panel: string, device: string, deviceName: string) {
        sheet.extension = extension
        sheet.panel = panel
        sheet.device = device
        sheet.deviceName = deviceName
        sheet.open()
    }

    function closeIfGone() {
        if (sheet.deviceRow === null)
            sheet.close()
    }

    component DeviceRow: QtObject {
        required property string deviceId
    }

    objectName: "devicePanelSheet"
    title: sheet.entry !== null ? sheet.entry.title : sheet.deviceName
    subtitle: sheet.entry !== null ? qsTr("%1 · %2").arg(sheet.entry.extensionName).arg(sheet.deviceName) : ""
    iconName: sheet.entry !== null && (sheet.entry.icon !== "" || sheet.entry.iconPath !== "") ? sheet.entry.icon
                                                                                              : "panel-top"
    iconPath: sheet.entry !== null ? sheet.entry.iconPath : ""
    tone: "azure"

    onDeviceRowChanged: {
        if (sheet.deviceRow === null && sheet.opened)
            Qt.callLater(sheet.closeIfGone)
    }

    Instantiator {
        id: rows

        model: DeviceManager.sorted
        delegate: DeviceRow {}
    }

    UiPanelBlock {
        id: view

        objectName: "devicePanelView"
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(view.implicitHeight, sheet.bodyLimit)
        entry: sheet.entry
        target: sheet.device
        shown: sheet.visible
        waitingFor: sheet.entry !== null ? sheet.entry.extensionName : sheet.deviceName
    }
}
