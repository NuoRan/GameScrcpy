pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Dialog {
    id: dialog

    property string serial
    property var phones: []
    property int ticket: 0
    property bool comparing: false
    property bool unstable: false
    property string probeProblem
    property string suggested
    property string chosen
    property bool picked: false
    property string captureName
    readonly property real bodyLimit: (parent ? parent.height : 0) - 2 * Theme.space.x4 - implicitHeaderHeight
                                      - implicitFooterHeight - topPadding - bottomPadding

    signal notified(string message)

    function show(target: string, capture: var) {
        const assignment = capture?.assignment ?? ""
        const current = assignment === "assigned" ? capture.phone ?? ""
                      : assignment === "standalone" ? "standalone" : ""
        dialog.captureName = capture?.name ?? ""
        dialog.serial = target
        dialog.phones = DeviceManager.phonesForCapture(target)
        dialog.suggested = ""
        dialog.picked = false
        dialog.unstable = false
        dialog.probeProblem = ""
        dialog.chosen = dialog.listed(current) ? current : ""
        dialog.ticket = 0
        dialog.comparing = true
        dialog.open()
        const issued = DeviceManager.suggestPhoneForCapture(target)
        if (dialog.comparing) {
            dialog.ticket = issued
            dialog.comparing = issued !== 0
        }
    }

    function listed(id: string): bool {
        return id === "standalone" || (id !== "" && dialog.phones.some(phone => phone.deviceId === id))
    }

    function choose(id: string) {
        dialog.chosen = id
        dialog.picked = true
    }

    function refresh() {
        dialog.phones = DeviceManager.phonesForCapture(dialog.serial)
        if (!dialog.listed(dialog.chosen))
            dialog.chosen = ""
    }

    function kindText(kind: string): string {
        switch (kind) {
        case "aoa":
            return qsTr("AOA on USB")
        case "demo":
            return qsTr("Demo device")
        default:
            return qsTr("USB debugging")
        }
    }

    function confirmFocused() {
        if (dialog.chosen !== "")
            dialog.accept()
    }

    objectName: "captureAssignDialog"
    iconName: "monplay"
    tone: "orange"
    implicitWidth: Theme.size.mcpConfirmDialog
    width: parent ? Math.min(implicitWidth, parent.width - 2 * Theme.space.lg) : implicitWidth
    title: qsTr("Which phone is this capture card for?")
    subtitle: dialog.captureName
    acceptText: qsTr("Assign")
    acceptEnabled: dialog.chosen !== ""
    onAccepted: {
        const problem = DeviceManager.assignCapture(dialog.serial, dialog.chosen)
        if (problem !== "")
            dialog.notified(problem)
    }

    Connections {
        target: DeviceManager
        enabled: dialog.visible

        function onDataChanged() {
            dialog.refresh()
        }

        function onRowsInserted() {
            dialog.refresh()
        }

        function onRowsRemoved() {
            dialog.refresh()
        }

        function onModelReset() {
            dialog.refresh()
        }

        function onPhoneSuggested(ticket: int, captureSerial: string, deviceId: string) {
            if (!dialog.comparing || captureSerial !== dialog.serial || (dialog.ticket !== 0 && ticket !== dialog.ticket))
                return
            dialog.comparing = false
            dialog.unstable = false
            dialog.probeProblem = deviceId === "" ? qsTr("Could not tell from the picture; choose the phone yourself.") : ""
            dialog.suggested = deviceId
            if (deviceId !== "" && !dialog.picked && dialog.listed(deviceId))
                dialog.chosen = deviceId
        }

        function onCaptureProbeUnstable(ticket: int, captureSerial: string) {
            if (!dialog.comparing || captureSerial !== dialog.serial || (dialog.ticket !== 0 && ticket !== dialog.ticket))
                return
            dialog.comparing = false
            dialog.unstable = true
            dialog.probeProblem = ""
            dialog.suggested = ""
        }

        function onCaptureProbeFailed(ticket: int, captureSerial: string, reason: string) {
            if (!dialog.comparing || captureSerial !== dialog.serial || (dialog.ticket !== 0 && ticket !== dialog.ticket))
                return
            dialog.comparing = false
            dialog.unstable = false
            dialog.suggested = ""
            switch (reason) {
            case "openFailed":
                dialog.probeProblem = qsTr("The capture card could not be opened to compare its picture.")
                break
            case "noPhones":
                dialog.probeProblem = qsTr("No phone is connected to compare the picture with.")
                break
            case "gone":
                dialog.probeProblem = qsTr("The capture card is gone, so its picture could not be compared.")
                break
            case "replaced":
                dialog.probeProblem = qsTr("Comparing started again, so this attempt was given up.")
                break
            default:
                dialog.probeProblem = qsTr("The capture card shows no picture yet, so nothing was compared.")
                break
            }
        }
    }

    Flickable {
        id: scroller

        width: dialog.availableWidth
        height: implicitHeight
        implicitHeight: dialog.bodyLimit > 0 ? Math.min(body.implicitHeight, dialog.bodyLimit) : body.implicitHeight
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: body

            objectName: "captureAssignList"
            width: scroller.width
            spacing: Theme.space.sm - Theme.space.xxs

            Row {
                objectName: "captureAssignComparing"
                visible: dialog.comparing && dialog.phones.length > 0
                bottomPadding: Theme.space.xs
                spacing: Theme.space.sm

                Spinner {
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Comparing the pictures…")
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.font
                }
            }

            Item {
                visible: !dialog.comparing && dialog.suggested !== ""
                width: parent.width
                height: Theme.size.chip + Theme.space.xs

                StatusPill {
                    objectName: "captureAssignSuggested"
                    tone: "ok"
                    text: qsTr("Probably %1").arg((dialog.phones.find(phone => phone.deviceId === dialog.suggested) ?? {}).name ?? "")
                }
            }

            Text {
                objectName: "captureAssignUnstable"
                width: parent.width
                visible: !dialog.comparing && dialog.unstable
                bottomPadding: Theme.space.xs
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("The picture is not steady yet, so nothing was compared. Choose the phone yourself or try again.")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Text {
                objectName: "captureAssignUnsure"
                width: parent.width
                visible: !dialog.comparing && !dialog.unstable && dialog.suggested === "" && dialog.phones.length > 0
                bottomPadding: Theme.space.xs
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: dialog.probeProblem !== "" ? dialog.probeProblem
                                                 : qsTr("Could not tell from the picture; choose the phone yourself.")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Text {
                objectName: "captureAssignNoPhone"
                width: parent.width
                visible: dialog.phones.length === 0
                bottomPadding: Theme.space.xs
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("No phone is connected with USB or wireless debugging.")
                color: Theme.colors.textSecondary
                font: Theme.type.text13.font
            }

            Repeater {
                model: dialog.phones

                delegate: ChoiceCard {
                    id: phoneChoice

                    required property var modelData
                    readonly property string kind: phoneChoice.modelData.kind ?? ""
                    readonly property string choiceId: phoneChoice.modelData.deviceId ?? ""

                    objectName: "captureAssignPhone"
                    width: parent ? parent.width : implicitWidth
                    smallTile: true
                    iconName: phoneChoice.kind === "aoa" ? "usb" : "phone"
                    text: phoneChoice.modelData.name ?? ""
                    detail: [dialog.kindText(phoneChoice.kind),
                             phoneChoice.modelData.online === false ? qsTr("Offline") : qsTr("Online")]
                            .filter(part => part !== "").join(" · ")
                    selected: phoneChoice.choiceId === dialog.chosen
                    onClicked: dialog.choose(phoneChoice.choiceId)
                }
            }

            ChoiceCard {
                objectName: "captureAssignStandalone"
                width: parent.width
                smallTile: true
                iconName: "monplay"
                text: qsTr("Not assigned")
                detail: qsTr("Use this capture card on its own")
                selected: dialog.chosen === "standalone"
                onClicked: dialog.choose("standalone")
            }
        }
    }
}
