pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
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
    readonly property string shownSummary: [card.summary, card.watchText].filter(text => text !== "").join(" · ")

    signal captureSettingsRequested()
    signal captureAssignRequested()

    active: connected
    lifts: true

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

    component Figure: Row {
        id: figure

        required property string value
        required property string unit

        spacing: Theme.space.xs

        Text {
            id: number

            textFormat: Text.PlainText
            text: figure.value
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.label.size
            font.weight: Font.DemiBold
            font.features: ({ "tnum": 1 })
        }

        Text {
            anchors.baseline: number.baseline
            textFormat: Text.PlainText
            text: figure.unit
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.caption.size
        }
    }

    component Stat: Rectangle {
        id: stat

        required property string value
        required property string unit
        required property var trend
        required property color ink

        Layout.fillWidth: true
        Layout.preferredWidth: 0
        implicitHeight: statColumn.implicitHeight + 2 * Theme.space.sm
        radius: Theme.radius.md
        color: Theme.glass.well

        Column {
            id: statColumn

            x: Theme.space.sm + Theme.space.xxs
            y: Theme.space.sm
            width: stat.width - 2 * x
            spacing: Theme.space.xxs

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: stat.value
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.title.size
                font.weight: Theme.type.title.weight
                font.features: ({ "tnum": 1 })
                elide: Text.ElideRight
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: stat.unit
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
    readonly property string delayUnit: card.stats.latencyMs !== undefined ? qsTr("ms latency") : qsTr("ms to the picture")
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
        columns: 2
        columnSpacing: Theme.space.lg
        rowSpacing: Theme.space.xs

        Item {
            id: thumb

            Layout.row: 0
            Layout.column: 0
            Layout.rowSpan: card.featured ? 10 : 1
            Layout.alignment: Qt.AlignTop
            implicitWidth: card.isPhone ? (card.featured ? Theme.size.heroThumbWidth : Theme.size.tileThumbWidth)
                                        : (card.featured ? Theme.size.heroThumbWidth : Theme.size.tileLarge)
            implicitHeight: card.isPhone ? (card.featured ? Theme.size.heroThumbHeight : Theme.size.tileThumbHeight)
                                         : (card.featured ? Theme.size.heroThumbWidth : Theme.size.tileLarge)

            Rectangle {
                id: phoneFrame

                anchors.fill: parent
                visible: card.isPhone
                radius: card.featured ? Theme.radius.xl : Theme.radius.md
                color: Theme.glass.well
                border.width: Theme.size.stroke
                border.color: Theme.colors.strokeDefault

                Rectangle {
                    id: screen

                    anchors.fill: parent
                    anchors.margins: card.featured ? Theme.space.xs : Theme.space.xxs + Theme.size.stroke
                    radius: card.featured ? Theme.radius.lg : Theme.radius.sm
                    color: card.connected ? Theme.colors.accentSubtle : "transparent"

                    ThumbnailView {
                        anchors.fill: parent
                        visible: card.connected
                        radius: screen.radius
                        image: card.thumbnail
                    }
                }
            }

            Rectangle {
                id: box

                objectName: "deviceThumb"
                anchors.fill: parent
                visible: !card.isPhone
                radius: card.featured ? Theme.radius.lg : Theme.radius.md
                color: card.isProvided ? Theme.toneFill("amber") : Theme.glass.well

                Icon {
                    anchors.centerIn: parent
                    name: card.isProvided ? (card.provided.icon !== "" ? ExtensionPanels.iconOf(card.provided.icon) : "plug")
                          : "monitor-play"
                    customPath: card.isProvided ? card.provided.iconPath ?? "" : ""
                    size: card.featured ? Theme.size.iconHero : Theme.size.iconSmall
                    color: card.isProvided ? Theme.toneInk("amber") : Theme.colors.textSecondary
                }

                ThumbnailView {
                    anchors.fill: parent
                    visible: card.isCapture && card.connected
                    radius: box.radius
                    image: card.thumbnail
                }
            }

            Rectangle {
                visible: card.connected
                x: parent.width - width + Theme.space.xxs
                y: -Theme.space.xxs
                width: Theme.size.pillDot + Theme.space.xs
                height: width
                radius: width / 2
                color: Theme.colors.accent
            }

            Checkbox {
                id: pick

                objectName: "deviceSelect"
                x: -Theme.space.xs
                y: -Theme.space.xs
                visible: DeviceManager.batch.selecting || cardHover.hovered || pick.checked || pick.visualFocus
                checkState: DeviceManager.batch.selected.includes(card.serial) ? Qt.Checked : Qt.Unchecked
                Accessible.name: qsTr("Select %1").arg(card.name)
                onToggled: on => DeviceManager.batch.setSelected(card.serial, on)
            }
        }

        ColumnLayout {
            Layout.row: 0
            Layout.column: 1
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: Theme.space.xxs

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space.sm

                Text {
                    id: nameText

                    objectName: "deviceName"
                    Layout.fillWidth: true
                    Layout.maximumWidth: implicitWidth
                    textFormat: Text.PlainText
                    text: card.name
                    color: Theme.colors.textPrimary
                    font.pixelSize: card.featured ? Theme.type.title.size : Theme.type.heading.size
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

                StatusPill {
                    id: status

                    text: card.pill
                    tone: card.tone
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            RowLayout {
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
                    color: card.providedTrouble ? Theme.colors.warningText : Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                    elide: Text.ElideRight
                }
            }

            Row {
                objectName: "deviceQuickPages"
                Layout.leftMargin: -Theme.space.md
                visible: card.isPhone && (appsCommand.enabled || filesCommand.enabled)
                spacing: Theme.space.xs

                Button {
                    objectName: "deviceAppsQuick"
                    small: true
                    tone: "ghost"
                    iconName: appsCommand.icon
                    text: appsCommand.title
                    visible: appsCommand.enabled
                    onClicked: appsCommand.trigger()
                }

                Button {
                    objectName: "deviceFilesQuick"
                    small: true
                    tone: "ghost"
                    iconName: filesCommand.icon
                    text: filesCommand.title
                    visible: filesCommand.enabled
                    onClicked: filesCommand.trigger()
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

                Button {
                    objectName: "captureChoosePhone"
                    small: true
                    tone: "ghost"
                    iconName: "link"
                    text: qsTr("Choose phone…")
                    onClicked: card.captureAssignRequested()
                }
            }
        }

        SegmentedControl {
            id: linkChoice

            objectName: "linkChoice"
            Layout.row: 1
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.topMargin: Theme.space.xs
            visible: card.links.length > 1 && transportCommand.enabled
            model: card.links.map(link => ({ text: link.name, icon: link.wireless ? "wifi" : "plug" }))
            currentIndex: card.links.findIndex(link => link.chosen)
            onActivated: index => DeviceManager.chooseLink(card.links[index].serial)
        }

        Row {
            objectName: "deviceFigures"
            Layout.row: 2
            Layout.column: 0
            Layout.columnSpan: 2
            Layout.topMargin: Theme.space.sm
            visible: !card.featured && card.connected && card.stats.fps !== undefined
            spacing: Theme.space.lg + Theme.space.xxs

            Figure {
                value: Math.round(card.stats.fps ?? 0).toString()
                unit: qsTr("fps")
            }
            Figure {
                value: card.delayValue
                unit: card.delayUnit
            }
            Figure {
                value: (card.stats.megabits ?? 0).toFixed(1)
                unit: qsTr("Mbit/s")
            }
        }

        RowLayout {
            objectName: "deviceStats"
            Layout.row: 3
            Layout.column: 1
            Layout.fillWidth: true
            Layout.topMargin: Theme.space.md
            visible: card.featured && card.connected && card.stats.fps !== undefined
            spacing: Theme.space.sm

            Stat {
                value: card.delayValue
                unit: card.delayUnit
                trend: card.delayTrend
                ink: Theme.colors.successText
            }
            Stat {
                value: Math.round(card.stats.fps ?? 0).toString()
                unit: qsTr("fps")
                trend: card.fpsTrend
                ink: Theme.colors.infoText
            }
            Stat {
                value: (card.stats.megabits ?? 0).toFixed(1)
                unit: qsTr("Mbit/s")
                trend: card.bitrateTrend
                ink: Theme.colors.accentText
            }
        }

        RowLayout {
            objectName: "deviceProblem"
            Layout.row: 4
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.fillWidth: true
            Layout.topMargin: Theme.space.xs
            visible: card.problem !== ""
            spacing: Theme.space.xs

            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: card.problem
                color: card.failed ? Theme.colors.dangerText : Theme.colors.warningText
                font.pixelSize: Theme.type.body.size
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
            Layout.row: 5
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.fillWidth: true
            visible: card.action !== ""
            textFormat: Text.PlainText
            text: card.action
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.caption.size
            wrapMode: Text.Wrap
        }

        Flow {
            Layout.row: 6
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.fillWidth: true
            Layout.leftMargin: -Theme.space.md
            visible: card.tunnelOffer || card.guide !== "" || card.help !== ""
            spacing: Theme.space.xs

            Button {
                visible: card.tunnelOffer
                small: true
                tone: "ghost"
                iconName: "plug"
                text: qsTr("Use adb tunnel")
                onClicked: {
                    DeviceManager.setTransport(card.serial, 0)
                    DeviceManager.connectDevice(card.serial)
                }
            }

            Button {
                visible: card.guide !== ""
                small: true
                tone: "ghost"
                iconName: "circle-help"
                text: qsTr("View guide")
                onClicked: {
                    const parts = card.guide.split("/")
                    SetupGuide.open(1, parts[0], parts[1] ?? "")
                }
            }

            Button {
                objectName: "driverGuide"
                visible: card.help !== ""
                small: true
                tone: "ghost"
                iconName: "circle-help"
                text: qsTr("How to install the driver")
                onClicked: Commands.trigger("app.help", card.help)
            }
        }

        ConnectionStepper {
            Layout.row: 7
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.topMargin: Theme.space.sm
            visible: card.stage >= 0 && !card.isCapture && !card.isProvided
            current: card.stage
            failed: card.failed
        }

        Item {
            Layout.row: 8
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: Theme.space.sm
        }

        Flow {
            id: actions

            objectName: "deviceActions"
            Layout.row: 9
            Layout.column: card.featured ? 1 : 0
            Layout.columnSpan: card.featured ? 1 : 2
            Layout.fillWidth: true
            spacing: Theme.space.sm

            Button {
                objectName: card.isProvided ? "providedControl" : "deviceMirror"
                visible: mirrorCommand.enabled
                tone: "primary"
                iconName: card.isProvided ? "mouse-pointer-click" : mirrorCommand.icon
                text: card.failed ? qsTr("Try again")
                      : card.isProvided ? qsTr("Control") : mirrorCommand.title
                onClicked: mirrorCommand.trigger()
            }

            Button {
                visible: cancelCommand.enabled
                tone: "ghost"
                text: qsTr("Cancel")
                onClicked: cancelCommand.trigger()
            }

            Button {
                visible: showCommand.enabled
                iconName: showCommand.icon
                text: showCommand.title
                onClicked: showCommand.trigger()
            }

            Button {
                visible: disconnectCommand.enabled
                tone: "ghost"
                text: disconnectCommand.title
                onClicked: disconnectCommand.trigger()
            }

            Row {
                visible: muteCommand.enabled
                spacing: Theme.space.xxs

                Button {
                    anchors.verticalCenter: parent.verticalCenter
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

            SegmentedControl {
                id: transportChoice

                objectName: "deviceTransport"
                visible: transportCommand.enabled && card.isPhone
                model: [
                    { text: qsTr("adb tunnel"), icon: "plug" },
                    { text: qsTr("WiFi direct"), icon: "wifi" },
                    { text: qsTr("Auto") }
                ]
                currentIndex: card.transport
                onActivated: index => Commands.trigger(card.transports[index], card.serial)
            }

            Button {
                id: settingsButton

                objectName: card.isCapture ? "captureSettings" : card.isProvided ? "providedSettings" : "deviceSettings"
                visible: card.isProvided ? card.settingsAction !== null : !card.isPhone || settingsCommand.enabled
                tone: "ghost"
                iconName: card.isPhone ? settingsCommand.icon : "sliders-horizontal"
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

            Button {
                id: moreButton

                readonly property bool ownItems: appsCommand.enabled || desktopCommand.enabled
                                                 || filesCommand.enabled || screenCommand.enabled
                                                 || followCommand.enabled || backCommand.enabled
                                                 || endWirelessCommand.enabled || networkCommand.enabled
                                                 || screenshotCommand.enabled || rebootCommand.enabled
                                                 || connectWithoutWindowCommand.enabled
                                                 || card.isCapture || card.menuActions.length > 0

                objectName: "deviceMore"
                visible: moreButton.ownItems || extensionItems.count > 0
                tone: "ghost"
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
                        iconName: "eye"
                        text: qsTr("This is not a capture card, hide it")
                        onTriggered: DeviceManager.hideCaptureCard(card.serial)
                    }
                    MenuItem {
                        objectName: "hideCaptureDevice"
                        visible: card.isCapture && card.capture.demo !== true
                        iconName: "eye"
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
