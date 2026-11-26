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
    property bool featured: false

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
    readonly property var providedJob: card.isProvided ? card.provided.job ?? {} : {}
    readonly property bool providedTrouble: card.isProvided && (card.provided.state === "busy"
                                                                || card.provided.state === "problem"
                                                                || card.providedJob.failed === true)
    readonly property string assignment: card.isCapture ? (card.capture.assignment ?? "standalone") : ""
    readonly property var chosenLink: card.links.find(link => link.chosen) ?? null
    readonly property string linkText: card.chosenLink === null ? ""
                                       : card.chosenLink.wireless ? qsTr("Wireless debugging") : qsTr("USB")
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
        return [card.meta, card.pictureText].filter(text => text !== "").join(" · ")
    }
    readonly property string watchText: card.watchOnly ? qsTr("Watch only, no control") : ""
    readonly property int stageStep: card.connectionStage !== undefined && card.connectionStage !== null
                                     ? card.connectionStage.step ?? -1 : -1
    readonly property var fixList: card.fixes ?? []
    readonly property string lastText: card.lastConnection !== undefined && card.lastConnection !== null
                                       ? card.lastConnection.text ?? "" : ""
    readonly property bool offline: card.lastText !== "" && !card.connected && card.stageStep < 0 && card.stage < 0
                                    && !mirrorCommand.enabled
    readonly property string shownSummary: [card.summary, card.watchText, card.offline ? card.lastText : ""]
        .filter(text => text !== "").join(" · ")
    readonly property real stripHeight: Math.round(Math.min(card.width * 0.42, Theme.size.heroStrip))
    readonly property bool sideBySide: card.featured && card.width >= Theme.size.heroSideMin

    signal captureSettingsRequested()
    signal captureAssignRequested()
    signal syncRequested()

    active: DeviceManager.batch.selected.includes(card.serial)
    lifts: true
    padding: card.featured ? 0 : Theme.space.lg
    horizontalPadding: card.featured ? 0 : Theme.space.lg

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

    component Stat: Rectangle {
        id: stat

        required property string value
        required property string unit
        required property string label
        required property var trend
        required property color ink

        Layout.fillWidth: true
        Layout.preferredWidth: 0
        implicitHeight: statColumn.implicitHeight + Theme.space.sm + Theme.space.md
        radius: Theme.radius.md + Theme.space.xxs
        color: Theme.glass.well
        border.width: Theme.size.stroke
        border.color: Theme.glass.wellStroke

        Column {
            id: statColumn

            x: Theme.space.md
            y: Theme.space.sm + Theme.space.xxs
            width: stat.width - 2 * x
            spacing: Theme.space.xxs

            Row {
                width: parent.width
                spacing: Theme.space.xs

                Text {
                    id: statValue

                    textFormat: Text.PlainText
                    text: stat.value
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.stat.size
                    font.weight: Theme.type.stat.weight
                    font.features: ({ "tnum": 1 })
                }

                Text {
                    anchors.baseline: statValue.baseline
                    textFormat: Text.PlainText
                    text: stat.unit
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: stat.label
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
                elide: Text.ElideRight
            }

            Sparkline {
                width: parent.width
                values: stat.trend
                color: stat.ink
            }
        }
    }

    component Tool: Button {
        small: true
        tone: "ghost"
    }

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

    property var fpsTrend: []
    property var delayTrend: []
    property var bitrateTrend: []
    readonly property string delayValue: card.stats.latencyMs !== undefined
                                         ? Math.round(card.stats.latencyMs).toString()
                                         : card.stats.pictureMs !== undefined ? Math.round(card.stats.pictureMs).toString()
                                                                              : "–"
    readonly property string delayLabel: card.stats.latencyMs !== undefined ? qsTr("Latency") : qsTr("To the picture")
    readonly property string problemInfo: {
        const lines = card.unavailableFeatures.map(sentence => "• " + sentence)
        if (card.problemDetail !== "")
            lines.push(card.problemDetail)
        return lines.join("\n")
    }

    onStatsChanged: card.remember()
    onConnectedChanged: {
        if (card.connected)
            return
        card.fpsTrend = []
        card.delayTrend = []
        card.bitrateTrend = []
    }

    GridLayout {
        id: body

        width: card.availableWidth
        height: Math.max(implicitHeight, card.availableHeight)
        columns: card.sideBySide ? 2 : 1
        columnSpacing: 0
        rowSpacing: Theme.space.sm

        TextEdit {
            id: clipboard

            visible: false
            textFormat: TextEdit.PlainText
        }

        Item {
            id: strip

            objectName: "deviceThumb"
            Layout.fillWidth: !card.sideBySide
            Layout.fillHeight: card.sideBySide
            Layout.preferredWidth: card.sideBySide ? Theme.size.heroSideStrip : -1
            Layout.preferredHeight: card.sideBySide ? -1 : card.featured ? card.stripHeight : Theme.size.tileLarge
            Layout.minimumHeight: card.sideBySide ? Theme.size.heroStrip : 0
            Layout.bottomMargin: card.featured && !card.sideBySide ? Theme.space.xs : 0

            Rectangle {
                id: picture

                visible: card.featured
                anchors.fill: parent
                topLeftRadius: Theme.radius.lg
                topRightRadius: card.sideBySide ? 0 : Theme.radius.lg
                bottomLeftRadius: card.sideBySide ? Theme.radius.lg : 0
                color: Theme.colors.videoBackdrop
                clip: true

                ThumbnailView {
                    anchors.fill: parent
                    visible: card.connected
                    image: card.thumbnail
                }

                Icon {
                    anchors.centerIn: parent
                    visible: !card.connected
                    name: card.isCapture ? "monitor-play" : card.isProvided ? "plug" : "smartphone"
                    size: Theme.size.iconHero
                    color: Theme.colors.textTertiary
                }
            }

            Row {
                visible: card.featured
                x: Theme.space.md
                y: Theme.space.md
                spacing: Theme.space.xs + Theme.space.xxs

                OnPicturePill {
                    text: card.pill
                    tone: card.tone
                }

                OnPicturePill {
                    visible: card.linkText !== ""
                    iconName: card.chosenLink !== null && card.chosenLink.wireless ? "wifi" : "usb"
                    text: card.linkText
                }
            }

            RowLayout {
                visible: !card.featured
                anchors.fill: parent
                spacing: Theme.space.md

                Tile {
                    large: true
                    tone: card.isCapture ? "orange" : card.isProvided ? "amber" : ""
                    iconName: card.isProvided ? (card.provided.icon !== "" ? ExtensionPanels.iconOf(card.provided.icon) : "plug")
                              : card.isCapture ? "monitor-play" : "smartphone"
                    iconPath: card.isProvided ? card.provided.iconPath ?? "" : ""

                    ThumbnailView {
                        anchors.fill: parent
                        visible: card.connected && card.thumbnail !== null && card.thumbnail !== undefined
                        radius: parent.radius
                        image: card.thumbnail
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.xs

                    NameText {
                        Layout.fillWidth: true
                        Layout.maximumWidth: implicitWidth
                    }

                    Row {
                        spacing: Theme.space.xs + Theme.space.xxs

                        StatusPill {
                            text: card.pill
                            tone: card.tone
                        }

                        Chip {
                            visible: card.linkText !== "" || card.kindText !== ""
                            iconName: card.isPhone ? (card.chosenLink !== null && card.chosenLink.wireless ? "wifi" : "usb") : ""
                            text: card.isPhone ? card.linkText : card.kindText
                        }
                    }
                }
            }

            Checkbox {
                id: pick

                objectName: "deviceSelect"
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.rightMargin: card.featured ? Theme.space.md : 0
                anchors.topMargin: card.featured ? Theme.space.md : 0
                visible: DeviceManager.batch.selecting || cardHover.hovered || pick.checked || pick.visualFocus
                checkState: DeviceManager.batch.selected.includes(card.serial) ? Qt.Checked : Qt.Unchecked
                Accessible.name: qsTr("Select %1").arg(card.name)
                onToggled: on => DeviceManager.batch.setSelected(card.serial, on)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: card.featured ? Theme.space.lg : 0
            Layout.rightMargin: card.featured ? Theme.space.lg : 0
            Layout.topMargin: card.sideBySide ? Theme.space.lg : 0
            Layout.bottomMargin: card.featured ? Theme.space.md + Theme.space.xxs : 0
            spacing: Theme.space.sm

            RowLayout {
                visible: card.featured
                Layout.fillWidth: true
                spacing: Theme.space.md

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space.xxs

                    NameText {
                        Layout.fillWidth: true
                        Layout.maximumWidth: implicitWidth
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        textFormat: Text.PlainText
                        text: card.shownSummary
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                        elide: Text.ElideRight
                    }
                }
            }

            RowLayout {
                visible: !card.featured
                Layout.fillWidth: true
                spacing: Theme.space.xs

                Icon {
                    objectName: "deviceTransportIcon"
                    visible: card.isTransported
                    name: card.isTransported && card.transported.icon !== ""
                          ? ExtensionPanels.iconOf(card.transported.icon) : "puzzle"
                    customPath: card.isTransported ? card.transported.iconPath ?? "" : ""
                    size: Theme.size.iconSmall
                    color: Theme.colors.textTertiary
                }

                Text {
                    objectName: "deviceSummary"
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: card.shownSummary
                    color: card.providedTrouble ? Theme.colors.warningText : Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }

            RowLayout {
                objectName: "deviceStats"
                Layout.fillWidth: true
                visible: card.featured && card.connected && card.stats.fps !== undefined
                spacing: Theme.space.sm

                Stat {
                    value: card.delayValue
                    unit: qsTr("ms")
                    label: card.delayLabel
                    trend: card.delayTrend
                    ink: Theme.colors.accentText
                }
                Stat {
                    value: Math.round(card.stats.fps ?? 0).toString()
                    unit: qsTr("fps")
                    label: qsTr("Frame rate")
                    trend: card.fpsTrend
                    ink: Theme.colors.successText
                }
                Stat {
                    value: (card.stats.megabits ?? 0).toFixed(1)
                    unit: qsTr("Mb/s")
                    label: qsTr("Bitrate")
                    trend: card.bitrateTrend
                    ink: Theme.colors.infoText
                }
            }

            Row {
                objectName: "deviceFigures"
                visible: !card.featured && card.connected && card.stats.fps !== undefined
                spacing: Theme.space.md

                Repeater {
                    model: [
                        { value: Math.round(card.stats.fps ?? 0).toString(), unit: qsTr("fps") },
                        { value: card.delayValue, unit: qsTr("ms") },
                        { value: (card.stats.megabits ?? 0).toFixed(1), unit: qsTr("Mb/s") }
                    ]

                    delegate: Row {
                        id: figure

                        required property var modelData

                        spacing: Theme.space.xxs

                        Text {
                            id: figureValue

                            textFormat: Text.PlainText
                            text: figure.modelData.value
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.label.size
                            font.weight: Font.DemiBold
                            font.features: ({ "tnum": 1 })
                        }

                        Text {
                            anchors.baseline: figureValue.baseline
                            textFormat: Text.PlainText
                            text: figure.modelData.unit
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                        }
                    }
                }
            }

            RowLayout {
                objectName: "captureAsk"
                Layout.fillWidth: true
                visible: card.assignment === "ask"
                spacing: Theme.space.xs

                Text {
                    objectName: "captureAskText"
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: qsTr("Which phone is this the picture of?")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    elide: Text.ElideRight
                }

                Tool {
                    objectName: "captureChoosePhone"
                    iconName: "link"
                    text: qsTr("Choose phone…")
                    onClicked: card.captureAssignRequested()
                }
            }

            SegmentedControl {
                id: linkChoice

                objectName: "linkChoice"
                visible: card.links.length > 1 && transportCommand.enabled
                model: card.links.map(link => ({ text: link.name, icon: link.wireless ? "wifi" : "usb" }))
                currentIndex: card.links.findIndex(link => link.chosen)
                Accessible.name: qsTr("Link")
                onActivated: index => DeviceManager.chooseLink(card.links[index].serial)
            }

            SegmentedControl {
                id: transportChoice

                objectName: "deviceTransport"
                visible: transportCommand.enabled && card.isPhone
                model: [qsTr("adb tunnel"), qsTr("WiFi direct"), qsTr("Auto")]
                currentIndex: card.transport
                Accessible.name: qsTr("Connection")
                onActivated: index => {
                    if (card.connected)
                        DeviceManager.switchTransport(card.serial, index)
                    else
                        Commands.trigger(card.transports[index], card.serial)
                }
            }

            RowLayout {
                objectName: "deviceProblem"
                Layout.fillWidth: true
                visible: card.problem !== "" || card.unavailableFeatures.length > 0
                spacing: Theme.space.xs

                Text {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: card.problem !== "" ? card.problem
                                              : qsTr("%n feature(s) unavailable", "", card.unavailableFeatures.length)
                    color: card.problem === "" ? Theme.colors.textTertiary
                           : card.failed ? Theme.colors.dangerText : Theme.colors.warningText
                    font.pixelSize: Theme.type.caption.size
                    font.weight: Font.Medium
                    wrapMode: Text.Wrap
                }

                InfoButton {
                    objectName: "deviceProblemInfo"
                    Layout.alignment: Qt.AlignTop
                    visible: card.problemInfo !== ""
                    title: card.unavailableFeatures.length > 0 ? qsTr("Unavailable on this phone") : qsTr("Details")
                    info: card.problemInfo
                }
            }

            Text {
                Layout.fillWidth: true
                visible: card.action !== ""
                textFormat: Text.PlainText
                text: card.action
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
                wrapMode: Text.Wrap
            }

            ConnectionStepper {
                objectName: "deviceStages"
                Layout.fillWidth: true
                visible: (card.stageStep >= 0 || card.stage >= 0) && !card.isCapture && !card.isProvided
                         && !(card.connectionStage?.done ?? false)
                current: card.stageStep >= 0 ? card.stageStep : card.stage
                failed: card.stageStep >= 0 ? card.connectionStage.failed === true : card.failed

                Binding on steps {
                    when: card.stageStep >= 0 && (card.connectionStage.steps ?? []).length > 0
                    value: card.connectionStage.steps
                }
            }

            Flow {
                objectName: "deviceFixes"
                Layout.fillWidth: true
                visible: card.fixList.length > 0
                spacing: Theme.space.xs

                Repeater {
                    model: card.fixList

                    delegate: Button {
                        required property var modelData

                        objectName: "deviceFix"
                        small: true
                        tone: modelData.kind === 2 ? "ghost" : "secondary"
                        iconName: modelData.kind === 2 ? "circle-help" : "zap"
                        text: modelData.title
                        onClicked: DeviceManager.applyFix(card.serial, modelData.id)
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            RowLayout {
                id: actions

                objectName: "deviceActions"
                Layout.fillWidth: true
                Layout.leftMargin: card.featured ? -Theme.space.xs : 0
                spacing: Theme.space.xs

                Button {
                    objectName: card.isProvided ? "providedControl" : "deviceMirror"
                    visible: mirrorCommand.enabled
                    small: true
                    tone: "primary"
                    iconName: card.failed ? "refresh-cw" : card.isProvided ? "mouse-pointer-click" : "play"
                    text: card.failed ? qsTr("Try again")
                          : card.isProvided ? qsTr("Control") : mirrorCommand.title
                    onClicked: mirrorCommand.trigger()
                }

                Button {
                    objectName: "deviceReconnect"
                    visible: card.offline
                    small: true
                    tone: "primary"
                    iconName: "refresh-cw"
                    text: qsTr("Reconnect")
                    onClicked: DeviceManager.reconnectDevice(card.serial)
                }

                Button {
                    visible: cancelCommand.enabled
                    small: true
                    tone: "ghost"
                    text: qsTr("Cancel")
                    onClicked: cancelCommand.trigger()
                }

                Button {
                    objectName: "deviceShowWindow"
                    visible: showCommand.enabled
                    small: true
                    tone: "primary"
                    iconName: showCommand.icon
                    text: showCommand.title
                    onClicked: showCommand.trigger()
                }

                Tool {
                    visible: card.tunnelOffer
                    iconName: "plug"
                    text: qsTr("Use adb tunnel")
                    onClicked: {
                        DeviceManager.setTransport(card.serial, 0)
                        DeviceManager.connectDevice(card.serial)
                    }
                }

                Tool {
                    visible: card.guide !== ""
                    iconName: "image"
                    text: qsTr("View guide")
                    onClicked: {
                        const parts = card.guide.split("/")
                        SetupGuide.open(1, parts[0], parts[1] ?? "")
                    }
                }

                Tool {
                    objectName: "driverGuide"
                    visible: card.help !== ""
                    iconName: "circle-help"
                    text: qsTr("How to install the driver")
                    onClicked: Commands.trigger("app.help", card.help)
                }

                Tool {
                    objectName: "deviceAppsQuick"
                    visible: appsCommand.enabled
                    iconName: "apps"
                    text: card.featured ? appsCommand.title : ""
                    toolTip: card.featured ? "" : appsCommand.title
                    onClicked: appsCommand.trigger()
                }

                Tool {
                    objectName: "deviceFilesQuick"
                    visible: filesCommand.enabled
                    iconName: "folder"
                    text: card.featured ? filesCommand.title : ""
                    toolTip: card.featured ? "" : filesCommand.title
                    onClicked: filesCommand.trigger()
                }

                Tool {
                    objectName: "deviceSync"
                    visible: card.isPhone && card.connected && !card.watchOnly
                    iconName: "sync"
                    text: card.featured ? qsTr("Sync") : ""
                    toolTip: card.featured ? "" : qsTr("Sync")
                    onClicked: card.syncRequested()
                }

                Item {
                    Layout.fillWidth: true
                }

                Tool {
                    id: volumeButton

                    objectName: "deviceVolume"
                    visible: muteCommand.enabled
                    iconName: card.muted ? "volume-x" : "volume-2"
                    toolTip: qsTr("Volume")
                    onClicked: volumePopup.open()

                    T.Popup {
                        id: volumePopup

                        y: -height - Theme.space.xs
                        x: (volumeButton.width - width) / 2
                        padding: Theme.space.sm
                        background: PopupSurface {
                            radius: Theme.radius.lg
                        }
                        contentItem: Row {
                            spacing: Theme.space.xs

                            Button {
                                anchors.verticalCenter: parent.verticalCenter
                                small: true
                                tone: "ghost"
                                iconName: muteCommand.icon
                                toolTip: muteCommand.title
                                onClicked: muteCommand.trigger()
                            }

                            Slider {
                                anchors.verticalCenter: parent.verticalCenter
                                implicitWidth: Theme.size.sliderCompact + valueWidth
                                enabled: !card.muted
                                from: 0
                                to: 1
                                value: card.volume
                                valueText: card.muted ? qsTr("Muted") : Math.round(shownValue * 100) + "%"
                                onMoved: value => DeviceManager.setVolume(card.serial, value)
                            }
                        }
                    }
                }

                Tool {
                    id: settingsButton

                    objectName: card.isCapture ? "captureSettings" : card.isProvided ? "providedSettings" : "deviceSettings"
                    visible: card.isProvided ? card.settingsAction !== null : !card.isPhone || settingsCommand.enabled
                    iconName: "settings-2"
                    toolTip: card.isPhone ? settingsCommand.title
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

                    readonly property bool ownItems: appsCommand.enabled || desktopCommand.enabled
                                                     || filesCommand.enabled || screenCommand.enabled
                                                     || followCommand.enabled || backCommand.enabled
                                                     || endWirelessCommand.enabled || networkCommand.enabled
                                                     || screenshotCommand.enabled || rebootCommand.enabled
                                                     || connectWithoutWindowCommand.enabled
                                                     || disconnectCommand.enabled
                                                     || card.isCapture || card.menuActions.length > 0

                    objectName: "deviceMore"
                    visible: moreButton.ownItems || extensionItems.count > 0
                    iconName: "ellipsis"
                    toolTip: qsTr("More")
                    onClicked: more.open()

                    Menu {
                        id: more

                        objectName: "deviceMoreMenu"
                        x: moreButton.width - width
                        y: moreButton.height + Theme.space.xs

                        Instantiator {
                            model: card.menuActions.length

                            delegate: MenuItem {
                                id: actionItem

                                required property int index
                                readonly property var deviceAction: card.menuActions[actionItem.index] ?? null

                                objectName: "providedAction"
                                iconName: actionItem.deviceAction === null ? ""
                                        : actionItem.deviceAction.job !== "" ? "play"
                                        : actionItem.deviceAction.panel !== "" ? "panel-top" : "zap"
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
                            onTriggered: {
                                clipboard.text = card.serial
                                clipboard.selectAll()
                                clipboard.copy()
                                clipboard.deselect()
                            }
                        }
                        Menu {
                            objectName: "deviceRebootMenu"
                            title: qsTr("Restart the phone")
                            enabled: rebootCommand.enabled

                            MenuItem {
                                objectName: "deviceReboot"
                                iconName: rebootCommand.icon
                                text: rebootCommand.title
                                onTriggered: rebootCommand.trigger()
                            }
                            MenuItem {
                                objectName: "deviceRebootRecovery"
                                iconName: rebootCommand.icon
                                text: rebootRecoveryCommand.title
                                onTriggered: rebootRecoveryCommand.trigger()
                            }
                            MenuItem {
                                objectName: "deviceRebootBootloader"
                                iconName: rebootCommand.icon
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
                            visible: disconnectCommand.enabled
                        }
                        CommandMenuItem {
                            objectName: "deviceDisconnect"
                            commandState: disconnectCommand
                        }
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
                            iconName: "eye-off"
                            text: qsTr("This is not a capture card, hide it")
                            onTriggered: DeviceManager.hideCaptureCard(card.serial)
                        }
                        MenuItem {
                            objectName: "hideCaptureDevice"
                            visible: card.isCapture && card.capture.demo !== true
                            iconName: "eye-off"
                            text: qsTr("Don't show this device")
                            onTriggered: DeviceManager.hideCaptureDevice(card.serial)
                        }
                        MenuItem {
                            objectName: "captureGuide"
                            visible: card.isCapture
                            iconName: "circle-help"
                            text: qsTr("About capture cards")
                            onTriggered: Commands.trigger("app.help", "capture-card")
                        }
                        MenuSeparator {
                            visible: extensionItems.count > 0 && moreButton.ownItems
                        }

                        UiCardMenuItems {
                            id: extensionItems

                            menu: more
                            kind: "device"
                            target: card.serial
                            targetName: card.name
                        }
                    }
                }
            }
        }
    }

    component NameText: Text {
        id: nameText

        objectName: "deviceName"
        textFormat: Text.PlainText
        text: card.name
        color: Theme.colors.textPrimary
        font.pixelSize: Theme.type.heading.size
        font.weight: Font.DemiBold
        elide: Text.ElideRight

        HoverHandler {
            id: nameHover
        }

        Tooltip {
            text: card.name
            wanted: nameText.truncated && nameHover.hovered
        }
    }

    component Chip: Rectangle {
        id: chip

        property string iconName
        property string text

        implicitWidth: chipRow.implicitWidth + 2 * Theme.space.sm
        implicitHeight: Theme.size.pill
        radius: height / 2
        color: Theme.glass.chip

        Row {
            id: chipRow

            anchors.centerIn: parent
            spacing: Theme.space.xs

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: chip.iconName !== ""
                name: chip.iconName
                size: Theme.size.iconTiny
                color: Theme.colors.textSecondary
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: chip.text
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.micro.size
                font.weight: Font.Medium
            }
        }
    }

    component OnPicturePill: Rectangle {
        id: onPicture

        property string iconName
        property string text
        property string tone: "idle"

        implicitWidth: pictureRow.implicitWidth + 2 * Theme.space.sm
        implicitHeight: Theme.size.pill
        radius: height / 2
        color: Theme.glass.onPicture
        border.width: Theme.size.stroke
        border.color: Theme.glass.onPictureEdge

        Row {
            id: pictureRow

            anchors.centerIn: parent
            spacing: Theme.space.xs + Theme.space.xxs

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: onPicture.iconName === "" && onPicture.tone !== "idle"
                width: Theme.size.pillDot
                height: width
                radius: width / 2
                color: onPicture.tone === "live" ? Theme.colors.accent
                       : onPicture.tone === "ok" ? Theme.colors.success
                       : onPicture.tone === "warn" ? Theme.colors.warning : Theme.colors.danger
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: onPicture.iconName !== ""
                name: onPicture.iconName
                size: Theme.size.iconTiny
                color: Theme.glass.onPictureText
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: onPicture.text
                color: Theme.glass.onPictureText
                font.pixelSize: Theme.type.micro.size
                font.weight: Font.Medium
            }
        }
    }
}
