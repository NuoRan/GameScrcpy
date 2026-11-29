pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property string clashText: "This task has both task.gsbp and task.ts. Choose one of them as its entry in the "
                               + "task settings."
    property var examples: []
    property var tasks: []
    property string revealProblem: ""

    function copyExample(id) {
        remember({ call: "copyExample", id: id })
        return "copied"
    }

    function add(name, kind) {
        remember({ call: "add", name: name, kind: kind })
        return "new-task"
    }

    function phonesToRun(phones, serials) {
        return serials
    }

    function remember(what: var) {
        calls = calls.concat([what])
    }

    function setPhones(id, serials) {
        remember({ call: "setPhones", id: id, serials: serials })
        return true
    }

    function setDays(id, days) {
        remember({ call: "setDays", id: id, days: days })
        return true
    }

    function rename(id, name) {
        remember({ call: "rename", id: id, name: name })
        return true
    }

    function setSchedule(id, mode, time) {
        remember({ call: "setSchedule", id: id, mode: mode, time: time })
        return true
    }

    function setProfile(id, profile) {
        remember({ call: "setProfile", id: id, profile: profile })
        return true
    }

    function setValue(id, name, value) {
        remember({ call: "setValue", id: id, name: name, value: value })
        return true
    }

    function setOption(id, key, value) {
        remember({ call: "setOption", id: id, key: key, value: value })
        return true
    }

    function setEntry(id, name) {
        remember({ call: "setEntry", id: id, name: name })
        return true
    }

    function entryClashText() {
        return clashText
    }

    function remove(id) {
        remember({ call: "remove", id: id })
        return true
    }

    function copyToMine(source) {
        remember({ call: "copyToMine", source: source })
        return ""
    }

    function reveal(id) {
        remember({ call: "reveal", id: id })
        return revealProblem
    }
}
