pragma Singleton

import QtQuick

QtObject {
    property var globals: []
    property var problems: ({})
    property var eligible: ["mirror.record", "device.keymap", "device.profile.next", "app.mainWindow"]

    function isGlobal(command) {
        return globals.indexOf(command) >= 0
    }

    function problemOf(command) {
        return problems[command] ?? ""
    }

    function setGlobal(command, on) {
        const next = globals.filter(entry => entry !== command)
        if (on)
            next.push(command)
        globals = next
    }

    function registeredCount() {
        return 0
    }

    signal changed()
}