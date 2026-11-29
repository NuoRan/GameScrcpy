import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 700
    height: 900

    readonly property var morning: ({
        id: "morning", name: "Morning", readOnly: false, phones: [], days: [], schedule: "daily",
        time: "09:00", wake: false, sleepAfter: false, onError: "stop", params: [], exampleNote: "",
        extension: ""
    })
    readonly property var evening: ({
        id: "evening", name: "Evening", readOnly: false, phones: [], days: [], schedule: "daily",
        time: "18:00", wake: true, sleepAfter: true, onError: "retry", params: [], exampleNote: "",
        extension: ""
    })

    Loader {
        id: loader

        width: parent.width
        height: parent.height
        source: "../../../src/app/qml/TaskSettings.qml"
        onLoaded: item.task = root.morning
    }

    TestCase {
        name: "TaskSettings"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            TaskLibrary.calls = []
            TaskLibrary.revealProblem = ""
            DeviceManager.calls = []
            loader.item.task = root.morning
            loader.item.bubbleClear = 0
            root.forceActiveFocus()
        }

        function test_R12_theMoreButtonStepsAsideForTheAssistantBubble() {
            const panel = loader.item
            const more = findChild(panel, "taskDetailMore")
            compare(panel.width - more.mapToItem(panel, 0, 0).x - more.width, Theme.space.lg)
            panel.bubbleClear = Theme.size.aiBubbleClear
            compare(panel.width - more.mapToItem(panel, 0, 0).x - more.width, Theme.size.aiBubbleClear)
            verify(Theme.size.aiBubbleClear >= Theme.size.aiBubble + Theme.size.aiBubbleInset)
        }

        function test_R10_thePanelShowsTheValuesOfItsTask() {
            const panel = loader.item
            const name = findChild(panel, "taskName")
            const time = findChild(panel, "scheduleTime")
            const mode = findChild(panel, "scheduleMode")
            const wake = findChild(findChild(panel, "wake"), "rowSwitch")
            verify(panel !== null)
            compare(name.text, "Morning")
            compare(time.text, "09:00")
            compare(mode.currentIndex, 1)
            verify(!wake.checked)
            verify(findChild(panel, "onErrorStop").checked)
            verify(!findChild(panel, "onErrorRetry").checked)
            compare(findChild(panel, "sleepAfter").visible, true)
        }

        function test_R10_anotherTaskBringsItsOwnValues() {
            const panel = loader.item
            const name = findChild(panel, "taskName")
            const time = findChild(panel, "scheduleTime")
            const wake = findChild(findChild(panel, "wake"), "rowSwitch")
            name.forceActiveFocus(Qt.TabFocusReason)
            name.selectAll()
            keyClick("x")
            compare(name.text, "x")
            root.forceActiveFocus()
            panel.task = root.evening
            compare(name.text, "Evening")
            compare(time.text, "18:00")
            verify(wake.checked)
            verify(findChild(panel, "onErrorRetry").checked)
            verify(!findChild(panel, "onErrorStop").checked)
        }

        function typeText(text) {
            for (const character of text)
                keyClick(character)
        }

        function test_R12_theNameFieldEscapeRestoresWithoutRenaming() {
            const panel = loader.item
            const name = findChild(panel, "taskName")
            name.forceActiveFocus(Qt.TabFocusReason)
            name.selectAll()
            typeText("daily")
            compare(name.text, "daily")
            keyClick(Qt.Key_Escape)
            compare(name.text, "Morning")
            compare(TaskLibrary.calls.filter(call => call.call === "rename").length, 0)
        }

        function test_R11_theNameFieldRenamesTheTaskItShows() {
            const panel = loader.item
            const name = findChild(panel, "taskName")
            compare(name.text, "Morning")
            name.forceActiveFocus(Qt.TabFocusReason)
            name.selectAll()
            typeText("daily")
            keyClick(Qt.Key_Return)
            let calls = TaskLibrary.calls.filter(call => call.call === "rename")
            compare(calls.length, 1)
            compare(calls[0].id, "morning")
            compare(calls[0].name, "daily")
            panel.task = root.evening
            compare(name.text, "Evening")
            name.forceActiveFocus(Qt.TabFocusReason)
            name.selectAll()
            typeText("nightly")
            keyClick(Qt.Key_Return)
            calls = TaskLibrary.calls.filter(call => call.call === "rename")
            compare(calls.length, 2)
            compare(calls[1].id, "evening")
            compare(calls[1].name, "nightly")
        }

        function test_R10_theTimeFieldDoesNotWriteTheOldTimeIntoTheNewTask() {
            const panel = loader.item
            const time = findChild(panel, "scheduleTime")
            time.forceActiveFocus(Qt.TabFocusReason)
            time.text = "23:00"
            compare(time.text, "23:00")
            panel.task = root.evening
            compare(time.text, "18:00")
            const schedules = TaskLibrary.calls.filter(call => call.call === "setSchedule")
            compare(schedules.length, 0)
        }

        function test_R11_theTimeFieldSaysWhyItKeptTheOldTime() {
            const panel = loader.item
            const time = findChild(panel, "scheduleTime")
            compare(time.errorText, "")
            time.forceActiveFocus(Qt.TabFocusReason)
            time.selectAll()
            typeText("9:00")
            keyClick(Qt.Key_Return)
            compare(time.errorText, "Use 24-hour time, such as 09:30")
            compare(time.text, "09:00")
            compare(TaskLibrary.calls.filter(call => call.call === "setSchedule").length, 0)
            time.selectAll()
            typeText("10:15")
            keyClick(Qt.Key_Return)
            compare(time.errorText, "")
            const schedules = TaskLibrary.calls.filter(call => call.call === "setSchedule")
            compare(schedules.length, 1)
            compare(schedules[0].time, "10:15")
        }

        function test_R11_anotherTaskClearsTheTimeFieldMessage() {
            const panel = loader.item
            const time = findChild(panel, "scheduleTime")
            time.forceActiveFocus(Qt.TabFocusReason)
            time.selectAll()
            typeText("9:00")
            keyClick(Qt.Key_Return)
            verify(time.errorText !== "")
            root.forceActiveFocus()
            panel.task = root.evening
            compare(time.errorText, "")
            compare(time.text, "18:00")
        }

        function test_R11_aCardRemovalDeletesThatCardNotTheOpenOne() {
            const panel = loader.item
            compare(panel.task.id, "morning")
            panel.confirmRemoval(root.evening)
            compare(findChild(panel, "removeTaskDialog"), null)
            const stops = DeviceManager.calls.filter(call => call.call === "stopTask")
            compare(stops.length, 1)
            compare(stops[0].id, "evening")
            const removals = TaskLibrary.calls.filter(call => call.call === "remove")
            compare(removals.length, 1)
            compare(removals[0].id, "evening")
            compare(loader.item.task.id, "morning")
        }

        function test_R11_aCopyAsksAboutTheCardNotTheOpenOne() {
            const panel = loader.item
            const wanted = Object.assign({}, root.evening, { readOnly: true, name: "Evening", id: "evening" })
            panel.askCopy(wanted)
            const copy = findChild(panel, "copyToMineDialog")
            verify(copy !== null)
            tryVerify(() => copy.opened)
            compare(copy.source, "evening")
            compare(copy.sourceName, "Evening")
            compare(panel.task.id, "morning")
            copy.close()
            tryVerify(() => !copy.visible)
        }

        function test_R10_aSwitchWritesTheChoiceItWasGiven() {
            const panel = loader.item
            const wake = findChild(findChild(panel, "wake"), "rowSwitch")
            mouseClick(wake, wake.width / 2, wake.height / 2)
            const options = TaskLibrary.calls.filter(call => call.call === "setOption")
            compare(options.length, 1)
            compare(options[0].key, "wake")
            compare(options[0].value, true)
            verify(!wake.checked)
        }

        function test_R10_aPhoneTickedInTheListWritesTheChosenList() {
            const panel = loader.item
            panel.mirrors = [{ serial: "one", name: "One" }]
            const row = findChild(panel, "taskPhone")
            verify(row !== null)
            compare(row.children[0].checkState, Qt.Unchecked)
            mouseClick(row.children[0], row.children[0].width / 2, row.children[0].height / 2)
            const calls = TaskLibrary.calls.filter(call => call.call === "setPhones")
            compare(calls.length, 1)
            compare(calls[0].serials, ["one"])
        }

        function test_R12_aTaskFolderThatCannotBeOpenedFromSettingsSaysSo() {
            const panel = loader.item
            TaskLibrary.revealProblem = "The folder of Morning cannot be opened"
            let told = []
            panel.notify.connect((message, tone) => told.push({ message: message, tone: tone }))
            findChild(panel, "taskDetailMore").clicked()
            const menu = findChild(panel, "taskDetailMenu")
            verify(menu !== null)
            tryVerify(() => menu.visible)
            const item = findChild(menu.contentItem, "openTaskFolder")
            verify(item !== null)
            item.triggered()
            tryVerify(() => told.length === 1)
            compare(told[0].message, "The folder of Morning cannot be opened")
            compare(told[0].tone, "bad")

            TaskLibrary.revealProblem = ""
            item.triggered()
            compare(told.length, 1)
            menu.close()
        }

        function test_R12_theOnlyMirroringPhoneCanBeUnticked() {
            const panel = loader.item
            panel.mirrors = [{ serial: "one", name: "One" }]
            panel.task = Object.assign({}, root.morning, { phones: ["one"] })
            const row = findChild(panel, "taskPhone")
            verify(row !== null)
            compare(row.children[0].checkState, Qt.Checked)
            mouseClick(row.children[0], row.children[0].width / 2, row.children[0].height / 2)
            const calls = TaskLibrary.calls.filter(call => call.call === "setPhones")
            compare(calls.length, 1)
            compare(calls[0].serials, [])
            panel.task = root.morning
            compare(findChild(panel, "taskPhone").children[0].checkState, Qt.Unchecked)
            verify(findChild(panel, "nothingTicked").visible)
        }
    }
}
