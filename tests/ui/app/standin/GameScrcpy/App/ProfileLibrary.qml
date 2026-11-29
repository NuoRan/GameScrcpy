pragma Singleton

import QtQuick

QtObject {
    property var entries: []
    property var names: ({})
    property int nameLimit: 64
    property var allTemplates: []
    property var calls: []
    property var usage: ({})
    property var stats: ({})
    property string renameProblem: ""
    property string openFolderProblem: ""
    property bool removeWorks: true

    function lastWriteBusy() {
        return false
    }

    function rename(id, name) {
        calls = calls.concat([{ call: "rename", id: id, name: name }])
        return renameProblem === ""
    }

    function remove(id) {
        calls = calls.concat([{ call: "remove", id: id }])
        return removeWorks
    }

    function duplicate(id, name) {
        calls = calls.concat([{ call: "duplicate", id: id, name: name }])
        return name === "" ? "" : "dup"
    }

    function nameOf(id) {
        return names[id] ?? ""
    }

    function lastRenameProblem() {
        return renameProblem
    }

    function templates() {
        return allTemplates
    }

    function createFromTemplate(template, name, game, portrait) {
        calls = calls.concat([{ call: "createFromTemplate", template: template, name: name, game: game,
                                portrait: portrait }])
        return "made"
    }

    function createAndApply(template, name, game, portrait, serial) {
        calls = calls.concat([{ call: "createAndApply", template: template, name: name, game: game,
                                portrait: portrait, serial: serial }])
        return { id: "made", applied: true, previous: "old" }
    }

    function applyAfterCreate(serial, id) {
        calls = calls.concat([{ call: "applyAfterCreate", serial: serial, id: id }])
        return "old"
    }

    function undoApply(serial, applied, previous) {
        calls = calls.concat([{ call: "undoApply", serial: serial, applied: applied, previous: previous }])
        return true
    }

    function setApp(id, app) {
        calls = calls.concat([{ call: "setApp", id: id, app: app }])
    }

    function openFolder() {
        calls = calls.concat([{ call: "openFolder" }])
        return openFolderProblem
    }
}
