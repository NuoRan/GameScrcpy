pragma Singleton

import QtQuick

QtObject {
    property var states: ({})
    property int sources: 0
    property bool checking: false
    property string downloading: ""
    property real progress: 0
    property string saveProblem: ""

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
}
