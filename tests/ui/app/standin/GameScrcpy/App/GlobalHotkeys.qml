pragma Singleton

import QtQuick

QtObject {
    property bool active: true
    property var keys: ({})
    property var problems: ({})
    property var presses: []

    function allowed(command) {
        return ["mirror.record", "device.keymap", "device.profile.next", "app.mainWindow"].indexOf(command) >= 0
    }

    function keyOf(command) {
        return keys[command] ?? ""
    }

    function problemOf(command) {
        return problems[command] ?? ""
    }

    function keyCapsOf(command) {
        return []
    }

    function setKey(command, combination) {
        const next = Object.assign({}, keys)
        next[command] = combination
        keys = next
    }

    function clearKey(command) {
        const next = Object.assign({}, keys)
        delete next[command]
        keys = next
    }

    function registeredCount() {
        return 0
    }

    signal changed()
    signal pressed(string command)
}