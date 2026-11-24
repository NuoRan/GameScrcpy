pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: tour

    property string tourKey: ""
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
    property var cornerItem: null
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
                                      || (tour.wholeApp !== true && tour.settings.toursRunning > 0))
    readonly property bool hostShown: tour.parent !== null && tour.parent.visible && tour.width > 0
                                      && tour.height > 0
    readonly property bool waitingForClick: tour.current !== null && tour.current.waitForClick === true
                                            && !tour.missing
    readonly property string art: tour.current !== null ? (tour.current.art ?? "") : ""
    readonly property string chapter: tour.current !== null ? (tour.current.chapter ?? "") : ""
    readonly property string tip: tour.current !== null ? (tour.current.tip ?? "") : ""
    readonly property string nextText: tour.current !== null ? (tour.current.next ?? "") : ""
    readonly property rect hole: {
        const item = tour.targetItem
        if (item === null)
            return Qt.rect(0, 0, 0, 0)
        const spot = item.parent !== null ? item.parent.mapToItem(tour, item.x, item.y) : item.mapToItem(tour, 0, 0)
        return Qt.rect(Math.round(spot.x), Math.round(spot.y), Math.round(item.width), Math.round(item.height))
    }
    readonly property real bubbleWidth: Math.max(Theme.space.x6l,
                                                 Math.min(Theme.size.tourCard, tour.width - 2 * Theme.space.lg))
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
            if (entry === null || entry === undefined || entry.finish === true)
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
        tour.holdCorner(true)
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

    function findCorner(root: Item): Item {
        if (root === null)
            return null
        if (root.objectName === "aiCorner" || root.objectName.endsWith("AiCorner"))
            return root
        const kids = root.children
        for (let index = 0; index < kids.length; ++index) {
            const found = tour.findCorner(kids[index])
            if (found !== null)
                return found
        }
        return null
    }

    function holdCorner(on: bool) {
        if (on) {
            const root = tour.Window.contentItem
            tour.cornerItem = root !== null ? tour.findCorner(root) : null
            if (tour.cornerItem !== null && tour.cornerItem.tours !== undefined)
                tour.cornerItem.tours += 1
            else
                tour.cornerItem = null
            return
        }
        if (tour.cornerItem !== null) {
            tour.cornerItem.tours = Math.max(0, tour.cornerItem.tours - 1)
            tour.cornerItem = null
        }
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
        tour.holdCorner(false)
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
        tour.holdCorner(false)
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
    onQuietChanged: if (!tour.quiet)
        tour.offer()
    onStepChanged: {
        if (tour.running && tour.step >= 0)
            tour.visit(tour.step)
        if (tour.running && tour.current !== null && tour.current.page !== undefined)
            tour.pageWanted(tour.current.page)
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
        if (tour.settings === null || tour.wholeApp !== true)
            return
        tour.settings.toursRunning = Math.max(0, tour.settings.toursRunning + (tour.running ? 1 : -1))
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
            duration: Theme.reducedMotion ? Theme.motion.fade : Theme.motion.medium
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: slider
            property: "y"
            from: Theme.reducedMotion ? 0 : Theme.space.sm
            to: 0
            duration: Theme.motion.medium
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.emphasized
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

    component Shade: Rectangle {
        color: Theme.colors.scrim

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            onWheel: wheel => wheel.accepted = true
            onClicked: tour.nudge()
        }

        Behavior on x {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on y {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on width {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on height {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
    }

    component StepDots: Row {
        id: stepDots

        spacing: Theme.space.xs

        Repeater {
            model: tour.stepCount

            Rectangle {
                required property int index

                width: index === tour.step ? Theme.size.tourDotActive : Theme.size.tourDot
                height: Theme.size.tourDot
                radius: height / 2
                color: index === tour.step ? Theme.colors.accent
                     : tour.visited[index] === true ? Theme.colors.textTertiary
                     : index < tour.step ? Theme.colors.accentLine
                                         : Theme.colors.strokeStrong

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

    Rectangle {
        id: glow

        property real breath: 0

        visible: !tour.missing && !Theme.reducedMotion
        x: ring.x - glow.breath * Theme.space.md
        y: ring.y - glow.breath * Theme.space.md
        width: ring.width + 2 * glow.breath * Theme.space.md
        height: ring.height + 2 * glow.breath * Theme.space.md
        radius: ring.radius + glow.breath * Theme.space.md
        color: "transparent"
        border.width: Theme.size.focusRing
        border.color: Theme.colors.accentEdge
        opacity: 1 - glow.breath

        SequentialAnimation on breath {
            running: tour.shown && !tour.missing && !Theme.reducedMotion
            loops: Animation.Infinite

            NumberAnimation {
                from: 0
                to: 1
                duration: Theme.motion.pulse
                easing.type: Easing.OutCubic
            }
            PauseAnimation {
                duration: Theme.motion.pulse / 2
            }
        }
    }

    Rectangle {
        id: ring

        visible: !tour.missing
        x: tour.hole.x - Theme.size.stroke
        y: tour.hole.y - Theme.size.stroke
        width: tour.hole.width + 2 * Theme.size.stroke
        height: tour.hole.height + 2 * Theme.size.stroke
        radius: Theme.radius.md
        color: "transparent"
        border.width: Theme.size.focusRing
        border.color: Theme.colors.accentEdge

        Behavior on x {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on y {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on width {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on height {
            enabled: !Theme.reducedMotion
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
    }

    Item {
        id: bubble

        objectName: "tourCard"
        x: tour.cardSpot.x
        y: tour.cardSpot.y
        width: tour.bubbleWidth
        height: content.implicitHeight + 2 * Theme.space.xl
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
                easing.bezierCurve: Theme.motion.emphasized
            }
        }
        Behavior on y {
            enabled: !Theme.reducedMotion && tour.placedOnce
            NumberAnimation {
                duration: Theme.motion.medium
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.emphasized
            }
        }

        PopupSurface {
            anchors.fill: parent
            radius: Theme.radius.lg
        }

        Rectangle {
            id: progress

            objectName: "progress"
            visible: tour.wholeApp && !tour.missing
            x: Theme.radius.lg
            y: 0
            width: Math.max(0, (bubble.width - 2 * Theme.radius.lg) * (tour.step + 1) / Math.max(1, tour.stepCount))
            height: Theme.size.tourProgress
            radius: height / 2
            color: Theme.colors.accent

            Behavior on width {
                enabled: !Theme.reducedMotion
                NumberAnimation {
                    duration: Theme.motion.slow
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.emphasized
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: wheel => wheel.accepted = true
        }

        Column {
            id: content

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.space.xl
            anchors.rightMargin: Theme.space.xl
            spacing: Theme.space.sm

            Item {
                id: artPanel

                objectName: "art"
                visible: tour.art !== ""
                width: parent.width
                height: visible ? Theme.size.tourArt : 0

                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: Theme.space.xs
                    radius: Theme.radius.md
                    color: Theme.colors.bgSunken
                    border.width: Theme.size.stroke
                    border.color: Theme.colors.strokeSubtle
                }

                TourArt {
                    anchors.fill: parent
                    anchors.margins: Theme.space.sm
                    anchors.topMargin: Theme.space.sm + Theme.space.xs
                    kind: tour.art
                }
            }

            Row {
                id: kicker

                objectName: "kicker"
                visible: tour.wholeApp && tour.chapter !== ""
                width: parent.width
                spacing: Theme.space.sm

                StatusPill {
                    id: chapterPill

                    objectName: "chapter"
                    anchors.verticalCenter: parent.verticalCenter
                    tone: "live"
                    text: tour.chapterSpot.size > 0
                          ? tour.chapter + " · " + tour.chapterSpot.at + "/" + tour.chapterSpot.size
                          : tour.chapter
                }

                StepDots {
                    id: chapterDots

                    objectName: "chapterDots"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: implicitWidth + chapterPill.width + kicker.spacing <= kicker.width
                }
            }

            Text {
                objectName: "counter"
                width: parent.width
                visible: !tour.wholeApp
                textFormat: Text.PlainText
                text: qsTr("Step %1 of %2").arg(tour.step + 1).arg(tour.stepCount)
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
                font.weight: Font.DemiBold
            }

            Text {
                id: title

                objectName: "title"
                width: parent.width
                visible: text !== ""
                textFormat: Text.PlainText
                text: tour.current !== null ? (tour.current.title ?? "") : ""
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.subtitle.size
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }

            Text {
                id: sentence

                objectName: "sentence"
                width: parent.width
                textFormat: Text.PlainText
                text: tour.current !== null ? (tour.current.text ?? "") : ""
                color: title.visible ? Theme.colors.textSecondary : Theme.colors.textPrimary
                font.pixelSize: Theme.type.body.size
                lineHeight: Theme.type.body.lineHeight
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.Wrap
            }

            Rectangle {
                objectName: "tip"
                visible: tour.tip !== ""
                width: parent.width
                height: visible ? tipRow.implicitHeight + 2 * Theme.space.sm : 0
                radius: Theme.radius.sm
                color: Theme.colors.bgOverlay
                border.width: Theme.size.stroke
                border.color: Theme.colors.strokeSubtle

                Row {
                    id: tipRow

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Theme.space.md
                    anchors.rightMargin: Theme.space.md
                    spacing: Theme.space.sm

                    Text {
                        id: tipLabel

                        anchors.top: parent.top
                        anchors.topMargin: Theme.space.xxs
                        textFormat: Text.PlainText
                        text: qsTr("Tip")
                        color: Theme.colors.accentText
                        font.pixelSize: Theme.type.micro.size
                        font.weight: Theme.type.micro.weight
                    }

                    Text {
                        width: tipRow.width - tipLabel.width - tipRow.spacing
                        textFormat: Text.PlainText
                        text: tour.tip
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                        wrapMode: Text.Wrap
                    }
                }
            }

            Flow {
                objectName: "keys"
                width: parent.width
                visible: tour.keys.length > 0
                spacing: Theme.space.xs

                Text {
                    height: Theme.size.keycap
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    text: qsTr("Shortcut")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                Repeater {
                    model: tour.keys

                    Keycap {
                        required property var modelData

                        text: String(modelData)
                    }
                }
            }

            Item {
                width: parent.width
                height: Math.max(dots.visible ? dots.height : 0, buttons.height)

                StepDots {
                    id: dots

                    objectName: "dots"
                    visible: !tour.wholeApp && (implicitWidth + buttons.implicitWidth + Theme.space.md <= parent.width)
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                }

                Row {
                    id: buttons

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.xs

                    Button {
                        objectName: "later"
                        visible: tour.wholeApp && tour.step === 0
                        small: true
                        tone: "ghost"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Later")
                        onClicked: tour.later()
                    }

                    Button {
                        objectName: "skip"
                        visible: !tour.wholeApp && !tour.last
                        small: true
                        tone: "ghost"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Skip")
                        onClicked: tour.skip()
                    }

                    Button {
                        objectName: "previous"
                        visible: tour.step > 0
                        small: true
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Back")
                        onClicked: tour.previous()
                    }

                    Button {
                        objectName: "contents"
                        visible: tour.wholeApp && tour.hasContents && tour.last
                        small: true
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Contents")
                        onClicked: tour.openContents()
                    }

                    Button {
                        objectName: "skipStep"
                        visible: tour.waitingForClick
                        small: true
                        tone: "ghost"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Skip this step")
                        onClicked: tour.forward()
                    }

                    Button {
                        objectName: "next"
                        small: true
                        tone: "primary"
                        focusPolicy: Qt.NoFocus
                        enabled: !tour.waitingForClick
                        text: tour.waitingForClick ? qsTr("Waiting for your click…")
                              : tour.nextText !== "" ? tour.nextText
                              : tour.last ? qsTr("Done")
                              : qsTr("Next")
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
            width: Math.min(tour.bubbleWidth + Theme.space.x6l, tour.width - 2 * Theme.space.lg)
            height: Math.min(sheetColumn.implicitHeight + 2 * Theme.space.xxl, sheet.room)

            PopupSurface {
                anchors.fill: parent
                radius: Theme.radius.xl
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onWheel: wheel => wheel.accepted = true
            }

            Column {
                id: sheetColumn

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: Theme.space.xxl
                anchors.rightMargin: Theme.space.xxl
                spacing: Theme.space.md

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("Tour contents")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.title.size
                    font.weight: Theme.type.title.weight
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("Pick a chapter to start it at its first step. Steps you have seen are filled in.")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                }

                Flickable {
                    id: chapterScroll

                    width: parent.width
                    height: Math.min(chapterGrid.implicitHeight,
                                     Math.max(Theme.size.control * 3,
                                              sheet.room - 2 * Theme.space.xxl - sheetColumn.spacing * 3
                                              - closeRow.height - 2 * Theme.type.label.lineHeight))
                    contentWidth: width
                    contentHeight: chapterGrid.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true

                    T.ScrollBar.vertical: ScrollBar {}

                    Grid {
                        id: chapterGrid

                        width: chapterScroll.width
                        columns: width >= Theme.size.tourCard + Theme.space.x4l ? 2 : 1
                        spacing: Theme.space.md

                        Repeater {
                            id: chapterList

                            model: tour.chapters

                            delegate: Rectangle {
                                id: chapterFace

                                required property var modelData
                                required property int index

                                width: (chapterGrid.width - (chapterGrid.columns - 1) * chapterGrid.spacing)
                                       / chapterGrid.columns
                                implicitHeight: chapterColumn.implicitHeight + 2 * Theme.space.md
                                radius: Theme.radius.md
                                color: chapterHover.hovered ? Theme.colors.stateHover : Theme.colors.bgOverlay
                                border.width: Theme.size.stroke
                                border.color: chapterHover.hovered ? Theme.colors.accentLine
                                                                   : Theme.colors.strokeSubtle

                                HoverHandler {
                                    id: chapterHover

                                    cursorShape: Qt.PointingHandCursor
                                }

                                TapHandler {
                                    gesturePolicy: TapHandler.ReleaseWithinBounds
                                    onTapped: tour.startFromChapter(chapterFace.index)
                                }

                                Column {
                                    id: chapterColumn

                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.leftMargin: Theme.space.md
                                    anchors.rightMargin: Theme.space.md
                                    spacing: Theme.space.xxs

                                    Row {
                                        width: parent.width
                                        spacing: Theme.space.sm

                                        Text {
                                            id: chapterName

                                            textFormat: Text.PlainText
                                            text: chapterFace.modelData.name
                                            color: Theme.colors.textPrimary
                                            font.pixelSize: Theme.type.label.size
                                            font.weight: Font.DemiBold
                                        }

                                        Text {
                                            anchors.baseline: chapterName.baseline
                                            textFormat: Text.PlainText
                                            text: qsTr("%n step(s)", "", chapterFace.modelData.count)
                                            color: Theme.colors.textTertiary
                                            font.pixelSize: Theme.type.caption.size
                                        }
                                    }

                                    Repeater {
                                        model: chapterFace.modelData.count

                                        Row {
                                            id: chapterStep

                                            required property int index

                                            width: chapterColumn.width
                                            spacing: Theme.space.xs + Theme.space.xxs

                                            Rectangle {
                                                anchors.verticalCenter: parent.verticalCenter
                                                width: Theme.size.tourDot
                                                height: width
                                                radius: width / 2
                                                color: tour.visited[chapterFace.modelData.first + chapterStep.index]
                                                       === true ? Theme.colors.success
                                                                : Theme.colors.strokeStrong
                                            }

                                            Text {
                                                width: parent.width - Theme.size.tourDot - parent.spacing
                                                textFormat: Text.PlainText
                                                text: tour.steps[chapterFace.modelData.first
                                                                 + chapterStep.index]?.title ?? ""
                                                color: Theme.colors.textSecondary
                                                font.pixelSize: Theme.type.caption.size
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Row {
                    id: closeRow

                    width: parent.width
                    spacing: Theme.space.sm

                    Item {
                        width: Math.max(0, parent.width - closeButton.width - startButton.width - 2 * parent.spacing)
                        height: Theme.size.control
                    }

                    Button {
                        id: closeButton

                        objectName: "contentsClose"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Close")
                        onClicked: tour.closeContents()
                    }

                    Button {
                        id: startButton

                        objectName: "contentsStart"
                        tone: "primary"
                        focusPolicy: Qt.NoFocus
                        text: qsTr("Start from the beginning")
                        onClicked: {
                            tour.closeContents()
                            tour.startAt(0)
                        }
                    }
                }
            }
        }
    }
}