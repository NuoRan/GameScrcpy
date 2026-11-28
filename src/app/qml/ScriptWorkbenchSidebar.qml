pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: sidebar

    required property ScriptWorkbench bench
    property bool stripShown: true
    property int page: 0
    property int breakpoints: 0
    readonly property real contentTop: sidebar.stripShown ? head.height : 0
    readonly property var entries: sidebar.bench.api
    readonly property var shownEntries: {
        const query = apiSearch.text.trim().toLowerCase()
        if (query === "")
            return sidebar.entries
        return sidebar.entries.filter(entry => (entry.kind ?? "") !== "heading"
                                      && (entry.label + " " + entry.detail + " " + entry.documentation)
                                      .toLowerCase().includes(query))
    }
    readonly property bool componentMode: sidebar.bench.component !== ""
    readonly property var currentEntry: sidebar.bench.files.find(entry => entry.path === sidebar.bench.currentPath) ?? null
    readonly property bool keyChanged: currentEntry !== null && currentEntry.keyFile === true && currentEntry.modified === true
    readonly property real stripHeight: keyStrip.visible ? keyStrip.height : 0
    property string restoreProblem
    readonly property bool watching: sidebar.visible && sidebar.page === 0 && !sidebar.componentMode
    readonly property bool running: sidebar.bench.logicState === "running"

    signal recordOpened()

    function stateText(item: var): string {
        if (!item.enabled)
            return qsTr("Turned off")
        if (item.aiming)
            return qsTr("Aiming")
        if (item.walking)
            return qsTr("Walking")
        if (item.moving)
            return qsTr("Pushed to %1°").arg(item.direction)
        if (item.cell !== undefined)
            return qsTr("On cell %1").arg(item.cell + 1)
        if (item.touching)
            return item.type === "tempCursor" ? qsTr("Cursor out") : item.type === "actionWheel" ? qsTr("Open")
                                                                                                  : qsTr("Touching")
        return qsTr("Idle")
    }

    function valueText(value: var): string {
        if (typeof value === "boolean")
            return value ? qsTr("On") : qsTr("Off")
        if (typeof value === "number")
            return String(Math.round(value * 1000) / 1000)
        return value === "" ? qsTr("(empty)") : String(value)
    }

    function valueColor(value: var): color {
        if (typeof value === "boolean")
            return Theme.colors.bpBool
        if (typeof value === "number")
            return Theme.colors.bpNumber
        if (typeof value === "string")
            return Theme.colors.bpText
        return Theme.colors.bpAny
    }

    onWatchingChanged: sidebar.bench.setWatching(sidebar.watching)
    Component.onCompleted: sidebar.bench.setWatching(sidebar.watching)

    component SmallHead: Text {
        width: parent ? parent.width : 0
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.micro.font
    }

    component Note: Text {
        width: parent ? parent.width : 0
        visible: text !== ""
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Theme.colors.textSecondary
        font: Theme.type.cap.font
    }

    FolderDialog {
        id: debugRecordPicker

        title: qsTr("Choose a debug record")
        currentFolder: sidebar.bench.debugRecordsFolder
        onAccepted: {
            if (sidebar.bench.openDebugRecord(debugRecordPicker.selectedFolder))
                sidebar.recordOpened()
        }
    }

    RecordingPicker {
        id: recordingPicker

        objectName: "sideRecordingPicker"
        recordings: sidebar.bench.recordings
        logicName: sidebar.bench.name
        recordable: sidebar.bench.canRecord && !sidebar.bench.recording
        onRecordingChosen: file => sidebar.bench.runOnRecording(file)
        onRecordWanted: sidebar.bench.toggleRecording()
    }

    Item {
        id: head

        width: parent.width
        height: Theme.space.md + tabs.height + Theme.space.sm - Theme.space.xxs
        visible: sidebar.stripShown

        Tabs {
            id: tabs

            objectName: "sideTabs"
            x: Theme.space.md + Theme.space.xxs
            y: Theme.space.md
            model: sidebar.componentMode ? [qsTr("Component"), qsTr("API")] : [qsTr("Run"), qsTr("API")]
            currentIndex: sidebar.page
            onActivated: index => sidebar.page = index
        }
    }

    Column {
        id: keyStrip

        objectName: "keyFileStrip"
        x: Theme.space.lg
        y: sidebar.contentTop
        width: parent.width - 2 * Theme.space.lg
        visible: sidebar.page === 0 && sidebar.keyChanged
        spacing: Theme.space.xs
        bottomPadding: Theme.space.sm

        Note {
            width: parent.width
            text: {
                const extra = sidebar.currentEntry !== null ? sidebar.currentEntry.extraBlocks ?? 0 : 0
                if (extra > 0)
                    return qsTr("Changed · %n more block(s) than the default", "", extra)
                if (extra < 0)
                    return qsTr("Changed · %n fewer block(s) than the default", "", -extra)
                return qsTr("Changed from the default")
            }
        }

        Button {
            objectName: "restoreKeyDefault"
            tiny: true
            tone: "ghost"
            iconName: "reset"
            text: qsTr("Restore the default logic")
            onClicked: {
                sidebar.restoreProblem = sidebar.bench.restoreKeyDefault(sidebar.bench.currentPath)
                        ? "" : qsTr("This key's logic could not be put back to its default.")
            }
        }

        Note {
            width: parent.width
            visible: sidebar.restoreProblem !== ""
            text: sidebar.restoreProblem
            color: Theme.colors.warningText
        }
    }

    Connections {
        target: sidebar.bench

        function onCurrentChanged() {
            sidebar.restoreProblem = ""
        }
    }

    ComponentSettings {
        anchors.fill: parent
        anchors.topMargin: sidebar.contentTop + sidebar.stripHeight
        visible: sidebar.page === 0 && sidebar.componentMode
        ref: sidebar.bench.component
        locked: sidebar.bench.locked
    }

    Flickable {
        id: runView

        objectName: "runTab"
        anchors.fill: parent
        anchors.topMargin: sidebar.contentTop + sidebar.stripHeight
        visible: sidebar.page === 0 && !sidebar.componentMode
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: runColumn.implicitHeight + Theme.space.lg

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: runColumn

            x: Theme.space.md + Theme.space.xxs
            y: Theme.space.sm - Theme.space.xxs
            width: runView.width - 2 * x

            Rectangle {
                objectName: "phonePicture"
                width: parent.width
                height: Theme.size.runPicture
                radius: Theme.radius.thumb
                color: Theme.colors.videoBackdrop
                clip: true

                ThumbnailView {
                    anchors.fill: parent
                    visible: sidebar.bench.hasThumbnail
                    radius: Theme.radius.thumb
                    image: sidebar.bench.thumbnail
                }

                Text {
                    anchors.centerIn: parent
                    width: parent.width - 2 * Theme.space.lg
                    visible: !sidebar.bench.hasThumbnail
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: sidebar.bench.phone === "" ? qsTr("No phone is mirroring") : qsTr("No picture yet")
                    color: Theme.glass.onPictureText
                    font: Theme.type.cap.font
                }

                StatusPill {
                    id: stateLabel

                    objectName: "logicState"
                    x: Theme.space.sm
                    y: Theme.space.sm
                    onPicture: true
                    tone: sidebar.running ? "live" : sidebar.bench.logicState === "failed" ? "bad" : "off"
                    text: sidebar.running ? qsTr("Running")
                          : sidebar.bench.logicState === "failed" ? qsTr("Failed") : qsTr("Stopped")
                }
            }

            Row {
                objectName: "runRow"
                visible: sidebar.bench.task === ""
                topPadding: Theme.space.md - Theme.space.xxs
                spacing: Theme.space.sm

                Select {
                    id: phoneSelect

                    readonly property int chosen: sidebar.bench.phones.findIndex(phone => phone.serial === sidebar.bench.phone)

                    objectName: "runPhone"
                    width: Theme.size.runPhone
                    dense: true
                    enabled: count > 0
                    model: sidebar.bench.phones
                    textRole: "name"
                    currentIndex: phoneSelect.chosen
                    shownText: count > 0 ? currentText : qsTr("No phone is mirroring")
                    Accessible.name: qsTr("Phone to run the logic on")
                    onActivated: index => sidebar.bench.phone = sidebar.bench.phones[index].serial
                }

                Button {
                    objectName: "runAgain"
                    small: true
                    iconName: "play"
                    text: sidebar.running ? qsTr("Restart") : qsTr("Run")
                    enabled: sidebar.bench.canRun
                    toolTip: sidebar.bench.runNote
                    onClicked: sidebar.bench.run()
                }
            }

            Flow {
                width: parent.width
                topPadding: Theme.space.sm
                spacing: Theme.space.sm - Theme.space.xxs

                Button {
                    objectName: "runOnRecording"
                    tiny: true
                    tone: "ghost"
                    iconName: "flask"
                    text: qsTr("Run on a recording…")
                    enabled: sidebar.bench.hasLogic && sidebar.bench.task === "" && !sidebar.bench.replaying
                    onClicked: recordingPicker.ask()
                }

                Button {
                    objectName: "recordRun"
                    tiny: true
                    tone: "ghost"
                    iconName: "record"
                    visible: sidebar.bench.task === "" && sidebar.bench.component === ""
                    enabled: sidebar.bench.canRecord || sidebar.bench.recording
                    text: sidebar.bench.recording ? qsTr("Stop recording · %1").arg(sidebar.bench.recordElapsed)
                                                  : qsTr("Record a run")
                    toolTip: sidebar.bench.recordWhy
                    onClicked: sidebar.bench.toggleRecording()
                }

                Button {
                    objectName: "runLastRecording"
                    tiny: true
                    tone: "ghost"
                    iconName: "play"
                    visible: sidebar.bench.lastRecording.toString() !== "" && !sidebar.bench.recording
                    enabled: !sidebar.bench.replaying
                    text: qsTr("Run on what was just recorded")
                    toolTip: sidebar.bench.lastRecordingNote
                    onClicked: sidebar.bench.runOnLatestRecording()
                }

                Button {
                    objectName: "openDebugRecord"
                    tiny: true
                    tone: "ghost"
                    iconName: "history"
                    text: qsTr("Debug records…")
                    enabled: sidebar.bench.hasLogic && !sidebar.bench.debugging
                    toolTip: sidebar.bench.debugging ? qsTr("Stop debugging first")
                                                     : qsTr("Look back at a part kept while debugging: the picture, each step and its values")
                    onClicked: debugRecordPicker.open()
                }

                Button {
                    objectName: "runTests"
                    tiny: true
                    tone: "ghost"
                    visible: sidebar.bench.hasTests
                    iconName: "okc"
                    text: qsTr("Run tests")
                    enabled: sidebar.bench.hasLogic && !sidebar.bench.tests.running
                    onClicked: sidebar.bench.runTests()
                }
            }

            Column {
                width: parent.width
                topPadding: Theme.space.sm
                spacing: Theme.space.xs

                Note {
                    objectName: "lastError"
                    text: sidebar.bench.lastError
                    color: Theme.colors.dangerText
                }

                Note {
                    objectName: "runNoteText"
                    text: !sidebar.bench.canRun ? sidebar.bench.runNote : ""
                }

                Note {
                    objectName: "breakpointNote"
                    text: sidebar.breakpoints > 0 && (sidebar.bench.task !== "" || !sidebar.bench.debugging)
                          ? (sidebar.bench.task !== ""
                             ? qsTr("A task run does not stop at breakpoints. Breakpoints work when a profile's logic runs in Debug.")
                             : qsTr("Breakpoints stop the logic only while Debug is on."))
                          : ""
                }

                Note {
                    objectName: "replayNote"
                    text: sidebar.bench.replayNote
                }

                Note {
                    objectName: "testNote"
                    text: sidebar.bench.hasTests ? sidebar.bench.tests.note : ""
                }
            }

            Repeater {
                model: sidebar.bench.hasTests ? sidebar.bench.tests.results : []

                delegate: ListRow {
                    id: testRow

                    required property var modelData
                    readonly property string result: testRow.modelData.result

                    objectName: "testResult"
                    width: runColumn.width
                    height: Theme.size.outlineRow
                    leftPadding: 0
                    iconName: testRow.result === "pass" ? "okc" : testRow.result === "fail" ? "xc" : "alert"
                    iconColor: testRow.result === "pass" ? Theme.colors.successText
                               : testRow.result === "fail" ? Theme.colors.dangerText : Theme.colors.warningText
                    text: testRow.modelData.name
                    note: testRow.modelData.text
                    font: Theme.type.small.font
                }
            }

            SmallHead {
                visible: sidebar.bench.liveComponents.length > 0
                topPadding: Theme.space.lg
                bottomPadding: Theme.space.sm - Theme.space.xxs
                text: qsTr("Components · live")
            }

            Repeater {
                model: sidebar.bench.liveComponents

                delegate: Item {
                    id: componentRow

                    required property var modelData
                    readonly property bool busy: modelData.touching || modelData.moving || modelData.aiming
                                                 || modelData.walking

                    objectName: "liveComponent"
                    width: runColumn.width
                    height: Theme.size.outlineRow

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - componentState.width - Theme.space.sm
                        textFormat: Text.PlainText
                        text: componentRow.modelData.name
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.small.font
                    }

                    Text {
                        id: componentState

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width / 2)
                        horizontalAlignment: Text.AlignRight
                        textFormat: Text.PlainText
                        text: sidebar.stateText(componentRow.modelData)
                        elide: Text.ElideRight
                        color: componentRow.busy ? Theme.colors.accentText : Theme.colors.textTertiary
                        font: Theme.type.small.font
                    }
                }
            }

            SmallHead {
                visible: sidebar.bench.liveVars.length > 0
                topPadding: Theme.space.md + Theme.space.xxs
                bottomPadding: Theme.space.sm - Theme.space.xxs
                text: qsTr("Variables")
            }

            Repeater {
                model: sidebar.bench.liveVars

                delegate: Item {
                    id: varRow

                    required property var modelData

                    objectName: "liveVar"
                    width: runColumn.width
                    height: Theme.size.outlineRow

                    Rectangle {
                        id: varDot

                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.size.bpMemberMark
                        height: width
                        radius: width / 2
                        color: sidebar.valueColor(varRow.modelData.value)
                    }

                    Text {
                        anchors.left: varDot.right
                        anchors.leftMargin: Theme.space.sm
                        anchors.right: varValue.left
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: varRow.modelData.name
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.small.font
                    }

                    Text {
                        id: varValue

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width / 2)
                        horizontalAlignment: Text.AlignRight
                        textFormat: Text.PlainText
                        text: sidebar.valueText(varRow.modelData.value)
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.mono.font
                    }
                }
            }
        }
    }

    Item {
        objectName: "apiTab"
        anchors.fill: parent
        anchors.topMargin: sidebar.contentTop + sidebar.stripHeight
        visible: sidebar.page === 1

        SearchField {
            id: apiSearch

            objectName: "apiSearch"
            x: Theme.space.md - Theme.space.xxs
            y: Theme.space.xs
            width: parent.width - 2 * x
            dense: true
            placeholderText: qsTr("Search the API")
        }

        ListView {
            id: apiList

            anchors.fill: parent
            anchors.topMargin: apiSearch.y + apiSearch.height + Theme.space.sm
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: sidebar.shownEntries

            T.ScrollBar.vertical: ScrollBar {}

            delegate: Column {
                id: apiEntry

                required property var modelData
                readonly property real inner: width - leftPadding - rightPadding
                readonly property bool heading: (apiEntry.modelData.kind ?? "") === "heading"

                objectName: apiEntry.heading ? "apiHeading" : "apiEntry"
                width: apiList.width
                leftPadding: Theme.space.md + Theme.space.xxs
                rightPadding: Theme.space.md + Theme.space.xxs
                topPadding: apiEntry.heading ? Theme.space.sm : 0
                spacing: Theme.space.xxs
                bottomPadding: apiEntry.heading ? Theme.space.xs : Theme.space.md

                Text {
                    width: apiEntry.inner
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    text: apiEntry.modelData.label
                    color: apiEntry.heading ? Theme.colors.textTertiary : Theme.colors.textPrimary
                    font: apiEntry.heading ? Theme.type.micro.font : Theme.type.mono.font
                }

                Text {
                    width: apiEntry.inner
                    visible: text !== ""
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    text: apiEntry.modelData.detail ?? ""
                    color: Theme.colors.textTertiary
                    font: Theme.type.monoSmall.font
                }

                Text {
                    width: apiEntry.inner
                    visible: text !== ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: apiEntry.modelData.documentation ?? ""
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.font
                }

                Text {
                    width: apiEntry.inner
                    visible: text !== ""
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    text: apiEntry.modelData.example ?? ""
                    color: Theme.colors.accentText
                    font: Theme.type.monoSmall.font
                }
            }
        }

        Text {
            objectName: "apiEmpty"
            anchors.centerIn: apiList
            width: apiList.width - 2 * Theme.space.lg
            visible: apiList.count === 0
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("Nothing in the API matches “%1”").arg(apiSearch.text.trim())
            color: Theme.colors.textSecondary
            font: Theme.type.small.font
        }
    }
}
