pragma Singleton

import QtQuick

QtObject {
    property var panels: []
    property var calls: []

    signal treeChanged(string key)
    signal closeRequested(string key)

    property var sideStates: ({})

    property var trees: ({})

    function send(logic, name, type, id, value) {
        calls = calls.concat([{ call: "send", logic: logic, name: name, type: type, id: id, value: value }])
        return true
    }

    function iconOf(name) {
        return ""
    }

    function tree(key) {
        return trees[key] ?? ({})
    }

    function sideState(serial) {
        return sideStates[serial] ?? ({})
    }

    function setSideState(serial, panel, open, width) {
        sideStates = Object.assign({}, sideStates, { [serial]: { panel: panel, open: open, width: width } })
    }
}
