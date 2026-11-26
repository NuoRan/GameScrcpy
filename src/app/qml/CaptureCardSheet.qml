pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

SettingsSheet {
    id: sheet

    property string serial
    readonly property DeviceRow device: {
        for (let index = 0; index < rows.count; ++index) {
            const row = rows.objectAt(index) as DeviceRow
            if (row !== null && row.serial === sheet.serial)
                return row
        }
        return null
    }
    readonly property var capture: sheet.device !== null ? sheet.device.capture : ({})
    readonly property var methods: sheet.capture.touchMethods ?? []
    readonly property var phones: sheet.capture.phones ?? []
    readonly property var formats: [""].concat(sheet.capture.formats ?? [])
    readonly property var profiles: [{ id: "", name: qsTr("No profile") }]
                                    .concat(ProfileLibrary.entries.filter(entry => entry.error === ""))
    readonly property string touch: sheet.capture.touch ?? "none"
    readonly property string assignment: sheet.capture.assignment ?? "standalone"
    readonly property bool assigned: sheet.assignment === "assigned"
    readonly property string phoneName: {
        const name = sheet.capture.phoneName ?? ""
        return name !== "" ? name : sheet.capture.phone ?? ""
    }

    signal assignWanted()

    property string problem

    component DeviceRow: QtObject {
        required property string serial
        required property string name
        required property string pill
        required property string tone
        required property bool connected
        required property var capture
    }

    function show(target: string): bool {
        for (let index = 0; index < rows.count; ++index) {
            const row = rows.objectAt(index) as DeviceRow
            if (row !== null && row.serial === target && row.capture.isCapture === true) {
                sheet.serial = target
                sheet.open()
                return true
            }
        }
        return false
    }

    function closeIfGone() {
        if (sheet.device === null)
            sheet.close()
    }

    function openPhoneSettings() {
        const phone = sheet.capture.phone ?? ""
        if (phone === "")
            return
        const entry = DeviceManager.phonesForCapture(sheet.serial).find(candidate => candidate.deviceId === phone)
        const target = entry?.serial ?? ""
        sheet.close()
        if (target === "" || !Commands.trigger("device.settings", target))
            SettingsCatalog.enterDevice(phone, sheet.phoneName)
    }

    function formatLabel(name: string): string {
        if (name === "") {
            const live = sheet.capture.format ?? ""
            return (sheet.capture.chosenFormat ?? "") === "" && live !== "" ? qsTr("Automatic · %1").arg(live)
                                                                             : qsTr("Automatic")
        }
        const parts = /^(\d+)x(\d+)@([\d.]+)\/(\w+)$/.exec(name)
        return parts === null ? name
                              : qsTr("%1 × %2 · %3 fps · %4").arg(parts[1]).arg(parts[2]).arg(parts[3]).arg(parts[4])
    }

    objectName: "captureSheet"
    iconName: "monplay"
    tone: "orange"
    title: sheet.device !== null ? sheet.device.name : ""
    subtitle: (sheet.capture.format ?? "") !== "" ? qsTr("Capture card · %1").arg(sheet.formatLabel(sheet.capture.format))
                                                  : qsTr("Capture card")
    statusText: sheet.device !== null ? sheet.device.pill : ""
    statusTone: sheet.device !== null ? sheet.device.tone : "idle"
    alternativeText: qsTr("About capture cards")
    alternativeIcon: "info"
    onAlternativeChosen: Commands.trigger("app.help", "capture-card")
    onDeviceChanged: {
        if (sheet.device === null && sheet.opened)
            Qt.callLater(sheet.closeIfGone)
    }

    Instantiator {
        id: rows

        model: DeviceManager
        delegate: DeviceRow {}
    }

    Text {
        objectName: "captureSheetProblem"
        Layout.fillWidth: true
        Layout.leftMargin: Theme.size.dialogPadding
        Layout.rightMargin: Theme.size.dialogPadding
        visible: sheet.problem !== ""
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: sheet.problem
        color: Theme.colors.dangerText
        font: Theme.type.cap.font
    }

    SettingsRow {
        objectName: "captureAssignment"
        Layout.fillWidth: true
        divider: false
        title: qsTr("Phone it belongs to")

        Text {
            visible: sheet.assigned
            textFormat: Text.PlainText
            text: sheet.phoneName
            color: Theme.colors.textPrimary
            font: Theme.type.label.font
        }

        Text {
            visible: !sheet.assigned
            textFormat: Text.PlainText
            text: sheet.assignment === "ask" ? qsTr("Not decided yet") : qsTr("Used on its own")
            color: Theme.colors.textSecondary
            font: Theme.type.text13.font
        }

        Button {
            objectName: "captureSheetChoosePhone"
            tiny: true
            tone: "ghost"
            text: sheet.assigned ? qsTr("Change…") : qsTr("Choose…")
            onClicked: sheet.assignWanted()
        }

        Button {
            objectName: "captureUseAlone"
            visible: sheet.assigned
            tiny: true
            tone: "ghost"
            iconName: "unlink"
            description: qsTr("Use on its own")
            toolTip: qsTr("Use on its own")
            onClicked: {
                const problem = DeviceManager.assignCapture(sheet.serial, "standalone")
                if (problem !== "")
                    sheet.problem = problem
            }
        }

        below: Text {
            objectName: "capturePhoneSettings"
            visible: sheet.assigned
            textFormat: Text.StyledText
            text: "<a href=\"touch\">" + qsTr("Touch settings") + "</a>"
            linkColor: Theme.colors.accentText
            color: Theme.colors.accentText
            font: Theme.type.cap.font
            onLinkActivated: sheet.openPhoneSettings()

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
        }
    }

    SettingsRow {
        objectName: "captureTouchRow"
        Layout.fillWidth: true
        visible: !sheet.assigned
        title: qsTr("Touch method")

        Select {
            id: touchChoice

            objectName: "captureTouch"
            width: Theme.size.fieldWidth
            model: sheet.methods.map(method => method.name)
            currentIndex: Math.max(0, sheet.methods.findIndex(method => method.id === sheet.touch))
            Accessible.name: qsTr("Touch method")
            onActivated: index => {
                const problem = DeviceManager.setCaptureOption(sheet.serial, "touch", sheet.methods[index].id)
                sheet.problem = problem
            }
        }
    }

    SettingsRow {
        objectName: "capturePhoneRow"
        Layout.fillWidth: true
        visible: !sheet.assigned && sheet.touch === "aoa"
        nested: true
        title: qsTr("Phone on USB")
        note: sheet.phones.length === 0 ? qsTr("Connect the phone to this computer with a USB cable") : ""

        Select {
            id: phoneChoice

            objectName: "capturePhone"
            visible: sheet.phones.length > 0
            width: Theme.size.fieldWidth
            model: sheet.phones.map(phone => phone.ready ? phone.name
                                                         : qsTr("%1 · needs the WinUSB driver").arg(phone.name))
            currentIndex: sheet.phones.findIndex(phone => phone.serial === sheet.capture.aoaPhone)
            shownText: phoneChoice.currentIndex >= 0 ? phoneChoice.currentText : qsTr("Choose a phone")
            Accessible.name: qsTr("Phone on USB")
            onActivated: index => {
                const problem = DeviceManager.setCaptureOption(sheet.serial, "aoaPhone", sheet.phones[index].serial)
                sheet.problem = problem
            }
        }

        Button {
            objectName: "captureDriverHelp"
            visible: sheet.phones.length === 0
            tiny: true
            tone: "ghost"
            iconName: "help"
            text: qsTr("How to install the driver")
            onClicked: Commands.trigger("app.help", "aoa-driver")
        }
    }

    SettingsRow {
        Layout.fillWidth: true
        title: qsTr("Picture format")
        note: sheet.capture.formatNote ?? ""

        Select {
            id: formatChoice

            objectName: "captureFormat"
            width: Theme.size.aiServiceSelect
            model: sheet.formats.map(name => sheet.formatLabel(name))
            currentIndex: Math.max(0, sheet.formats.indexOf(sheet.capture.chosenFormat ?? ""))
            Accessible.name: qsTr("Picture format")
            onActivated: index => {
                const problem = DeviceManager.setCaptureOption(sheet.serial, "format", sheet.formats[index])
                sheet.problem = problem
            }
        }
    }

    SettingsRow {
        Layout.fillWidth: true
        title: qsTr("Use the capture card's sound")
        note: sheet.device !== null && sheet.device.connected && sheet.capture.sound === true
              && sheet.capture.soundFound !== true
              ? ((sheet.capture.soundProblem ?? "") !== "" ? sheet.capture.soundProblem
                                                          : qsTr("No sound device of its own was found")) : ""

        Switch {
            id: soundSwitch

            objectName: "captureSound"
            checked: sheet.capture.sound === true
            Accessible.name: qsTr("Sound")
            onToggled: on => {
                const problem = DeviceManager.setCaptureOption(sheet.serial, "sound", on)
                sheet.problem = problem
            }
        }
    }

    SettingsRow {
        Layout.fillWidth: true
        visible: sheet.capture.encoderHardware === true || sheet.capture.encoderHardware === false
        title: qsTr("Recording encoder")
        note: sheet.capture.encoderHardware === true ? qsTr("Hardware encoding") : qsTr("Software encoding")
    }

    SettingsRow {
        Layout.fillWidth: true
        title: qsTr("Key mapping profile")

        Select {
            id: profileChoice

            objectName: "captureProfile"
            width: Theme.size.fieldWidth
            model: sheet.profiles.map(entry => entry.name)
            currentIndex: Math.max(0, sheet.profiles.findIndex(entry => entry.id === (sheet.capture.profileId
                                                                                     ?? "")))
            Accessible.name: qsTr("Profile")
            onActivated: index => DeviceManager.useProfile(sheet.serial, sheet.profiles[index].id)
        }
    }
}
