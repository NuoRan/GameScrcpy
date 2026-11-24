pragma Singleton

import QtQuick

QtObject {
    property var panels: []
    property var calls: []

    signal treeChanged(string key)

    function send(logic, name, type, id, value) {
        calls = calls.concat([{ call: "send", logic: logic, name: name, type: type, id: id, value: value }])
        return true
    }

    function iconOf(name) {
        return ""
    }

    function tree(key) {
        return ({})
    }
}
