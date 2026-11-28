pragma Singleton

import QtQuick

QtObject {
    property var details: ({})
    property var examples: []
    property var mine: []
    property var calls: []
    property var icons: ["sparkles", "copy", "workflow"]

    signal componentRemoved(string ref)

    function remove(ref) {
        calls = calls.concat([{ call: "remove", ref: ref }])
        const kept = mine.filter(entry => entry.ref !== ref)
        if (kept.length === mine.length)
            return false
        mine = kept
        componentRemoved(ref)
        return true
    }

    function setInfo(ref, key, value) {
        calls = calls.concat([{ call: "setInfo", ref: ref, key: key, value: value }])
        const info = Object.assign({}, details[ref] ?? ({}))
        info[key] = value
        const next = Object.assign({}, details)
        next[ref] = info
        details = next
        return true
    }

    function copyToMine(ref) {
        calls = calls.concat([{ call: "copyToMine", ref: ref }])
        return ""
    }
}
