pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

T.Popup {
    id: guide

    property int page: 0
    property string vendorId: "other"
    property int step: 0
    property bool playing: true
    property bool holdAfterWelcome: false
    property bool finished: false

    signal welcomeAccepted()

    readonly property var vendors: setup.vendors
    readonly property var vendor: setup.vendor
    readonly property var steps: setup.steps
    readonly property var current: guide.steps[Math.min(guide.step, guide.steps.length - 1)]
    readonly property var lead: DeviceManager.leadDevice
    readonly property string leadState: guide.lead.state ?? ""
    readonly property string leadName: guide.lead.name ?? ""
    readonly property bool waiting: guide.leadState === "" || guide.leadState === "offline"
    readonly property bool found: guide.leadState === "ready" || guide.leadState === "busy"
                                  || guide.leadState === "streaming"
    readonly property bool canMirror: guide.leadState === "ready"
                                      || (guide.leadState === "failed" && guide.lead.canConnect === true)

    readonly property string connectTitle: {
        switch (guide.leadState) {
        case "unauthorized":
            return qsTr("Allow this computer on the phone")
        case "ready":
            return qsTr("%1 is connected").arg(guide.leadName)
        case "busy":
            return qsTr("Connecting to %1").arg(guide.leadName)
        case "streaming":
            return qsTr("%1 is on screen").arg(guide.leadName)
        case "failed":
            return qsTr("Could not connect to %1").arg(guide.leadName)
        default:
            return qsTr("Connect your phone")
        }
    }

    readonly property string connectDetail: {
        switch (guide.leadState) {
        case "offline":
            return qsTr("%1 is plugged in but not answering. Unplug the cable and plug it in again.")
                       .arg(guide.leadName)
        case "unauthorized":
            return qsTr("Unlock the phone. When it asks “Allow USB debugging?”, tick “Always allow from this computer” and tap Allow.")
        case "ready":
        case "busy":
        case "streaming":
            return [guide.lead.connection ?? "", guide.lead.android ? qsTr("Android %1").arg(guide.lead.android) : ""]
                .filter(part => part !== "").join(" · ")
        case "failed":
            return qsTr("%1. %2").arg(guide.lead.problem ?? "").arg(guide.lead.action ?? "")
        default:
            return qsTr("Plug the phone into this computer with a USB cable. It shows up here by itself.")
        }
    }

    readonly property string primaryText: {
        if (guide.page === 0)
            return qsTr("Get started")
        if (guide.page === 1)
            return qsTr("Next")
        if (guide.canMirror)
            return guide.leadState === "failed" ? qsTr("Try again") : qsTr("Start mirroring")
        return qsTr("Done")
    }

    function text(entry: var): string {
        return setup.text(entry)
    }

    function choose(vendorId: string) {
        guide.vendorId = vendorId
        guide.step = 0
        guide.playing = true
    }

    function show(start: int, vendorId: string, stepScreen: string) {
        guide.finished = false
        guide.page = start
        const fromLead = guide.lead.vendor ?? ""
        guide.choose(vendorId !== "" ? vendorId : fromLead !== "" ? fromLead : guide.vendorId)
        const at = guide.steps.findIndex(entry => entry.screen === stepScreen)
        if (at >= 0) {
            guide.step = at
            guide.playing = false
        }
        guide.open()
    }

    function showSteps() {
        const parts = (guide.lead.guide ?? "").split("/")
        guide.show(1, parts[0] ?? "", parts[1] ?? "")
    }

    function advance() {
        if (guide.page === 0 && guide.holdAfterWelcome) {
            guide.welcomeAccepted()
            guide.finish()
            return
        }
        if (guide.page < 2) {
            guide.page += 1
            return
        }
        if (guide.canMirror) {
            const serial = guide.lead.serial ?? ""
            guide.finish()
            Commands.trigger("device.mirror", serial)
            return
        }
        guide.finish()
    }

    function finish() {
        guide.finished = true
        guide.close()
    }

    function connectWirelessly() {
        guide.close()
        Commands.trigger("wireless.pair")
    }

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.size.guideWidth, (guide.parent?.width ?? Theme.size.guideWidth) - 2 * Theme.space.x4)
    height: Math.min(Theme.size.guideHeight, (guide.parent?.height ?? Theme.size.guideHeight) - 2 * Theme.space.x4)
    modal: true
    focus: true
    padding: 0
    closePolicy: T.Popup.CloseOnEscape
    onOpened: guideNext.forceActiveFocus()
    onClosed: {
        if (guide.finished)
            AppSettings.markSetupGuideShown()
    }
    onVisibleChanged: {
        if (guide.visible)
            ModalStack.hold(guide)
        else
            ModalStack.release(guide)
    }

    Timer {
        interval: Theme.motion.guideStep
        repeat: true // source-rule-allow R9: the guide advances its pages while it plays
        running: guide.opened && guide.page === 1 && guide.playing && !Theme.reducedMotion && !stepsHover.hovered
        onTriggered: guide.step = (guide.step + 1) % guide.steps.length
    }

    SetupSteps {
        id: setup

        vendorId: guide.vendorId
    }

    component GuidePage: Item {
        id: section

        property bool shown: false

        opacity: section.shown ? 1 : 0
        visible: section.opacity > 0
        transform: Translate {
            y: section.shown ? 0 : Theme.space.sm

            Behavior on y {
                NumberAnimation {
                    duration: Theme.motion.snappy
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.standard
                }
            }
        }

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    component Feature: Row {
        id: feature

        property string iconName
        property string title
        property string detail

        spacing: Theme.space.md

        Tile {
            id: tile

            tone: "accent"
            iconName: feature.iconName
        }

        Column {
            anchors.verticalCenter: tile.verticalCenter
            width: feature.width - tile.width - feature.spacing

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: feature.title
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
                wrapMode: Text.Wrap
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: feature.detail
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
                wrapMode: Text.Wrap
            }
        }
    }

    component StepRow: T.AbstractButton {
        id: stepRow

        property int number: 1
        property string title
        property string detail
        property string note
        property bool current: false

        implicitHeight: stepContent.implicitHeight
        hoverEnabled: true
        Accessible.name: stepRow.title

        background: FocusRing {
            visible: stepRow.visualFocus
            baseRadius: Theme.radius.sm
        }

        contentItem: Item {
            id: stepContent

            implicitHeight: Math.max(badge.height, texts.implicitHeight)

            Rectangle {
                id: badge

                width: Theme.size.guideBadge
                height: width
                radius: width / 2
                color: stepRow.current ? Theme.colors.accent : Theme.colors.statePress

                Text {
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: stepRow.number.toString()
                    color: stepRow.current ? Theme.colors.textOnAccent : Theme.colors.textSecondary
                    font: Theme.type.badge.figures
                }
            }

            Column {
                id: texts

                anchors.left: badge.right
                anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                anchors.right: parent.right

                Text {
                    width: parent.width
                    height: Math.max(implicitHeight, Theme.size.guideBadge)
                    textFormat: Text.PlainText
                    text: stepRow.title
                    color: stepRow.current || stepRow.hovered ? Theme.colors.textPrimary : Theme.colors.textSecondary
                    font: Theme.type.label.font
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.Wrap
                }

                Text {
                    width: parent.width
                    visible: stepRow.current && text !== ""
                    topPadding: Theme.space.xxs
                    textFormat: Text.PlainText
                    text: stepRow.detail
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }

                Text {
                    width: parent.width
                    visible: stepRow.current && stepRow.note !== ""
                    topPadding: Theme.space.xxs
                    textFormat: Text.PlainText
                    text: stepRow.note
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }
            }
        }
    }

    background: GlassPanel {
        level: GlassPanel.Thick
        radius: Theme.radius.guide
    }

    T.Overlay.modal: Rectangle {
        color: Theme.colors.scrim

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motion.fast
            }
        }
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.dialogScale
                to: 1
                duration: Theme.motion.bouncy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.spring
            }
        }
    }

    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.exit
        }
    }

    contentItem: Item {
        id: frame

        focus: true
        clip: true
        Keys.onReturnPressed: guide.advance()
        Keys.onEnterPressed: guide.advance()

        Rectangle {
            id: art

            width: Theme.size.guideArt
            height: frame.height
            topLeftRadius: Theme.radius.guide
            bottomLeftRadius: Theme.radius.guide
            color: Theme.glass.well

            Loader {
                anchors.fill: parent
                active: guide.visible

                sourceComponent: Component {
                    Item {
                        anchors.fill: parent

                        GuideCable {
                            anchors.centerIn: parent
                            width: Theme.size.guideCableWidth
                            height: Theme.size.guideCableHeight
                            visible: guide.page !== 1
                            phase: guide.page === 0 ? "" : guide.found ? "ok" : "wait"
                        }

                        GuidePhone {
                            anchors.centerIn: parent
                            visible: guide.page === 1
                            screen: guide.current.screen
                            title: guide.current.phoneTitle
                            target: guide.current.target
                        }
                    }
                }
            }
        }

        Button {
            objectName: "guideSkip"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: Theme.space.md + Theme.space.xxs
            visible: guide.page < 2
            small: true
            tone: "ghost"
            text: qsTr("Skip")
            onClicked: guide.finish()
        }

        Item {
            id: column

            anchors.left: art.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: footer.top
            anchors.leftMargin: Theme.size.guidePad
            anchors.rightMargin: Theme.size.guidePad
            anchors.topMargin: Theme.size.guidePad
            anchors.bottomMargin: Theme.space.md

            GuidePage {
                anchors.fill: parent
                shown: guide.page === 0

                Column {
                    width: parent.width
                    spacing: Theme.space.md

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: qsTr("Welcome to GameScrcpy")
                        color: Theme.colors.textPrimary
                        font: Theme.type.display.font
                        wrapMode: Text.Wrap
                    }

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: qsTr("Mirror your phone to this computer and play with a keyboard, mouse and gamepad.")
                        color: Theme.colors.textSecondary
                        font: Theme.type.lead.font
                        lineHeight: Theme.type.lead.lineHeight
                        lineHeightMode: Text.FixedHeight
                        wrapMode: Text.Wrap
                    }

                    Column {
                        width: parent.width
                        topPadding: Theme.space.sm + Theme.space.xxs
                        spacing: Theme.space.md

                        Feature {
                            width: parent.width
                            iconName: "monplay"
                            title: qsTr("Low-latency mirroring")
                            detail: qsTr("Over a cable or wireless")
                        }

                        Feature {
                            width: parent.width
                            iconName: "keyboard"
                            title: qsTr("Key mapping")
                            detail: qsTr("Turns keys into touches")
                        }

                        Feature {
                            width: parent.width
                            iconName: "workflow"
                            title: qsTr("Logic and vision")
                            detail: qsTr("Write logic for a key")
                        }
                    }
                }
            }

            GuidePage {
                anchors.fill: parent
                shown: guide.page === 1

                Column {
                    width: parent.width
                    spacing: Theme.space.md

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: qsTr("Turn on USB debugging")
                        color: Theme.colors.textPrimary
                        font: Theme.type.title.font
                        wrapMode: Text.Wrap
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space.sm - Theme.space.xxs

                        Repeater {
                            model: guide.vendors

                            delegate: FilterChip {
                                required property var modelData

                                objectName: "guideVendor"
                                text: guide.text(modelData.name)
                                selected: modelData.id === guide.vendorId
                                onClicked: guide.choose(modelData.id)
                            }
                        }
                    }

                    Column {
                        id: stepList

                        width: parent.width
                        topPadding: Theme.space.sm - Theme.space.xxs
                        spacing: Theme.space.sm + Theme.space.xxs

                        HoverHandler {
                            id: stepsHover
                        }

                        Repeater {
                            model: guide.steps

                            delegate: StepRow {
                                required property var modelData
                                required property int index

                                objectName: "guideStep"
                                width: stepList.width
                                number: index + 1
                                title: modelData.title
                                detail: modelData.detail
                                note: modelData.note
                                current: index === guide.step
                                onClicked: {
                                    guide.step = index
                                    guide.playing = false
                                }
                            }
                        }
                    }
                }

                Text {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("Can't find it? Search the phone's Settings for “Developer”.")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }
            }

            GuidePage {
                anchors.fill: parent
                shown: guide.page === 2

                Column {
                    width: parent.width
                    spacing: Theme.space.md

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: guide.connectTitle
                        color: Theme.colors.textPrimary
                        font: Theme.type.title.font
                        wrapMode: Text.Wrap
                    }

                    Text {
                        width: parent.width
                        visible: text !== ""
                        textFormat: Text.PlainText
                        text: guide.connectDetail
                        color: Theme.colors.textSecondary
                        font: Theme.type.cap.font
                        wrapMode: Text.Wrap
                    }

                    Item {
                        objectName: "guidePhoneCard"
                        visible: guide.found
                        width: parent.width
                        height: Theme.size.tileLarge + 2 * Theme.space.md

                        GlassPanel {
                            anchors.fill: parent
                            level: GlassPanel.Card
                            radius: Theme.radius.lg
                        }

                        Tile {
                            id: phoneTile

                            x: Theme.space.md + Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            large: true
                            tone: "azure"
                            iconName: "phone"
                        }

                        Column {
                            anchors.left: phoneTile.right
                            anchors.leftMargin: Theme.space.md
                            anchors.verticalCenter: parent.verticalCenter

                            Text {
                                textFormat: Text.PlainText
                                text: guide.leadName
                                color: Theme.colors.textPrimary
                                font: Theme.type.label.font
                            }

                            Text {
                                textFormat: Text.PlainText
                                text: guide.leadState === "streaming" ? qsTr("Mirroring")
                                      : guide.leadState === "busy" ? qsTr("Connecting") : qsTr("Online")
                                color: Theme.colors.successText
                                font: Theme.type.cap.font
                            }
                        }
                    }

                    InlineAlert {
                        width: parent.width
                        visible: !DeviceManager.adbReady && DeviceManager.setupProblem !== ""
                        compact: true
                        tone: "warn"
                        title: DeviceManager.setupProblem
                        detail: DeviceManager.setupAction
                        technicalDetail: DeviceManager.setupDetail
                    }

                    Column {
                        id: tips

                        width: parent.width
                        visible: guide.waiting
                        spacing: Theme.space.xs

                        Repeater {
                            model: [qsTr("Use a cable that carries data; some cables only charge."),
                                    qsTr("If the phone asks what the USB connection is for, choose File transfer."),
                                    qsTr("Not set up on the phone yet? Go back for the steps.")]

                            delegate: Row {
                                id: tip

                                required property string modelData

                                width: tips.width
                                spacing: Theme.space.sm

                                Rectangle {
                                    y: (Theme.type.cap.lineHeight - height) / 2
                                    width: Theme.space.xs
                                    height: width
                                    radius: width / 2
                                    color: Theme.colors.textTertiary
                                }

                                Text {
                                    width: tip.width - Theme.space.xs - tip.spacing
                                    textFormat: Text.PlainText
                                    text: tip.modelData
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.font
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }

                    Row {
                        spacing: Theme.space.sm

                        Button {
                            visible: guide.leadState === "unauthorized"
                                     || (guide.leadState === "failed" && (guide.lead.guide ?? "") !== "")
                            small: true
                            iconName: "help"
                            text: qsTr("See the steps")
                            onClicked: guide.showSteps()
                        }

                        Button {
                            visible: !guide.found
                            small: true
                            tone: "ghost"
                            iconName: "wifi"
                            text: qsTr("Connect over WiFi instead")
                            onClicked: guide.connectWirelessly()
                        }
                    }
                }
            }
        }

        Item {
            id: footer

            anchors.left: column.left
            anchors.right: column.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.space.xxl
            height: Theme.size.button

            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm - Theme.space.xxs

                Repeater {
                    model: 3

                    delegate: Rectangle {
                        required property int index
                        readonly property bool lit: index === guide.page

                        objectName: "guideDot"

                        anchors.verticalCenter: parent.verticalCenter
                        width: lit ? Theme.size.tourDotActive : Theme.size.tourDot
                        height: Theme.size.tourDot
                        radius: height / 2
                        color: lit ? Theme.colors.accent : Theme.colors.strokeStrong

                        Behavior on width {
                            NumberAnimation {
                                duration: Theme.motion.base
                                easing.type: Easing.BezierSpline
                                easing.bezierCurve: Theme.motion.standard
                            }
                        }
                    }
                }
            }

            Row {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Button {
                    objectName: "guideBack"
                    visible: guide.page > 0
                    tone: "ghost"
                    text: guide.page === 2 && guide.found ? qsTr("Connect later") : qsTr("Back")
                    onClicked: {
                        if (guide.page === 2 && guide.found)
                            guide.close()
                        else
                            guide.page -= 1
                    }
                }

                Button {
                    objectName: "guideNext"
                    tone: "primary"
                    iconName: guide.page === 2 && guide.canMirror ? "play" : ""
                    text: guide.primaryText
                    onClicked: guide.advance()
                }
            }
        }
    }
}
