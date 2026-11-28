import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 700

    TestCase {
        id: test

        name: "SettingsTaskRecords"
        when: windowShown

        property var page: null

        function reset() {
            AppSettings.toursQuiet = true
            AppSettings.values = ({ "taskHistory.keep": "days", "taskHistory.keepDays": 30 })
            AppSettings.overrides = ({})
            AppSettings.deviceValues = ({})
            AppSettings.globalWrites = 0
            AppSettings.deviceWrites = 0
            SettingsCatalog.searching = false
            SettingsCatalog.query = ""
            SettingsCatalog.hits = ({})
            SettingsCatalog.groupHits = ({})
            SettingsCatalog.pageHits = ({})
            SettingsCatalog.entries = ({
                "taskHistory.keep": { title: "Keep task run records for", description: "Older records are removed.",
                                      page: "recording", group: "recording", kind: "choice",
                                      choices: ["days", "forever"], defaultValue: "days" },
                "taskHistory.keepDays": { title: "Days to keep task run records", description: "",
                                          page: "recording", group: "recording", kind: "integer",
                                          minimum: 1, maximum: 3650, defaultValue: 30 }
            })
            SettingsCatalog.taskRecordKeepDays = [7, 30, 90]
            SettingsCatalog.extensionGroups = []
            SettingsCatalog.perDevicePages = []
            SettingsCatalog.pageOverrides = ({})
            SettingsCatalog.invalidOverrides = ({})
            SettingsCatalog.enterGlobal()
            SettingsCatalog.scopeDevice = ""
            SettingsCatalog.scopeDeviceName = ""
            DeviceManager.phones = []
            DeviceManager.pictures = ({})
            TaskRecords.calls = []
            TaskRecords.keepProblem = ""
            TaskRecords.usedBytes = 0
            TaskRecords.usageCalls = 0
            TaskRecords.clearWorks = true
            TaskRecords.runs.clear()
            TaskRecords.steps.clear()
        }

        function makePage(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/SettingsPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width, height: root.height })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.page = test.makePage()
            test.page.open("recording")
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            AppSettings.toursQuiet = false
        }

        function test_R12_theRowOffersTheDayChoicesFollowedByForever() {
            const row = findChild(test.page, "taskKeepRow")
            const segments = findChild(test.page, "taskKeepSegments")
            verify(row !== null)
            verify(segments !== null)

            compare(row.title, "Keep task run records for")
            compare(segments.model.length, 4)
            compare(segments.model[0], "7 day(s)")
            compare(segments.model[1], "30 day(s)")
            compare(segments.model[2], "90 day(s)")
            compare(segments.model[3], "Forever")
            compare(segments.currentIndex, 1)
            compare(row.note, "0 B used")
        }

        function test_R12_theChoicesComeFromTheCatalog() {
            SettingsCatalog.taskRecordKeepDays = [5, 25]
            AppSettings.values = ({ "taskHistory.keep": "days", "taskHistory.keepDays": 25 })

            const segments = findChild(test.page, "taskKeepSegments")
            compare(segments.model.length, 3)
            compare(segments.model[0], "5 day(s)")
            compare(segments.model[1], "25 day(s)")
            compare(segments.model[2], "Forever")
            compare(segments.currentIndex, 1)
        }

        function test_R12_aSearchForTheDayCountStillMatchesTheRow() {
            const row = findChild(test.page, "taskKeepRow")
            SettingsCatalog.searching = true
            compare(row.matched, false)

            SettingsCatalog.hits = ({ "taskHistory.keepDays": true })

            compare(row.matched, true)
            SettingsCatalog.searching = false
        }

        function test_R12_aDayChoiceWritesTheDaysAndTheMode() {
            const segments = findChild(test.page, "taskKeepSegments")
            compare(segments.currentIndex, 1)

            segments.select(2)

            compare(AppSettings.values["taskHistory.keepDays"], 90)
            compare(AppSettings.values["taskHistory.keep"], "days")
            compare(AppSettings.globalWrites, 1)
            compare(AppSettings.deviceWrites, 0)
            tryCompare(segments, "currentIndex", 2)
        }

        function test_R12_foreverKeepsTheDayCountAndADayChoiceBringsItBack() {
            const segments = findChild(test.page, "taskKeepSegments")

            segments.select(3)

            compare(AppSettings.values["taskHistory.keep"], "forever")
            compare(AppSettings.values["taskHistory.keepDays"], 30)
            tryCompare(segments, "currentIndex", 3)

            segments.select(0)

            compare(AppSettings.values["taskHistory.keep"], "days")
            compare(AppSettings.values["taskHistory.keepDays"], 7)
            tryCompare(segments, "currentIndex", 0)
            compare(AppSettings.globalWrites, 2)
        }

        function test_R12_aDayCountOutsideTheChoicesLeavesEveryChoiceUnselected() {
            AppSettings.values = ({ "taskHistory.keep": "days", "taskHistory.keepDays": 14 })

            const row = findChild(test.page, "taskKeepRow")
            const segments = findChild(test.page, "taskKeepSegments")
            compare(segments.currentIndex, -1)
            compare(row.note, "Kept for 14 day(s) · 0 B used")

            segments.select(1)

            compare(AppSettings.values["taskHistory.keepDays"], 30)
            tryCompare(segments, "currentIndex", 1)
            tryCompare(row, "note", "0 B used")
        }

        function test_R12_theRowSaysHowMuchTheRecordsUse() {
            const row = findChild(test.page, "taskKeepRow")
            compare(TaskRecords.usageCalls, 1)
            compare(row.note, "0 B used")

            TaskRecords.usedBytes = 1234
            TaskRecords.recordsChanged()
            compare(TaskRecords.usageCalls, 2)
            compare(row.note, "1.2 KB used")

            TaskRecords.usedBytes = 12 * 1024 * 1024
            TaskRecords.recordsChanged()
            compare(row.note, "12.0 MB used")

            TaskRecords.usedBytes = 5 * 1024 * 1024
            TaskRecords.recordsChanged()
            compare(row.note, "5.0 MB used")

            TaskRecords.usedBytes = 2 * 1024 * 1024 * 1024
            TaskRecords.recordsChanged()
            compare(row.note, "2.0 GB used")
        }

        function test_R12_aRetentionProblemIsShownBeforeTheUsage() {
            TaskRecords.keepProblem = "Some old records could not be removed"

            const row = findChild(test.page, "taskKeepRow")
            compare(row.note, "Some old records could not be removed · 0 B used")
        }

        function test_R12_clearingTheRecordsTakesTheUsageBackToZero() {
            TaskRecords.usedBytes = 4096
            TaskRecords.recordsChanged()
            const row = findChild(test.page, "taskKeepRow")
            compare(row.note, "4.0 KB used")

            const button = findChild(test.page, "clearTaskRecordsButton")
            verify(button !== null)
            button.clicked()

            compare(TaskRecords.calls.filter(call => call.call === "clearAll").length, 1)
            compare(TaskRecords.usedBytes, 0)
            compare(row.note, "0 B used")
        }

        function test_R12_aClearThatFailsSaysSo() {
            TaskRecords.usedBytes = 4096
            TaskRecords.recordsChanged()
            TaskRecords.clearWorks = false

            const button = findChild(test.page, "clearTaskRecordsButton")
            verify(button !== null)
            button.clicked()

            const notice = findChild(test.page, "recordsNotice")
            verify(notice !== null)
            tryVerify(() => notice.opened)
            compare(notice.tone, "bad")
            compare(findChild(notice.contentItem, "message").text, "Could not clear the task run records")
            compare(findChild(test.page, "taskKeepRow").note, "4.0 KB used")
            notice.close()
        }
    }
}
