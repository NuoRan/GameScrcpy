import QtQuick
import QtTest
import GameScrcpy.Theme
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

        readonly property string picture: Qt.resolvedUrl("../../data/scripts/sleep-find/res/coin.png").toString()
                                             .replace("file:///", "")

        function init() {
            failOnWarning(/.?/)
            TaskRecords.calls = []
            TaskRecords.stepsOf = ({})
            TaskRecords.steps.clear()
            TaskRecords.steps.leadFrame = ""
            TaskRecords.runs.clear()
            TaskRecords.runs.append({ runId: "empty", phone: "Pixel 8", startedMs: 0, durationMs: 1000,
                                      result: "failed", message: "No phone", stepCount: 0 })
            TaskRecords.runs.append({ runId: "full", phone: "Pixel 8", startedMs: 0, durationMs: 4000,
                                      result: "done", message: "", stepCount: 2 })
        }

        function rowOf(dialog, runId) {
            const list = findChild(dialog.contentItem, "taskRunList")
            for (let index = 0; index < list.contentItem.children.length; ++index) {
                const row = list.contentItem.children[index]
                if (row.objectName === "taskRunRow" && row.runId === runId)
                    return row
            }
            return null
        }

        function step(name, frame) {
            return { name: name, durationMs: 1000, result: "done", message: "", frame: frame }
        }

        function expand(dialog, runId) {
            const row = rowOf(dialog, runId)
            verify(row !== null)
            mouseClick(findChild(row, "taskRunHead"))
            tryVerify(() => dialog.openRun === runId)
            return row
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

        function test_R12_aRunWithoutStepsSaysSoInsteadOfShowingAnEmptyPicture() {
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const row = expand(dialog, "empty")
            const frame = findChild(row, "taskRunFrame")
            verify(frame !== null)
            verify(!frame.visible)
            const none = findChild(row, "taskRunNoSteps")
            verify(none !== null)
            tryVerify(() => none.visible)
            verify(none.height > 0)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        function test_R12_aRunWithStepsButNoPicturesGivesTheStepsTheWholeWidth() {
            TaskRecords.stepsOf = { full: { steps: [step("Enter the lobby", ""), step("Pick a stage", "")], leadFrame: "" } }
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const row = expand(dialog, "full")
            verify(!findChild(row, "taskRunFrame").visible)
            verify(!findChild(row, "taskRunNoSteps").visible)
            const steps = findChild(row, "taskRunSteps")
            tryCompare(steps, "x", Theme.space.sm)
            compare(steps.width, row.width - Theme.space.sm)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        function test_R12_aRunWithPicturesOpensOnItsLeadPicture() {
            TaskRecords.stepsOf = { full: { steps: [step("Enter the lobby", ""), step("Pick a stage", picture)],
                                            leadFrame: picture } }
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const row = expand(dialog, "full")
            const frame = findChild(row, "taskRunFrame")
            tryVerify(() => frame.visible)
            compare(dialog.shownFrame, picture)
            const steps = findChild(row, "taskRunSteps")
            compare(steps.x, frame.x + frame.width + Theme.space.md)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        function test_R12_closingTheDialogClosesTheRunThatWasOpen() {
            TaskRecords.stepsOf = { full: { steps: [step("Enter the lobby", picture)], leadFrame: picture } }
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            expand(dialog, "full")
            compare(TaskRecords.steps.count, 1)
            dialog.close()
            tryVerify(() => !dialog.visible)
            compare(dialog.openRun, "")
            compare(dialog.shownFrame, "")
            compare(TaskRecords.steps.count, 0)
            verify(TaskRecords.calls.some(call => call.call === "closeRun"))
        }

        function stepRows(row) {
            const column = findChild(row, "taskRunSteps")
            const rows = []
            for (let index = 0; index < column.children.length; ++index) {
                if (column.children[index].objectName === "taskRunStep")
                    rows.push(column.children[index])
            }
            return rows
        }

        function test_R12_stepsOfARunWithoutPicturesDrawNoPictureSlots() {
            TaskRecords.stepsOf = { full: { steps: [step("Enter the lobby", ""), step("Pick a stage", "")], leadFrame: "" } }
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const row = expand(dialog, "full")
            tryVerify(() => stepRows(row).length === 2)
            for (const each of stepRows(row))
                verify(!findChild(each, "taskRunStepThumb").visible)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        function test_R12_aStepWithoutAPictureNeitherDrawsABlackFrameNorBlanksTheShownPicture() {
            TaskRecords.stepsOf = { full: { steps: [step("Enter the lobby", ""), step("Pick a stage", picture)],
                                            leadFrame: picture } }
            const dialog = loader.item
            dialog.show("task", "Task")
            tryVerify(() => dialog.opened)
            const row = expand(dialog, "full")
            tryVerify(() => stepRows(row).length === 2)
            const bare = stepRows(row)[0]
            waitForItemPolished(row)
            waitForItemPolished(findChild(row, "taskRunSteps"))
            const slot = findChild(bare, "taskRunStepThumb")
            verify(slot.visible)
            verify(!Qt.colorEqual(slot.color, Theme.colors.videoBackdrop))
            verify(Qt.colorEqual(findChild(stepRows(row)[1], "taskRunStepThumb").color, Theme.colors.videoBackdrop))
            mouseClick(bare)
            compare(dialog.openRun, "full")
            compare(dialog.shownFrame, picture)
            dialog.close()
            tryVerify(() => !dialog.visible)
        }
    }
}
