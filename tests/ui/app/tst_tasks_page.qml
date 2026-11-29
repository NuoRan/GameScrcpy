import QtQuick
import QtTest
import GameScrcpy.App
import GameScrcpy.Theme
import "../TextFit.js" as TextFit

Item {
    id: root

    width: 1100
    height: 700

    TestCase {
        id: test

        name: "TasksPage"
        when: windowShown

        property var page: null

        function reset() {
            TaskLibrary.calls = []
            TaskLibrary.tasks = []
            TaskLibrary.revealProblem = ""
            DeviceManager.calls = []
            DeviceManager.taskRuns = []
            DeviceManager.taskHistory = []
            DeviceManager.mirrors = []
            TaskRecords.calls = []
            TaskRecords.stepsOf = ({})
            AppSettings.toursQuiet = true
        }

        function makePage(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/TasksPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width, height: root.height })
            verify(item !== null)
            return item
        }

        function demoTask(): var {
            return { id: "demo", name: "Demo task", folder: "demo", phones: [], schedule: "manual", time: "",
                     days: [], onError: "stop", wake: false, sleepAfter: false, blueprint: false,
                     entry: "task.gsbp", entries: ["task.gsbp"], entryClash: false, params: [], readOnly: false,
                     extension: "", profile: "", exampleNote: "" }
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.page = test.makePage()
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            AppSettings.toursQuiet = false
        }

        function test_R11_yesterdaysRunIsNotCalledTodayWhenNothingIsRunning() {
            const midnight = new Date(2026, 4, 20, 0, 0, 0, 0)
            const yesterday = new Date(2026, 4, 19, 23, 50, 0, 0)
            test.page.dayStart = midnight.getTime()

            const label = test.page.whenText(yesterday.getTime())
            verify(!label.startsWith("Today"))
            compare(label, "Yesterday 23:50")

            const today = new Date(2026, 4, 20, 9, 5, 0, 0)
            compare(test.page.whenText(today.getTime()), "Today 09:05")
            compare(test.page.whenText(new Date(2026, 4, 18, 23, 50, 0, 0).getTime()), "05-18 23:50")
        }

        function test_R11_theDayFollowsTheCalendarNotTheLastRun() {
            compare(DeviceManager.taskRuns.length, 0)
            compare(test.page.dayStart, test.page.midnight(Date.now()))

            const rollover = test.page.nextMidnight(test.page.dayStart)
            const hours = (rollover - test.page.dayStart) / 3600000
            verify(hours >= 23 && hours <= 25)
            const next = new Date(rollover)
            compare(next.getHours(), 0)
            compare(next.getMinutes(), 0)
            compare(test.page.midnight(rollover), rollover)
        }

        function test_R12_aTaskCardIsChosenFromTheKeyboard() {
            TaskLibrary.tasks = [test.demoTask()]
            const card = findChild(test.page, "taskCard")
            verify(card !== null)
            verify(card.activeFocusOnTab)
            card.forceActiveFocus()
            compare(test.page.chosen, "")
            keyClick(Qt.Key_Space)
            compare(test.page.chosen, "demo")
        }

        function test_R12_aTaskCardsMenuOpensFromTheKeyboard() {
            TaskLibrary.tasks = [test.demoTask()]
            const card = findChild(test.page, "taskCard")
            verify(card !== null)
            card.forceActiveFocus()
            const menu = findChild(test.page, "taskMenu")
            verify(menu !== null)
            keyClick(Qt.Key_Menu)
            tryVerify(() => menu.opened)
            menu.close()
            tryVerify(() => !menu.visible)
            keyClick(Qt.Key_F10, Qt.ShiftModifier)
            tryVerify(() => menu.opened)
        }

        function test_R12_aTaskFolderThatCannotBeOpenedSaysSo() {
            TaskLibrary.tasks = [test.demoTask()]
            TaskLibrary.revealProblem = "The folder of Demo task cannot be opened"
            let told = []
            test.page.notify.connect((message, tone) => told.push({ message: message, tone: tone }))
            const card = findChild(test.page, "taskCard")
            verify(card !== null)
            card.forceActiveFocus()
            const menu = findChild(test.page, "taskMenu")
            keyClick(Qt.Key_Menu)
            tryVerify(() => menu.opened)
            const item = findChild(menu.contentItem, "openTaskFolder")
            verify(item !== null)
            item.triggered()
            tryVerify(() => told.length === 1)
            compare(told[0].message, "The folder of Demo task cannot be opened")
            compare(told[0].tone, "bad")

            TaskLibrary.revealProblem = ""
            item.triggered()
            compare(told.length, 1)
        }

        function test_R12_aTaskCardsKeyboardMenuOpensOnTheCardNotAtTheMouse() {
            TaskLibrary.tasks = [test.demoTask()]
            const card = findChild(test.page, "taskCard")
            verify(card !== null)
            const menu = findChild(test.page, "taskMenu")
            verify(menu !== null)
            for (const key of [[Qt.Key_Menu, Qt.NoModifier], [Qt.Key_F10, Qt.ShiftModifier]]) {
                card.forceActiveFocus()
                keyClick(key[0], key[1])
                tryVerify(() => menu.opened)
                const at = menu.parent.mapToItem(card, menu.x, menu.y)
                fuzzyCompare(at.x, Theme.space.sm, 1)
                fuzzyCompare(at.y, Theme.space.sm, 1)
                menu.close()
                tryVerify(() => !menu.visible)
            }
        }

        function test_R12_aRecentRunRowOpensItsRunsFromTheKeyboard() {
            TaskLibrary.tasks = [test.demoTask()]
            DeviceManager.taskHistory = [{ task: "demo", name: "Demo task", phone: "Pixel 8",
                                           whenMs: new Date(2026, 4, 20, 9, 5, 0, 0).getTime(),
                                           result: "done", durationMs: 65000 }]
            const row = findChild(test.page, "historyRow")
            verify(row !== null)
            verify(row.activeFocusOnTab)
            const dialog = findChild(test.page, "taskRunsDialog")
            verify(dialog !== null)
            verify(!dialog.opened)
            row.forceActiveFocus()
            keyClick(Qt.Key_Return)
            tryVerify(() => dialog.opened)
            compare(dialog.taskId, "demo")
        }

        function test_R12_aHistoryRowOffersTheRunRecordItKept() {
            TaskLibrary.tasks = [test.demoTask()]
            TaskRecords.stepsOf = {
                "run-1": {
                    steps: [{ name: "Open the game", durationMs: 4000, result: "done", message: "", frame: "" },
                            { name: "Tap the reward", durationMs: 2000, result: "failed", message: "The tap missed",
                              frame: "" }],
                    leadFrame: ""
                }
            }
            DeviceManager.taskHistory = [{ task: "demo", name: "Demo task", phone: "Pixel 8", whenMs: Date.now(),
                                           result: "failed", durationMs: 130000, message: "The tap missed",
                                           record: "run-1" }]
            const entry = findChild(test.page, "historyRunEntry")
            verify(entry !== null)
            verify(entry.visible)
            const card = findChild(test.page, "taskRunCard")
            verify(card !== null)
            verify(!card.opened)
            entry.forceActiveFocus()
            keyClick(Qt.Key_Return)
            tryVerify(() => card.opened)
            compare(card.record, "run-1")
            const opens = TaskRecords.calls.filter(call => call.call === "openRun")
            compare(opens.length, 1)
            compare(opens[0].runId, "run-1")
            compare(TaskRecords.steps.count, 2)
            verify(findChild(card.contentItem, "taskRunStep") !== null)
            compare(findChild(card, "taskRunCardResult").text, "Failed")
            verify(findChild(card, "taskRunCardWhere").text.endsWith("The tap missed"))
            verify(findChild(card, "taskRunCardTitle").text.startsWith("Demo task · "))
            card.close()
            tryVerify(() => !card.opened)
            tryVerify(() => TaskRecords.calls.some(call => call.call === "closeRun"))
        }

        function test_R12_aHistoryRowWithoutAStoredRunOffersNoRunEntry() {
            TaskLibrary.tasks = [test.demoTask()]
            DeviceManager.taskHistory = [{ task: "demo", name: "Demo task", phone: "Pixel 8", whenMs: Date.now(),
                                           result: "done", durationMs: 65000 }]
            let entry = findChild(test.page, "historyRunEntry")
            verify(entry !== null)
            verify(!entry.visible)

            DeviceManager.taskHistory = [{ task: "demo", name: "Demo task", phone: "Pixel 8", whenMs: Date.now(),
                                           result: "done", durationMs: 65000, record: "gone" }]
            entry = findChild(test.page, "historyRunEntry")
            verify(entry !== null)
            verify(!entry.visible)

            TaskRecords.stepsOf = { gone: { steps: [], leadFrame: "" } }
            TaskRecords.recordsChanged()
            tryVerify(() => entry.visible)
        }

        function test_R12_taskCardsAndTheirSettingsKeepTheirTextInside() {
            test.page.destroy()
            TaskLibrary.tasks = [
                { id: "daily", name: "Collect the daily rewards in every game before the server resets", kind: "script",
                  schedule: "weekly", time: "08:30", days: [1, 2, 3, 4, 5], phones: [], readOnly: false, params: [],
                  onError: "stop", wake: true, sleepAfter: false, profile: "", extension: "", exampleNote: "" },
                { id: "idle", name: "Idle", kind: "blueprint", schedule: "manual", time: "", days: [], phones: [],
                  readOnly: true, params: [], onError: "stop", wake: false, sleepAfter: false, profile: "",
                  extension: "", exampleNote: "" }
            ]
            DeviceManager.mirrors = [{ serial: "A1", name: "Pixel 8", profileName: "", profileId: "" }]
            DeviceManager.taskRuns = [{ task: "daily", phone: "Pixel 8", progress: "Step 3 of 12",
                                        startedMs: Date.now() }]
            DeviceManager.taskHistory = [{ task: "daily", name: "Collect the daily rewards in every game", phone: "Pixel 8",
                                           whenMs: Date.now(), durationMs: 65000, result: "failed",
                                           message: "The game asked for a captcha" }]
            test.page = test.makePage()
            try {
                for (const language of ["zh_CN", "en"]) {
                    verify(TestLanguage.use(language))
                    waitForRendering(test.page)
                    compare(TextFit.overflows(test.page), [], language)
                }
            } finally {
                TestLanguage.use("en")
            }
        }
    }
}
