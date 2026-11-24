pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App
import "TabOrder.js" as TabOrder

Item {
    id: page

    property string appsSerial
    property string appsTarget
    property string filesSerial
    property bool pairingWanted: false
    property bool networkWanted: false
    readonly property bool listShown: appsSerial === "" && filesSerial === ""
    readonly property Item headerLast: headerMore

    onListShownChanged: {
        if (!page.listShown) {
            tour.cancel()
            return
        }
        page.settlePairing()
        page.settleNetwork()
    }

    function showApps(serial: string) {
        filesSerial = ""
        appsTarget = ""
        appsSerial = serial
    }

    function showAppsForDisplay(displaySerial: string) {
        filesSerial = ""
        appsTarget = displaySerial
        appsSerial = DeviceManager.hostOf(displaySerial)
    }

    function showFiles(serial: string) {
        appsSerial = ""
        appsTarget = ""
        filesSerial = serial
    }

    function startPairing() {
        appsSerial = ""
        appsTarget = ""
        filesSerial = ""
        AppSettings.wirelessCollapsed = false
        page.pairingWanted = true
        page.settlePairing()
    }

    function settlePairing() {
        if (!page.pairingWanted || !page.listShown)
            return
        const footer = list.footerItem as DevicesFooter
        if (footer === null) {
            if (list.width <= 0 || list.height <= 0)
                return
            list.positionViewAtEnd()
            return
        }
        page.pairingWanted = false
        list.positionViewAtEnd()
        footer.wireless.focusPairing()
    }

    function showNetwork() {
        appsSerial = ""
        appsTarget = ""
        filesSerial = ""
        AppSettings.wirelessCollapsed = false
        page.networkWanted = true
        page.settleNetwork()
    }

    function settleNetwork() {
        if (!page.networkWanted || !page.listShown || list.width <= 0 || list.height <= 0)
            return
        page.networkWanted = false
        list.positionViewAtEnd()
    }

    function openCaptureSheet(serial: string): bool {
        return captureSheet.show(serial)
    }

    component DevicesFooter: Column {
        id: footer

        required property bool listed
        property alias wireless: wirelessSection
        readonly property var others: DeviceManager.otherVideoDevices

        topPadding: footer.listed && footer.others.length > 0 ? Theme.space.sm + Theme.space.xxs : 0
        spacing: Theme.space.xxl + Theme.space.xxs

        onHeightChanged: list.relink()

        Card {
            id: otherVideo

            objectName: "otherVideo"
            width: footer.width
            visible: footer.others.length > 0
            topPadding: Theme.space.sm + Theme.space.xxs
            bottomPadding: Theme.space.sm + Theme.space.xxs
            horizontalPadding: Theme.space.lg

            ColumnLayout {
                width: otherVideo.availableWidth
                spacing: Theme.space.sm

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.md

                    Tile {
                        iconName: "camera"
                    }

                    Text {
                        textFormat: Text.PlainText
                        text: qsTr("Other video devices")
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.label.size
                        font.weight: Font.DemiBold
                    }

                    InfoButton {
                        objectName: "otherVideoInfo"
                        title: qsTr("Other video devices")
                        info: footer.others.every(other => other.hidden === true)
                              ? qsTr("You hid these because they are not capture cards. Choose Treat as capture card "
                                     + "to bring one back.")
                              : qsTr("Their names do not look like a capture card, so some webcams start out here. "
                                     + "Choose Treat as capture card to bring one back.")
                    }

                    Text {
                        objectName: "otherVideoNames"
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: qsTr("%n device(s)", "", footer.others.length)
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                        elide: Text.ElideRight
                    }

                    Button {
                        objectName: "otherVideoToggle"
                        small: true
                        tone: "ghost"
                        text: AppSettings.otherVideoExpanded ? qsTr("Hide") : qsTr("Show")
                        onClicked: AppSettings.otherVideoExpanded = !AppSettings.otherVideoExpanded
                    }
                }

                Repeater {
                    model: AppSettings.otherVideoExpanded ? footer.others : []

                    delegate: Item {
                        id: entry

                        required property var modelData

                        objectName: "otherVideoDevice"
                        Layout.fillWidth: true
                        implicitHeight: entryRow.implicitHeight + Theme.space.sm

                        Rectangle {
                            width: parent.width
                            height: Theme.size.stroke
                            color: Theme.colors.strokeSubtle
                        }

                        RowLayout {
                            id: entryRow

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            spacing: Theme.space.md

                            Item {
                                implicitWidth: Theme.size.tile
                                implicitHeight: Theme.size.controlSmall

                                Icon {
                                    anchors.centerIn: parent
                                    name: "camera"
                                    size: Theme.size.iconSmall
                                    color: Theme.colors.textSecondary
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                text: entry.modelData.name
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                elide: Text.ElideRight
                            }

                            Button {
                                objectName: "treatAsCaptureCard"
                                small: true
                                tone: "ghost"
                                text: qsTr("Treat as capture card")
                                onClicked: DeviceManager.showCaptureCard(entry.modelData.serial)
                            }
                        }
                    }
                }
            }
        }

        WirelessSection {
            id: wirelessSection

            width: footer.width
            topPadding: footer.listed && footer.others.length === 0 ? Theme.space.xxl + Theme.space.xxs : 0
        }
    }

    Row {
        id: header

        x: Theme.size.panelPaddingH
        y: Theme.size.panelPaddingV
        visible: page.listShown
        spacing: Theme.space.lg

        Text {
            id: title

            textFormat: Text.PlainText
            text: qsTr("Devices")
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.display.size
            font.weight: Theme.type.display.weight
        }

        Text {
            anchors.baseline: title.baseline
            visible: DeviceManager.deviceCount > 0
            textFormat: Text.PlainText
            text: DeviceManager.mirroringCount > 0
                  ? qsTr("%n device(s)", "", DeviceManager.deviceCount) + " · "
                    + qsTr("%n mirroring", "", DeviceManager.mirroringCount)
                  : qsTr("%n device(s)", "", DeviceManager.deviceCount)
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.body.size
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.size.panelPaddingH
        anchors.verticalCenter: header.verticalCenter
        visible: page.listShown
        spacing: Theme.space.sm

        Button {
            objectName: "gridButton"
            enabled: gridCommand.enabled
            iconName: gridCommand.icon
            text: qsTr("Grid")
            onClicked: gridCommand.trigger()
        }

        Button {
            id: pairButton

            objectName: "devicesPair"
            iconName: "wifi"
            text: qsTr("Wireless pairing")
            onClicked: Commands.trigger("wireless.pair")
        }

        Button {
            id: headerMore

            objectName: "devicesMore"
            tone: "ghost"
            iconName: "ellipsis"
            toolTip: qsTr("More")
            onClicked: headerMenu.open()

            Menu {
                id: headerMenu

                x: headerMore.width - width
                y: headerMore.height + Theme.space.xs

                MenuItem {
                    objectName: "tileWindows"
                    enabled: tileCommand.enabled
                    iconName: tileCommand.icon
                    text: tileCommand.title
                    onTriggered: tileCommand.trigger()
                }
            }
        }
    }

    CommandState {
        id: gridCommand

        command: "devices.grid"
    }

    CommandState {
        id: tileCommand

        command: "devices.tile"
    }

    CommandState {
        id: retryCommand

        command: "adb.retry"
    }

    Column {
        id: alerts

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.leftMargin: Theme.size.panelPaddingH
        anchors.rightMargin: Theme.size.panelPaddingH
        anchors.topMargin: Theme.space.xl
        visible: page.listShown
        spacing: Theme.space.md

        InlineAlert {
            width: parent.width
            visible: DeviceManager.setupProblem !== ""
            tone: "warn"
            title: DeviceManager.setupProblem
            detail: DeviceManager.setupAction
            technicalDetail: DeviceManager.setupDetail
            actionText: DeviceManager.canRetryAdb ? qsTr("Retry") : ""
            actionEnabled: retryCommand.enabled
            onActionTriggered: retryCommand.trigger()
        }

        InlineAlert {
            width: parent.width
            visible: DeviceManager.captureDevicesProblem !== ""
            tone: "warn"
            title: DeviceManager.captureDevicesProblem
        }

        InlineAlert {
            width: parent.width
            visible: DeviceManager.renderNotice !== ""
            tone: "info"
            title: DeviceManager.renderNotice
            detail: DeviceManager.renderDetail
        }

        InlineAlert {
            objectName: "usbCandidates"
            width: parent.width
            visible: DeviceManager.usbCandidates > 0
            tone: "info"
            title: qsTr("%n USB device(s) may be a phone that Windows cannot tell apart", "",
                        DeviceManager.usbCandidates)
            detail: qsTr("These devices have only a vendor interface and the WinUSB driver, as some phones do without adb; GameScrcpy leaves them out of the list until one of them answers as a phone.")
        }
    }

    ListView {
        id: list

        function cardAt(index: int): Item {
            const card = list.itemAtIndex(index)
            return card !== null && card !== undefined ? card : null
        }

        function liveCards(): var {
            const found = []
            for (let index = 0; index < list.count; ++index) {
                const card = list.cardAt(index)
                if (card !== null)
                    found.push(card)
            }
            return found
        }

        property var chained: []

        function relink() {
            list.chained = TabOrder.chain(page.headerLast, list.liveCards(), list.footerItem, list.chained)
        }

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: alerts.bottom
        anchors.bottom: batchBar.top
        anchors.leftMargin: Theme.size.panelPaddingH
        anchors.rightMargin: Theme.size.panelPaddingH
        anchors.topMargin: alerts.height > 0 ? Theme.space.md : 0
        anchors.bottomMargin: batchBar.shown ? Theme.space.md : Theme.size.panelPaddingV
        visible: page.listShown
        spacing: Theme.space.sm + Theme.space.xxs
        clip: true
        model: DeviceManager.sorted

        T.ScrollBar.vertical: ScrollBar {}

        onCountChanged: {
            list.relink()
            page.settlePairing()
            page.settleNetwork()
        }
        onFooterItemChanged: {
            list.relink()
            page.settlePairing()
            page.settleNetwork()
        }
        onWidthChanged: {
            page.settlePairing()
            page.settleNetwork()
        }
        onHeightChanged: {
            page.settlePairing()
            page.settleNetwork()
        }

        delegate: DeviceCard {
            id: deviceCard

            required property int index
            objectName: "deviceCard"
            width: ListView.view.width
            onCaptureSettingsRequested: captureSheet.show(deviceCard.serial)
            onCaptureAssignRequested: assignDialog.show(deviceCard.serial, deviceCard.capture)
            onIndexChanged: list.relink()
            Component.onCompleted: list.relink()
        }

        Connections {
            target: list.contentItem

            function onChildrenChanged() {
                list.relink()
            }
        }

        Connections {
            target: list.model

            function onDataChanged() {
                list.relink()
            }

            function onRowsInserted() {
                list.relink()
            }

            function onRowsRemoved() {
                list.relink()
            }

            function onRowsMoved() {
                list.relink()
            }

            function onLayoutChanged() {
                list.relink()
            }

            function onModelReset() {
                list.relink()
            }
        }

        header: Item {
            width: ListView.view.width
            height: visible ? empty.implicitHeight + 2 * Theme.space.x4l : 0
            visible: list.count === 0 && DeviceManager.adbReady

            Column {
                id: empty

                anchors.centerIn: parent
                spacing: Theme.space.lg

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "smartphone"
                    size: Theme.size.iconHero
                    color: Theme.colors.textTertiary
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: qsTr("No device yet. Connect a phone with USB debugging turned on.")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.body.size
                }

                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    small: true
                    tone: "ghost"
                    iconName: "circle-help"
                    text: qsTr("How to turn on USB debugging")
                    onClicked: SetupGuide.open(1, "", "")
                }
            }
        }

        footer: DevicesFooter {
            width: ListView.view.width
            listed: list.count > 0
        }

        add: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        remove: Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
        }
        move: Transition {
            NumberAnimation {
                property: "y"
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        displaced: Transition {
            NumberAnimation {
                property: "y"
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
    }

    BatchBar {
        id: batchBar

        objectName: "batchBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.size.panelPaddingH
        anchors.rightMargin: Theme.size.panelPaddingH
        anchors.bottomMargin: batchBar.shown ? Theme.size.panelPaddingV : 0
        visible: page.listShown && batchBar.shown
    }

    Loader {
        anchors.fill: parent
        active: page.appsSerial !== ""
        sourceComponent: AppsPage {
            serial: page.appsSerial
            target: page.appsTarget
            onBack: {
                page.appsSerial = ""
                page.appsTarget = ""
            }
        }
    }

    Loader {
        objectName: "filesPageLoader"
        anchors.fill: parent
        active: page.filesSerial !== ""
        sourceComponent: FilesPage {
            serial: page.filesSerial
            onBack: page.filesSerial = ""
        }
    }

    CaptureCardSheet {
        id: captureSheet

        onAssignWanted: assignDialog.show(captureSheet.serial, captureSheet.capture)
    }

    CaptureAssignDialog {
        id: assignDialog

        onNotified: message => DeviceManager.notifyMain(qsTr("The capture card was not assigned"), message)
    }

    DevicePanelSheet {
        id: devicePanel
    }

    Connections {
        target: DeviceManager

        function onDevicePanelWanted(extension: string, panel: string, device: string, name: string) {
            devicePanel.show(extension, panel, device, name)
        }
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "devicesTour"
        tourKey: "devices"
        settings: AppSettings
        startWhen: page.listShown && DeviceManager.adbReady && !AppSettings.toursQuiet
        steps: [
            {
                centered: true,
                title: qsTr("Devices"),
                text: qsTr("Every phone connected to this computer gets a card here, and so do capture cards and "
                           + "the devices extensions add, such as touch boxes. A card shows up as soon as the device "
                           + "connects; there is nothing to refresh.")
            },
            {
                target: function() { return list.count > 0 ? list.itemAtIndex(0) : list.headerItem },
                title: qsTr("Connect a phone"),
                text: qsTr("Plug the phone in with a USB cable and turn on USB debugging in its developer options. "
                           + "The first time, the phone asks whether to allow USB debugging from this computer: tap "
                           + "Allow.")
            },
            {
                target: pairButton,
                title: qsTr("Wireless pairing"),
                text: qsTr("No cable at hand? Turn on Wireless debugging on the phone and pair with the code or QR "
                           + "code it shows. After that the phone reconnects by itself on the same Wi-Fi.")
            },
            {
                target: function() { return tour.findItem(list, "deviceTransport") },
                title: qsTr("How the picture travels"),
                text: qsTr("The adb tunnel goes through USB or wireless debugging and works everywhere. WiFi direct "
                           + "sends the picture straight over Wi-Fi with less delay. Auto picks for you.")
            },
            {
                target: function() { return tour.findItem(list, "deviceMirror") },
                optional: true,
                title: qsTr("Start mirroring"),
                text: qsTr("Mirroring opens the phone's screen on this computer. Click and type there to work the "
                           + "phone, or pick a profile so that keys tap the screen for you. Try it now.")
            },
            {
                target: function() { return tour.findItem(list, "deviceSettings") },
                optional: true,
                title: qsTr("Settings for this phone"),
                text: qsTr("Resolution, frame rate, bitrate and the other mirroring settings can be set for each "
                           + "phone. Whatever you leave alone follows the settings for all phones.")
            },
            {
                target: function() { return tour.findItem(list, "deviceMore") },
                optional: true,
                title: qsTr("More for this phone"),
                text: qsTr("Apps, files, keeping the screen on and ending a wireless connection are in this menu.")
            },
            {
                target: function() { return tour.findItem(page, "gridButton") },
                title: qsTr("Grid"),
                text: qsTr("With several phones connected, Grid puts them side by side in one window so you can "
                           + "watch and work them together.")
            },
            {
                centered: true,
                title: qsTr("That's the devices page"),
                text: qsTr("The other pages are on the left: profiles hold your key mappings, tasks run things on a "
                           + "schedule, extensions add features. Each page has its own tour, and Help can replay "
                           + "them.")
            }
        ]
        advance: {
            switch (tour.step) {
            case 1:
                return DeviceManager.deviceCount > 0
            case 4:
                return DeviceManager.mirroringCount > 0
            }
            return false
        }
    }

    function startTour() {
        tour.restart()
    }
}
