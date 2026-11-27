pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Item {
    id: tour

    property string tourKey: ""
    property string title: ""
    property var settings: null
    property var steps: []
    property bool startWhen: false
    property bool advance: false
    property int step: -1
    property bool running: false
    property bool pendingNext: false
    property bool offering: false
    property bool manualArrival: false
    property bool held: false
    property bool placedOnce: false
    property bool wholeApp: false
    property bool contentsOpen: false
    property var visited: ({})

    readonly property Item candidateItem: {
        if (!tour.running || tour.step < 0 || tour.step >= tour.stepCount)
            return null
        const entry = tour.steps[tour.step]
        if (entry === null || entry === undefined || entry.centered === true)
            return null
        const candidate = typeof entry.target === "function" ? entry.target() : entry.target
        return (candidate !== null && candidate !== undefined && typeof candidate === "object") ? candidate : null
    }
    readonly property Item targetItem: tour.candidateItem !== null && tour.shownIn(tour.candidateItem)
                                       ? tour.candidateItem : null
    readonly property var current: tour.running && tour.step >= 0 && tour.step < tour.stepCount
                                     ? tour.steps[tour.step] : null
    readonly property int stepCount: (tour.steps ?? []).length
    readonly property bool centered: tour.current !== null && tour.current.centered === true
    readonly property bool missing: tour.targetItem === null
    readonly property bool last: tour.step === tour.stepCount - 1
    readonly property var keys: {
        const value = tour.current !== null ? tour.current.keys : undefined
        if (value === undefined || value === null || value === "")
            return []
        return Array.isArray(value) ? value : [value]
    }
    readonly property bool shown: tour.running && tour.visible
    readonly property bool quiet: tour.settings !== null
                                  && (tour.settings.toursQuiet === true
                                      || (tour.wholeApp !== true && tour.settings.wholeTourRunning === true))
    readonly property bool hostShown: tour.parent !== null && tour.parent.visible && tour.width > 0
                                      && tour.height > 0
    readonly property bool waitingForClick: tour.current !== null && tour.current.waitForClick === true
                                            && !tour.missing
    readonly property string art: tour.current !== null ? (tour.current.art ?? "") : ""
    readonly property string chapter: tour.current !== null ? (tour.current.chapter ?? "") : ""
    readonly property string tip: tour.current !== null ? (tour.current.tip ?? "") : ""
    readonly property string nextText: tour.current !== null ? (tour.current.next ?? "") : ""
    readonly property string clickText: tour.current !== null ? (tour.current.clickHint ?? "") : ""
    readonly property rect hole: {
        const item = tour.targetItem
        if (item === null)
            return Qt.rect(0, 0, 0, 0)
        const spot = item.parent !== null ? item.parent.mapToItem(tour, item.x, item.y) : item.mapToItem(tour, 0, 0)
        let left = Math.max(0, spot.x)
        let top = Math.max(0, spot.y)
        let right = Math.min(tour.width, spot.x + item.width)
        let bottom = Math.min(tour.height, spot.y + item.height)
        for (let above = item.parent; above !== null; above = above.parent) {
            if (!above.clip)
                continue
            const box = above.mapToItem(tour, 0, 0)
            left = Math.max(left, box.x)
            top = Math.max(top, box.y)
            right = Math.min(right, box.x + above.width)
            bottom = Math.min(bottom, box.y + above.height)
        }
        return Qt.rect(Math.round(left), Math.round(top), Math.round(Math.max(0, right - left)),
                       Math.round(Math.max(0, bottom - top)))
    }
    readonly property real bubbleWidth: Math.min(Theme.size.tourCard, tour.width - 2 * Theme.space.lg)
    readonly property real cardHeight: bubble.height
    readonly property point cardSpot: {
        const margin = Theme.space.lg
        const gap = Theme.space.md
        const clampX = x => Math.max(margin, Math.min(x, tour.width - tour.bubbleWidth - margin))
        const clampY = y => Math.max(margin, Math.min(y, tour.height - tour.cardHeight - margin))
        if (tour.missing)
            return Qt.point(clampX((tour.width - tour.bubbleWidth) / 2), clampY((tour.height - tour.cardHeight) / 2))
        const spot = tour.hole
        const middleX = clampX(spot.x + spot.width / 2 - tour.bubbleWidth / 2)
        if (spot.y + spot.height + gap + tour.cardHeight + margin <= tour.height)
            return Qt.point(middleX, spot.y + spot.height + gap)
        if (spot.y - gap - tour.cardHeight >= margin)
            return Qt.point(middleX, spot.y - gap - tour.cardHeight)
        const middleY = clampY(spot.y + spot.height / 2 - tour.cardHeight / 2)
        if (spot.x + spot.width + gap + tour.bubbleWidth + margin <= tour.width)
            return Qt.point(spot.x + spot.width + gap, middleY)
        if (spot.x - gap - tour.bubbleWidth >= margin)
            return Qt.point(spot.x - gap - tour.bubbleWidth, middleY)
        return Qt.point(clampX(spot.x + spot.width - tour.bubbleWidth - gap),
                        clampY(spot.y + spot.height - tour.cardHeight - gap))
    }
    readonly property var chapters: {
        const list = []
        const entries = tour.steps ?? []
        for (let index = 0; index < entries.length; ++index) {
            const entry = entries[index]
            if (entry === null || entry === undefined)
                continue
            const name = entry.chapter ?? ""
            if (name === "")
                continue
            if (list.length > 0 && list[list.length - 1].name === name) {
                const last = list[list.length - 1]
                last.count = last.count + 1
            } else {
                list.push({ name: name, first: index, count: 1 })
            }
        }
        return list
    }
    readonly property var chapterSpot: {
        for (let index = 0; index < tour.chapters.length; ++index) {
            const entry = tour.chapters[index]
            if (tour.step >= entry.first && tour.step < entry.first + entry.count)
                return { at: tour.step - entry.first + 1, size: entry.count }
        }
        return { at: 0, size: 0 }
    }
    readonly property bool hasContents: tour.wholeApp && tour.chapters.length > 0
    readonly property string kickerText: tour.wholeApp && tour.chapter !== "" && tour.chapterSpot.size > 0
                                         ? qsTr("%1 · %2 / %3").arg(tour.chapter).arg(tour.chapterSpot.at).arg(tour.chapterSpot.size)
                                         : tour.title !== "" ? qsTr("%1 · %2 / %3").arg(tour.title).arg(tour.step + 1).arg(tour.stepCount)
                                         : qsTr("%1 / %2").arg(tour.step + 1).arg(tour.stepCount)

    signal started()
    signal ended(bool completed)
    signal pageWanted(int index)

    visible: tour.running && !tour.quiet
    z: 10000

    function seen(): bool {
        if (tour.tourKey === "")
            return false
        if (tour.settings === null)
            return false
        return tour.settings.tourSeen(tour.tourKey)
    }

    function wanted(): bool {
        return !tour.running && tour.startWhen && tour.steps.length > 0 && !tour.quiet && tour.hostShown
               && !tour.seen()
    }

    function offer() {
        if (tour.offering || !tour.wanted())
            return
        tour.offering = true
        Qt.callLater(tour.startOffered)
    }

    function startOffered() {
        if (!tour.offering)
            return
        tour.offering = false
        if (tour.wanted())
            tour.start()
    }

    function start() {
        if (tour.running || tour.steps.length === 0)
            return
        tour.running = true
        tour.pendingNext = false
        tour.manualArrival = false
        tour.held = false
        tour.placedOnce = false
        tour.contentsOpen = false
        tour.visited = ({})
        tour.started()
        tour.step = 0
        Qt.callLater(tour.settle)
    }

    function settle() {
        tour.placedOnce = tour.running
    }

    function settleHeld() {
        if (tour.held && !tour.advance)
            tour.held = false
    }

    function findItem(root: Item, name: string): Item {
        if (root === null)
            return null
        if (root.objectName === name)
            return root
        const kids = root.children
        for (let index = 0; index < kids.length; ++index) {
            const found = tour.findItem(kids[index], name)
            if (found !== null)
                return found
        }
        return null
    }

    function available(index: int): bool {
        const entry = tour.steps[index]
        if (entry === null || entry === undefined || entry.optional !== true)
            return true
        const candidate = typeof entry.target === "function" ? entry.target() : entry.target
        return candidate !== null && candidate !== undefined && typeof candidate === "object" && tour.shownIn(candidate)
    }

    function visit(index: int) {
        const marks = Object.assign({}, tour.visited)
        marks[index] = true
        tour.visited = marks
    }

    function next() {
        if (!tour.running)
            return
        let index = tour.step + 1
        while (index < tour.steps.length && !tour.available(index))
            ++index
        if (index >= tour.steps.length) {
            tour.stop(true)
            return
        }
        tour.step = index
    }

    function forward() {
        if (!tour.running)
            return
        tour.pendingNext = false
        tour.manualArrival = true
        tour.next()
        tour.manualArrival = false
    }

    function previous() {
        if (!tour.running || tour.step <= 0)
            return
        let index = tour.step - 1
        while (index > 0 && !tour.available(index))
            --index
        if (!tour.available(index))
            return
        tour.pendingNext = false
        tour.manualArrival = true
        tour.step = index
        tour.manualArrival = false
    }

    function startAt(index: int) {
        if (tour.steps.length === 0)
            return
        if (!tour.running) {
            const wanted = index
            tour.start()
            tour.step = Math.max(0, Math.min(wanted, tour.stepCount - 1))
            return
        }
        tour.step = Math.max(0, Math.min(index, tour.stepCount - 1))
    }

    function startFromChapter(index: int) {
        const entry = tour.chapters[index] ?? null
        if (entry === null)
            return
        tour.contentsOpen = false
        tour.startAt(entry.first)
    }

    function openContents() {
        if (!tour.running || !tour.hasContents)
            return
        tour.contentsOpen = true
    }

    function closeContents() {
        tour.contentsOpen = false
    }

    function nudge() {
        if (!tour.running || tour.contentsOpen)
            return
        nudgeAnimation.restart()
    }

    function later() {
        if (!tour.running)
            return
        if (tour.settings !== null && typeof tour.settings.postponeWelcomeTour === "function")
            tour.settings.postponeWelcomeTour()
        tour.cancel()
    }

    function skip() {
        tour.stop(false)
    }

    function restart() {
        if (tour.steps.length === 0)
            return
        tour.cancel()
        tour.offer()
    }

    function cancel() {
        if (!tour.running)
            return
        tour.running = false
        tour.pendingNext = false
        tour.held = false
        tour.contentsOpen = false
        tour.step = -1
        tour.ended(false)
    }

    function stop(completed: bool) {
        if (!tour.running)
            return
        tour.running = false
        tour.pendingNext = false
        tour.held = false
        tour.contentsOpen = false
        tour.step = -1
        if (tour.tourKey !== "" && tour.settings !== null)
            tour.settings.markTourSeen(tour.tourKey)
        tour.ended(completed)
    }

    function shownIn(item: Item): bool {
        if (item === null)
            return false
        let node = item
        while (node !== null && node !== undefined) {
            if (!node.visible || node.width <= 0 || node.height <= 0)
                return false
            node = node.parent
        }
        return true
    }

    function checkAdvance() {
        if (!tour.running || !tour.advance || tour.pendingNext)
            return
        tour.pendingNext = true
        Qt.callLater(tour.runPending)
    }

    function runPending() {
        if (!tour.pendingNext)
            return
        tour.pendingNext = false
        if (!tour.running)
            return
        if (tour.advance && !tour.held)
            tour.next()
    }

    Connections {
        target: tour.waitingForClick ? tour.targetItem : null
        ignoreUnknownSignals: true

        function onClicked() {
            tour.forward()
        }
    }

    onStartWhenChanged: tour.offer()
    Component.onDestruction: {
        if (tour.settings !== null && tour.settings.holdTour !== undefined)
            tour.settings.holdTour(tour, false, tour.wholeApp === true)
    }
    onQuietChanged: if (!tour.quiet)
        tour.offer()
    onStepChanged: {
        if (tour.running && tour.step >= 0)
            tour.visit(tour.step)
        const entry = tour.running && tour.step >= 0 && tour.step < (tour.steps ?? []).length
                      ? tour.steps[tour.step] : null
        if (entry !== null && entry !== undefined && entry.page !== undefined)
            tour.pageWanted(entry.page)
        tour.held = tour.manualArrival
        if (tour.held)
            Qt.callLater(tour.settleHeld)
        if (tour.running)
            cardIn.restart()
        if (!tour.held)
            tour.checkAdvance()
    }
    onAdvanceChanged: {
        if (!tour.advance) {
            tour.held = false
            return
        }
        if (!tour.held)
            tour.checkAdvance()
    }
    onHostShownChanged: {
        if (tour.hostShown)
            tour.offer()
        else
            tour.cancel()
    }
    onRunningChanged: {
        if (!tour.running)
            tour.contentsOpen = false
        if (tour.settings !== null && tour.settings.holdTour !== undefined)
            tour.settings.holdTour(tour, tour.running, tour.wholeApp === true)
    }
    Component.onCompleted: tour.offer()

    Shortcut {
        sequence: "Escape"
        enabled: tour.shown
        onActivated: {
            if (tour.contentsOpen)
                tour.closeContents()
            else
                tour.skip()
        }
    }

    Shortcut {
        sequence: "Right"
        enabled: tour.shown && !tour.contentsOpen && !tour.waitingForClick
        onActivated: tour.forward()
    }

    Shortcut {
        sequence: "Left"
        enabled: tour.shown && !tour.contentsOpen
        onActivated: tour.previous()
    }

    Shortcut {
        sequence: "T"
        enabled: tour.shown && tour.hasContents && !tour.contentsOpen
        onActivated: tour.openContents()
    }

    ParallelAnimation {
        id: cardIn

        NumberAnimation {
            target: bubble
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.reducedMotion ? Theme.motion.fadeIn : Theme.motion.snappy
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
        NumberAnimation {
            target: slider
            property: "y"
            from: Theme.reducedMotion ? 0 : Theme.space.sm
            to: 0
            duration: Theme.motion.snappy
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    SequentialAnimation {
        id: nudgeAnimation

        NumberAnimation {
            target: nudgeShift
            property: "x"
            to: -Theme.space.sm
            duration: Theme.motion.tourNudge / 4
        }
        NumberAnimation {
            target: nudgeShift
            property: "x"
            to: Theme.space.sm
            duration: Theme.motion.tourNudge / 2
        }
        NumberAnimation {
            target: nudgeShift
            property: "x"
            to: 0
            duration: Theme.motion.tourNudge / 4
        }
    }

    component Moving: Behavior {
        enabled: !Theme.reducedMotion

        NumberAnimation {
            duration: Theme.motion.medium
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    component Shade: Rectangle {
        color: Theme.dark ? Theme.glass.tourDim : Theme.glass.tourDimLight

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            onWheel: wheel => wheel.accepted = true
            onClicked: tour.nudge()
        }

        Moving on x {}
        Moving on y {}
        Moving on width {}
        Moving on height {}
    }

    component StepDots: Row {
        spacing: Theme.space.sm - Theme.space.xxs

        Repeater {
            model: tour.wholeApp && tour.chapterSpot.size > 0 ? tour.chapterSpot.size : tour.stepCount

            Rectangle {
                required property int index
                readonly property bool lit: tour.wholeApp && tour.chapterSpot.size > 0
                                            ? index === tour.chapterSpot.at - 1 : index === tour.step

                anchors.verticalCenter: parent.verticalCenter
                width: lit ? Theme.size.tourDotActive : Theme.size.tourDot
                height: Theme.size.tourDot
                radius: height / 2
                color: lit ? Theme.colors.accent : Theme.colors.strokeStrong

                Behavior on width {
                    enabled: !Theme.reducedMotion
                    NumberAnimation {
                        duration: Theme.motion.base
                    }
                }
            }
        }
    }

    Shade {
        id: shadeTop

        x: 0
        y: 0
        width: tour.width
        height: tour.hole.y
    }

    Shade {
        id: shadeBottom

        x: 0
        y: tour.hole.y + tour.hole.height
        width: tour.width
        height: Math.max(0, tour.height - tour.hole.y - tour.hole.height)
    }

    Shade {
        id: shadeLeft

        x: 0
        y: tour.hole.y
        width: tour.hole.x
        height: tour.hole.height
    }

    Shade {
        id: shadeRight

        x: tour.hole.x + tour.hole.width
        y: tour.hole.y
        width: Math.max(0, tour.width - tour.hole.x - tour.hole.width)
        height: tour.hole.height
    }

    Item {
        id: ring

        objectName: "tourSpot"
        visible: !tour.missing
        x: tour.hole.x
        y: tour.hole.y
        width: tour.hole.width
        height: tour.hole.height
        layer.enabled: !Theme.reducedTransparency
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowColor: Theme.glass.tourGlow
            shadowBlur: 1
            blurMax: Theme.size.tourGlow
            shadowHorizontalOffset: 0
            shadowVerticalOffset: 0
            autoPaddingEnabled: true
        }

        Moving on x {}
        Moving on y {}
        Moving on width {}
        Moving on height {}

        Rectangle {
            anchors.fill: parent
            anchors.margins: -Theme.size.focusRing
            radius: Theme.radius.lg
            color: "transparent"
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accent
        }
    }

    Item {
        id: bubble

        objectName: "tourCard"
        x: tour.cardSpot.x
        y: tour.cardSpot.y
        width: tour.bubbleWidth
        height: content.implicitHeight + 2 * Theme.space.md + Theme.space.xxs
        transform: [
            Translate {
                id: slider
            },
            Translate {
                id: nudgeShift
            }
        ]

        Accessible.role: Accessible.Dialog
        Accessible.name: title.text !== "" ? title.text : sentence.text

        Behavior on x {
            enabled: !Theme.reducedMotion && tour.placedOnce
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
        Behavior on y {
            enabled: !Theme.reducedMotion && tour.placedOnce
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Thick
            radius: Theme.radius.xl
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: wheel => wheel.accepted = true
        }

        Column {
            id: content

            x: Theme.space.lg
            y: Theme.space.md + Theme.space.xxs / 2
            width: parent.width - 2 * Theme.space.lg

            Item {
                id: artPanel

                objectName: "art"
                visible: tour.art !== ""
                width: parent.width
                height: visible ? Theme.size.tourArt + Theme.space.sm + Theme.space.xxs : 0

                Rectangle {
                    width: parent.width
                    height: Theme.size.tourArt
                    radius: Theme.radius.lg
                    color: Theme.glass.well

                    TourArt {
                        anchors.fill: parent
                        anchors.margins: Theme.space.sm
                        kind: tour.art
                    }
                }
            }

            Item {
                id: kicker

                objectName: "kicker"
                width: parent.width
                height: Theme.type.micro.lineHeight

                Text {
                    objectName: "chapter"
                    anchors.left: parent.left
                    anchors.right: contentsHint.visible ? contentsHint.left : parent.right
                    anchors.rightMargin: Theme.space.sm
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: tour.kickerText
                    elide: Text.ElideRight
                    color: Theme.colors.accentText
                    font: Theme.type.micro.figures
                }

                Row {
                    id: contentsHint

                    objectName: "contents"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: tour.hasContents
                    spacing: Theme.space.xs

                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Contents")
                    Accessible.onPressAction: tour.openContents()

                    Keycap {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "T"
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Contents")
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: tour.openContents()
                    }
                }
            }

            Text {
                id: title

                objectName: "title"
                width: parent.width
                visible: text !== ""
                topPadding: Theme.space.sm
                textFormat: Text.PlainText
                text: tour.current !== null ? (tour.current.title ?? "") : ""
                color: Theme.colors.textPrimary
                font: Theme.type.head.font
                wrapMode: Text.Wrap
            }

            Text {
                id: sentence

                objectName: "sentence"
                width: parent.width
                topPadding: Theme.space.xs
                textFormat: Text.PlainText
                text: tour.current !== null ? (tour.current.text ?? "") : ""
                color: Theme.colors.textSecondary
                font: Theme.type.cap.font
                lineHeight: Theme.size.helpStepLine
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.Wrap
            }

            Text {
                objectName: "tip"
                visible: tour.tip !== ""
                width: parent.width
                topPadding: Theme.space.sm - Theme.space.xxs
                textFormat: Text.PlainText
                text: tour.tip
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
                wrapMode: Text.Wrap
            }

            Flow {
                objectName: "keys"
                width: parent.width
                visible: tour.keys.length > 0
                topPadding: Theme.space.sm
                spacing: Theme.size.kbdGap

                Repeater {
                    model: tour.keys

                    Keycap {
                        required property var modelData

                        text: String(modelData)
                    }
                }
            }

            Row {
                objectName: "waiting"
                visible: tour.waitingForClick
                topPadding: Theme.space.sm + Theme.space.xxs
                spacing: Theme.space.sm - Theme.space.xxs

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "pointer"
                    color: Theme.colors.accentText
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: tour.clickText !== "" ? tour.clickText : qsTr("Click the highlighted part to go on")
                    color: Theme.colors.accentText
                    font: Theme.type.cap.font
                }
            }

            Item {
                width: parent.width
                height: Theme.space.md + Math.max(dots.height, buttons.height)

                StepDots {
                    id: dots

                    objectName: "dots"
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    height: buttons.height
                    visible: implicitWidth + buttons.implicitWidth + Theme.space.md <= parent.width
                }

                Row {
                    id: buttons

                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    spacing: Theme.space.xs

                    Button {
                        objectName: "previous"
                        visible: tour.step > 0
                        tiny: true
                        tone: "ghost"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Back")
                        onClicked: tour.previous()
                    }

                    Button {
                        objectName: "later"
                        visible: tour.wholeApp || !tour.last
                        tiny: true
                        tone: "ghost"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Later")
                        onClicked: tour.wholeApp ? tour.later() : tour.cancel()
                    }

                    Button {
                        objectName: "skipStep"
                        visible: tour.waitingForClick
                        tiny: true
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Skip this step")
                        onClicked: tour.forward()
                    }

                    Button {
                        objectName: "next"
                        visible: !tour.waitingForClick
                        tiny: true
                        tone: "primary"
                        focusPolicy: Qt.NoFocus
                        text: tour.nextText !== "" ? tour.nextText : tour.last ? qsTr("Done") : qsTr("Next")
                        onClicked: tour.forward()
                    }
                }
            }
        }
    }

    Item {
        id: contents

        objectName: "contentsSheet"
        anchors.fill: parent
        visible: tour.contentsOpen && tour.shown
        z: 1

        Rectangle {
            anchors.fill: parent
            color: Theme.colors.scrim

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onWheel: wheel => wheel.accepted = true
                onClicked: tour.closeContents()
            }
        }

        Item {
            id: sheet

            readonly property real room: tour.height - 2 * Theme.space.lg

            anchors.centerIn: parent
            width: Math.min(Theme.size.tourContents, tour.width - 2 * Theme.space.lg)
            height: Math.min(sheetColumn.implicitHeight, sheet.room)

            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Thick
                radius: Theme.radius.xxl
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onWheel: wheel => wheel.accepted = true
            }

            Column {
                id: sheetColumn

                width: parent.width

                Row {
                    x: Theme.size.dialogPadding
                    topPadding: Theme.size.dialogHeadTop
                    bottomPadding: Theme.size.dialogHeadBottom
                    spacing: Theme.space.md

                    Tile {
                        large: true
                        tone: "accent"
                        iconName: "play"
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Tours")
                        color: Theme.colors.textPrimary
                        font: Theme.type.dialogTitle.font
                    }
                }

                Flickable {
                    id: chapterScroll

                    x: Theme.size.dialogPadding
                    width: parent.width - 2 * x
                    height: Math.min(chapterList.implicitHeight + Theme.size.dialogBodyTop + Theme.size.dialogBodyBottom,
                                     Math.max(Theme.size.buttonSmall * 3,
                                              sheet.room - Theme.size.tileLarge - Theme.size.dialogHeadTop
                                              - Theme.size.dialogHeadBottom - closeRow.height))
                    contentWidth: width
                    contentHeight: chapterList.implicitHeight + Theme.size.dialogBodyTop + Theme.size.dialogBodyBottom
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true

                    T.ScrollBar.vertical: ScrollBar {}

                    Column {
                        id: chapterList

                        y: Theme.size.dialogBodyTop
                        width: chapterScroll.width
                        spacing: Theme.space.sm

                        Repeater {
                            model: tour.chapters

                            delegate: Item {
                                id: chapterFace

                                required property var modelData
                                required property int index
                                readonly property bool seen: {
                                    for (let step = 0; step < chapterFace.modelData.count; ++step) {
                                        if (tour.visited[chapterFace.modelData.first + step] !== true)
                                            return false
                                    }
                                    return true
                                }
                                readonly property bool here: tour.step >= chapterFace.modelData.first
                                                             && tour.step < chapterFace.modelData.first + chapterFace.modelData.count
                                readonly property string summary: {
                                    const names = []
                                    for (let step = 0; step < chapterFace.modelData.count; ++step)
                                        names.push(tour.steps[chapterFace.modelData.first + step]?.title ?? "")
                                    return names.filter(name => name !== "").join(qsTr(", ", "list separator"))
                                }

                                width: chapterList.width
                                height: Math.max(Theme.size.badgeLarge, chapterText.implicitHeight) + 2 * Theme.space.md

                                Shadows {
                                    anchors.fill: parent
                                    radius: Theme.radius.lg
                                    specs: Theme.glass.cardShadow
                                }

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.radius.lg
                                    color: Theme.glass.card
                                    border.width: chapterFace.here ? Theme.size.selectRing : 0
                                    border.color: Theme.colors.accent
                                }

                                Rectangle {
                                    id: chapterNumber

                                    x: Theme.space.md
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.badgeLarge
                                    height: width
                                    radius: width / 2
                                    color: chapterFace.seen ? Theme.colors.statePress : Theme.colors.accent

                                    Text {
                                        anchors.centerIn: parent
                                        textFormat: Text.PlainText
                                        text: chapterFace.index + 1
                                        color: chapterFace.seen ? Theme.colors.textSecondary : Theme.colors.textOnAccent
                                        font: Theme.type.badge.figures
                                    }
                                }

                                Column {
                                    id: chapterText

                                    anchors.left: chapterNumber.right
                                    anchors.leftMargin: Theme.space.md
                                    anchors.right: chapterStart.left
                                    anchors.rightMargin: Theme.space.md
                                    anchors.verticalCenter: parent.verticalCenter

                                    Text {
                                        width: parent.width
                                        textFormat: Text.PlainText
                                        text: chapterFace.modelData.name
                                        elide: Text.ElideRight
                                        color: Theme.colors.textPrimary
                                        font: Theme.type.label.font
                                    }

                                    Text {
                                        width: parent.width
                                        textFormat: Text.PlainText
                                        text: [chapterFace.summary, qsTr("%n step(s)", "", chapterFace.modelData.count),
                                               chapterFace.seen ? qsTr("Seen") : ""].filter(part => part !== "").join(" · ")
                                        elide: Text.ElideRight
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.font
                                    }
                                }

                                Button {
                                    id: chapterStart

                                    objectName: "contentsChapter"
                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space.md
                                    anchors.verticalCenter: parent.verticalCenter
                                    tiny: true
                                    focusPolicy: Qt.NoFocus
                                    text: qsTr("Start")
                                    onClicked: tour.startFromChapter(chapterFace.index)
                                }
                            }
                        }
                    }
                }

                Item {
                    id: closeRow

                    width: parent.width
                    height: Theme.size.buttonSmall + Theme.size.dialogFootTop + Theme.size.dialogFootBottom

                    Button {
                        objectName: "contentsStart"
                        x: Theme.size.dialogPadding
                        y: Theme.size.dialogFootTop
                        small: true
                        tone: "ghost"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Start from the beginning")
                        onClicked: {
                            tour.closeContents()
                            tour.startAt(0)
                        }
                    }

                    Button {
                        objectName: "contentsClose"
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.size.dialogPadding
                        y: Theme.size.dialogFootTop
                        small: true
                        tone: "primary"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Close")
                        onClicked: tour.closeContents()
                    }
                }
            }
        }
    }
}
