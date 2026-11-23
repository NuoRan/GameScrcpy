import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 500
    height: 400

    Loader {
        id: loader

        width: parent.width
        height: parent.height
        source: "../../../src/app/qml/TaskEntryChoice.qml"
    }

    TestCase {
        name: "TaskEntryChoice"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            TaskLibrary.calls = []
            verify(loader.item !== null)
            loader.item.task = null
        }

        function test_r10StaysOutOfTheWayWithOneEntry() {
            loader.item.task = { id: "farm", entries: ["task.gsbp"], entry: "task.gsbp", entryClash: false }
            verify(!loader.item.visible)
        }

        function test_r10AsksWhichEntryWhenBothFilesExist() {
            loader.item.task = { id: "farm", entries: ["task.gsbp", "task.ts"], entry: "", entryClash: true }
            verify(loader.item.visible)

            const choice = findChild(loader.item, "taskEntryChoice")
            verify(choice !== null)
            compare(choice.currentIndex, -1)

            const problem = findChild(loader.item, "taskEntryProblem")
            verify(problem.visible)
            compare(problem.text, TaskLibrary.clashText)

            choice.select(1)
            compare(TaskLibrary.calls.length, 1)
            compare(TaskLibrary.calls[0].call, "setEntry")
            compare(TaskLibrary.calls[0].id, "farm")
            compare(TaskLibrary.calls[0].name, "task.ts")
        }

        function test_r10ShowsTheChosenEntry() {
            loader.item.task = { id: "farm", entries: ["task.gsbp", "task.ts"], entry: "task.ts", entryClash: false }
            const choice = findChild(loader.item, "taskEntryChoice")
            compare(choice.currentIndex, 1)
            verify(!findChild(loader.item, "taskEntryProblem").visible)

            choice.select(0)
            compare(TaskLibrary.calls.length, 1)
            compare(TaskLibrary.calls[0].name, "task.gsbp")
        }
    }
}
