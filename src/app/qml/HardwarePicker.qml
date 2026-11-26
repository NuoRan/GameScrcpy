pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: picker

    signal attentionWanted(string question)

    function question(): string {
        const asked = HardwareAccess.picker
        return asked.own === true ? qsTr("Your logic wants to use a device")
                                  : qsTr("%1 wants to use a device").arg(asked.requester ?? "")
    }

    function kindLabel(kind: string): string {
        switch (kind) {
        case "serial":
            return qsTr("Serial port")
        case "hid":
            return qsTr("USB HID device")
        case "ble":
            return qsTr("Bluetooth LE device")
        default:
            return kind
        }
    }

    function kindIcon(kind: string): string {
        switch (kind) {
        case "ble":
            return "bluetooth"
        case "hid":
            return "usb"
        default:
            return "plug"
        }
    }

    function sync() {
        const asked = HardwareAccess.picker
        if (dialog.visible) {
            if (asked.ticket === dialog.ticket)
                return
            dialog.answered = true
            dialog.close()
            return
        }
        if (asked.open !== true)
            return
        dialog.ticket = asked.ticket
        dialog.chosen = []
        dialog.answered = false
        dialog.open()
    }

    Connections {
        target: HardwareAccess

        function onPickerChanged() {
            Qt.callLater(picker.sync)
        }

        function onAttentionWanted() {
            picker.attentionWanted(picker.question())
        }
    }

    Component.onCompleted: sync()

    Dialog {
        id: dialog

        property string ticket
        property var chosen: []
        property bool answered: false
        readonly property var asked: HardwareAccess.picker
        readonly property var devices: dialog.asked.devices ?? []
        readonly property string kind: dialog.asked.kind ?? ""
        readonly property bool own: dialog.asked.own === true
        readonly property var picked: dialog.devices.filter(device => device.granted === true
                                                                      || dialog.chosen.indexOf(device.id) >= 0)
        readonly property real bodyLimit: (dialog.parent ? dialog.parent.height : 0) - 2 * Theme.space.x4
                                          - dialog.implicitHeaderHeight - dialog.implicitFooterHeight
                                          - dialog.topPadding - dialog.bottomPadding

        function toggle(id: string, wanted: bool) {
            const next = dialog.chosen.filter(each => each !== id)
            if (wanted)
                next.push(id)
            dialog.chosen = next
        }

        objectName: "hardwarePicker"
        iconName: picker.kindIcon(dialog.kind)
        tone: "lime"
        implicitWidth: Theme.size.mcpConfirmDialog
        title: dialog.own ? qsTr("Choose a device for your logic")
                          : qsTr("Choose a device for %1").arg(dialog.asked.requester ?? "")
        subtitle: dialog.own ? qsTr("Your logic") : qsTr("Extension · %1").arg(dialog.asked.requester ?? "")
        acceptText: qsTr("Allow")
        acceptEnabled: dialog.picked.length > 0
        onAccepted: {
            dialog.answered = true
            HardwareAccess.allow(dialog.picked.map(device => device.id))
        }
        onRejected: {
            dialog.answered = true
            HardwareAccess.cancelPicker()
        }
        onClosed: {
            if (!dialog.answered && HardwareAccess.picker.ticket === dialog.ticket)
                HardwareAccess.cancelPicker()
            Qt.callLater(picker.sync)
        }

        Flickable {
            id: scroller

            width: dialog.availableWidth
            height: implicitHeight
            implicitHeight: Math.max(0, Math.min(body.implicitHeight, dialog.bodyLimit))
            contentWidth: width
            contentHeight: body.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: body

                width: scroller.width
                spacing: Theme.space.sm - Theme.space.xxs

                Text {
                    width: parent.width
                    bottomPadding: Theme.space.xs
                    visible: (dialog.asked.reason ?? "") !== ""
                    textFormat: Text.PlainText
                    text: qsTr("The author says: %1").arg(dialog.asked.reason ?? "")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }

                Row {
                    objectName: "hardwareScanning"
                    visible: dialog.kind === "ble"
                    bottomPadding: Theme.space.xs
                    spacing: Theme.space.sm

                    Spinner {
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Looking for Bluetooth devices nearby…")
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }
                }

                Repeater {
                    model: dialog.devices

                    delegate: ChoiceCard {
                        id: row

                        required property var modelData
                        readonly property bool granted: row.modelData.granted === true

                        objectName: "hardwareDevice"
                        width: parent ? parent.width : implicitWidth
                        smallTile: true
                        iconName: picker.kindIcon(row.modelData.kind ?? "")
                        text: row.modelData.name ?? ""
                        detail: [picker.kindLabel(row.modelData.kind ?? ""), row.modelData.detail ?? ""]
                                .filter(part => part !== "").join(" · ")
                        monoDetail: true
                        selected: row.granted || dialog.chosen.indexOf(row.modelData.id) >= 0
                        enabled: !row.granted
                        onClicked: dialog.toggle(row.modelData.id, !row.selected)

                        Chip {
                            objectName: "hardwareAllowed"
                            anchors.verticalCenter: parent.verticalCenter
                            visible: row.granted
                            tone: "ok"
                            text: qsTr("Allowed")
                        }
                    }
                }

                Column {
                    objectName: "hardwareEmpty"
                    width: parent.width
                    visible: dialog.devices.length === 0
                    topPadding: Theme.space.md
                    bottomPadding: Theme.space.md
                    spacing: Theme.space.sm

                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        textFormat: Text.PlainText
                        text: dialog.kind === "ble" ? qsTr("No Bluetooth device found yet")
                                                    : qsTr("No matching device is connected")
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                        wrapMode: Text.Wrap
                    }

                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        textFormat: Text.PlainText
                        text: dialog.kind === "ble"
                              ? qsTr("Turn the device on and put it in pairing mode; check that Bluetooth is on in Windows.")
                              : qsTr("Plug the device in; if it does not show up, try another cable or USB port.")
                        color: Theme.colors.textSecondary
                        font: Theme.type.cap.font
                        wrapMode: Text.Wrap
                    }

                    Text {
                        objectName: "hardwareScanProblem"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        visible: text !== ""
                        textFormat: Text.PlainText
                        text: dialog.asked.scanProblem ?? ""
                        color: Theme.colors.warningText
                        font: Theme.type.cap.font
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }
}
