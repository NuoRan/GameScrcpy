pragma Singleton

import QtQuick

ListModel {
    dynamicRoles: true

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
