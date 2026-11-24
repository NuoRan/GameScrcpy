pragma Singleton

import QtQuick

QtObject {
    property ListModel rows: ListModel {}
    property bool busy: false
    property bool waiting: false
    property bool asking: false
    property var choice: ({})
    property bool seesDevice: true
    property bool seesProfile: true
    property bool seesBlueprint: true
    property bool seesLogs: true
    property var calls: []

    function send(text) {
        calls = calls.concat([{ call: "send" }])
        return true
    }

    function stop() {
        calls = calls.concat([{ call: "stop" }])
    }

    function clear() {
        calls = calls.concat([{ call: "clear" }])
    }

    function note(text) {
        calls = calls.concat([{ call: "note" }])
    }

    function allow(row, always) {
        calls = calls.concat([{ call: "allow", row: row, always: always }])
    }

    function refuse(row) {
        calls = calls.concat([{ call: "refuse", row: row }])
    }
}