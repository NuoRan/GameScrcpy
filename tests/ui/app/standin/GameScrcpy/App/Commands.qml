pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var shortcuts: ({})
    property var conflictsOf: ({})

    function trigger(id, target) {
        calls = calls.concat([[id, target]])
    }

    function conflicts(commandId, keys) {
        return conflictsOf[commandId] ?? []
    }

    function keyCapsOf(keys) {
        return String(keys).split("+").filter(part => part !== "")
    }

    function icon(commandId) {
        return ""
    }

    function setShortcut(commandId, keys) {
        const next = Object.assign({}, shortcuts)
        next[commandId] = keys
        shortcuts = next
        calls = calls.concat([{ call: "setShortcut", id: commandId, keys: keys }])
        return []
    }

    function resetShortcut(commandId) {
        const next = Object.assign({}, shortcuts)
        delete next[commandId]
        shortcuts = next
        calls = calls.concat([{ call: "resetShortcut", id: commandId }])
    }
}
