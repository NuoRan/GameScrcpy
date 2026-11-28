pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: section

    property int mode: 0
    property bool focusWanted: false
    property bool collapsible: false
    property string chosenTarget
    readonly property bool open: true
    readonly property bool awake: section.visible && section.Window.visibility !== Window.Minimized
                                  && section.Window.visibility !== Window.Hidden

    readonly property var nearby: WirelessController.nearby
    readonly property string typedAddress: pairingAddress.text.trim()
    readonly property bool typedAddressValid: WirelessController.looksLikeAddress(typedAddress)
    readonly property string pairTarget: section.typedAddress !== ""
                                         ? (section.typedAddressValid ? section.typedAddress : "")
                                         : section.chosenTarget !== "" ? section.chosenTarget
                                         : nearby.length > 0 ? nearby[0].address : ""

    function connectTyped() {
        if (WirelessController.looksLikeAddress(addressField.text))
            WirelessController.connectTo(addressField.text)
    }

    function focusPairing() {
        section.choose(1)
        if (code.enabled)
            code.forceActiveFocus(Qt.OtherFocusReason)
        else
            section.focusWanted = true
    }

    function choose(index: int) {
        section.mode = index
        if (index === 0)
            WirelessController.showQrCode()
        else
            WirelessController.hideQrCode()
    }

    function pairWith(address: string) {
        pairingAddress.text = ""
        section.chosenTarget = address
        section.focusPairing()
    }

    spacing: 0
    Component.onCompleted: section.choose(section.mode)
    Component.onDestruction: WirelessController.hideQrCode()

    Binding {
        target: WirelessController
        property: "discovering"
        value: section.awake
    }

    Connections {
        target: WirelessController

        function onPairingChanged() {
            if (WirelessController.pairProblem !== "" || WirelessController.pairedAddress !== "")
                code.text = ""
        }
    }

    component Status: Text {
        width: parent ? parent.width : implicitWidth
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    Item {
        width: 1
        height: Theme.space.md
    }

    SegmentedControl {
        objectName: "addDeviceMode"
        model: [{ text: qsTr("Scan"), icon: "qr" }, { text: qsTr("Pairing code"), icon: "keyboard" },
                { text: qsTr("Address"), icon: "link" }]
        currentIndex: section.mode
        Accessible.name: qsTr("How to add the phone")
        onActivated: index => section.choose(index)
    }

    Item {
        width: 1
        height: Theme.space.md
    }

    RowLayout {
        width: section.width
        visible: section.mode === 0
        spacing: Theme.space.lg

        Item {
            Layout.alignment: Qt.AlignTop
            implicitWidth: Theme.size.qr
            implicitHeight: Theme.size.qr

            Rectangle {
                anchors.fill: parent
                radius: Theme.radius.lg
                color: Theme.glass.qrPaper
                visible: WirelessController.qrProblem === ""
            }

            QrCodeView {
                anchors.fill: parent
                anchors.margins: Theme.space.md - Theme.space.xxs
                modules: WirelessController.qrSize
                path: WirelessController.qrPath
                visible: WirelessController.qrProblem === ""
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: Theme.space.xs
            spacing: Theme.space.sm

            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: qsTr("Scan the QR code with the phone")
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: qsTr("Developer options › Wireless debugging › Pair device with QR code")
                color: Theme.colors.textSecondary
                font: Theme.type.cap.font
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.small.lineHeight
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Text {
                Layout.fillWidth: true
                visible: WirelessController.qrProblem !== ""
                textFormat: Text.PlainText
                text: WirelessController.qrProblem
                color: Theme.colors.dangerText
                font: Theme.type.cap.font
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.topMargin: Theme.space.xs + Theme.space.xxs
                visible: WirelessController.qrProblem === "" && WirelessController.pairedAddress === ""
                         && WirelessController.pairProblem === ""
                spacing: Theme.space.xs + Theme.space.xxs

                Spinner {}

                Text {
                    textFormat: Text.PlainText
                    text: WirelessController.pairingAddress !== ""
                          ? qsTr("Pairing with %1…").arg(WirelessController.pairingAddress)
                          : qsTr("Waiting for the phone to scan the code…")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                Button {
                    visible: WirelessController.pairingAddress !== ""
                    tiny: true
                    tone: "ghost"
                    text: qsTr("Cancel")
                    onClicked: WirelessController.cancelPairing()
                }
            }
        }
    }

    ColumnLayout {
        width: section.width
        visible: section.mode === 1
        spacing: Theme.space.sm

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.space.sm

            Text {
                objectName: "pairTargetNote"
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: section.pairTarget === ""
                      ? qsTr("Looking for a phone that shows its pairing dialog…")
                      : qsTr("Pairing with %1").arg(section.pairTarget)
                color: section.pairTarget === "" ? Theme.colors.textTertiary : Theme.colors.textSecondary
                font: Theme.type.cap.font
                elide: Text.ElideRight
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            InfoButton {
                objectName: "pairInfo"
                title: qsTr("Pair with a pairing code")
                info: qsTr("On the phone: Developer options > Wireless debugging > Pair device with pairing code.")
            }
        }

        TextField {
            id: pairingAddress

            objectName: "pairingAddress"
            Layout.fillWidth: true
            dense: true
            mono: true
            placeholderText: qsTr("IP address and port of the pairing dialog")
            errorText: section.typedAddress !== "" && !section.typedAddressValid
                       ? qsTr("Enter the address as 192.168.1.5:37123.") : ""
            Accessible.name: placeholderText
            onTextEdited: section.focusWanted = false
            onAccepted: {
                if (section.typedAddressValid && code.enabled)
                    code.forceActiveFocus(Qt.OtherFocusReason)
            }
            onTextChanged: WirelessController.clearPairProblem()
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.space.md

            CodeField {
                id: code

                objectName: "pairingCode"
                description: qsTr("Pairing code")
                enabled: section.pairTarget !== "" && WirelessController.pairingAddress === ""
                onCompleted: digits => WirelessController.pair(section.pairTarget, digits)
                onEnabledChanged: {
                    if (code.enabled && section.focusWanted) {
                        section.focusWanted = false
                        code.forceActiveFocus(Qt.OtherFocusReason)
                    }
                }
            }

            Button {
                objectName: "pairWithCode"
                small: true
                text: qsTr("Pair")
                enabled: code.complete && section.pairTarget !== "" && WirelessController.pairingAddress === ""
                onClicked: WirelessController.pair(section.pairTarget, code.text)
            }

            Button {
                visible: WirelessController.pairingAddress !== ""
                small: true
                tone: "ghost"
                text: qsTr("Cancel")
                onClicked: WirelessController.cancelPairing()
            }
        }

        Status {
            Layout.fillWidth: true
            visible: WirelessController.pairingAddress !== ""
            text: qsTr("Pairing with %1…").arg(WirelessController.pairingAddress)
            color: Theme.colors.textSecondary
        }
    }

    ColumnLayout {
        width: section.width
        visible: section.mode === 2
        spacing: Theme.space.sm

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.space.sm

            TextField {
                id: addressField

                objectName: "connectAddress"
                Layout.fillWidth: true
                mono: true
                enabled: WirelessController.pendingAddress === ""
                placeholderText: qsTr("IP address and port, such as 192.168.1.5:5555")
                errorText: addressField.text.trim() !== "" && !WirelessController.looksLikeAddress(addressField.text)
                           ? qsTr("Enter the address as 192.168.1.5:5555.") : ""
                Accessible.name: placeholderText
                onAccepted: section.connectTyped()
                onTextChanged: WirelessController.clearProblem()
            }

            Button {
                visible: WirelessController.pendingAddress === ""
                enabled: WirelessController.looksLikeAddress(addressField.text)
                iconName: "link"
                text: qsTr("Connect")
                onClicked: section.connectTyped()
            }

            Button {
                visible: WirelessController.pendingAddress !== ""
                tone: "ghost"
                text: qsTr("Cancel")
                onClicked: WirelessController.cancel()
            }
        }

        Status {
            Layout.fillWidth: true
            visible: WirelessController.pendingAddress !== ""
            text: qsTr("Connecting to %1…").arg(WirelessController.pendingAddress)
            color: Theme.colors.textSecondary
        }

        ColumnLayout {
            id: networkBox

            readonly property string phoneName: WirelessController.networkPhone
            readonly property string phase: WirelessController.networkState
            readonly property bool looking: networkBox.phase === "enabling" || networkBox.phase === "searching"

            objectName: "networkSearch"
            Layout.fillWidth: true
            visible: networkBox.phase !== ""
            spacing: Theme.space.xs

            Status {
                Layout.fillWidth: true
                color: networkBox.phase === "connected" ? Theme.colors.successText
                     : networkBox.phase === "unavailable" || networkBox.phase === "notFound"
                       ? Theme.colors.dangerText : Theme.colors.textSecondary
                text: {
                    switch (networkBox.phase) {
                    case "enabling":
                        return qsTr("Turning on network debugging on %1…").arg(networkBox.phoneName)
                    case "searching":
                        return qsTr("%1 takes adb connections on port 5555 until it restarts. Unplug the cable "
                                    + "and put the phone on the same network as this computer; GameScrcpy "
                                    + "finds it.")
                               .arg(networkBox.phoneName)
                    case "connected":
                        return qsTr("Connected to %1 at %2.")
                               .arg(networkBox.phoneName).arg(WirelessController.networkAddress)
                    case "unavailable":
                        return qsTr("Network debugging could not be turned on for %1.").arg(networkBox.phoneName)
                    case "notFound":
                        return qsTr("%1 was not found on the network within 5 minutes. Check that it is on "
                                    + "the same network as this computer, then connect it with USB and "
                                    + "choose Connect over the network again.").arg(networkBox.phoneName)
                    }
                    return ""
                }

                HoverHandler {
                    id: networkHover
                }

                Tooltip {
                    text: networkBox.phoneName
                    detail: qsTr("adb: %1").arg(WirelessController.networkDetail)
                    wanted: networkHover.hovered && WirelessController.networkDetail !== ""
                }
            }

            Button {
                objectName: "networkSearchStop"
                tone: "ghost"
                tiny: true
                text: networkBox.looking ? qsTr("Stop looking") : qsTr("Dismiss")
                onClicked: WirelessController.stopNetworkSearch()
            }
        }
    }

    Column {
        width: section.width
        topPadding: Theme.space.sm

        Status {
            visible: WirelessController.pairingAddress === "" && WirelessController.pairedAddress !== ""
            text: qsTr("Paired with %1.").arg(WirelessController.pairedAddress)
            color: Theme.colors.successText
        }

        Status {
            visible: WirelessController.pendingAddress === ""
                     && DeviceManager.onlineSerials.indexOf(WirelessController.connectedAddress) >= 0
            text: qsTr("Connected to %1.").arg(WirelessController.connectedAddress)
            color: Theme.colors.successText
        }

        Status {
            visible: WirelessController.pairingAddress === "" && WirelessController.pairProblem !== ""
            text: WirelessController.pairProblem + (WirelessController.pairAction !== ""
                                                    ? "\n" + WirelessController.pairAction : "")
            color: Theme.colors.dangerText

            HoverHandler {
                id: pairProblemHover
            }

            Tooltip {
                text: WirelessController.pairProblem
                detail: qsTr("adb: %1").arg(WirelessController.pairDetail)
                wanted: pairProblemHover.hovered && WirelessController.pairDetail !== ""
            }
        }

        Status {
            visible: WirelessController.problem !== ""
            text: WirelessController.problem + (WirelessController.action !== "" ? "\n" + WirelessController.action : "")
            color: Theme.colors.dangerText

            HoverHandler {
                id: connectProblemHover
            }

            Tooltip {
                text: WirelessController.problem
                detail: qsTr("adb: %1").arg(WirelessController.detail)
                wanted: connectProblemHover.hovered && WirelessController.detail !== ""
            }
        }
    }

    Rectangle {
        width: section.width
        height: Theme.size.stroke + Theme.space.md + Theme.space.xxs + Theme.space.sm
        color: "transparent"
        visible: section.nearby.length > 0 || AppSettings.recentConnections.length > 0

        Rectangle {
            y: Theme.space.md + Theme.space.xxs
            width: parent.width
            height: Theme.size.stroke
            color: Theme.glass.divider
        }
    }

    SectionLabel {
        visible: section.nearby.length > 0 || AppSettings.recentConnections.length > 0
        leftPadding: Theme.space.xxs
        topPadding: Theme.space.xs
        bottomPadding: Theme.space.xs + Theme.space.xxs
        text: qsTr("Nearby")
    }

    Repeater {
        model: section.nearby

        delegate: ListRow {
            id: found

            required property var modelData

            objectName: "nearbyPairing"
            width: section.width
            iconName: "phone"
            text: found.modelData.label
            note: found.modelData.address

            Button {
                anchors.verticalCenter: parent.verticalCenter
                tiny: true
                text: qsTr("Pair")
                onClicked: section.pairWith(found.modelData.address)
            }
        }
    }

    Repeater {
        model: AppSettings.recentConnections

        delegate: ListRow {
            id: entry

            required property var modelData
            readonly property bool online: DeviceManager.onlineSerials.indexOf(modelData.address) >= 0

            objectName: "recentConnection"
            width: section.width
            iconName: "history"
            text: entry.modelData.name !== "" ? entry.modelData.name : entry.modelData.address
            note: entry.online ? "" : qsTr("Last %1").arg(Qt.formatDateTime(new Date(entry.modelData.lastUsed * 1000), "MM-dd"))

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: entry.online
                textFormat: Text.PlainText
                text: qsTr("Connected")
                color: Theme.colors.successText
                font: Theme.type.cap.font
            }

            Button {
                anchors.verticalCenter: parent.verticalCenter
                visible: !entry.online
                tiny: true
                enabled: WirelessController.pendingAddress === ""
                text: qsTr("Connect")
                onClicked: WirelessController.connectTo(entry.modelData.address)
            }

            Button {
                anchors.verticalCenter: parent.verticalCenter
                tone: "ghost"
                tiny: true
                iconName: "x"
                toolTip: qsTr("Remove from the list")
                onClicked: AppSettings.forgetConnection(entry.modelData.address)
            }
        }
    }
}
