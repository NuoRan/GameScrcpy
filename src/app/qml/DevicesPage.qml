pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App
import "TabOrder.js" as TabOrder
import "BentoLayout.js" as BentoLayout

Item {
    id: page

    property bool pairingWanted: false
    property bool networkWanted: false
    property bool networkPending: false
    readonly property bool listShown: !toolDialog.visible
    property string syncSerial
    property var counts: ({ phones: 0, captures: 0, boxes: 0 })
    readonly property Item headerLast: pairButton
    readonly property bool narrow: page.width < Theme.size.devicesNarrow
    readonly property real padH: page.narrow ? Theme.size.devicesPadNarrow : Theme.size.devicesPadH
    readonly property real padV: page.narrow ? Theme.size.devicesPadNarrow : Theme.size.devicesPadV
    readonly property real columnWidth: page.width - 2 * page.padH
    readonly property real columnX: page.padH
    readonly property string summary: {
        if (DeviceManager.batch.selecting)
            return qsTr("%n selected", "", DeviceManager.batch.selected.length)
        if (DeviceManager.deviceCount === 0)
            return qsTr("No device yet")
        const parts = []
        if (page.counts.phones > 0)
            parts.push(qsTr("%n phone(s)", "", page.counts.phones))
        if (page.counts.captures > 0)
            parts.push(qsTr("%n capture card(s)", "", page.counts.captures))
        if (page.counts.boxes > 0)
            parts.push(qsTr("%n board(s)", "", page.counts.boxes))
        if (DeviceManager.mirroringCount > 0)
            parts.push(DeviceManager.deviceCount === 1 ? qsTr("Mirroring")
                                                         : qsTr("%n mirroring", "", DeviceManager.mirroringCount))
        return parts.join(" · ")
    }

    onListShownChanged: {
        if (!page.listShown) {
            tour.cancel()
            return
        }
        page.settlePairing()
        page.settleNetwork()
    }

    function showApps(serial: string) {
        toolDialog.showApps(serial, "")
    }

    function showAppsForDisplay(displaySerial: string) {
        toolDialog.showApps(DeviceManager.hostOf(displaySerial), displaySerial)
    }

    function showFiles(serial: string) {
        toolDialog.showFiles(serial)
    }

    function showSync(serial: string) {
        page.syncSerial = serial
        syncDialog.show()
    }

    function showUnavailable(): bool {
        for (let at = 0; at < cards.count; ++at) {
            const card = cards.itemAt(at) as DeviceCard
            if (card !== null && card.showUnavailable())
                return true
        }
        return false
    }

    function firstCapture(): string {
        for (let at = 0; at < cards.count; ++at) {
            const card = cards.itemAt(at) as DeviceCard
            if (card !== null && card.isCapture)
                return card.serial
        }
        return ""
    }

    function showCaptureAssign(serial: string): bool {
        if (!captureSheet.show(serial))
            return false
        captureSheet.close()
        assignDialog.show(serial, captureSheet.capture)
        return true
    }

    function startPairing() {
        toolDialog.close()
        page.pairingWanted = true
        page.settlePairing()
    }

    function settlePairing() {
        if (!page.pairingWanted || !page.listShown || list.width <= 0 || list.height <= 0)
            return
        page.pairingWanted = false
        addPanel.open()
    }

    function showNetwork() {
        toolDialog.close()
        page.networkWanted = true
        page.settleNetwork()
    }

    function settleNetwork() {
        if (!page.networkWanted || !page.listShown || list.width <= 0 || list.height <= 0)
            return
        page.networkWanted = false
        page.networkPending = true
        addPanel.open()
        page.chooseNetworkWhenReady()
    }

    function chooseNetworkWhenReady() {
        if (!page.networkPending || addPanel.wireless === null)
            return
        page.networkPending = false
        addPanel.wireless.choose(2)
    }

    function openCaptureSheet(serial: string): bool {
        return captureSheet.show(serial)
    }

    function recount() {
        const found = { phones: 0, captures: 0, boxes: 0 }
        for (const card of list.liveCards()) {
            if (card.isCapture)
                ++found.captures
            else if (card.isProvided)
                ++found.boxes
            else
                ++found.phones
        }
        page.counts = found
    }

    component FoldCard: Card {
        topPadding: Theme.space.md - Theme.space.xxs
        bottomPadding: Theme.space.md - Theme.space.xxs
        leftPadding: Theme.space.md + Theme.space.xxs
        rightPadding: Theme.space.md + Theme.space.xxs
    }

    component NearbyRow: FoldCard {
        id: nearbyCard

        readonly property NearbyPhones phones: WirelessController.nearbyPhones

        objectName: "nearbyPhones"
        visible: nearbyCard.phones !== null && nearbyCard.phones.count > 0

        RowLayout {
            width: nearbyCard.availableWidth
            spacing: Theme.space.md

            Tile {
                small: true
                iconName: "wifi"
                tone: "azure"
            }

            Text {
                textFormat: Text.PlainText
                text: qsTr("Nearby phones")
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            Badge {
                neutral: true
                text: nearbyCard.phones !== null ? String(nearbyCard.phones.count) : ""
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
                    spacing: Theme.space.md

                    Chip {
                        anchors.verticalCenter: parent.verticalCenter
                        large: true
                        iconName: "phone"
                        text: nearby.name !== "" ? nearby.name : nearby.address
                        note: nearby.name !== "" ? nearby.address : ""
                    }

                    Button {
                        anchors.verticalCenter: parent.verticalCenter
                        tiny: true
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

    component OtherVideoRow: FoldCard {
        id: otherVideo

        readonly property var others: DeviceManager.otherVideoDevices

        objectName: "otherVideo"
        visible: otherVideo.others.length > 0

        ColumnLayout {
            width: otherVideo.availableWidth
            spacing: Theme.space.sm

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space.md

                Tile {
                    small: true
                    iconName: "camera"
                }

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Other video devices")
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                InfoButton {
                    objectName: "otherVideoInfo"
                    title: qsTr("Other video devices")
                    info: otherVideo.others.every(other => other.hidden === true)
                          ? qsTr("You hid these because they are not capture cards. Choose Treat as capture card "
                                 + "to bring one back.")
                          : qsTr("Their names do not look like a capture card, so some webcams start out here. "
                                 + "Choose Treat as capture card to bring one back.")
                }

                Text {
                    objectName: "otherVideoNames"
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: otherVideo.others.map(other => other.name).join("、")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    elide: Text.ElideRight
                }

                Button {
                    objectName: "otherVideoToggle"
                    tiny: true
                    tone: "ghost"
                    iconName: AppSettings.otherVideoExpanded ? "cu" : "cd"
                    text: AppSettings.otherVideoExpanded ? qsTr("Collapse") : qsTr("Expand")
                    onClicked: AppSettings.otherVideoExpanded = !AppSettings.otherVideoExpanded
                }
            }

            Repeater {
                model: AppSettings.otherVideoExpanded ? otherVideo.others : []

                delegate: ListRow {
                    id: entry

                    required property var modelData

                    objectName: "otherVideoDevice"
                    Layout.fillWidth: true
                    iconName: "camera"
                    text: entry.modelData.name

                    Button {
                        objectName: "treatAsCaptureCard"
                        anchors.verticalCenter: parent.verticalCenter
                        tiny: true
                        tone: "ghost"
                        text: qsTr("Treat as capture card")
                        onClicked: DeviceManager.showCaptureCard(entry.modelData.serial)
                    }
                }
            }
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

    Flickable {
        id: list

        readonly property int count: cards.count
        readonly property Item footerItem: footerArea
        readonly property Item headerItem: emptyState
        readonly property real gap: Theme.space.md
        readonly property int columns: page.narrow ? 1
                                       : Math.max(2, Math.min(Theme.size.bentoColumns,
                                                              Math.floor((page.columnWidth + gap)
                                                                         / (Theme.size.bentoMin + gap))))
        readonly property real cell: (page.columnWidth - (columns - 1) * gap) / columns
        readonly property DeviceCard leading: cards.count > 0 ? cards.itemAt(0) as DeviceCard : null
        readonly property bool featuring: leading !== null && leading.isPhone
                                          && (leading.connected || (leading.thumbnail !== null
                                                                    && leading.thumbnail !== undefined))
        readonly property bool single: cards.count === 1 && featuring && !page.narrow
        readonly property var plan: {
            const heights = []
            for (let index = 0; index < cards.count; ++index) {
                const card = cards.itemAt(index)
                heights.push(card !== null ? card.implicitHeight : 0)
            }
            return BentoLayout.arrange(cards.count, list.columns, list.cell, list.gap, list.featuring, heights,
                                       page.narrow ? 0 : Theme.size.bentoRow)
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
            page.recount()
        }

        function positionViewAtEnd() {
            list.contentY = Math.max(0, list.contentHeight - list.height)
        }

        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(content.height + 2 * page.padV, height)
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
            y: page.padV
            width: page.columnWidth
            height: Math.max(implicitHeight, list.height - 2 * page.padV)

            PageHeader {
                id: header

                width: parent.width
                title: qsTr("Devices")
                summary: page.summary

                Button {
                    objectName: "gridButton"
                    visible: !page.narrow && DeviceManager.deviceCount > 1
                    small: true
                    tone: "ghost"
                    enabled: gridCommand.enabled
                    iconName: "grid"
                    text: qsTr("Grid")
                    onClicked: gridCommand.trigger()
                }

                Button {
                    objectName: "tileButton"
                    visible: !page.narrow && DeviceManager.deviceCount > 1
                    small: true
                    tone: "ghost"
                    enabled: tileCommand.enabled
                    iconName: "layout"
                    text: qsTr("Tile mirror windows")
                    onClicked: tileCommand.trigger()
                }

                Button {
                    id: headerMore

                    objectName: "devicesMore"
                    visible: page.narrow
                    small: true
                    tone: "ghost"
                    iconName: "dots"
                    toolTip: qsTr("More")
                    onClicked: headerMenu.popup(headerMore, headerMore.width - headerMenu.width,
                                                headerMore.height + Theme.space.xs)

                    Menu {
                        id: headerMenu

                        MenuItem {
                            objectName: "gridMenuItem"
                            enabled: gridCommand.enabled
                            iconName: "grid"
                            text: qsTr("Grid")
                            onTriggered: gridCommand.trigger()
                        }

                        MenuItem {
                            objectName: "tileWindows"
                            enabled: tileCommand.enabled
                            iconName: "layout"
                            text: qsTr("Tile mirror windows")
                            onTriggered: tileCommand.trigger()
                        }
                    }
                }

                Button {
                    id: pairButton

                    objectName: "devicesPair"
                    small: true
                    tone: "primary"
                    iconName: "plus"
                    text: qsTr("Add device")
                    onClicked: Commands.trigger("wireless.pair")
                }
            }

            Column {
                id: alerts

                width: parent.width
                topPadding: visibleChildren.length > 0 ? Theme.space.lg : 0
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

            Item {
                id: emptyState

                width: parent.width
                height: cards.count === 0 && DeviceManager.adbReady ? Math.max(emptyColumn.implicitHeight,
                                           content.height - header.height - alerts.height - footerArea.height
                                           - Theme.space.md) : 0
                visible: cards.count === 0 && DeviceManager.adbReady

                Column {
                    id: emptyColumn

                    anchors.centerIn: parent
                    spacing: Theme.space.md

                    Shape {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Theme.size.emptyArtWidth
                        height: Theme.size.emptyArtHeight
                        preferredRendererType: Shape.CurveRenderer

                        ShapePath {
                            strokeColor: Theme.colors.textTertiary
                            strokeWidth: Theme.size.emptyArtStroke
                            fillColor: "transparent"

                            PathRectangle {
                                x: 20
                                y: 20
                                width: 62
                                height: 110
                                radius: 12
                            }
                        }

                        ShapePath {
                            strokeWidth: -1
                            fillColor: Theme.glass.chip

                            PathRectangle {
                                x: 30
                                y: 34
                                width: 42
                                height: 74
                                radius: 4
                            }
                        }

                        ShapePath {
                            strokeColor: Theme.colors.textTertiary
                            strokeWidth: Theme.size.emptyArtStroke
                            strokeStyle: ShapePath.DashLine
                            dashPattern: [2, 2.4]
                            fillColor: "transparent"
                            startX: 51
                            startY: 130

                            PathCubic {
                                x: 130
                                y: 112
                                control1X: 51
                                control1Y: 150
                                control2X: 120
                                control2Y: 150
                            }
                        }

                        ShapePath {
                            strokeColor: Theme.colors.textTertiary
                            strokeWidth: Theme.size.emptyArtStroke
                            fillColor: "transparent"

                            PathRectangle {
                                x: 120
                                y: 30
                                width: 110
                                height: 76
                                radius: 8
                            }
                        }

                        ShapePath {
                            strokeWidth: -1
                            fillColor: Theme.glass.accentWash

                            PathRectangle {
                                x: 130
                                y: 40
                                width: 90
                                height: 56
                                radius: 4
                            }
                        }

                        ShapePath {
                            strokeColor: Theme.colors.textTertiary
                            strokeWidth: Theme.size.emptyArtStroke
                            fillColor: "transparent"
                            startX: 160
                            startY: 122

                            PathLine {
                                x: 190
                                y: 122
                            }
                            PathMove {
                                x: 175
                                y: 106
                            }
                            PathLine {
                                x: 175
                                y: 122
                            }
                        }
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        textFormat: Text.PlainText
                        text: qsTr("No phone yet")
                        color: Theme.colors.textPrimary
                        font: Theme.type.sub.font
                    }

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        topPadding: Theme.space.xs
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
                            iconName: "help"
                            text: qsTr("How to turn on USB debugging")
                            onClicked: SetupGuide.open(1, "", "")
                        }
                    }
                }
            }

            Item {
                id: bento

                width: parent.width
                height: cards.count > 0 ? list.plan.height + Theme.space.lg + Theme.space.xxs : 0
                visible: cards.count > 0

                Repeater {
                    id: cards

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
                        featured: deviceCard.index === 0 && list.featuring && !list.single
                        wide: deviceCard.index === 0 && list.single
                        row: page.narrow
                        selectable: DeviceManager.batch.selecting
                        x: deviceCard.place !== null ? deviceCard.place.x : 0
                        y: Theme.space.lg + Theme.space.xxs + (deviceCard.place !== null ? deviceCard.place.y : 0)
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
                            NumberAnimation {
                                duration: Theme.motion.smooth
                                easing.type: Easing.BezierSpline
                                easing.bezierCurve: Theme.motion.spring
                            }
                        }
                        Behavior on y {
                            NumberAnimation {
                                duration: Theme.motion.smooth
                                easing.type: Easing.BezierSpline
                                easing.bezierCurve: Theme.motion.spring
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

            Column {
                id: footerArea

                width: parent.width
                spacing: Theme.space.md
                topPadding: visibleChildren.length > 0 && cards.count > 0 ? Theme.space.md : 0

                onHeightChanged: list.relink()

                OtherVideoRow {
                    width: parent.width
                }

                NearbyRow {
                    width: parent.width
                }
            }
        }
    }

    T.Popup {
        id: addPanel

        readonly property WirelessSection wireless: addLoader.item as WirelessSection
        readonly property PopupFollower follower: PopupFollower {
            target: addPanel
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        objectName: "addDevicePanel"
        x: page.width - Theme.size.addPanelRight - width
        y: Theme.size.addPanelTop
        width: Math.min(Theme.size.addPanel, page.width - 2 * Theme.space.lg)
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        height: Math.min(implicitHeight, page.height - y - Theme.space.lg)
        topPadding: Theme.space.md + Theme.space.xxs
        bottomPadding: Theme.space.lg
        leftPadding: Theme.space.lg
        rightPadding: Theme.space.lg
        focus: true
        modal: !addPanel.follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape
        onVisibleChanged: {
            if (visible)
                ModalStack.hold(addPanel)
            else
                ModalStack.release(addPanel)
        }

        background: PopupSurface {}

        contentItem: Flickable {
            implicitHeight: panelColumn.implicitHeight
            contentHeight: panelColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            Accessible.role: Accessible.Dialog
            Accessible.name: qsTr("Add a phone")

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: panelColumn

                width: parent.width

                RowLayout {
                    width: parent.width

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: qsTr("Add a phone")
                        color: Theme.colors.textPrimary
                        font: Theme.type.head.font
                    }

                    Button {
                        objectName: "addDeviceClose"
                        tiny: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Close")
                        onClicked: addPanel.close()
                    }
                }

                Loader {
                    id: addLoader

                    objectName: "addDeviceLoader"
                    width: parent.width
                    active: addPanel.visible
                    sourceComponent: WirelessSection {}
                    onLoaded: page.chooseNetworkWhenReady()
                    onItemChanged: if (addLoader.item === null)
                                       page.networkPending = false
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
                    duration: Theme.motion.smooth
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.spring
                }
            }
        }
    }

    BatchBar {
        id: batchBar

        objectName: "batchBar"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.size.aiBubbleInset
        visible: batchBar.shown
        onSyncWanted: serial => {
            page.syncSerial = serial
            syncDialog.show()
        }
    }

    PhoneToolDialog {
        id: toolDialog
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
