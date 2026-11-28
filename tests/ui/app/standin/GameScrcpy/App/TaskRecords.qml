pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property string keepProblem: ""
    property var stepsOf: ({})
    readonly property ListModel runs: ListModel {
        property string task
    }
    readonly property ListModel steps: ListModel {
        property string leadFrame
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
        return true
    }

    function refresh() {
    }
}
