pragma Singleton

import QtQuick

QtObject {
    property var states: ({})
    property int sources: 0
    property bool checking: false
    property string downloading: ""
    property real progress: 0
    property string saveProblem: ""
    property int queued: 0
    property bool updatingAll: false
    property int updateAllCalls: 0

    signal queueChanged()

    function check() {
    }

    function update(id) {
    }

    function skip(id) {
    }

    function cancel() {
    }

    function release() {
    }

    function retrySave() {
    }

    function updateAll() {
        updateAllCalls += 1
    }
}
