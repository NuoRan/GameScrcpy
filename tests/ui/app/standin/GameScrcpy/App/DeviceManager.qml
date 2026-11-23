pragma Singleton

import QtQuick

QtObject {
    property var calls: []

    function stopTask(id, serial) {
        calls = calls.concat([{ call: "stopTask", id: id, serial: serial }])
    }

    function openTaskLogic(id) {
        calls = calls.concat([{ call: "openTaskLogic", id: id }])
        return ""
    }
}
