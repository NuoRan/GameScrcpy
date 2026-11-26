pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: section

    property real now: Date.now() / 1000
    property bool typedPairing: false
    property bool focusWanted: false
    property bool collapsible: true
    readonly property bool open: !section.collapsible || !AppSettings.wirelessCollapsed
    readonly property bool awake: section.visible && section.open
                                  && section.Window.visibility !== Window.Minimized
                                  && section.Window.visibility !== Window.Hidden

    readonly property var nearby: WirelessController.nearby
    readonly property string typedAddress: pairingAddress.text.trim()
    readonly property bool typedAddressValid: WirelessController.looksLikeAddress(typedAddress)
    readonly property string pairTarget: typedPairing
                                         ? (section.typedAddressValid ? section.typedAddress : "")
                                         : nearby.length > 0
                                           ? nearby[Math.max(0, Math.min(phoneChoice.currentIndex, nearby.length - 1))].address
                                           : ""

    function connectTyped() {
        if (WirelessController.looksLikeAddress(addressField.text))
            WirelessController.connectTo(addressField.text)
    }

    function focusPairing() {
        if (code.enabled)
            code.forceActiveFocus(Qt.OtherFocusReason)
        else if (section.typedPairing)
            pairingAddress.forceActiveFocus(Qt.OtherFocusReason)
        else
            section.focusWanted = true
    }

    function since(lastUsed) {
        const minutes = Math.floor((section.now - lastUsed) / 60)
        if (minutes < 1)
            return qsTr("just now")
        if (minutes < 60)
            return qsTr("%n minute(s) ago", "", minutes)
        const hours = Math.floor(minutes / 60)
        if (hours < 24)
            return qsTr("%n hour(s) ago", "", hours)
        const days = Math.floor(hours / 24)
        return days === 1 ? qsTr("yesterday") : qsTr("%n day(s) ago", "", days)
    }

    spacing: Theme.space.md

    Timer {
        interval: 30000
        repeat: true // source-rule-allow R9: the pairing countdown is shown from the wall clock
        running: section.awake
        onTriggered: section.now = Date.now() / 1000
    }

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

    Connections {
        target: AppSettings

        function onWirelessChanged() {
            if (!section.open)
                section.focusWanted = false
        }
    }

    Item {
        width: section.width
        visible: section.collapsible
        implicitHeight: toggle.implicitHeight

        Text {
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: qsTr("Wireless debugging")
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.label.size
            font.weight: Theme.type.label.weight
        }

        Button {
            id: toggle

            anchors.right: parent.right
            tone: "ghost"
            small: true
            text: AppSettings.wirelessCollapsed ? qsTr("Show") : qsTr("Hide")
            onClicked: AppSettings.wirelessCollapsed = !AppSettings.wirelessCollapsed
        }
    }

    GridLayout {
        width: section.width
        visible: section.open
        columns: section.width >= 2 * Theme.size.tileMinWidth + Theme.space.md ? 2 : 1
        columnSpacing: Theme.space.md
        rowSpacing: Theme.space.md

        Card {
            id: pairingCard

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 0
            Layout.horizontalStretchFactor: 115

            ColumnLayout {
                width: pairingCard.availableWidth
                spacing: Theme.space.xs

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.sm

                    Icon {
                        name: "wifi"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textSecondary
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.maximumWidth: Math.ceil(implicitWidth)
                        textFormat: Text.PlainText
                        text: WirelessController.qrText === "" ? qsTr("Pair with a pairing code") : qsTr("Pair with a QR code")
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.body.size
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    InfoButton {
                        objectName: "pairInfo"
                        title: WirelessController.qrText === "" ? qsTr("Pair with a pairing code")
                                                               : qsTr("Pair with a QR code")
                        info: WirelessController.qrText === ""
                              ? qsTr("On the phone: Developer options > Wireless debugging > Pair device with "
                                     + "pairing code.")
                              : qsTr("On the phone: Developer options > Wireless debugging > Pair device with "
                                     + "QR code.")
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Button {
                        visible: WirelessController.qrText === ""
                        small: true
                        tone: "ghost"
                        iconName: "qr-code"
                        text: qsTr("Use a QR code")
                        onClicked: WirelessController.showQrCode()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.sm
                    visible: WirelessController.qrText === ""
                    spacing: Theme.space.sm

                    Text {
                        Layout.fillWidth: true
                        visible: !section.typedPairing && section.nearby.length <= 1
                        textFormat: Text.PlainText
                        text: section.nearby.length === 0
                              ? qsTr("Looking for a phone that shows its pairing dialog…")
                              : qsTr("Found %1 at %2").arg(section.nearby[0].label).arg(section.nearby[0].address)
                        color: section.nearby.length === 0 ? Theme.colors.textTertiary : Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                        elide: Text.ElideRight
                    }

                    Select {
                        id: phoneChoice

                        Layout.fillWidth: true
                        visible: !section.typedPairing && section.nearby.length > 1
                        model: section.nearby.map(phone => phone.label + "  " + phone.address)
                        onActivated: index => currentIndex = index
                    }

                    TextField {
                        id: pairingAddress

                        Layout.fillWidth: true
                        visible: section.typedPairing
                        mono: true
                        placeholderText: qsTr("IP address and port of the pairing dialog")
                        onAccepted: {
                            if (section.typedAddressValid)
                                code.forceActiveFocus(Qt.OtherFocusReason)
                        }
                        onTextChanged: WirelessController.clearPairProblem()
                    }

                    Button {
                        small: true
                        tone: "ghost"
                        text: section.typedPairing ? qsTr("Find it nearby") : qsTr("Type the address")
                        onClicked: {
                            if (!section.typedPairing)
                                WirelessController.clearProblem()
                            section.typedPairing = !section.typedPairing
                        }
                    }
                }

                Text {
                    objectName: "pairAddressError"
                    Layout.fillWidth: true
                    visible: section.typedPairing && section.typedAddress !== "" && !section.typedAddressValid
                    textFormat: Text.PlainText
                    text: qsTr("Enter the address as 192.168.1.5:37123.")
                    color: Theme.colors.dangerText
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.sm
                    visible: WirelessController.qrText === ""
                    spacing: Theme.space.md

                    CodeField {
                        id: code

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
                        enabled: code.complete && section.pairTarget !== ""
                                 && WirelessController.pairingAddress === ""
                        onClicked: WirelessController.pair(section.pairTarget, code.text)
                    }

                    Button {
                        visible: WirelessController.pairingAddress !== ""
                        tone: "ghost"
                        text: qsTr("Cancel")
                        onClicked: WirelessController.cancelPairing()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.sm
                    visible: WirelessController.qrText !== ""
                    spacing: Theme.space.lg

                    QrCodeView {
                        modules: WirelessController.qrSize
                        path: WirelessController.qrPath
                        visible: WirelessController.qrProblem === ""
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: Theme.space.sm

                        Text {
                            Layout.fillWidth: true
                            visible: WirelessController.qrProblem !== ""
                            textFormat: Text.PlainText
                            text: WirelessController.qrProblem
                            color: Theme.colors.dangerText
                            font.pixelSize: Theme.type.caption.size
                            wrapMode: Text.Wrap
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: WirelessController.pairingAddress === "" && WirelessController.pairedAddress === ""
                                     && WirelessController.pairProblem === ""
                            textFormat: Text.PlainText
                            text: qsTr("Waiting for the phone to scan the code…")
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                            wrapMode: Text.Wrap
                        }

                        RowLayout {
                            spacing: Theme.space.sm

                            Button {
                                visible: WirelessController.pairingAddress !== ""
                                small: true
                                tone: "ghost"
                                text: qsTr("Cancel")
                                onClicked: WirelessController.cancelPairing()
                            }

                            Button {
                                small: true
                                tone: "ghost"
                                text: qsTr("Use a pairing code")
                                onClicked: WirelessController.hideQrCode()
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: WirelessController.pairingAddress !== ""
                    textFormat: Text.PlainText
                    text: qsTr("Pairing with %1…").arg(WirelessController.pairingAddress)
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    elide: Text.ElideRight
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: WirelessController.pairingAddress === "" && WirelessController.pairedAddress !== ""
                    spacing: Theme.space.xxs

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: qsTr("Paired with %1.").arg(WirelessController.pairedAddress)
                        color: Theme.colors.successText
                        font.pixelSize: Theme.type.label.size
                        font.weight: Theme.type.label.weight
                        wrapMode: Text.Wrap
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: WirelessController.pairingAddress === "" && WirelessController.pairProblem !== ""
                    spacing: Theme.space.xxs

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: WirelessController.pairProblem
                        color: Theme.colors.dangerText
                        font.pixelSize: Theme.type.label.size
                        font.weight: Theme.type.label.weight
                        wrapMode: Text.Wrap

                        HoverHandler {
                            id: pairProblemHover
                        }

                        Tooltip {
                            text: WirelessController.pairProblem
                            detail: qsTr("adb: %1").arg(WirelessController.pairDetail)
                            wanted: pairProblemHover.hovered && WirelessController.pairDetail !== ""
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: WirelessController.pairAction
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                        wrapMode: Text.Wrap
                    }
                }
            }
        }

        Card {
            id: recent

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 0
            Layout.horizontalStretchFactor: 100

            ColumnLayout {
                width: recent.availableWidth
                spacing: Theme.space.xs

                RowLayout {
                    spacing: Theme.space.sm

                    Icon {
                        name: "history"
                        size: Theme.size.iconSmall
                        color: Theme.colors.textSecondary
                    }

                    Text {
                        textFormat: Text.PlainText
                        text: qsTr("Recent connections")
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.body.size
                        font.weight: Font.DemiBold
                    }
                }

                Repeater {
                    model: AppSettings.recentConnections

                    delegate: Item {
                        id: entry

                        required property var modelData
                        required property int index
                        readonly property bool online: DeviceManager.onlineSerials.indexOf(modelData.address) >= 0

                        Layout.fillWidth: true
                        implicitHeight: row.implicitHeight + 2 * Theme.space.sm

                        Rectangle {
                            width: parent.width
                            height: Theme.size.stroke
                            visible: entry.index > 0
                            color: Theme.colors.strokeSubtle
                        }

                        RowLayout {
                            id: row

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Theme.space.md

                            Text {
                                Layout.minimumWidth: 0
                                textFormat: Text.PlainText
                                text: entry.modelData.name !== "" ? entry.modelData.name : qsTr("Wireless device")
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                elide: Text.ElideRight
                            }

                            Text {
                                textFormat: Text.PlainText
                                text: entry.modelData.address
                                color: Theme.colors.textSecondary
                                font.family: Theme.type.monoFamily
                                font.pixelSize: Theme.type.caption.size
                            }

                            Item {
                                Layout.fillWidth: true
                            }

                            Text {
                                textFormat: Text.PlainText
                                text: entry.online ? qsTr("Connected") : section.since(entry.modelData.lastUsed)
                                color: entry.online ? Theme.colors.successText : Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                            }

                            Button {
                                visible: !entry.online
                                small: true
                                enabled: WirelessController.pendingAddress === ""
                                text: qsTr("Connect")
                                onClicked: WirelessController.connectTo(entry.modelData.address)
                            }

                            Button {
                                small: true
                                tone: "ghost"
                                iconName: "x"
                                toolTip: qsTr("Remove from the list")
                                onClicked: AppSettings.forgetConnection(entry.modelData.address)
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.sm
                    spacing: Theme.space.sm

                    TextField {
                        id: addressField

                        Layout.fillWidth: true
                        mono: true
                        enabled: WirelessController.pendingAddress === ""
                        placeholderText: qsTr("IP address and port, such as 192.168.1.5:5555")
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

                Text {
                    Layout.fillWidth: true
                    visible: WirelessController.pendingAddress !== ""
                    textFormat: Text.PlainText
                    text: qsTr("Connecting to %1…").arg(WirelessController.pendingAddress)
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    visible: WirelessController.pendingAddress === ""
                             && DeviceManager.onlineSerials.indexOf(WirelessController.connectedAddress) >= 0
                    textFormat: Text.PlainText
                    text: qsTr("Connected to %1.").arg(WirelessController.connectedAddress)
                    color: Theme.colors.successText
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: WirelessController.problem !== ""
                    spacing: Theme.space.xxs

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: WirelessController.problem
                        color: Theme.colors.dangerText
                        font.pixelSize: Theme.type.label.size
                        font.weight: Theme.type.label.weight
                        wrapMode: Text.Wrap

                        HoverHandler {
                            id: connectProblemHover
                        }

                        Tooltip {
                            text: WirelessController.problem
                            detail: qsTr("adb: %1").arg(WirelessController.detail)
                            wanted: connectProblemHover.hovered && WirelessController.detail !== ""
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: WirelessController.action
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                        wrapMode: Text.Wrap
                    }
                }

                ColumnLayout {
                    id: networkBox

                    readonly property string phoneName: WirelessController.networkPhone
                    readonly property string phase: WirelessController.networkState
                    readonly property bool looking: networkBox.phase === "enabling" || networkBox.phase === "searching"

                    objectName: "networkSearch"
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.sm
                    visible: networkBox.phase !== ""
                    spacing: Theme.space.xxs

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.type.caption.size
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
                        small: true
                        text: networkBox.looking ? qsTr("Stop looking") : qsTr("Dismiss")
                        onClicked: WirelessController.stopNetworkSearch()
                    }
                }
            }
        }
    }
}
