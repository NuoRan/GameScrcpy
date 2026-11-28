pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: page

    property string chosen
    property real bubbleClear: 0
    property double now: Date.now()
    property double dayStart: page.midnight(Date.now())
    readonly property var tasks: TaskLibrary.tasks
    readonly property var runs: DeviceManager.taskRuns
    readonly property var history: DeviceManager.taskHistory
    readonly property var mirrors: DeviceManager.mirrors
    readonly property var current: tasks.find(task => task.id === chosen) ?? (tasks.length > 0 ? tasks[0] : null)
    readonly property int panelWidth: Theme.size.taskDetail
    readonly property var dayNames: [qsTr("Mon"), qsTr("Tue"), qsTr("Wed"), qsTr("Thu"), qsTr("Fri"), qsTr("Sat"),
                                     qsTr("Sun")]
    property var runIds: ({})
    readonly property bool historyWithRuns: page.history.some(entry => page.runRecordOf(entry) !== "")
    readonly property real historyTrailing: page.historyWithRuns ? Theme.size.buttonTiny + Theme.space.sm : 0

    signal notify(string message, string tone)

    function runsOf(id: string): var {
        return page.runs.filter(run => run.task === id)
    }

    function midnight(ms: double): double {
        const at = new Date(ms)
        at.setHours(0, 0, 0, 0)
        return at.getTime()
    }

    function nextMidnight(ms: double): double {
        const at = new Date(page.midnight(ms))
        at.setDate(at.getDate() + 1)
        return at.getTime()
    }

    function settleDay() {
        const now = Date.now()
        page.dayStart = page.midnight(now)
        dayTimer.interval = Math.max(1, page.nextMidnight(now) - now)
        if (page.visible)
            dayTimer.restart()
        else
            dayTimer.stop()
    }

    function elapsed(startedMs: double): string {
        return page.clock(page.now - startedMs)
    }

    function clock(ms: double): string {
        const seconds = Math.max(0, Math.floor(ms / 1000))
        const hours = Math.floor(seconds / 3600)
        const minutes = Math.floor(seconds / 60) % 60
        const rest = String(seconds % 60).padStart(2, "0")
        return hours > 0 ? hours + ":" + String(minutes).padStart(2, "0") + ":" + rest
                         : String(minutes).padStart(2, "0") + ":" + rest
    }

    function scheduleText(task: var): string {
        if (task.schedule === "daily")
            return qsTr("Every day %1").arg(task.time)
        if (task.schedule === "weekly") {
            const days = (task.days ?? []).map(day => page.dayNames[day - 1] ?? "")
            return days.length === 7 ? qsTr("Every day %1").arg(task.time)
                                     : qsTr("%1 %2").arg(days.join(qsTr(", "))).arg(task.time)
        }
        if (task.schedule === "once")
            return qsTr("Once at %1").arg(task.time)
        return qsTr("By hand")
    }

    function runPhones(task: var): var {
        return TaskLibrary.phonesToRun(task.phones, page.mirrors.map(mirror => mirror.serial))
    }

    function start(task: var) {
        page.chosen = task.id
        const phones = page.runPhones(task)
        if (phones.length === 0) {
            page.notify(page.mirrors.length === 0 ? qsTr("Mirror a phone first, then start the task on it")
                                                  : qsTr("Tick the phones to run %1 on").arg(task.name), "warn")
            return
        }
        for (const serial of phones) {
            const problem = DeviceManager.startTask(task.id, serial)
            if (problem !== "")
                page.notify(problem, "warn")
        }
    }

    function create(kind: string) {
        const id = TaskLibrary.add("", kind)
        if (id === "") {
            page.notify(qsTr("The task could not be created"), "bad")
            return
        }
        page.chosen = id
    }

    function showRuns(task: var) {
        page.chosen = task.id
        runsDialog.show(task.id, task.name)
    }

    function openMenu(task: var, source: Item, at: point) {
        page.chosen = task.id
        cardMenu.task = task
        const spot = source.mapToItem(page, at.x, at.y)
        cardMenu.popup(page, spot.x, spot.y)
    }

    function startExample(previewFirst: bool) {
        exampleDialog.start()
        if (previewFirst && exampleDialog.examples.length > 0)
            exampleDialog.preview(exampleDialog.examples[0])
    }

    function resultText(entry: var): string {
        switch (entry.result) {
        case "done":
            return qsTr("Done")
        case "failed":
            return entry.message !== "" ? qsTr("Failed: %1").arg(entry.message) : qsTr("Failed")
        case "stopped":
            return qsTr("Stopped")
        case "disconnected":
            return qsTr("The phone disconnected")
        case "offline":
            return qsTr("Skipped: not mirroring")
        case "missed":
            return qsTr("Missed while the computer was asleep")
        case "unreachable":
            return entry.message !== "" ? qsTr("Could not connect: %1").arg(entry.message) : qsTr("Could not connect")
        }
        return entry.result
    }

    function warns(entry: var): bool {
        return ["failed", "offline", "missed", "unreachable"].includes(entry.result)
    }

    function whenText(ms: double): string {
        const when = new Date(ms)
        const today = new Date(page.dayStart)
        const yesterday = new Date(today.getFullYear(), today.getMonth(), today.getDate() - 1)
        const time = String(when.getHours()).padStart(2, "0") + ":" + String(when.getMinutes()).padStart(2, "0")
        if (when.toDateString() === today.toDateString())
            return qsTr("Today %1").arg(time)
        if (when.toDateString() === yesterday.toDateString())
            return qsTr("Yesterday %1").arg(time)
        return String(when.getMonth() + 1).padStart(2, "0") + "-" + String(when.getDate()).padStart(2, "0") + " " + time
    }

    function runRecordOf(entry: var): string {
        const record = entry.record ?? ""
        return record !== "" && page.runIds[record] === true ? record : ""
    }

    function refreshRunIds() {
        const known = {}
        for (const entry of page.history) {
            const record = entry.record ?? ""
            if (record !== "" && TaskRecords.summaryOf(record).runId !== undefined)
                known[record] = true
        }
        page.runIds = known
    }

    function resultTone(entry: var): string {
        switch (entry.result) {
        case "failed":
            return "bad"
        case "done":
            return "ok"
        case "running":
            return "live"
        }
        return page.warns(entry) ? "warn" : "off"
    }

    function resultWord(entry: var): string {
        switch (entry.result) {
        case "failed":
            return qsTr("Failed")
        case "stopped":
            return qsTr("Stopped")
        case "disconnected":
            return qsTr("The phone disconnected")
        case "offline":
            return qsTr("Skipped: not mirroring")
        case "missed":
            return qsTr("Missed while the computer was asleep")
        case "unreachable":
            return qsTr("Could not connect")
        case "running":
            return qsTr("Running")
        case "done":
            return qsTr("Done")
        }
        return entry.result ?? ""
    }

    function openRunCard(entry: var, source: Item) {
        const record = page.runRecordOf(entry)
        if (record === "")
            return
        TaskRecords.openRun(record)
        runCard.record = record
        runCard.runName = entry.name ?? ""
        runCard.startedMs = entry.whenMs ?? 0
        runCard.phone = entry.phone ?? ""
        runCard.durationMs = entry.durationMs ?? 0
        runCard.result = entry.result ?? ""
        runCard.anchorItem = source
        runCard.message = entry.message ?? ""
        runCard.shownFrame = TaskRecords.steps.leadFrame
        runCard.open()
    }

    function followRunCard() {
        if (!runCard.opened || runCard.anchorItem === null)
            return
        const margin = Theme.space.sm
        const spot = runCard.anchorItem.mapToItem(page, 0, 0)
        runCard.x = Math.max(margin, Math.min(spot.x, page.width - runCard.width - margin))
        const above = spot.y - runCard.height - margin
        runCard.y = above >= margin ? above
                                    : Math.min(spot.y + runCard.anchorItem.height + margin,
                                               Math.max(margin, page.height - runCard.height - margin))
    }

    Timer {
        interval: 1000
        repeat: true // source-rule-allow R9: the task list shows how long each run has been going
        running: page.visible && page.runs.length > 0
        onTriggered: page.now = Date.now()
    }

    onVisibleChanged: page.settleDay()
    onHistoryChanged: page.refreshRunIds()
    onWidthChanged: page.followRunCard()
    onHeightChanged: page.followRunCard()
    Component.onCompleted: {
        page.refreshRunIds()
        page.settleDay()
    }

    Connections {
        target: TaskRecords

        function onRecordsChanged() {
            page.refreshRunIds()
        }
    }

    Timer {
        id: dayTimer

        interval: 1 // source-rule-allow R9: midnight is a calendar boundary, so the label has no signal to wait for
        onTriggered: page.settleDay()
    }

    component NewTaskButton: Button {
        id: newButton

        tone: "primary"
        iconName: "plus"
        text: qsTr("New task")
        onClicked: exampleDialog.start()
    }

    component RunCells: Item {
        id: cells

        property string when
        property string name
        property string phone
        property string result
        property string duration
        property bool warn: false
        property bool heading: false
        property real trailing: 0

        readonly property real spare: Math.max(0, width - 2 * Theme.space.md - 2 * Theme.size.runColumn - Theme.size.runDuration
                                                - 4 * (Theme.space.md - Theme.space.xxs) - cells.trailing)
        readonly property real nameWidth: cells.spare * Theme.size.runNameShare
        readonly property font cellFont: cells.heading ? Theme.type.tiny.font : Theme.type.small.font

        height: cells.heading ? Theme.size.outlineRow : Theme.size.listRow

        Row {
            x: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.md - Theme.space.xxs

            Text {
                width: Theme.size.runColumn
                textFormat: Text.PlainText
                text: cells.when
                elide: Text.ElideRight
                color: cells.heading ? Theme.colors.textTertiary : Theme.colors.textSecondary
                font: cells.heading ? Theme.type.tiny.font : Theme.type.small.figures
            }

            Text {
                width: cells.nameWidth
                textFormat: Text.PlainText
                text: cells.name
                elide: Text.ElideRight
                color: cells.heading ? Theme.colors.textTertiary : Theme.colors.textPrimary
                font: cells.cellFont
            }

            Text {
                width: Theme.size.runColumn
                textFormat: Text.PlainText
                text: cells.phone
                elide: Text.ElideRight
                color: cells.heading ? Theme.colors.textTertiary : Theme.colors.textSecondary
                font: cells.cellFont
            }

            Text {
                width: cells.spare - cells.nameWidth
                textFormat: Text.PlainText
                text: cells.result
                elide: Text.ElideRight
                color: cells.heading ? Theme.colors.textTertiary : cells.warn ? Theme.colors.warningText : Theme.colors.textPrimary
                font: cells.cellFont
            }

            Text {
                width: Theme.size.runDuration
                horizontalAlignment: Text.AlignRight
                textFormat: Text.PlainText
                text: cells.duration
                color: Theme.colors.textTertiary
                font: cells.heading ? Theme.type.tiny.font : Theme.type.small.figures
            }
        }
    }

    PageHeader {
        id: header

        x: Theme.size.pagePaddingH
        y: Theme.size.pagePaddingV
        width: (page.current !== null ? panel.x : page.width) - x - Theme.size.pagePaddingH
        title: qsTr("Tasks")
        summary: page.tasks.length === 0 ? qsTr("No tasks yet")
                 : page.runs.length > 0
                   ? qsTr("%n task(s)", "", page.tasks.length) + " · " + qsTr("%n running", "", page.runs.length)
                   : qsTr("%n task(s)", "", page.tasks.length)

        NewTaskButton {
            objectName: "newTask"
            small: true
        }
    }

    Item {
        x: Theme.size.pagePaddingH
        y: header.y + header.height
        width: page.width - 2 * Theme.size.pagePaddingH
        height: page.height - y - Theme.size.pagePaddingV
        visible: page.tasks.length === 0

        Column {
            objectName: "noTasks"
            anchors.centerIn: parent
            spacing: Theme.space.md

            Tile {
                anchors.horizontalCenter: parent.horizontalCenter
                huge: true
                tone: "teal"
                iconName: "bot"
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                textFormat: Text.PlainText
                text: qsTr("No tasks yet")
                color: Theme.colors.textPrimary
                font: Theme.type.sub.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            NewTaskButton {
                objectName: "newFirstTask"
                anchors.horizontalCenter: parent.horizontalCenter
            }
        }
    }

    Flickable {
        id: list

        objectName: "taskList"
        anchors.left: parent.left
        anchors.right: page.current !== null ? panel.left : parent.right
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.size.pagePaddingH - Theme.size.cardRoom
        anchors.rightMargin: Theme.size.pagePaddingH - Theme.size.cardRoom
        anchors.topMargin: Theme.space.lg + Theme.space.xxs - Theme.size.ringRoom
        visible: page.tasks.length > 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: listColumn.implicitHeight + Theme.size.ringRoom + Theme.size.pagePaddingV

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: listColumn

            x: Theme.size.cardRoom
            y: Theme.size.ringRoom
            width: list.width - 2 * Theme.size.cardRoom
            spacing: Theme.space.md - Theme.space.xxs

            Repeater {
                model: page.tasks

                delegate: Item {
                    id: cardRow

                    required property var modelData
                    readonly property var running: page.runsOf(cardRow.modelData.id)

                    objectName: "taskCard"
                    width: listColumn.width
                    height: card.implicitHeight

                    activeFocusOnTab: true
                    Accessible.role: Accessible.ListItem
                    Accessible.name: cardRow.modelData.name
                    Accessible.onPressAction: page.chosen = cardRow.modelData.id
                    Keys.onSpacePressed: page.chosen = cardRow.modelData.id
                    Keys.onReturnPressed: page.chosen = cardRow.modelData.id
                    Keys.onEnterPressed: page.chosen = cardRow.modelData.id
                    Keys.onPressed: event => {
                        if (event.key === Qt.Key_Menu
                                || (event.key === Qt.Key_F10 && event.modifiers & Qt.ShiftModifier)) {
                            event.accepted = true
                            page.openMenu(cardRow.modelData, cardRow, Qt.point(Theme.space.sm, Theme.space.sm))
                        }
                    }

                    FocusRing {
                        visible: cardRow.activeFocus
                        baseRadius: Theme.radius.lg
                    }

                    Card {
                        id: card

                        width: cardRow.width
                        active: page.current !== null && page.current.id === cardRow.modelData.id
                        lifts: true
                        topPadding: Theme.space.md
                        bottomPadding: Theme.space.md
                        leftPadding: Theme.space.md + Theme.space.xxs
                        rightPadding: Theme.space.md + Theme.space.xxs

                        TapHandler {
                            onTapped: page.chosen = cardRow.modelData.id
                        }

                        TapHandler {
                            objectName: "taskCardMenu"
                            acceptedButtons: Qt.RightButton
                            gesturePolicy: TapHandler.ReleaseWithinBounds
                            onTapped: eventPoint => page.openMenu(cardRow.modelData, card, eventPoint.position)
                        }

                        Item {
                            implicitWidth: card.availableWidth
                            implicitHeight: Math.max(cardTile.height, cardText.implicitHeight, cardSide.height)

                            Tile {
                                id: cardTile

                                anchors.verticalCenter: parent.verticalCenter
                                large: true
                                tone: cardRow.running.length > 0 ? "teal" : "slate"
                                iconName: "bot"
                            }

                            Column {
                                id: cardText

                                x: cardTile.width + Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                width: cardSide.x - x - Theme.space.md
                                spacing: Theme.space.xs + Theme.size.stroke

                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: cardRow.modelData.name
                                    elide: Text.ElideRight
                                    color: Theme.colors.textPrimary
                                    font: Theme.type.head.font
                                }

                                Flow {
                                    width: parent.width
                                    spacing: Theme.space.sm - Theme.space.xxs

                                    Repeater {
                                        model: cardRow.running

                                        delegate: StatusPill {
                                            required property var modelData

                                            objectName: "taskRun"
                                            tone: "live"
                                            text: [modelData.phone, modelData.progress, page.elapsed(modelData.startedMs)]
                                                  .filter(part => part !== "").join(" · ")
                                        }
                                    }

                                    Text {
                                        visible: cardRow.running.length === 0
                                        textFormat: Text.PlainText
                                        text: qsTr("Not running")
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.font
                                    }
                                }
                            }

                            Row {
                                id: cardSide

                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.md

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: page.scheduleText(cardRow.modelData)
                                    color: Theme.colors.textSecondary
                                    font: Theme.type.cap.figures
                                }

                                Button {
                                    objectName: "startStop"
                                    anchors.verticalCenter: parent.verticalCenter
                                    readonly property bool runnable: cardRow.running.length > 0
                                                                     || page.runPhones(cardRow.modelData).length > 0
                                    small: true
                                    enabled: runnable
                                    toolTip: runnable ? "" : qsTr("Choose a phone to run it on")
                                    iconName: cardRow.running.length > 0 ? "stop" : "play"
                                    text: cardRow.running.length > 0 ? qsTr("Stop") : qsTr("Start")
                                    onClicked: {
                                        if (cardRow.running.length > 0)
                                            DeviceManager.stopTask(cardRow.modelData.id, "")
                                        else
                                            page.start(cardRow.modelData)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Item {
                width: listColumn.width
                height: Theme.space.md + clearHistory.height + Theme.space.sm - Theme.space.xxs
                visible: page.history.length > 0

                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: clearHistory.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Recent runs")
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Button {
                    id: clearHistory

                    objectName: "clearTaskHistory"
                    anchors.right: parent.right
                    y: Theme.space.md
                    tiny: true
                    tone: "ghost"
                    iconName: "trash"
                    text: qsTr("Clear records")
                    onClicked: DeviceManager.clearTaskHistory()
                }
            }

            Card {
                objectName: "taskHistory"
                width: listColumn.width
                visible: page.history.length > 0
                padding: Theme.space.sm - Theme.space.xxs

                Column {
                    width: parent.width

                    RunCells {
                        width: parent.width
                        trailing: page.historyTrailing
                        heading: true
                        when: qsTr("Time")
                        name: qsTr("Task")
                        phone: qsTr("Phone")
                        result: qsTr("Result")
                        duration: qsTr("Took")
                    }

                    Repeater {
                        model: page.history

                        delegate: RunCells {
                            id: line

                            required property var modelData

                            objectName: "historyRow"
                            width: parent.width
                            trailing: page.historyTrailing
                            when: page.whenText(line.modelData.whenMs)
                            name: line.modelData.name
                            phone: line.modelData.phone
                            result: page.resultText(line.modelData)
                            warn: page.warns(line.modelData)
                            duration: line.modelData.durationMs > 0 ? page.clock(line.modelData.durationMs) : "—"
                            activeFocusOnTab: true
                            Accessible.role: Accessible.ListItem
                            Accessible.name: [line.when, line.phone, line.result].join(qsTr(", "))
                            Accessible.onPressAction: line.openRuns()
                            Keys.onSpacePressed: line.openRuns()
                            Keys.onReturnPressed: line.openRuns()
                            Keys.onEnterPressed: line.openRuns()

                            function openRuns() {
                                const task = page.tasks.find(each => each.id === (line.modelData.task ?? ""))
                                             ?? page.tasks.find(each => each.name === line.modelData.name)
                                if (task !== undefined)
                                    runsDialog.show(task.id, task.name)
                            }

                            FocusRing {
                                visible: line.activeFocus
                                baseRadius: Theme.radius.md
                            }

                            Rectangle {
                                z: -1
                                anchors.fill: parent
                                radius: Theme.radius.md
                                color: lineArea.containsMouse ? Theme.colors.stateHover : "transparent"
                            }

                            MouseArea {
                                id: lineArea

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: line.openRuns()
                            }

                            Button {
                                objectName: "historyRunEntry"
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                visible: page.runRecordOf(line.modelData) !== ""
                                activeFocusOnTab: true
                                tiny: true
                                tone: "ghost"
                                iconName: "history"
                                description: qsTr("Run records")
                                toolTip: qsTr("Run records")
                                onClicked: page.openRunCard(line.modelData, line)
                            }
                        }
                    }
                }
            }
        }
    }

    Item {
        id: panel

        objectName: "taskPanel"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: page.current !== null ? page.panelWidth : 0
        visible: page.current !== null

        Rectangle {
            width: Theme.size.stroke
            height: parent.height
            color: Theme.glass.divider
        }

        TaskSettings {
            id: taskSettings

            anchors.fill: parent
            anchors.leftMargin: Theme.size.stroke
            task: page.current
            runs: page.current !== null ? page.runsOf(page.current.id) : []
            mirrors: page.mirrors
            dayNames: page.dayNames
            bubbleClear: page.bubbleClear
            onNotify: (message, tone) => page.notify(message, tone)
        }
    }

    Menu {
        id: cardMenu

        property var task: null

        objectName: "taskMenu"

        MenuItem {
            iconName: "folder"
            text: qsTr("Open folder")
            onTriggered: TaskLibrary.reveal(cardMenu.task.id)
        }

        MenuItem {
            visible: cardMenu.task !== null && cardMenu.task.readOnly === true
            iconName: "copy"
            text: qsTr("Copy to my tasks")
            onTriggered: taskSettings.askCopy(cardMenu.task)
        }

        MenuSeparator {
            visible: cardMenu.task !== null && cardMenu.task.readOnly !== true
        }

        MenuItem {
            objectName: "deleteTaskFromCard"
            visible: cardMenu.task !== null && cardMenu.task.readOnly !== true
            iconName: "trash"
            danger: true
            text: qsTr("Delete")
            onTriggered: taskSettings.confirmRemoval(cardMenu.task)
        }
    }

    T.Popup {
        id: runCard

        readonly property PopupFollower follower: PopupFollower {
            target: runCard
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        objectName: "taskRunCard"
        property string record
        property string runName
        property double startedMs: 0
        property string phone
        property double durationMs: 0
        property string result
        property string message
        property string shownFrame
        property Item anchorItem: null

        width: Math.min(Theme.size.runCard, page.width - 2 * Theme.space.lg)
        padding: Theme.space.lg
        margins: Theme.space.sm
        focus: true
        modal: !runCard.follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape
        background: PopupSurface {}
        onVisibleChanged: {
            if (visible)
                ModalStack.hold(runCard)
            else
                ModalStack.release(runCard)
        }
        onOpened: page.followRunCard()
        onHeightChanged: page.followRunCard()
        onClosed: TaskRecords.closeRun()

        contentItem: Column {
            width: runCard.availableWidth
            spacing: Theme.space.sm
            Accessible.role: Accessible.Grouping
            Accessible.name: headText.text

            Item {
                width: parent.width
                height: Math.max(headText.implicitHeight, headPill.height)

                Text {
                    id: headText

                    objectName: "taskRunCardTitle"
                    anchors.left: parent.left
                    anchors.right: headPill.left
                    anchors.rightMargin: Theme.space.md
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("%1 · %2").arg(runCard.runName).arg(page.whenText(runCard.startedMs))
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                StatusPill {
                    id: headPill

                    objectName: "taskRunCardResult"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    tone: page.resultTone(runCard)
                    text: page.resultWord(runCard)
                }
            }

            Text {
                objectName: "taskRunCardWhere"
                width: parent.width
                textFormat: Text.PlainText
                text: [runCard.phone,
                       runCard.durationMs > 0 ? qsTr("took %1").arg(page.clock(runCard.durationMs)) : "",
                       runCard.message]
                      .filter(part => part !== "").join(" · ")
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            TaskRunDetail {
                runOpen: true
                runId: runCard.record
                stepCount: TaskRecords.steps.count
                shownFrame: runCard.shownFrame
                clock: ms => page.clock(ms)
                onFrameChosen: frame => runCard.shownFrame = frame
                onNotify: (message, tone) => page.notify(message, tone)
            }
        }
    }

    TaskRunsDialog {
        id: runsDialog

        onNotify: (message, tone) => page.notify(message, tone)
    }

    TaskExampleDialog {
        id: exampleDialog

        onBlankWanted: kind => page.create(kind)
        onCopied: (id, name) => {
            page.chosen = id
            page.notify(qsTr("Added %1 to your tasks").arg(name), "ok")
        }
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "tasksTour"
        tourKey: "tasks"
        title: qsTr("Tasks")
        settings: AppSettings
        startWhen: page.visible && !AppSettings.toursQuiet
        steps: [
            {
                target: function() { return tour.findItem(page, page.tasks.length > 0 ? "newTask" : "newFirstTask") },
                title: qsTr("New task"),
                text: qsTr("Start from an example and change it, or from a blank task and write your own logic.")
            },
            {
                target: function() { return tour.findItem(page, "taskCard") },
                optional: true,
                title: qsTr("A task card"),
                text: qsTr("The card shows the task's name, when it runs and whether it is running now.")
            },
            {
                target: function() { return tour.findItem(page, "startStop") },
                optional: true,
                title: qsTr("Run and stop"),
                text: qsTr("Run a task by hand or stop it at any time.")
            },
            {
                target: function() { return tour.findItem(page, "taskPanel") },
                optional: true,
                title: qsTr("Task settings"),
                text: qsTr("Choose which phones it runs on, which profile they use meanwhile, when it starts and what "
                           + "happens if it fails, and open its logic to edit it.")
            },
            {
                target: function() { return tour.findItem(page, "historyRow") },
                optional: true,
                title: qsTr("Recent runs"),
                text: qsTr("Every run is kept here: when it started, on which phone, how long it took and how it "
                           + "ended. Click one to see each of its steps.")
            },
            {
                centered: true,
                title: qsTr("That's tasks"),
                text: qsTr("With the setting for it on, closing the window leaves GameScrcpy in the notification area "
                           + "so that tasks with a schedule still run on time. Help can replay this tour.")
            }
        ]
    }

    function startTour() {
        tour.restart()
    }
}
