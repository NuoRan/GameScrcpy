pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var examples: []
    property var tasks: []

    function copyExample(id) {
        calls = calls.concat([{ call: "copyExample", id: id }])
        return "copied"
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

    function setValue(id, name, value) {
        remember({ call: "setValue", id: id, name: name, value: value })
        return true
    }

    function setOption(id, key, value) {
        remember({ call: "setOption", id: id, key: key, value: value })
        return true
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
    }
}
