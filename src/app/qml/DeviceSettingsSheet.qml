pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

SettingsSheet {
    id: sheet

    property string deviceId
    property string serial
    property string phoneName
    property var rows: null
    property var facts: null
    property var snapshot: ({})
    readonly property var labels: ({
        "video.codec": { h264: qsTr("H.264 (AVC)"), h265: qsTr("H.265 (HEVC)"), av1: "AV1" },
        "video.priority": { balanced: qsTr("Balanced"), quality: qsTr("Picture quality"), latency: qsTr("Low latency") },
        "audio.source": { system: qsTr("The phone's sound"), microphone: qsTr("Microphone") },
        "picture.source": { phone: qsTr("Phone"), capture: qsTr("Capture card"), none: qsTr("No picture") },
        "touch.method": { inject: qsTr("Normal"), uhid: qsTr("UHID touch screen"), aoa: qsTr("AOA"), none: qsTr("No touch") },
        "display.statusCapsule": { auto: qsTr("Automatic"), always: qsTr("Always shown"), hidden: qsTr("Hidden") },
        "display.toolbar": { dwell: qsTr("Rest the pointer at the top"), pinned: qsTr("Pinned above the picture"),
                             shortcut: qsTr("Shortcut only") },
        "display.titleBar": { fixed: qsTr("Fixed above the picture"), auto: qsTr("Shown with the toolbar") }
    })
    readonly property var zeroWords: ({ "video.maxSize": qsTr("Same as the phone"), "video.maxFps": qsTr("Follow phone") })
    readonly property var units: ({ "video.maxSize": "px", "video.maxFps": "fps" })
    readonly property var groupTitles: ({
        video: qsTr("Mirrored picture"), audio: qsTr("Audio"), input: qsTr("Keys and controls"),
        general: qsTr("Phone and connection"), ai: qsTr("AI assistant"), extensions: qsTr("Extensions")
    })

    function show(deviceId: string, name: string, serial: string) {
        sheet.deviceId = deviceId
        sheet.phoneName = name
        sheet.serial = serial
        sheet.rows = DeviceManager.settingsOf(deviceId)
        sheet.facts = DeviceManager.settingFactsOf(deviceId)
        sheet.open()
    }

    function textOf(path: string, value: var): string {
        if (value === undefined || value === null)
            return ""
        if (typeof value === "boolean")
            return value ? qsTr("On") : qsTr("Off")
        if (value === 0 && sheet.zeroWords[path] !== undefined)
            return sheet.zeroWords[path]
        const named = sheet.labels[path]
        return named !== undefined && named[value] !== undefined ? named[value] : String(value)
    }

    function setValue(path: string, value: var) {
        AppSettings.setDeviceValue(sheet.deviceId, path, value)
    }

    objectName: "phoneSettingsSheet"
    implicitWidth: Theme.size.phoneSheetWidth
    iconName: "smartphone"
    title: sheet.phoneName
    subtitle: sheet.facts !== null && sheet.facts.connected
              ? qsTr("%1 × %2").arg(sheet.facts.screenWidth).arg(sheet.facts.screenHeight) : ""
    alternativeText: sheet.rows !== null && sheet.rows.ownCount > 0 ? qsTr("All back to global") : ""
    onAlternativeChosen: {
        sheet.snapshot = sheet.rows.resetAllToGlobal()
        backNotice.show(qsTr("Back to the global settings"), "info")
        sheet.open()
    }

    Repeater {
        id: rowList

        model: sheet.rows

        delegate: PhoneRow {
            id: row

            required property int index
            required property string path
            required property string title
            required property string kind
            required property var choices
            required property var minimum
            required property var maximum
            required property var globalValue
            required property var value
            required property bool own
            group: SettingsCatalog.entries[row.path]?.page ?? ""
            readonly property string previousGroup: row.index > 0
                                                    ? (rowList.itemAt(row.index - 1) as PhoneRow)?.group ?? "" : ""
            readonly property bool heading: row.index === 0 || row.previousGroup !== row.group

            objectName: "phoneSettingRow"
            Layout.fillWidth: true
            spacing: Theme.space.xs

            Text {
                Layout.topMargin: row.index > 0 ? Theme.space.sm : 0
                visible: row.heading
                textFormat: Text.PlainText
                text: sheet.groupTitles[row.group] ?? row.group
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.micro.size
                font.weight: Theme.type.micro.weight
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space.md

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.xxs

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: row.title
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.rowTitle.size
                        font.weight: Theme.type.rowTitle.weight
                    }

                    RowLayout {
                        spacing: Theme.space.xs

                        Text {
                            objectName: "phoneSettingFollows"
                            textFormat: Text.PlainText
                            text: row.own ? qsTr("Set for this phone · global %1").arg(sheet.textOf(row.path, row.globalValue))
                                          : qsTr("Follows global: %1").arg(sheet.textOf(row.path, row.globalValue))
                            color: row.own ? Theme.colors.accentText : Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                        }

                        Button {
                            objectName: "phoneSettingBack"
                            visible: row.own
                            small: true
                            tone: "ghost"
                            text: qsTr("Back to global")
                            onClicked: sheet.rows.resetToGlobal(row.path)
                        }
                    }
                }

                Switch {
                    visible: row.kind === "boolean"
                    checked: row.value === true
                    Accessible.name: row.title
                    onToggled: on => sheet.setValue(row.path, on)
                }

                SegmentedControl {
                    visible: row.kind === "choice" && row.choices.length <= 4
                    model: row.choices.map(choice => sheet.textOf(row.path, choice))
                    currentIndex: row.choices.indexOf(row.value)
                    Accessible.name: row.title
                    onActivated: index => sheet.setValue(row.path, row.choices[index])
                }

                Select {
                    visible: row.kind === "choice" && row.choices.length > 4
                    implicitWidth: Theme.size.fieldWidth
                    model: row.choices.map(choice => sheet.textOf(row.path, choice))
                    currentIndex: row.choices.indexOf(row.value)
                    Accessible.name: row.title
                    onActivated: index => sheet.setValue(row.path, row.choices[index])
                }

                NumberField {
                    visible: row.kind === "integer"
                    implicitWidth: Theme.size.numberFieldWide
                    numbers.minimum: Number(row.minimum)
                    numbers.maximum: Number(row.maximum)
                    clampInput: true
                    value: Number(row.value)
                    unit: sheet.units[row.path] ?? ""
                    word: Number(row.value) === 0 ? sheet.zeroWords[row.path] ?? "" : ""
                    Accessible.name: row.title
                    onSubmitted: value => sheet.setValue(row.path, Math.round(value))
                }

                TextField {
                    visible: row.kind === "text"
                    implicitWidth: Theme.size.fieldWidth
                    text: row.value ?? ""
                    Accessible.name: row.title
                    onEditingFinished: sheet.setValue(row.path, text)
                }
            }
        }
    }

    Text {
        Layout.topMargin: Theme.space.sm
        textFormat: Text.PlainText
        text: qsTr("Advanced")
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.micro.size
        font.weight: Theme.type.micro.weight
    }

    Flow {
        Layout.fillWidth: true
        spacing: Theme.space.sm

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

        Button {
            objectName: "phoneSettingsConsole"
            small: true
            iconName: "terminal"
            text: consoleCommand.title
            enabled: consoleCommand.enabled
            onClicked: consoleCommand.trigger()
        }

        Button {
            objectName: "phoneSettingsReboot"
            small: true
            tone: "danger"
            iconName: "power"
            text: rebootCommand.title
            enabled: rebootCommand.enabled
            onClicked: rebootCommand.trigger()
        }
    }

    component PhoneRow: ColumnLayout {
        property string group
    }

    Toast {
        id: backNotice

        capsule: true
        iconName: "undo-2"
        actionText: qsTr("Undo")
        actionDuration: Theme.motion.undoStay
        onActionTriggered: sheet.rows.restoreAll(sheet.snapshot)
    }
}
