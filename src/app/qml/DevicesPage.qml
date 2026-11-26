pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App
import "TabOrder.js" as TabOrder
import "BentoLayout.js" as BentoLayout

Item {
    id: page

    property string appsSerial
    property string appsTarget
    property string filesSerial
    property bool pairingWanted: false
    property bool networkWanted: false
    readonly property bool listShown: appsSerial === "" && filesSerial === ""
    property string syncSerial
    readonly property Item headerLast: pairButton
    readonly property bool narrow: list.columns < 2
    readonly property real columnWidth: Math.min(page.width - 2 * Theme.size.panelPaddingH, Theme.size.contentMaxWidth)
    readonly property real columnX: Math.max(Theme.size.panelPaddingH, (page.width - page.columnWidth) / 2)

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
        if (!page.pairingWanted || !page.listShown || list.width <= 0 || list.height <= 0)
            return
        page.pairingWanted = false
        addPanel.open()
        if (addPanel.wireless !== null)
            addPanel.wireless.focusPairing()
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
        addPanel.open()
    }

    function openCaptureSheet(serial: string): bool {
        return captureSheet.show(serial)
    }

    component DevicesFooter: Column {
        id: footer

        required property bool listed
        readonly property var others: DeviceManager.otherVideoDevices

        spacing: Theme.size.pageSection

        onHeightChanged: list.relink()

        NearbyRow {
            width: footer.width
        }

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
                        text: footer.others.map(other => other.name).join(" · ")
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                        elide: Text.ElideRight
                    }

                    Button {
                        objectName: "otherVideoToggle"
                        small: true
                        tone: "ghost"
                        iconName: AppSettings.otherVideoExpanded ? "chevron-up" : "chevron-down"
                        text: AppSettings.otherVideoExpanded ? qsTr("Collapse") : qsTr("Expand")
                        onClicked: AppSettings.otherVideoExpanded = !AppSettings.otherVideoExpanded
                    }
                }

                Repeater {
                    model: AppSettings.otherVideoExpanded ? footer.others : []

                    delegate: RowLayout {
                        id: entry

                        required property var modelData

                        objectName: "otherVideoDevice"
                        Layout.fillWidth: true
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

    component NearbyRow: Card {
        id: nearbyCard

        readonly property NearbyPhones phones: WirelessController.nearbyPhones

        objectName: "nearbyPhones"
        visible: nearbyCard.phones !== null && nearbyCard.phones.count > 0
        topPadding: Theme.space.sm + Theme.space.xxs
        bottomPadding: Theme.space.sm + Theme.space.xxs
        horizontalPadding: Theme.space.lg

        RowLayout {
            width: nearbyCard.availableWidth
            spacing: Theme.space.md

            Tile {
                iconName: "wifi"
                tone: "azure"
            }

            Text {
                textFormat: Text.PlainText
                text: qsTr("Nearby phones")
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
                font.weight: Font.DemiBold
            }

            Rectangle {
                implicitWidth: Math.max(height, nearbyCount.implicitWidth + Theme.space.sm)
                implicitHeight: Theme.size.iconSmall
                radius: height / 2
                color: Theme.glass.chip

                Text {
                    id: nearbyCount

                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: nearbyCard.phones !== null ? String(nearbyCard.phones.count) : ""
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.badge.size
                    font.weight: Theme.type.badge.weight
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Repeater {
                model: nearbyCard.phones

                delegate: Row {
                    id: nearby

                    required property string name
                    required property string address
                    required property bool pairing

                    objectName: "nearbyPhone"
                    spacing: Theme.space.xs

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: nearbyLabel.implicitWidth + 2 * Theme.space.md
                        height: Theme.size.controlSmall
                        radius: height / 2
                        color: Theme.glass.chip

                        Row {
                            id: nearbyLabel

                            anchors.centerIn: parent
                            spacing: Theme.space.xs + Theme.space.xxs

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: "smartphone"
                                size: Theme.size.iconTiny
                                color: Theme.colors.textSecondary
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: nearby.name !== "" ? nearby.name : nearby.address
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.caption.size
                                font.weight: Font.DemiBold
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: nearby.name !== ""
                                textFormat: Text.PlainText
                                text: nearby.address
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.caption.size
                                font.family: Theme.type.monoFamily
                            }
                        }
                    }

                    Button {
                        anchors.verticalCenter: parent.verticalCenter
                        small: true
                        text: nearby.pairing ? qsTr("Pair") : qsTr("Connect")
                        onClicked: {
                            if (nearby.pairing)
                                Commands.trigger("wireless.pair")
                            else
                                nearbyCard.phones.connectPhone(nearby.address)
                        }
                    }
                }
            }
        }
    }

    PageHeader {
        id: header

        x: page.columnX
        y: Theme.size.panelPaddingV
        width: page.columnWidth
        visible: page.listShown
        title: qsTr("Devices")
        summary: DeviceManager.deviceCount === 0 ? ""
                 : DeviceManager.mirroringCount > 0
                   ? qsTr("%n device(s)", "", DeviceManager.deviceCount) + " · "
                     + qsTr("%n mirroring", "", DeviceManager.mirroringCount)
                   : qsTr("%n device(s)", "", DeviceManager.deviceCount)

        Button {
            objectName: "gridButton"
            visible: !page.narrow
            tone: "ghost"
            enabled: gridCommand.enabled
            iconName: "layout-grid"
            text: qsTr("Grid")
            onClicked: gridCommand.trigger()
        }

        Button {
            objectName: "tileButton"
            visible: !page.narrow
            tone: "ghost"
            enabled: tileCommand.enabled
            iconName: "sidebar"
            text: tileCommand.title
            onClicked: tileCommand.trigger()
        }

        Button {
            id: headerMore

            objectName: "devicesMore"
            visible: page.narrow
            tone: "ghost"
            iconName: "ellipsis"
            toolTip: qsTr("More")
            onClicked: headerMenu.open()

            Menu {
                id: headerMenu

                x: headerMore.width - width
                y: headerMore.height + Theme.space.xs

                MenuItem {
                    objectName: "gridMenuItem"
                    enabled: gridCommand.enabled
                    iconName: "layout-grid"
                    text: qsTr("Grid")
                    onTriggered: gridCommand.trigger()
                }

                MenuItem {
                    objectName: "tileWindows"
                    enabled: tileCommand.enabled
                    iconName: tileCommand.icon
                    text: tileCommand.title
                    onTriggered: tileCommand.trigger()
                }
            }
        }

        Button {
            id: pairButton

            objectName: "devicesPair"
            tone: "primary"
            iconName: "plus"
            text: qsTr("Add device")
            onClicked: Commands.trigger("wireless.pair")
        }
    }

    Binding {
        target: WirelessController.nearbyPhones
        property: "discovering"
        value: page.visible && page.listShown
        when: WirelessController.nearbyPhones !== null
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

        x: page.columnX
        width: page.columnWidth
        anchors.top: header.bottom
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

    Flickable {
        id: list

        readonly property int count: cards.count
        readonly property Item footerItem: footerArea
        readonly property Item headerItem: emptyState
        readonly property real gap: Theme.size.pageGap
        readonly property int columns: Math.max(1, Math.min(Theme.size.tileColumnsMax,
                                                             Math.floor((page.columnWidth + gap)
                                                                        / (Theme.size.tileMinWidth + gap))))
        readonly property real cell: (page.columnWidth - (columns - 1) * gap) / columns
        readonly property bool featuring: cards.count > 0 && cards.leading !== null && cards.leading.connected
                                          && columns >= 2
        readonly property var plan: {
            const heights = []
            for (let index = 0; index < cards.count; ++index) {
                const card = cards.itemAt(index)
                heights.push(card !== null ? card.implicitHeight : 0)
            }
            return BentoLayout.arrange(cards.count, list.columns, list.cell, list.gap, list.featuring, heights,
                                       Theme.size.tileMinHeight)
        }
        property var chained: []

        function itemAtIndex(index: int): Item {
            return cards.itemAt(index)
        }

        function cardAt(index: int): Item {
            const card = cards.itemAt(index)
            return card !== null && card !== undefined ? card : null
        }

        function liveCards(): var {
            const found = []
            for (let index = 0; index < cards.count; ++index) {
                const card = list.cardAt(index)
                if (card !== null)
                    found.push(card)
            }
            return found
        }

        function relink() {
            list.chained = TabOrder.chain(page.headerLast, list.liveCards(), list.footerItem, list.chained)
        }

        function positionViewAtEnd() {
            list.contentY = Math.max(0, list.contentHeight - list.height)
        }

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: alerts.bottom
        anchors.bottom: batchBar.top
        anchors.topMargin: Theme.space.xl
        anchors.bottomMargin: batchBar.shown ? Theme.space.md : 0
        visible: page.listShown
        contentWidth: width
        contentHeight: content.height + Theme.size.panelPaddingV
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        onWidthChanged: {
            page.settlePairing()
            page.settleNetwork()
        }
        onHeightChanged: {
            page.settlePairing()
            page.settleNetwork()
        }

        Column {
            id: content

            x: page.columnX
            width: page.columnWidth
            spacing: Theme.size.pageSection

            Item {
                id: emptyState

                width: parent.width
                height: visible ? emptyColumn.implicitHeight + 2 * Theme.space.x4l : 0
                visible: cards.count === 0 && DeviceManager.adbReady

                Column {
                    id: emptyColumn

                    anchors.centerIn: parent
                    spacing: Theme.space.md

                    Icon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: "smartphone"
                        size: Theme.size.iconHero
                        color: Theme.colors.textTertiary
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        textFormat: Text.PlainText
                        text: qsTr("No phone yet")
                        color: Theme.colors.textPrimary
                        font.pixelSize: Theme.type.subtitle.size
                        font.weight: Theme.type.subtitle.weight
                    }

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: Theme.space.sm

                        Button {
                            objectName: "firstDevice"
                            tone: "primary"
                            iconName: "plus"
                            text: qsTr("Add device")
                            onClicked: Commands.trigger("wireless.pair")
                        }

                        Button {
                            tone: "ghost"
                            iconName: "circle-help"
                            text: qsTr("How to turn on USB debugging")
                            onClicked: SetupGuide.open(1, "", "")
                        }
                    }
                }
            }

            Item {
                id: bento

                width: parent.width
                height: list.plan.height
                visible: cards.count > 0

                Repeater {
                    id: cards

                    readonly property DeviceCard leading: count > 0 ? itemAt(0) as DeviceCard : null

                    model: DeviceManager.sorted
                    onCountChanged: {
                        list.relink()
                        page.settlePairing()
                        page.settleNetwork()
                    }

                    delegate: DeviceCard {
                        id: deviceCard

                        required property int index
                        readonly property var place: list.plan.places[deviceCard.index] ?? null

                        objectName: "deviceCard"
                        featured: deviceCard.index === 0 && list.featuring
                        x: deviceCard.place !== null ? deviceCard.place.x : 0
                        y: deviceCard.place !== null ? deviceCard.place.y : 0
                        width: deviceCard.place !== null ? deviceCard.place.width : list.cell
                        height: deviceCard.place !== null ? deviceCard.place.height : implicitHeight
                        onCaptureSettingsRequested: captureSheet.show(deviceCard.serial)
                        onCaptureAssignRequested: assignDialog.show(deviceCard.serial, deviceCard.capture)
                        onSyncRequested: {
                            page.syncSerial = deviceCard.serial
                            syncDialog.show()
                        }
                        onIndexChanged: list.relink()
                        Component.onCompleted: list.relink()

                        Behavior on x {
                            enabled: !Theme.reducedMotion

                            SpringAnimation {
                                spring: Theme.motion.springSnapStrength
                                damping: Theme.motion.springSnapDamping
                            }
                        }
                        Behavior on y {
                            enabled: !Theme.reducedMotion

                            SpringAnimation {
                                spring: Theme.motion.springSnapStrength
                                damping: Theme.motion.springSnapDamping
                            }
                        }
                    }
                }

                Connections {
                    target: DeviceManager.sorted

                    function onDataChanged() {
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
            }

            DevicesFooter {
                id: footerArea

                width: parent.width
                listed: cards.count > 0
            }
        }
    }

    T.Popup {
        id: addPanel

        readonly property WirelessSection wireless: addLoader.item as WirelessSection

        objectName: "addDevicePanel"
        x: page.columnX + page.columnWidth - width
        y: header.y + header.height + Theme.space.sm
        width: Math.min(Theme.size.addDevicePanel, page.columnWidth)
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        height: Math.min(implicitHeight, page.height - y - Theme.space.lg)
        padding: Theme.space.lg
        focus: true
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
        onAboutToShow: AppSettings.wirelessCollapsed = false

        background: PopupSurface {
            radius: Theme.radius.xl
        }

        contentItem: Flickable {
            implicitHeight: addLoader.implicitHeight
            contentHeight: addLoader.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Loader {
                id: addLoader

                width: parent.width
                active: addPanel.visible
                sourceComponent: WirelessSection {
                    collapsible: false
                }
            }
        }

        enter: Transition {
            ParallelAnimation {
                NumberAnimation {
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: Theme.motion.fast
                }
                NumberAnimation {
                    property: "scale"
                    from: Theme.motion.enterScale
                    to: 1
                    duration: Theme.motion.base
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.emphasized
                }
            }
        }
    }

    BatchBar {
        id: batchBar

        objectName: "batchBar"
        x: page.columnX
        width: page.columnWidth
        anchors.bottom: parent.bottom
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

    SyncDialog {
        id: syncDialog

        serial: page.syncSerial
        onNotified: message => DeviceManager.notifyMain(qsTr("Sync did not start"), message)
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
                title: qsTr("Add device"),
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
