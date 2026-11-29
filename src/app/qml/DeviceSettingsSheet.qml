pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

SettingsSheet {
    id: sheet

    property string deviceId
    property string serial
    property string phoneName
    property var rows: null
    property var facts: null
    property var details: ({})
    property var snapshot: ({})
    readonly property LiveRow live: {
        const count = liveRows.count
        for (let index = 0; index < count; ++index) {
            const row = liveRows.objectAt(index) as LiveRow
            if (row !== null && row.deviceId === sheet.deviceId)
                return row
        }
        return null
    }
    readonly property bool connected: live !== null && live.connected
    readonly property var unavailable: live !== null ? live.unavailableFeatures ?? [] : []
    readonly property int longSide: facts !== null && facts.connected ? Math.max(facts.screenWidth, facts.screenHeight)
                                                                      : details.longSide ?? 0
    readonly property int shortSide: facts !== null && facts.connected ? Math.min(facts.screenWidth, facts.screenHeight)
                                                                       : details.shortSide ?? 0
    readonly property var transports: ["device.transport.adb", "device.transport.wifi", "device.transport.auto"]

    function show(deviceId: string, name: string, serial: string) {
        sheet.deviceId = deviceId
        sheet.phoneName = name
        sheet.serial = serial
        sheet.rows = DeviceManager.settingsOf(deviceId)
        sheet.facts = DeviceManager.settingFactsOf(deviceId)
        sheet.details = DeviceManager.phoneDetails(deviceId)
        sheet.open()
    }

    function chooseTransport(index: int) {
        if (sheet.connected)
            DeviceManager.switchTransport(sheet.serial, index)
        else
            Commands.trigger(sheet.transports[index], sheet.serial)
    }

    objectName: "phoneSettingsSheet"
    iconName: "phone"
    tone: "azure"
    title: sheet.phoneName
    subtitle: {
        const parts = [qsTr("Phone")]
        if ((sheet.details.android ?? 0) > 0)
            parts.push(qsTr("Android %1").arg(sheet.details.android))
        if (sheet.longSide > 0)
            parts.push(qsTr("%1 × %2").arg(sheet.longSide).arg(sheet.shortSide))
        return parts.join(" · ")
    }
    alternativeText: sheet.rows !== null && sheet.rows.ownCount > 0 ? qsTr("All back to global") : ""
    onAlternativeChosen: {
        sheet.snapshot = sheet.rows.resetAllToGlobal()
        backNotice.show(qsTr("Back to the global settings"), "info")
    }

    Instantiator {
        id: liveRows

        model: sheet.visible ? DeviceManager.sorted : null
        delegate: LiveRow {}
    }

    CommandState {
        id: transportCommand

        command: "device.transport.adb"
        target: sheet.serial
    }

    CommandState {
        id: consoleCommand

        command: "device.adbConsole"
        target: sheet.serial
    }

    CommandState {
        id: rebootCommand

        command: "device.reboot"
        target: sheet.serial
    }

    CommandState {
        id: recoveryCommand

        command: "device.rebootRecovery"
        target: sheet.serial
    }

    CommandState {
        id: bootloaderCommand

        command: "device.rebootBootloader"
        target: sheet.serial
    }

    SectionLabel {
        Layout.fillWidth: true
        text: qsTr("Picture and touch")
    }

    Column {
        Layout.fillWidth: true

        PictureSourceSetting {
            objectName: "phonePictureSource"
            path: "picture.source"
            scopeDevice: sheet.deviceId
            searched: false
            labels: ({ phone: qsTr("Phone mirroring"), capture: qsTr("Capture card"), none: qsTr("No picture") })
        }

        TouchMethodSetting {
            id: phoneTouchMethod

            property string pending

            objectName: "phoneTouchMethod"
            path: "touch.method"
            scopeDevice: sheet.deviceId
            searched: false
            labels: ({ inject: qsTr("Normal"), uhid: qsTr("UHID"), aoa: qsTr("AOA"), none: qsTr("No touch") })
            confirmFirst: ["aoa"]
            onConfirmationWanted: option => phoneTouchMethod.pending = String(option)
            onCurrentChanged: phoneTouchMethod.pending = ""
        }

        Item {
            objectName: "phoneAoaConfirm"
            readonly property bool wantsConfirm: phoneTouchMethod.pending !== "" && phoneTouchMethod.matched && phoneTouchMethod.shown
            visible: wantsConfirm
            width: parent.width
            height: wantsConfirm ? phoneAoaColumn.implicitHeight + Theme.space.md : 0

            Column {
                id: phoneAoaColumn

                x: phoneTouchMethod.inset
                width: parent.width - 2 * phoneTouchMethod.inset
                spacing: Theme.space.sm

                InlineAlert {
                    width: parent.width
                    tone: "warn"
                    title: qsTr("Without wireless debugging, AOA has no picture")
                    detail: qsTr("You then watch the phone itself while the keys work. These do not work "
                                 + "without a picture: %1")
                            .arg(DeviceManager.noPictureLimits().join(qsTr(", ")))
                    actionText: qsTr("Use AOA")
                    onActionTriggered: {
                        const option = phoneTouchMethod.pending
                        phoneTouchMethod.pending = ""
                        phoneTouchMethod.apply(option)
                    }
                }

                Button {
                    objectName: "phoneAoaCancel"
                    tone: "ghost"
                    tiny: true
                    text: qsTr("Keep the current touch method")
                    onClicked: phoneTouchMethod.pending = ""
                }
            }
        }

        SettingsRow {
            objectName: "phoneTransport"
            width: parent.width
            visible: transportCommand.enabled
            title: qsTr("Connection")
            note: (sheet.details.routeLabel ?? "") === "" ? "" : qsTr("Now over %1").arg(sheet.details.routeLabel)

            SegmentedControl {
                small: true
                model: [qsTr("adb tunnel"), qsTr("Direct Wi-Fi"), qsTr("Automatic")]
                currentIndex: sheet.live !== null ? sheet.live.transport : 0
                Accessible.name: qsTr("Connection")
                onActivated: index => sheet.chooseTransport(index)
            }
        }
    }

    SectionLabel {
        Layout.fillWidth: true
        topPadding: Theme.space.md
        text: qsTr("Mirrored picture")
    }

    Column {
        Layout.fillWidth: true

        SliderSetting {
            objectName: "phoneMaxSize"
            path: "video.maxSize"
            scopeDevice: sheet.deviceId
            searched: false
            description: ""
            unit: "px"
            step: 8
            sliderFrom: 480
            sliderTo: sheet.longSide > 0 ? sheet.longSide : 3200
            special: ({ value: 0, text: qsTr("Same as the phone"), word: qsTr("Phone"), atEnd: true,
                        fallback: sheet.longSide > 0 ? sheet.longSide : 1920 })
        }

        FrameRateSetting {
            objectName: "phoneMaxFps"
            scopeDevice: sheet.deviceId
            searched: false
            description: ""
            fieldWidth: Theme.size.selectWidth
        }

        NumberSetting {
            objectName: "phoneBitrate"
            path: "video.bitrateKbps"
            scopeDevice: sheet.deviceId
            searched: false
            description: ""
            unit: qsTr("Mb/s")
            factor: 1000
            decimals: 1
            fieldWidth: Theme.size.bitrateField
        }
    }

    SectionLabel {
        Layout.fillWidth: true
        topPadding: Theme.space.md
        text: qsTr("Screen and sound")
    }

    Column {
        Layout.fillWidth: true

        SwitchSetting {
            path: "display.screenOffWhileMirroring"
            scopeDevice: sheet.deviceId
            searched: false
        }

        SwitchSetting {
            path: "display.wakeOnConnect"
            scopeDevice: sheet.deviceId
            searched: false
        }

        SoundPlaceSetting {
            scopeDevice: sheet.deviceId
            searched: false
            title: qsTr("Sound")
            description: ""
            places: sheet.details.soundPlaces ?? []
            phoneName: sheet.phoneName
        }
    }

    SectionLabel {
        Layout.fillWidth: true
        topPadding: Theme.space.md
        visible: sheet.unavailable.length > 0
        text: qsTr("Unavailable features")
    }

    Item {
        objectName: "phoneUnavailable"
        Layout.fillWidth: true
        visible: sheet.unavailable.length > 0
        implicitHeight: Math.max(Theme.size.settingRow, features.implicitHeight + 2 * Theme.size.settingRowPaddingV)

        Column {
            id: features

            x: Theme.size.settingRowPaddingH
            y: Theme.size.settingRowPaddingV
            spacing: Theme.space.xs + Theme.space.xxs

            Repeater {
                model: sheet.unavailable

                delegate: Row {
                    id: feature

                    required property var modelData

                    spacing: Theme.space.xs + Theme.space.xxs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "alert"
                        color: Theme.colors.warningText
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: feature.modelData.feature ?? ""
                        color: Theme.colors.textPrimary
                        font: Theme.type.smallStrong.font
                    }

                    InfoButton {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: (feature.modelData.reason ?? "") !== ""
                        title: feature.modelData.feature ?? ""
                        info: feature.modelData.reason ?? ""
                    }
                }
            }
        }
    }

    SectionLabel {
        Layout.fillWidth: true
        topPadding: Theme.space.md
        text: qsTr("Advanced")
    }

    Column {
        Layout.fillWidth: true

        SettingsRow {
            width: parent.width
            title: qsTr("ADB console")

            Button {
                objectName: "phoneSettingsConsole"
                small: true
                iconName: "terminal"
                text: qsTr("Open")
                enabled: consoleCommand.enabled
                onClicked: consoleCommand.trigger()
            }
        }

        SettingsRow {
            width: parent.width
            title: qsTr("Restart the phone")

            Button {
                id: rebootButton

                objectName: "phoneSettingsReboot"
                small: true
                iconName: "power"
                chevron: true
                text: qsTr("Restart")
                enabled: rebootCommand.enabled
                onClicked: rebootMenu.openAt(rebootButton, 0, rebootButton.height + Theme.space.xs)

                Menu {
                    id: rebootMenu

                    CommandMenuItem {
                        commandState: rebootCommand
                    }
                    CommandMenuItem {
                        commandState: recoveryCommand
                    }
                    CommandMenuItem {
                        commandState: bootloaderCommand
                    }
                }
            }
        }
    }

    component LiveRow: QtObject {
        required property string deviceId
        required property int transport
        required property bool connected
        required property var links
        required property var unavailableFeatures
    }

    Toast {
        id: backNotice

        capsule: true
        iconName: "reset"
        actionText: qsTr("Undo")
        actionDuration: Theme.motion.undoStay
        onActionTriggered: sheet.rows.restoreAll(sheet.snapshot)
    }
}
