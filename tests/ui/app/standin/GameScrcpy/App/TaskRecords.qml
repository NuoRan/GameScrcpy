pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property string keepProblem: ""
    readonly property ListModel runs: ListModel {
        property string task
    }
    readonly property ListModel steps: ListModel {}

    function openRun(runId) {
        calls = calls.concat([{ call: "openRun", runId: runId }])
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
