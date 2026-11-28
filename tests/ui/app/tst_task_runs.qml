import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 800

    Loader {
        id: loader

        source: "../../../src/app/qml/TaskRunsDialog.qml"
    }

    TestCase {
        name: "TaskRunsDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            TaskRecords.runs.clear()
            TaskRecords.runs.append({ runId: "empty", phone: "Pixel 8", startedMs: 0, durationMs: 1000,
                                      result: "failed", message: "No phone", stepCount: 0 })
            TaskRecords.runs.append({ runId: "full", phone: "Pixel 8", startedMs: 0, durationMs: 4000,
                                      result: "done", message: "", stepCount: 2 })
        }

        function openButtonOf(dialog, runId) {
            dialog.openRun = runId
            const list = findChild(dialog.contentItem, "taskRunList")
            for (let index = 0; index < list.contentItem.children.length; ++index) {
                const row = list.contentItem.children[index]
                if (row.objectName === "taskRunRow" && row.runId === runId)
                    return findChild(row, "openTaskStep")
            }
            return null
        }

        function test_R12_onlyARunWithStepsOffersToOpenAStep() {
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const none = openButtonOf(dialog, "empty")
            verify(none !== null)
            verify(!none.parent.visible)
            const some = openButtonOf(dialog, "full")
            verify(some !== null)
            tryVerify(() => some.parent.visible)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        function test_R12_theBodyIsAsTallAsTheRunsItLists() {
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const list = findChild(dialog.contentItem, "taskRunList")
            tryVerify(() => list.height > 0)
            verify(dialog.implicitContentHeight >= list.height)
            verify(dialog.availableHeight >= list.height)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }
    }
}
