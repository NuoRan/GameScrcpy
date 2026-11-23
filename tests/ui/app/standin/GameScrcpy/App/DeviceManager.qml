pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var mirrors: []

    function stopTask(id, serial) {
        calls = calls.concat([{ call: "stopTask", id: id, serial: serial }])
    }

    function openTaskLogic(id) {
        calls = calls.concat([{ call: "openTaskLogic", id: id }])
        return ""
    }

    function editProfile(serial, id) {
        return false
    }
}
