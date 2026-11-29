pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Card {
    id: card

    required property string serial
    required property string name
    required property string pill
    required property string tone
    required property string meta
    required property string problem
    required property string action
    required property string guide
    required property string help
    required property int stage
    required property bool failed
    required property bool connected
    required property bool muted
    required property real volume
    required property int transport
    required property bool tunnelOffer
    required property var links
    required property var stats
    required property var thumbnail
    required property var capture
    required property var picture
    required property var provided
    required property var transported
    required property bool watchOnly
    required property string problemDetail
    required property var unavailableFeatures
    required property var connectionStage
    required property var fixes
    required property var lastConnection
    required property string profileId
    required property string profileName
    property bool featured: false
    property bool wide: false
    property bool row: false
    property bool selectable: false
    property Menu profileMenu: null
    property Menu moreMenu: null

    readonly property var transports: ["device.transport.adb", "device.transport.wifi", "device.transport.auto"]
    readonly property bool isCapture: card.capture !== undefined && card.capture !== null
                                      && card.capture.isCapture === true
    readonly property bool isProvided: card.provided !== undefined && card.provided !== null
                                       && card.provided.isProvided === true
    readonly property bool isPhone: !card.isCapture && !card.isProvided
    readonly property bool isTransported: card.transported !== undefined && card.transported !== null
                                          && card.transported.isTransported === true
    readonly property var providedActions: card.isProvided ? card.provided.actions ?? [] : []
    readonly property var settingsAction: card.providedActions.find(each => each.id === "settings") ?? null
    readonly property var menuActions: card.providedActions.filter(each => each.id !== "settings")
    readonly property var footAction: card.menuActions.length > 0 && !mirrorCommand.enabled ? card.menuActions[0] : null
    readonly property var providedJob: card.isProvided ? card.provided.job ?? {} : {}
    readonly property bool providedTrouble: card.isProvided && (card.provided.state === "busy"
                                                                || card.provided.state === "problem"
                                                                || card.providedJob.failed === true)
    readonly property string assignment: card.isCapture ? (card.capture.assignment ?? "standalone") : ""
    readonly property var chosenLink: card.links.find(link => link.chosen) ?? null
    readonly property bool wireless: card.chosenLink !== null && card.chosenLink.wireless
    readonly property string linkText: card.chosenLink === null ? ""
                                       : card.wireless ? qsTr("Wireless debugging") : qsTr("USB")
    readonly property string kindText: card.isCapture ? qsTr("Capture card")
                                       : card.isProvided ? (card.provided.kindText ?? "") : ""
    readonly property string pictureText: {
        if (!card.isPhone || card.picture === undefined || card.picture === null)
            return ""
        const inUse = card.picture.inUse ?? ""
        const shown = inUse !== "" ? inUse : card.picture.source ?? ""
        if (shown === "capture") {
            const name = card.picture.captureName ?? ""
            return name !== "" ? qsTr("Picture: capture card · %1").arg(name) : qsTr("Picture: capture card")
        }
        return shown === "none" ? qsTr("No picture") : ""
    }
    readonly property string summary: {
        if (card.isCapture) {
            if (card.assignment !== "assigned")
                return card.capture.summary ?? ""
            const phone = card.capture.phoneName ?? ""
            return qsTr("Shows %1").arg(phone !== "" ? phone : card.capture.phone ?? "")
        }
        if (card.isProvided) {
            const job = card.providedJob
            if (job.running === true) {
                const fraction = job.fraction ?? -1
                const step = fraction >= 0 ? qsTr("%1 · %2%").arg(job.title ?? "").arg(Math.round(fraction * 100))
                                           : job.title ?? ""
                return [step, job.text ?? ""].filter(text => text !== "").join(" · ")
            }
            if (job.failed === true)
                return qsTr("%1 did not work: %2").arg(job.title ?? "").arg(job.text ?? "")
            return [card.provided.summary ?? "",
                    card.provided.state !== "ready" ? card.provided.stateText ?? "" : "",
                    job.finished === true ? qsTr("%1 finished").arg(job.title ?? "") : ""]
                .filter(text => text !== "").join(" · ")
        }
        if (card.problem !== "")
            return card.problem
        return [card.meta, card.pictureText].filter(text => text !== "").join(" · ")
    }
    readonly property string watchText: card.watchOnly ? qsTr("Watch only, no control") : ""
    readonly property int stageStep: card.connectionStage !== undefined && card.connectionStage !== null
                                     ? card.connectionStage.step ?? -1 : -1
    readonly property bool staging: (card.stageStep >= 0 || card.stage >= 0) && card.isPhone
                                    && !(card.connectionStage?.done ?? false) && !card.failed
    readonly property var fixList: card.fixes ?? []
    readonly property string lastText: card.lastConnection !== undefined && card.lastConnection !== null
                                       ? card.lastConnection.text ?? "" : ""
    readonly property bool offline: card.lastText !== "" && !card.connected && card.stageStep < 0 && card.stage < 0
                                    && !mirrorCommand.enabled
    readonly property string shownSummary: [card.summary, card.watchText, card.offline ? card.lastText : ""]
        .filter(text => text !== "").join(" · ")
    readonly property bool hasStats: card.connected && card.stats.fps !== undefined
    readonly property bool usableProfiles: card.isPhone && ProfileLibrary.entries.some(entry => entry.error === "")

    signal captureSettingsRequested()
    signal captureAssignRequested()
    signal syncRequested()
    signal unavailableRequested()

    lifts: true
    active: DeviceManager.batch.selected.includes(card.serial)
    glinted: true
    padding: card.featured || card.wide ? 0 : card.row ? Theme.space.md : Theme.space.md + Theme.space.xxs
    topPadding: card.featured || card.wide ? 0 : card.row ? Theme.space.md : Theme.space.md + Theme.space.xxs
    bottomPadding: card.featured || card.wide ? 0 : card.row ? Theme.space.md : Theme.space.md
    leftPadding: card.featured || card.wide ? 0 : Theme.space.md + Theme.space.xxs
    rightPadding: card.featured || card.wide ? 0 : Theme.space.md + Theme.space.xxs
    implicitHeight: card.wide ? Theme.size.heroWideHeight
                    : card.featured ? (card.row ? Theme.size.heroThumbNarrow + Theme.size.bentoRow
                                                : 2 * Theme.size.bentoRow + Theme.space.md)
                    : body.implicitHeight + topPadding + bottomPadding

    HoverHandler {
        id: cardHover
    }

    component DeviceCommand: CommandState {
        target: card.serial
    }

    DeviceCommand { id: mirrorCommand; command: "device.mirror" }
    DeviceCommand { id: connectWithoutWindowCommand; command: "device.connectWithoutWindow" }
    DeviceCommand { id: cancelCommand; command: "device.cancel" }
    DeviceCommand { id: transportCommand; command: "device.transport.adb" }
    DeviceCommand { id: muteCommand; command: "device.mute" }
    DeviceCommand { id: showCommand; command: "device.showWindow" }
    DeviceCommand { id: disconnectCommand; command: "device.disconnect" }
    DeviceCommand { id: screenCommand; command: "device.screenOff" }
    DeviceCommand { id: followCommand; command: "device.orientation.follow" }
    DeviceCommand { id: portraitCommand; command: "device.orientation.portrait" }
    DeviceCommand { id: landscapeCommand; command: "device.orientation.landscape" }
    DeviceCommand { id: backCommand; command: "device.back" }
    DeviceCommand { id: homeCommand; command: "device.home" }
    DeviceCommand { id: appSwitchCommand; command: "device.appSwitch" }
    DeviceCommand { id: diagnosticsCommand; command: "device.diagnostics" }
    DeviceCommand { id: endWirelessCommand; command: "device.endWireless" }
    DeviceCommand { id: networkCommand; command: "device.network" }
    DeviceCommand { id: settingsCommand; command: "device.settings" }
    DeviceCommand { id: appsCommand; command: "device.apps" }
    DeviceCommand { id: desktopCommand; command: "device.desktop" }
    DeviceCommand { id: filesCommand; command: "device.files" }
    DeviceCommand { id: screenshotCommand; command: "device.screenshot" }
    DeviceCommand { id: screenshotCopyCommand; command: "device.screenshotCopy" }
    DeviceCommand { id: rebootCommand; command: "device.reboot" }
    DeviceCommand { id: rebootRecoveryCommand; command: "device.rebootRecovery" }
    DeviceCommand { id: rebootBootloaderCommand; command: "device.rebootBootloader" }

    function remember() {
        if (!card.connected || card.stats.fps === undefined)
            return
        const keep = (list, value) => list.concat([value]).slice(-Theme.size.sparkSamples)
        card.fpsTrend = keep(card.fpsTrend, card.stats.fps ?? 0)
        card.bitrateTrend = keep(card.bitrateTrend, card.stats.megabits ?? 0)
        const delay = card.stats.latencyMs ?? card.stats.pictureMs
        if (delay !== undefined)
            card.delayTrend = keep(card.delayTrend, delay)
    }

    function copySerial() {
        clipboard.text = card.serial
        clipboard.selectAll()
        clipboard.copy()
        clipboard.deselect()
    }

    function ensureProfileMenu(): Menu {
        if (card.profileMenu === null)
            card.profileMenu = profileMenuComponent.createObject(card) as Menu
        return card.profileMenu
    }

    function ensureMoreMenu(): Menu {
        if (card.moreMenu === null)
            card.moreMenu = moreMenuComponent.createObject(card) as Menu
        return card.moreMenu
    }

    function openProfileMenu(anchor: Item) {
        const menu = card.ensureProfileMenu()
        menu.openAt(anchor, 0, anchor.height + Theme.space.xs)
    }

    function openMoreMenu(anchor: Item) {
        const menu = card.ensureMoreMenu()
        const width = menu.width > 0 ? menu.width : menu.implicitWidth
        menu.openAt(anchor, anchor.width - width, anchor.height + Theme.space.xs)
    }

    function showUnavailable(): bool {
        if (card.unavailableFeatures.length === 0)
            return false
        const layout = bodyLoader.item as Item
        if (layout === null || layout.objectName !== "tileLayout")
            return false
        card.unavailableRequested()
        return true
    }

    property var fpsTrend: []
    property var delayTrend: []
    property var bitrateTrend: []
    readonly property string delayValue: card.stats.latencyMs !== undefined
                                         ? Math.round(card.stats.latencyMs).toString()
                                         : card.stats.pictureMs !== undefined ? Math.round(card.stats.pictureMs).toString()
                                                                              : "–"
    readonly property string delayLabel: card.stats.latencyMs !== undefined ? qsTr("Latency") : qsTr("To the picture")

    onStatsChanged: card.remember()
    onConnectedChanged: {
        if (card.connected)
            return
        card.fpsTrend = []
        card.delayTrend = []
        card.bitrateTrend = []
    }

    TextEdit {
        id: clipboard

        visible: false
        textFormat: TextEdit.PlainText
    }

    component Tool: Button {
        tone: "ghost"
        tiny: !card.featured && !card.wide
        small: card.featured || card.wide
    }

    component ProfileChooser: Button {
        id: chooser

        objectName: "deviceProfile"
        visible: card.isPhone
        small: true
        iconName: "layers"
        chevron: true
        text: card.profileName !== "" ? card.profileName : qsTr("No profile")
        onClicked: card.openProfileMenu(chooser)
    }

    component StatsRow: RowLayout {
        objectName: "deviceStats"
        spacing: Theme.space.sm

        Stat {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 0
            value: card.delayValue
            unit: qsTr("ms")
            label: card.delayLabel
            points: card.delayTrend
            lineColor: Theme.colors.accent
        }
        Stat {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 0
            value: Math.round(card.stats.fps ?? 0).toString()
            unit: qsTr("fps")
            label: qsTr("Frame rate")
            points: card.fpsTrend
            lineColor: Theme.colors.success
        }
        Stat {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 0
            value: (card.stats.megabits ?? 0).toFixed(1)
            unit: qsTr("Mb/s")
            label: qsTr("Bitrate")
            points: card.bitrateTrend
            lineColor: Theme.colors.info
        }
    }

    component TransportChoice: SegmentedControl {
        objectName: "deviceTransport"
        visible: transportCommand.enabled && card.isPhone
        small: true
        model: [qsTr("adb tunnel"), qsTr("Direct Wi-Fi"), qsTr("Automatic")]
        currentIndex: card.transport
        Accessible.name: qsTr("Connection")
        onActivated: index => {
            if (card.connected)
                DeviceManager.switchTransport(card.serial, index)
            else
                Commands.trigger(card.transports[index], card.serial)
        }
    }

    component LinkChoice: SegmentedControl {
        objectName: "linkChoice"
        visible: card.links.length > 1 && transportCommand.enabled
        small: true
        model: card.links.map(link => ({ text: link.wireless ? qsTr("Wireless debugging") : qsTr("USB"),
                                         icon: link.wireless ? "wifi" : "usb" }))
        currentIndex: card.links.findIndex(link => link.chosen)
        Accessible.name: qsTr("Link")
        onActivated: index => DeviceManager.chooseLink(card.links[index].serial)
    }

    component Picture: Rectangle {
        id: picture

        property real cornerLeft: Theme.radius.lg
        property real cornerRight: Theme.radius.lg
        property bool bottomRound: false

        objectName: "deviceThumb"
        topLeftRadius: picture.cornerLeft
        topRightRadius: picture.cornerRight
        bottomLeftRadius: picture.bottomRound ? picture.cornerLeft : 0
        color: Theme.colors.videoBackdrop
        clip: true

        ThumbnailView {
            anchors.fill: parent
            visible: card.thumbnail !== null && card.thumbnail !== undefined
            image: card.thumbnail
        }

        Rectangle {
            anchors.fill: parent
            visible: !card.connected
            color: Theme.glass.pictureDim
        }

        Rectangle {
            width: parent.width
            height: Theme.size.thumbShade
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: Theme.glass.thumbShade
                }
                GradientStop {
                    position: 1
                    color: "transparent"
                }
            }
        }

        Row {
            x: Theme.space.md
            y: Theme.space.md
            spacing: Theme.space.xs + Theme.space.xxs

            StatusPill {
                onPicture: true
                text: card.pill
                tone: card.tone
            }

            Chip {
                visible: card.linkText !== ""
                onPicture: true
                iconName: card.wireless ? "wifi" : "usb"
                text: card.linkText
            }

            Chip {
                objectName: "lastPicture"
                visible: !card.connected && card.thumbnail !== null && card.thumbnail !== undefined
                onPicture: true
                text: qsTr("Last picture")
            }
        }

        Checkbox {
            objectName: "deviceSelect"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.rightMargin: Theme.space.md - Theme.space.xxs
            anchors.topMargin: Theme.space.md - Theme.space.xxs
            onPicture: true
            checkState: DeviceManager.batch.selected.includes(card.serial) ? Qt.Checked : Qt.Unchecked
            Accessible.name: qsTr("Select %1").arg(card.name)
            onToggled: on => DeviceManager.batch.setSelected(card.serial, on)
        }
    }

    component NameText: Text {
        id: nameText

        property TextStyle look: Theme.type.head

        objectName: "deviceName"
        textFormat: Text.PlainText
        text: card.name
        color: Theme.colors.textPrimary
        font: nameText.look.font
        lineHeightMode: Text.FixedHeight
        lineHeight: nameText.look.lineHeight
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
        Accessible.name: card.name

        HoverHandler {
            id: nameHover
        }

        Tooltip {
            text: card.name
            wanted: nameText.truncated && nameHover.hovered
        }
    }

    component SummaryLine: Row {
        id: line

        property bool tertiary: false

        function showUnavailable() {
            if (!info.shown)
                info.toggle()
        }

        objectName: "deviceSummary"
        spacing: Theme.space.xs

        Icon {
            objectName: "deviceTransportIcon"
            anchors.verticalCenter: parent.verticalCenter
            visible: card.isTransported
            name: card.isTransported && card.transported.icon !== "" ? ExtensionPanels.iconOf(card.transported.icon) : "puzzle"
            customPath: card.isTransported ? card.transported.iconPath ?? "" : ""
            size: Theme.size.iconSmall
            color: Theme.colors.textTertiary
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, line.width - (card.unavailableFeatures.length > 0 ? problemText.width + info.width + 2 * line.spacing : 0))
            visible: text !== ""
            textFormat: Text.PlainText
            text: card.shownSummary + (card.unavailableFeatures.length > 0 && card.shownSummary !== "" ? " ·" : "")
            color: card.failed ? Theme.colors.textSecondary
                   : card.providedTrouble ? Theme.colors.warningText
                   : line.tertiary ? Theme.colors.textTertiary : Theme.colors.textSecondary
            font: Theme.type.cap.font
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.type.cap.lineHeight + Theme.size.stroke
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }

        Text {
            id: problemText

            objectName: "deviceProblem"
            anchors.verticalCenter: parent.verticalCenter
            visible: card.unavailableFeatures.length > 0
            textFormat: Text.PlainText
            text: qsTr("%n feature(s) unavailable", "", card.unavailableFeatures.length)
            color: Theme.colors.warningText
            font: Theme.type.cap.font
        }

        InfoButton {
            id: info

            objectName: "deviceProblemInfo"
            anchors.verticalCenter: parent.verticalCenter
            visible: card.unavailableFeatures.length > 0
            tint: Theme.colors.accentText
            title: qsTr("Unavailable features")
            Accessible.description: card.unavailableFeatures.map(entry => entry.sentence ?? "").join("\n")
            extra: Component {
                Column {
                    spacing: Theme.space.xs + Theme.size.stroke

                    Repeater {
                        model: card.unavailableFeatures

                        delegate: Text {
                            required property var modelData

                            width: Theme.size.tipWidth - 2 * Theme.size.tipPaddingH
                            textFormat: Text.PlainText
                            text: modelData.sentence
                            wrapMode: Text.Wrap
                            color: Theme.colors.textSecondary
                            font: Theme.type.small.font
                        }
                    }

                    Text {
                        visible: card.problemDetail !== ""
                        width: Theme.size.tipWidth - 2 * Theme.size.tipPaddingH
                        textFormat: Text.PlainText
                        text: card.problemDetail
                        wrapMode: Text.Wrap
                        color: Theme.colors.textTertiary
                        font: Theme.type.monoSmall.font
                    }
                }
            }
        }
    }

    component Actions: Item {
        id: actions

        property bool labels: false
        readonly property real lineWidth: {
            let total = 0
            let shown = 0
            for (let index = 0; index < lead.children.length; ++index) {
                const child = lead.children[index]
                if (child.visible && child.implicitWidth > 0) {
                    total += child.implicitWidth
                    ++shown
                }
            }
            return total + Math.max(0, shown - 1) * lead.spacing
        }

        objectName: "deviceActions"
        implicitWidth: actions.lineWidth + (actions.lineWidth > 0 && tail.implicitWidth > 0 ? lead.spacing : 0)
                       + tail.implicitWidth
        implicitHeight: Math.max(lead.implicitHeight, tail.implicitHeight)

        Flow {
            id: lead

            objectName: "deviceActionsLead"
            width: Math.max(0, actions.width - tail.implicitWidth - (tail.implicitWidth > 0 ? lead.spacing : 0))
            spacing: Theme.space.xs

            Button {
                objectName: card.isProvided ? "providedControl" : "deviceMirror"
                visible: mirrorCommand.enabled
                small: actions.labels
                tiny: !actions.labels
                tone: "primary"
                iconName: card.isProvided ? "pointer" : "play"
                text: card.isProvided ? qsTr("Control") : qsTr("Mirror")
                onClicked: mirrorCommand.trigger()
            }

            Button {
                objectName: "deviceShowWindow"
                visible: showCommand.enabled
                small: actions.labels
                tiny: !actions.labels
                tone: "primary"
                iconName: "monitor"
                text: qsTr("Show window")
                onClicked: showCommand.trigger()
            }

            Button {
                objectName: "providedAction"
                visible: card.footAction !== null
                small: actions.labels
                tiny: !actions.labels
                iconName: "tap"
                text: card.footAction?.title ?? ""
                enabled: card.footAction !== null
                         && !(card.footAction.job !== "" && card.providedJob.running === true)
                onClicked: DeviceManager.runDeviceAction(card.serial, card.footAction.id)
            }

            Button {
                objectName: "deviceCancel"
                visible: cancelCommand.enabled
                small: actions.labels
                tiny: !actions.labels
                text: qsTr("Cancel")
                onClicked: cancelCommand.trigger()
            }

            Repeater {
                model: card.fixList

                delegate: Button {
                    required property var modelData
                    required property int index

                    objectName: "deviceFix"
                    small: actions.labels
                    tiny: !actions.labels
                    tone: modelData.kind === 2 ? "ghost" : index === 0 ? "primary" : "secondary"
                    iconName: modelData.kind === 2 ? "help" : index === 0 ? "refresh" : ""
                    text: modelData.title
                    onClicked: DeviceManager.applyFix(card.serial, modelData.id)
                }
            }

            Item {
                visible: card.failed && card.problemDetail !== ""
                implicitWidth: problemDetail.implicitWidth
                implicitHeight: actions.labels ? Theme.size.buttonSmall : Theme.size.buttonTiny

                InfoButton {
                    id: problemDetail

                    objectName: "deviceProblemDetail"
                    anchors.centerIn: parent
                    title: qsTr("Details")
                    info: card.problemDetail
                }
            }

            Button {
                objectName: "deviceReconnect"
                visible: card.offline
                small: actions.labels
                tiny: !actions.labels
                iconName: "refresh"
                text: qsTr("Reconnect")
                onClicked: DeviceManager.reconnectDevice(card.serial)
            }

            Button {
                objectName: "deviceTunnel"
                visible: card.tunnelOffer
                small: actions.labels
                tiny: !actions.labels
                tone: "ghost"
                iconName: "plug"
                text: qsTr("Use adb tunnel")
                onClicked: {
                    DeviceManager.setTransport(card.serial, 0)
                    DeviceManager.connectDevice(card.serial)
                }
            }

            Button {
                objectName: "deviceGuide"
                visible: card.guide !== ""
                small: actions.labels
                tiny: !actions.labels
                tone: "ghost"
                iconName: "image"
                text: qsTr("View guide")
                onClicked: {
                    const parts = card.guide.split("/")
                    SetupGuide.open(1, parts[0], parts[1] ?? "")
                }
            }

            Button {
                objectName: "driverGuide"
                visible: card.help !== ""
                small: actions.labels
                tiny: !actions.labels
                tone: "ghost"
                iconName: "help"
                text: qsTr("How to install the driver")
                onClicked: Commands.trigger("app.help", card.help)
            }

            RowLayout {
                objectName: "captureAsk"
                visible: card.assignment === "ask"
                spacing: Theme.space.xs

                Button {
                    objectName: "captureChoosePhone"
                    small: actions.labels
                    tiny: !actions.labels
                    iconName: "link"
                    text: qsTr("Choose phone…")
                    onClicked: card.captureAssignRequested()
                }
            }

            Tool {
                objectName: "deviceAppsQuick"
                visible: appsCommand.enabled && !card.row
                iconName: "apps"
                text: actions.labels ? qsTr("Apps") : ""
                toolTip: actions.labels ? "" : qsTr("Apps")
                onClicked: appsCommand.trigger()
            }

            Tool {
                objectName: "deviceFilesQuick"
                visible: filesCommand.enabled && !card.row
                iconName: "folder"
                text: actions.labels ? qsTr("Files") : ""
                toolTip: actions.labels ? "" : qsTr("Files")
                onClicked: filesCommand.trigger()
            }

            Tool {
                objectName: "deviceSync"
                visible: card.isPhone && card.connected && !card.watchOnly && !card.row
                iconName: "sync"
                text: actions.labels ? qsTr("Sync") : ""
                toolTip: actions.labels ? "" : qsTr("Sync")
                onClicked: card.syncRequested()
            }
        }

        Row {
            id: tail

            objectName: "deviceActionsTail"
            anchors.right: parent.right
            spacing: Theme.space.xs

            Tool {
                id: settingsButton

                objectName: card.isCapture ? "captureSettings" : card.isProvided ? "providedSettings" : "deviceSettings"
                visible: card.isProvided ? card.settingsAction !== null : !card.isPhone || settingsCommand.enabled
                iconName: "gear"
                toolTip: card.isPhone ? qsTr("Settings for this phone")
                         : card.settingsAction !== null ? card.settingsAction.title : qsTr("Settings")
                Accessible.name: settingsButton.toolTip
                onClicked: {
                    if (card.isCapture)
                        card.captureSettingsRequested()
                    else if (card.isProvided)
                        DeviceManager.runDeviceAction(card.serial, "settings")
                    else
                        settingsCommand.trigger()
                }
            }

            Tool {
                id: moreButton

                objectName: "deviceMore"
                iconName: "dots"
                toolTip: qsTr("More")
                Accessible.name: qsTr("More for %1").arg(card.name)
                onClicked: card.openMoreMenu(moreButton)
            }
        }
    }

    Item {
        id: body

        implicitHeight: (bodyLoader.item as Item) !== null ? (bodyLoader.item as Item).implicitHeight : 0
        width: card.availableWidth
        height: card.availableHeight

        Loader {
            id: bodyLoader

            anchors.fill: parent
            sourceComponent: card.featured ? featuredBody
                             : card.wide ? wideBody
                             : card.row ? rowBody : tileBody
        }

        Component {
            id: featuredBody

            ColumnLayout {
                id: featuredLayout

                visible: card.featured
                anchors.fill: parent
                spacing: 0

                Picture {
                    Layout.fillWidth: true
                    Layout.preferredHeight: card.row ? Theme.size.heroThumbNarrow : Theme.size.heroThumb
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: Theme.space.lg
                    Layout.rightMargin: Theme.space.lg
                    Layout.topMargin: Theme.space.md + Theme.space.xxs
                    Layout.bottomMargin: Theme.space.md + Theme.space.xxs
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space.sm

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Theme.space.xxs

                            NameText {
                                Layout.fillWidth: true
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: text !== ""
                                textFormat: Text.PlainText
                                text: card.shownSummary
                                color: Theme.colors.textTertiary
                                font: Theme.type.cap.font
                                elide: Text.ElideRight
                            }
                        }

                        ProfileChooser {}
                    }

                    StatsRow {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.space.md
                        visible: card.hasStats
                    }

                    RowLayout {
                        Layout.topMargin: Theme.space.md
                        visible: !card.hasStats && card.isPhone && transportCommand.enabled
                        spacing: Theme.space.md - Theme.space.xxs

                        Text {
                            textFormat: Text.PlainText
                            text: qsTr("Connection")
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        TransportChoice {}
                    }

                    Item {
                        Layout.fillHeight: true
                    }

                    Actions {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.space.md
                        labels: true
                    }
                }
            }
        }

        Component {
            id: wideBody
            RowLayout {
                id: wideLayout

                visible: card.wide
                anchors.fill: parent
                spacing: 0

                Picture {
                    Layout.fillHeight: true
                    Layout.preferredWidth: Theme.size.heroSideThumb
                    cornerRight: 0
                    bottomRound: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: Theme.space.xl
                    Layout.rightMargin: Theme.space.xl
                    Layout.topMargin: Theme.space.lg + Theme.space.xxs
                    Layout.bottomMargin: Theme.space.lg + Theme.space.xxs
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space.sm

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Theme.space.xxs + Theme.size.stroke

                            NameText {
                                Layout.fillWidth: true
                                look: Theme.type.title
                            }

                            Text {
                                Layout.fillWidth: true
                                visible: text !== ""
                                textFormat: Text.PlainText
                                text: card.shownSummary
                                color: Theme.colors.textTertiary
                                font: Theme.type.cap.font
                                elide: Text.ElideRight
                            }
                        }

                        ProfileChooser {}
                    }

                    StatsRow {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.space.md + Theme.space.xxs
                        visible: card.hasStats
                    }

                    RowLayout {
                        Layout.topMargin: Theme.space.md + Theme.space.xxs
                        spacing: Theme.space.md - Theme.space.xxs

                        Text {
                            visible: card.links.length > 1 && transportCommand.enabled
                            textFormat: Text.PlainText
                            text: qsTr("Link")
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        LinkChoice {}

                        Text {
                            Layout.leftMargin: card.links.length > 1 && transportCommand.enabled ? Theme.space.md - Theme.space.xxs : 0
                            visible: transportCommand.enabled && card.isPhone
                            textFormat: Text.PlainText
                            text: qsTr("Connection")
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        TransportChoice {}
                    }

                    Item {
                        Layout.fillHeight: true
                    }

                    Actions {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.space.md + Theme.space.xxs
                        labels: true
                    }
                }
            }
        }

        Component {
            id: tileBody
            ColumnLayout {
                id: tileLayout

                objectName: "tileLayout"
                visible: !card.featured && !card.wide && !card.row
                anchors.fill: parent
                spacing: 0

                Connections {
                    target: card

                    function onUnavailableRequested() {
                        summaryLine.showUnavailable()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.md

                    Tile {
                        Layout.alignment: Qt.AlignTop
                        large: true
                        tone: card.isCapture ? "orange" : card.isProvided ? "amber" : "slate"
                        iconName: card.isProvided ? (card.provided.icon !== "" ? ExtensionPanels.iconOf(card.provided.icon) : "chip")
                                  : card.isCapture ? "monplay" : "phone"
                        iconPath: card.isProvided ? card.provided.iconPath ?? "" : ""
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: Theme.space.xs + Theme.size.stroke

                        NameText {
                            Layout.fillWidth: true
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: Theme.space.xs + Theme.space.xxs

                            StatusPill {
                                text: card.pill
                                tone: card.tone
                            }

                            Chip {
                                visible: card.linkText !== "" || card.kindText !== ""
                                iconName: card.isPhone ? (card.wireless ? "wifi" : "usb") : ""
                                text: card.isPhone ? card.linkText : card.kindText
                            }
                        }
                    }

                    Checkbox {
                        id: selectBox

                        objectName: "deviceSelect"
                        Layout.alignment: Qt.AlignTop
                        opacity: card.selectable || DeviceManager.batch.selecting || cardHover.hovered || selectBox.activeFocus ? 1 : 0
                        checkState: DeviceManager.batch.selected.includes(card.serial) ? Qt.Checked : Qt.Unchecked
                        Accessible.name: qsTr("Select %1").arg(card.name)
                        onToggled: on => DeviceManager.batch.setSelected(card.serial, on)
                    }
                }

                SummaryLine {
                    id: summaryLine

                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.md - Theme.space.xxs
                }

                TransportChoice {
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    Layout.topMargin: Theme.space.md - Theme.space.xxs
                    visible: transportCommand.enabled && card.isPhone && !card.staging
                }

                ConnectionStepper {
                    objectName: "deviceStages"
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.md - Theme.space.xxs
                    visible: card.staging
                    current: card.stageStep >= 0 ? card.stageStep : card.stage
                    failed: card.stageStep >= 0 ? card.connectionStage.failed === true : card.failed

                    Binding on steps {
                        when: card.stageStep >= 0 && (card.connectionStage.steps ?? []).length > 0
                        value: card.connectionStage?.steps ?? []
                    }
                }

                Item {
                    Layout.fillHeight: true
                }

                Actions {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.space.md - Theme.space.xxs
                }
            }
        }

        Component {
            id: rowBody
            RowLayout {
                id: rowLayout

                visible: card.row && !card.featured
                anchors.fill: parent
                spacing: Theme.space.md

                Tile {
                    large: true
                    tone: card.isCapture ? "orange" : card.isProvided ? "amber" : "slate"
                    iconName: card.isProvided ? "chip" : card.isCapture ? "monplay" : "phone"
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.xxs + Theme.size.stroke

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.space.sm

                        NameText {
                            Layout.fillWidth: true
                            Layout.maximumWidth: implicitWidth
                        }

                        StatusPill {
                            text: card.pill
                            tone: card.tone
                        }

                        Item {
                            Layout.fillWidth: true
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: [card.linkText !== "" ? card.linkText : card.kindText, card.shownSummary]
                              .filter(part => part !== "").join(" · ")
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                        elide: Text.ElideRight
                    }
                }

                Actions {
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                }
            }
        }
    }

    Component {
        id: profileMenuComponent

        Menu {
            id: profileMenu

            objectName: "deviceProfileMenu"

            Instantiator {
                model: ProfileLibrary.entries.filter(entry => entry.error === "")

                delegate: MenuItem {
                    required property var modelData

                    choice: true
                    chosen: modelData.id === card.profileId
                    text: modelData.name
                    onTriggered: DeviceManager.useProfile(card.serial, modelData.id)
                }

                onObjectAdded: (index, object) => profileMenu.insertItem(index, object as Item)
                onObjectRemoved: (index, object) => profileMenu.removeItem(object as Item)
            }

            MenuItem {
                choice: true
                chosen: card.profileId === ""
                text: qsTr("No profile")
                onTriggered: DeviceManager.useProfile(card.serial, "")
            }
        }
    }

    Component {
        id: moreMenuComponent

        Menu {
            id: more

            objectName: "deviceMoreMenu"

            Instantiator {
                model: card.menuActions.length

                delegate: MenuItem {
                    id: actionItem

                    required property int index
                    readonly property var deviceAction: card.menuActions[actionItem.index] ?? null

                    objectName: "providedAction"
                    iconName: actionItem.deviceAction === null ? ""
                            : actionItem.deviceAction.job !== "" ? "play"
                            : actionItem.deviceAction.panel !== "" ? "panelb" : "zap"
                    text: actionItem.deviceAction?.title ?? ""
                    enabled: actionItem.deviceAction !== null
                             && !(actionItem.deviceAction.job !== "" && card.providedJob.running === true)
                    onTriggered: {
                        if (actionItem.deviceAction !== null)
                            DeviceManager.runDeviceAction(card.serial, actionItem.deviceAction.id)
                    }
                }

                onObjectAdded: (index, object) => more.insertItem(index, object as Item)
                onObjectRemoved: (index, object) => more.removeItem(object as Item)
            }

            MenuItem {
                objectName: "deviceVolume"
                visible: muteCommand.enabled
                iconName: card.muted ? "volx" : "vol"
                text: muteCommand.title
                onTriggered: muteCommand.trigger()
            }
            CommandMenuItem {
                objectName: "deviceConnectWithoutWindow"
                commandState: connectWithoutWindowCommand
            }
            CommandMenuItem {
                objectName: "deviceApps"
                commandState: appsCommand
            }
            CommandMenuItem {
                objectName: "deviceDesktop"
                commandState: desktopCommand
            }
            CommandMenuItem {
                objectName: "deviceFiles"
                commandState: filesCommand
            }
            CommandMenuItem {
                objectName: "deviceScreenshot"
                commandState: screenshotCommand
            }
            CommandMenuItem {
                objectName: "deviceScreenshotCopy"
                commandState: screenshotCopyCommand
            }
            MenuItem {
                objectName: "deviceCopySerial"
                visible: card.isPhone
                iconName: "copy"
                text: qsTr("Copy serial number")
                onTriggered: card.copySerial()
            }
            Menu {
                objectName: "deviceRebootMenu"
                title: qsTr("Restart the phone")
                iconName: "power"
                enabled: rebootCommand.enabled

                MenuItem {
                    objectName: "deviceReboot"
                    iconName: "power"
                    text: rebootCommand.title
                    onTriggered: rebootCommand.trigger()
                }
                MenuItem {
                    objectName: "deviceRebootRecovery"
                    iconName: "power"
                    text: rebootRecoveryCommand.title
                    onTriggered: rebootRecoveryCommand.trigger()
                }
                MenuItem {
                    objectName: "deviceRebootBootloader"
                    iconName: "power"
                    text: rebootBootloaderCommand.title
                    onTriggered: rebootBootloaderCommand.trigger()
                }
            }
            MenuSeparator {
                visible: (appsCommand.enabled || filesCommand.enabled || screenshotCommand.enabled
                          || rebootCommand.enabled)
                         && (screenCommand.enabled || followCommand.enabled || backCommand.enabled)
            }
            CommandMenuItem { commandState: screenCommand }
            CommandMenuItem { commandState: followCommand; choice: true }
            CommandMenuItem { commandState: portraitCommand; choice: true }
            CommandMenuItem { commandState: landscapeCommand; choice: true }
            MenuSeparator {
                visible: backCommand.enabled
            }
            CommandMenuItem { commandState: backCommand }
            CommandMenuItem { commandState: homeCommand }
            CommandMenuItem { commandState: appSwitchCommand }
            MenuSeparator {
                visible: diagnosticsCommand.enabled
            }
            CommandMenuItem { commandState: diagnosticsCommand; choice: true }
            MenuSeparator {
                visible: backCommand.enabled && endWirelessCommand.enabled
            }
            CommandMenuItem { commandState: endWirelessCommand }
            MenuSeparator {
                visible: backCommand.enabled && networkCommand.enabled
            }
            CommandMenuItem { commandState: networkCommand }
            MenuSeparator {
                visible: card.isCapture && (backCommand.enabled || diagnosticsCommand.enabled)
            }
            MenuItem {
                objectName: "assignCaptureCard"
                visible: card.assignment === "standalone" || card.assignment === "assigned"
                iconName: "link"
                text: qsTr("Assign to a phone…")
                onTriggered: card.captureAssignRequested()
            }
            MenuItem {
                objectName: "hideCaptureCard"
                visible: card.isCapture && card.capture.demo !== true
                iconName: "eyeoff"
                text: qsTr("This is not a capture card, hide it")
                onTriggered: DeviceManager.hideCaptureCard(card.serial)
            }
            MenuItem {
                objectName: "hideCaptureDevice"
                visible: card.isCapture && card.capture.demo !== true
                iconName: "eyeoff"
                text: qsTr("Don't show this device")
                onTriggered: DeviceManager.hideCaptureDevice(card.serial)
            }
            MenuItem {
                objectName: "captureGuide"
                visible: card.isCapture
                iconName: "help"
                text: qsTr("About capture cards")
                onTriggered: Commands.trigger("app.help", "capture-card")
            }
            MenuSeparator {
                visible: extensionItems.count > 0
            }

            UiCardMenuItems {
                id: extensionItems

                menu: more
                kind: "device"
                target: card.serial
                targetName: card.name
            }

            MenuSeparator {
                visible: disconnectCommand.enabled
            }
            CommandMenuItem {
                objectName: "deviceDisconnect"
                commandState: disconnectCommand
            }
        }
    }
}
