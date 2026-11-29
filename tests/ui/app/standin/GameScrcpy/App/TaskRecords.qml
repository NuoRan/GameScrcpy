pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property string keepProblem: ""
    property var stepsOf: ({})
    property real usedBytes: 0
    property int usageCalls: 0
    property bool clearWorks: true
    readonly property ListModel runs: ListModel {
        property string task
    }
    component StepsModel: ListModel {
        property string leadFrame
    }
    readonly property StepsModel steps: StepsModel {}

    signal recordsChanged()

    function summaryOf(runId) {
        const run = stepsOf[runId]
        return run ? { runId: runId, stepCount: run.steps.length } : ({})
    }

    function usageBytes(task) {
        usageCalls += 1
        return usedBytes
    }

    function openRun(runId) {
        calls = calls.concat([{ call: "openRun", runId: runId }])
        steps.clear()
        const run = stepsOf[runId]
        for (const step of run ? run.steps : [])
            steps.append(step)
        steps.leadFrame = run ? run.leadFrame : ""
    }

    function closeRun() {
        calls = calls.concat([{ call: "closeRun" }])
        steps.clear()
        steps.leadFrame = ""
    }

    function clearTask(taskId) {
        calls = calls.concat([{ call: "clearTask", taskId: taskId }])
        return true
    }

    function clearAll() {
        calls = calls.concat([{ call: "clearAll" }])
        if (!clearWorks)
            return false
        usedBytes = 0
        recordsChanged()
        return true
    }

    function refresh() {
    }
}
